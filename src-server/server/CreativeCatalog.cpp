#include "server/CreativeCatalog.h"

#include <algorithm>
#include <atomic>
#include <exception>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <fmt/format.h>

#include "ll/api/memory/Hook.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/FloatTag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/deps/shared_types/item/CreativeItemCategory.h"
#include "mc/network/packet/CreativeContentPacket.h"
#include "mc/network/packet/CreativeContentPacketPayload.h"
#include "mc/network/packet/CreativeGroupInfoPayload.h"
#include "mc/network/packet/CreativeItemEntryPayload.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/CraftingItemCatalogMergeResult.h"
#include "mc/world/item/CreativeItemInitializer.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemInstance.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/registry/CreativeGroupInfo.h"
#include "mc/world/item/registry/CreativeItemEntry.h"
#include "mc/world/item/registry/CreativeItemGroupCategory.h"
#include "mc/world/item/registry/CreativeItemRegistry.h"
#include "mc/world/item/registry/ItemRegistryRef.h"
#include "mc/world/level/Level.h"
#ifdef TACZ_CLIENT
#include "mc/client/game/IClientInstance.h"
#endif

#include "gun/WorkbenchCraft.h"
#include "mod/TaczMod.h"
#include "model/AmmoBox.h"
#include "model/TaczBlocks.h"
#include "nbt/AmmoBoxItem.h"
#include "nbt/PackItem.h"
#include "pack/CreativeCatalog.h"

inline bool operator==(CreativeItemNetId const& a, CreativeItemNetId const& b) noexcept {
    return a.mRawId == b.mRawId;
}

template <>
struct std::hash<CreativeItemNetId> {
    size_t operator()(CreativeItemNetId const& id) const noexcept { return std::hash<uint>{}(id.mRawId); }
};

namespace tacz::server::creative {

namespace {

static_assert(std::is_same_v<
              decltype(&CreativeItemInitializer::initializeFromCraftingItemCatalog),
              void (CreativeItemInitializer::*)(CraftingItemCatalogMergeResult const&)>);
static_assert(std::is_same_v<
              decltype(&CreativeItemInitializer::_addLooseCreativeItem),
              void (CreativeItemInitializer::*)(ItemInstance const&)>);

bool                hooked            = false;
bool                looseHooked       = false;
bool                packetPayloadHook = false;
std::atomic<size_t> suppressedLooseCount{0};
std::atomic<bool>   hasPrunedCreativeEntries{false};

LL_TYPE_INSTANCE_HOOK(
    FilterPrunedCreativePacketHook,
    ll::memory::HookPriority::Normal,
    CreativeContentPacketPayload,
    &CreativeContentPacketPayload::$ctor,
    void*,
    Bedrock::NonOwnerPointer<CreativeItemRegistry const> creativeItemRegistryForWrite
) {
    auto const regCopy = creativeItemRegistryForWrite;
    void*      res     = origin(std::move(creativeItemRegistryForWrite));
    if (!hasPrunedCreativeEntries.load(std::memory_order_acquire)) return res;
    auto const* reg = regCopy.get();
    if (!reg) return res;
    auto const& netIdIndex = reg->mCreativeNetIdIndex.get();
    if (netIdIndex.empty()) return res;

    std::unordered_set<uint> liveNetRawIds;
    liveNetRawIds.reserve(netIdIndex.size());
    for (auto const& [netId, _] : netIdIndex) {
        liveNetRawIds.insert(netId.mRawId);
    }
    std::erase_if(this->mEntries.get(), [&](CreativeItemEntryPayload const& entry) {
        return !liveNetRawIds.contains(entry.mCreativeItemNetId.get().mRawId);
    });
    return res;
}

bool isSuppressedLooseCreativeItem(std::string_view typeName) {
    return gun::workbench::isWorkbenchBlockName(typeName)
        || model::blocks::isTaczDecorationBlockName(typeName)
        || typeName == "tacz:gun_pegboard"
        || typeName == "tacz:glow_gun_pegboard"
        || typeName == "tacz:gun_display_case"
        || typeName == "tacz:ammo_storage"
        || typeName == "tacz:ammo_storage_gold"
        || typeName == "tacz:ammo_storage_diamond"
        || typeName == "tacz:ammo_box"
        || typeName == "tacz:target_minecart"
        || typeName == pack::itemType(pack::ItemKind::Gun)
        || typeName == pack::itemType(pack::ItemKind::Attachment)
        || typeName == pack::itemType(pack::ItemKind::Ammo);
}

LL_TYPE_INSTANCE_HOOK(
    SuppressLooseTaczItemsHook,
    ll::memory::HookPriority::Normal,
    CreativeItemInitializer,
    &CreativeItemInitializer::_addLooseCreativeItem,
    void,
    ItemInstance const& itemInstance
) {
    if (!itemInstance.isNull() && isSuppressedLooseCreativeItem(itemInstance.getTypeName())) {
        suppressedLooseCount.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    origin(itemInstance);
}

std::unique_ptr<CompoundTag> buildUserData(nlohmann::json const& values) {
    auto tag = std::make_unique<CompoundTag>();
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (it->is_boolean()) {
            (*tag)[it.key()] = ByteTag{it->get<bool>() ? 1 : 0};
        } else if (it->is_number_integer()) {
            (*tag)[it.key()] = IntTag{it->get<int>()};
        } else if (it->is_number_float()) {
            (*tag)[it.key()] = FloatTag{it->get<float>()};
        } else if (it->is_string()) {
            (*tag)[it.key()] = StringTag{it->get<std::string>()};
        }
    }
    return tag;
}

bool fillCreativeStack(ItemStack& out, Item const& baseItem, nlohmann::json const& userData) {
    out.reinit(baseItem, 1, 0);
    if (out.isNull()) return false;
    if (userData.is_object() && !userData.empty()) {
        out.setUserData(buildUserData(userData));
    }
    return true;
}

struct PreparedGroup {
    std::string            name;
    pack::ItemKind         kind;
    bool                   isWorkbenchGroup    = false;
    bool                   isConstructionGroup = false;
    ItemStack              icon;
    std::vector<ItemStack> items;
};

std::string creativeStackKey(ItemStackBase const& stack) {
    if (stack.isNull()) return {};
    std::string key = stack.getTypeName();
    key.push_back('|');
    key += std::to_string(stack.getAuxValue());
    key.push_back('|');
    if (stack.mUserData) {
        key += stack.mUserData->toSnbt(SnbtFormat::Minimize);
    }
    return key;
}

std::vector<PreparedGroup> buildPreparedCreativeGroups(
    pack::GunPackRegistry const& packs,
    ItemRegistryRef const&       itemRegistry,
    ll::io::Logger&              logger
) {
    auto plan = pack::buildCreativeCatalog(packs);
    {
        auto boxes = pack::builtinAmmoBoxCreativeItems();
        if (!boxes.empty()) {
            auto ammoIt = std::find_if(plan.groups.begin(), plan.groups.end(), [](auto const& g) {
                return g.name == pack::CreativeAmmoGroup.groupName;
            });
            if (ammoIt != plan.groups.end()) {
                ammoIt->items.insert(
                    ammoIt->items.begin(),
                    std::make_move_iterator(boxes.begin()),
                    std::make_move_iterator(boxes.end())
                );
            } else {
                plan.groups.push_back(pack::CreativeCatalogGroup{
                    std::string(pack::CreativeAmmoGroup.groupName),
                    pack::ItemKind::Ammo,
                    std::string(pack::CreativeAmmoGroup.typeKey),
                    boxes.front(),
                    std::move(boxes),
                    false,
                });
            }
        }
    }
    {
        auto deco = pack::builtinDecorationCreativeItems();
        if (!deco.empty()) {
            plan.groups.push_back(pack::CreativeCatalogGroup{
                std::string(pack::CreativeBlocksGroup.groupName),
                pack::ItemKind::Gun,
                std::string(pack::CreativeBlocksGroup.typeKey),
                deco.front(),
                std::move(deco),
                false,
            });
        }
    }

    auto resolveBase = [&](std::string_view itemName) -> WeakPtr<Item> {
        return itemRegistry.getItem(HashedString{itemName});
    };
    WeakPtr<Item> const gunBase        = resolveBase(pack::itemType(pack::ItemKind::Gun));
    WeakPtr<Item> const attachmentBase = resolveBase(pack::itemType(pack::ItemKind::Attachment));
    WeakPtr<Item> const ammoBase       = resolveBase(pack::itemType(pack::ItemKind::Ammo));

    auto baseFor = [&](pack::ItemKind kind) -> Item const* {
        WeakPtr<Item> const& ref = kind == pack::ItemKind::Gun
                                     ? gunBase
                                     : (kind == pack::ItemKind::Attachment ? attachmentBase : ammoBase);
        return (!ref.expired() && ref.get() != nullptr) ? ref.get() : nullptr;
    };
    std::map<std::string, WeakPtr<Item>, std::less<>> blockBases;
    auto baseForCatalogItem = [&](pack::CreativeCatalogItem const& entry, pack::ItemKind fallbackKind) -> Item const* {
        if (!entry.isBlock || entry.itemName.empty()) return baseFor(fallbackKind);
        auto it = blockBases.find(entry.itemName);
        if (it == blockBases.end()) {
            it = blockBases.emplace(entry.itemName, resolveBase(entry.itemName)).first;
        }
        return (!it->second.expired() && it->second.get() != nullptr) ? it->second.get() : nullptr;
    };

    if (plan.gunCount > 0 && !baseFor(pack::ItemKind::Gun)) {
        logger.warn("[creative] base item missing in ItemRegistry: {}", pack::itemType(pack::ItemKind::Gun));
    }
    if (plan.attachmentCount > 0 && !baseFor(pack::ItemKind::Attachment)) {
        logger.warn(
            "[creative] base item missing in ItemRegistry: {}",
            pack::itemType(pack::ItemKind::Attachment)
        );
    }
    if (plan.ammoCount > 0 && !baseFor(pack::ItemKind::Ammo)) {
        logger.warn("[creative] base item missing in ItemRegistry: {}", pack::itemType(pack::ItemKind::Ammo));
    }

    std::vector<PreparedGroup> prepared;
    prepared.reserve(plan.groups.size());

    for (auto const& group : plan.groups) {
        auto& out               = prepared.emplace_back();
        out.name                = group.name;
        out.kind                = group.kind;
        out.isWorkbenchGroup    = group.isWorkbenchGroup;
        out.isConstructionGroup = group.isWorkbenchGroup || group.name == pack::CreativeBlocksGroup.groupName;
        out.items.reserve(group.items.size());

        for (auto const& entry : group.items) {
            Item const* base = baseForCatalogItem(entry, group.kind);
            if (!base) continue;
            auto& stack = out.items.emplace_back();
            if (!fillCreativeStack(stack, *base, entry.userData)) {
                out.items.pop_back();
                continue;
            }
            if (!entry.isBlock && entry.identity.kind == pack::ItemKind::Gun) {
                if (auto const* gun = packs.gun(entry.identity.id)) {
                    auto tag = stack.mUserData ? stack.mUserData->clone() : std::make_unique<CompoundTag>();
                    nbt::applyDefaultBuiltInAttachments(*tag, packs, gun->data);
                    stack.setUserData(std::move(tag));
                }
            }
        }
        if (out.items.empty()) {
            prepared.pop_back();
            continue;
        }
        Item const* iconBase = baseForCatalogItem(group.icon, group.kind);
        if (!iconBase || !fillCreativeStack(out.icon, *iconBase, group.icon.userData)) {
            out.icon = out.items.front();
        } else if (!group.icon.isBlock && group.icon.identity.kind == pack::ItemKind::Gun) {
            if (auto const* gun = packs.gun(group.icon.identity.id)) {
                auto tag = out.icon.mUserData ? out.icon.mUserData->clone() : std::make_unique<CompoundTag>();
                nbt::applyDefaultBuiltInAttachments(*tag, packs, gun->data);
                out.icon.setUserData(std::move(tag));
            }
        }
    }
    return prepared;
}

struct GroupsRollbackGuard {
    std::vector<CraftingItemCatalogMergeResult::Group>& vec;
    size_t                                              targetSize;

    void rollback() noexcept {
        while (vec.size() > targetSize) {
            vec.pop_back();
        }
    }

    ~GroupsRollbackGuard() { rollback(); }
};

LL_TYPE_INSTANCE_HOOK(
    CreativeCatalogHook,
    ll::memory::HookPriority::Normal,
    CreativeItemInitializer,
    &CreativeItemInitializer::initializeFromCraftingItemCatalog,
    void,
    CraftingItemCatalogMergeResult const& craftingItemCatalogMergeResult
) {
    auto& mod    = TaczMod::getInstance();
    auto& logger = mod.getSelf().getLogger();

    // Never construct or destroy CraftingItemCatalogMergeResult (~CraftingItemCatalogMergeResult
    // is MCNAPI). Borrow the mutable view and roll back every appended Group before returning.
    auto&        catalog            = const_cast<CraftingItemCatalogMergeResult&>(craftingItemCatalogMergeResult);
    auto&        constructionGroups = catalog.mConstructionCategory->mGroups.get();
    auto&        equipmentGroups    = catalog.mEquipmentCategory->mGroups.get();
    size_t const origConstruction   = constructionGroups.size();
    size_t const origEquipment      = equipmentGroups.size();

    GroupsRollbackGuard constructionGuard{constructionGroups, origConstruction};
    GroupsRollbackGuard equipmentGuard{equipmentGroups, origEquipment};

    size_t injectedGroups      = 0;
    size_t injectedGuns        = 0;
    size_t injectedAttachments = 0;
    size_t injectedAmmo        = 0;
    size_t injectedWorkbenches = 0;
    size_t injectedBlocks      = 0;

    try {
        // BDS can build its catalog before LeviLamina enables the mods.
        mod.refreshStartupGunPacks();
        auto packs    = mod.gunPacksSnapshot();
        auto prepared = buildPreparedCreativeGroups(*packs, this->mItemRegistry.get(), logger);

        if (!prepared.empty()) {
            size_t extraConstruction = 0;
            size_t extraEquipment    = 0;
            for (auto const& src : prepared) {
                if (src.isConstructionGroup) ++extraConstruction;
                else ++extraEquipment;
            }
            constructionGroups.reserve(origConstruction + extraConstruction);
            equipmentGroups.reserve(origEquipment + extraEquipment);
            for (auto const& src : prepared) {
                auto& targetGroups = src.isConstructionGroup ? constructionGroups : equipmentGroups;
                auto& dst          = targetGroups.emplace_back();
                dst.mIdentifier->emplace(
                    CraftingItemCatalogMergeResult::Identifier{
                        src.name,
                        static_cast<ItemStackBase const&>(src.icon),
                    }
                );
                auto& dstItems = dst.mItems.get();
                dstItems.reserve(src.items.size());
                for (auto const& stack : src.items) {
                    dstItems.emplace_back(static_cast<ItemStackBase const&>(stack));
                }

                ++injectedGroups;
                if (src.isWorkbenchGroup) injectedWorkbenches += src.items.size();
                else if (src.isConstructionGroup) injectedBlocks += src.items.size();
                else if (src.kind == pack::ItemKind::Gun) injectedGuns += src.items.size();
                else if (src.kind == pack::ItemKind::Attachment) injectedAttachments += src.items.size();
                else injectedAmmo += src.items.size();
            }
        }
    } catch (std::exception const& e) {
        constructionGuard.rollback();
        equipmentGuard.rollback();
        injectedGroups = injectedGuns = injectedAttachments = injectedAmmo = injectedWorkbenches = injectedBlocks = 0;
        logger.warn("[creative] injection setup failed, falling back to vanilla: {}", e.what());
    } catch (...) {
        constructionGuard.rollback();
        equipmentGuard.rollback();
        injectedGroups = injectedGuns = injectedAttachments = injectedAmmo = injectedWorkbenches = injectedBlocks = 0;
        logger.warn("[creative] injection setup failed with unknown exception, falling back to vanilla");
    }

    try {
        suppressedLooseCount.store(0, std::memory_order_relaxed);
        origin(craftingItemCatalogMergeResult);
        logger.debug(
            "[creative] injected groups={} guns={} attachments={} ammo={} workbenches={} blocks={} suppressedLoose={}",
            injectedGroups,
            injectedGuns,
            injectedAttachments,
            injectedAmmo,
            injectedWorkbenches,
            injectedBlocks,
            suppressedLooseCount.load(std::memory_order_relaxed)
        );
    } catch (std::exception const& e) {
        constructionGuard.rollback();
        equipmentGuard.rollback();
        logger.warn("[creative] initializeFromCraftingItemCatalog threw: {}", e.what());
        throw;
    } catch (...) {
        constructionGuard.rollback();
        equipmentGuard.rollback();
        logger.warn("[creative] initializeFromCraftingItemCatalog threw unknown exception");
        throw;
    }
}

static_assert(std::is_same_v<uint, uint32_t>);

CreativeItemGroupCategory* findCreativeCategory(
    std::unordered_map<SharedTypes::CreativeItemCategory, CreativeItemGroupCategory>& categories,
    SharedTypes::CreativeItemCategory                                                 target
) {
    for (auto& [catId, category] : categories) {
        if (catId == target) return &category;
    }
    return nullptr;
}

template <typename MapT>
bool unorderedMapHashMatches(MapT const& map) {
    if (map.empty() || map.bucket_count() == 0) return false;
    size_t checked = 0;
    for (auto const& [key, _] : map) {
        size_t const b     = map.bucket(key);
        bool         found = false;
        for (auto lit = map.begin(b), lend = map.end(b); lit != lend; ++lit) {
            if (lit->first == key) {
                found = true;
                break;
            }
        }
        if (!found) return false;
        if (++checked >= 4) break;
    }
    return true;
}

void eraseCreativeNetIds(
    CreativeItemRegistry&           reg,
    std::unordered_set<uint> const& removedNetRawIds,
    char const*                     side
) {
    if (removedNetRawIds.empty()) return;
    auto& netIdIndex = reg.mCreativeNetIdIndex.get();
    if (unorderedMapHashMatches(netIdIndex)) {
        for (auto it = netIdIndex.begin(); it != netIdIndex.end();) {
            if (removedNetRawIds.contains(it->first.mRawId)) {
                it = netIdIndex.erase(it);
            } else {
                ++it;
            }
        }
    } else {
        TaczMod::getInstance().getSelf().getLogger().warn(
            "[creative] skipped mCreativeNetIdIndex erase on side={} due to hash layout mismatch",
            side
        );
    }
}

void eraseNamedGroups(
    CreativeItemGroupCategory&      category,
    std::unordered_set<uint> const& removedGroupIndexes,
    char const*                     side
) {
    if (removedGroupIndexes.empty()) return;
    auto& namedGroups = category.mNamedGroupIndex.get();
    if (unorderedMapHashMatches(namedGroups)) {
        for (auto it = namedGroups.begin(); it != namedGroups.end();) {
            if (removedGroupIndexes.contains(it->second)) {
                it = namedGroups.erase(it);
            } else {
                ++it;
            }
        }
    } else {
        TaczMod::getInstance().getSelf().getLogger().warn(
            "[creative] skipped mNamedGroupIndex erase on side={} due to hash layout mismatch",
            side
        );
    }
}

// Client-side fallback prune (used when ReloadGunPacksPacket runs independently of server packet).
void pruneCreativeRegistry(CreativeItemRegistry* reg, char const* side) {
    if (!reg) return;

    auto const  packs         = TaczMod::getInstance().gunPacksSnapshot();
    auto&       categories    = reg->mCreativeGroupCategories.get();
    auto&       groups        = reg->mCreativeGroups.get();
    auto const& creativeItems = reg->mCreativeItems.get();

    std::unordered_set<uint> removedNetRawIds;
    size_t                   removedItems    = 0;
    size_t                   remainingGroups = 0;

    for (auto const categoryId :
         {SharedTypes::CreativeItemCategory::Equipment, SharedTypes::CreativeItemCategory::Construction}) {
        CreativeItemGroupCategory* categoryPtr = findCreativeCategory(categories, categoryId);
        if (!categoryPtr) continue;

        CreativeItemGroupCategory& category     = *categoryPtr;
        auto&                      groupIndexes = category.mGroupIndexes.get();
        std::unordered_set<uint>   removedGroupIndexes;

        for (uint const groupIdx : groupIndexes) {
            if (groupIdx >= groups.size()) continue;
            CreativeGroupInfo&     group     = groups[groupIdx];
            std::string_view const groupName = group.mName.get().getString();
            if (!isTaczCreativeGroupName(groupName)) continue;
            if (groupName == pack::CreativeBlocksGroup.groupName) {
                ++remainingGroups;
                continue;
            }

            auto isStackAlive = [&](ItemStackBase const& stack) -> bool {
                if (auto id = nbt::readItemIdentity(stack)) {
                    return isCreativeIdentityAlive(*packs, id);
                }
                if (auto blockId = nbt::readBlockId(stack)) {
                    return packs->block(*blockId) != nullptr;
                }
                if (nbt::isAmmoBoxItem(stack)) {
                    return true;
                }
                return false;
            };

            auto&      itemIndexes = group.mItemIndexes.get();
            bool const iconAlive   = isStackAlive(group.mIcon.get());
            auto       plan        = planCreativeGroupPrune(
                itemIndexes,
                [&](uint32_t entryIdx) {
                    if (entryIdx >= creativeItems.size()) return false;
                    return isStackAlive(creativeItems[entryIdx].mItemInstance.get());
                },
                iconAlive
            );

            if (!plan.removedItemIndexes.empty()) {
                for (uint32_t const removedIdx : plan.removedItemIndexes) {
                    if (removedIdx < creativeItems.size()) {
                        removedNetRawIds.insert(creativeItems[removedIdx].mCreativeNetId.get().mRawId);
                    }
                }
                removedItems += plan.removedItemIndexes.size();
                itemIndexes = std::move(plan.keptItemIndexes);
            }

            if (plan.shouldRemoveGroup) {
                removedGroupIndexes.insert(groupIdx);
                removedGroupIndexes.insert(group.mIndex);
            } else {
                ++remainingGroups;
                if (plan.replacementIconItemIndex) {
                    uint32_t const iconIdx = *plan.replacementIconItemIndex;
                    if (iconIdx < creativeItems.size()) {
                        ItemInstance& icon = group.mIcon.get();
                        icon.~ItemInstance();
                        new (&icon) ItemInstance(
                            static_cast<ItemStackBase const&>(creativeItems[iconIdx].mItemInstance.get())
                        );
                    }
                }
            }
        }

        if (!removedGroupIndexes.empty()) {
            std::erase_if(groupIndexes, [&](uint idx) { return removedGroupIndexes.contains(idx); });
            eraseNamedGroups(category, removedGroupIndexes, side);
        }
    }

    eraseCreativeNetIds(*reg, removedNetRawIds, side);

    TaczMod::getInstance().getSelf().getLogger().debug(
        "[creative] reloaded/pruned side={} removedItems={} remainingGroups={}",
        side,
        removedItems,
        remainingGroups
    );
}

CreativeSyncStats syncCreativeRegistryServer(Level& level) {
    CreativeSyncStats stats;
    auto&             logger  = TaczMod::getInstance().getSelf().getLogger();
    auto              itemReg = level.getItemRegistry();
    auto              regPtr  = itemReg.getCreativeItemRegistry();
    CreativeItemRegistry* reg = regPtr.get();
    if (!reg) return stats;

    auto const packs    = TaczMod::getInstance().gunPacksSnapshot();
    auto const prepared = buildPreparedCreativeGroups(*packs, itemReg, logger);

    std::unordered_map<std::string, PreparedGroup const*> desiredEquipment;
    std::unordered_map<std::string, PreparedGroup const*> desiredConstruction;
    for (auto const& src : prepared) {
        if (src.isConstructionGroup) desiredConstruction.emplace(src.name, &src);
        else desiredEquipment.emplace(src.name, &src);
    }

    // Build set of currently valid NetIds and track the highest raw NetId so any newly
    // added entry is guaranteed a unique, indexed CreativeItemNetId.
    std::unordered_set<uint> activeNetRawIds;
    uint                     maxNetRawId = 0;
    for (auto const& [netId, _] : reg->mCreativeNetIdIndex.get()) {
        activeNetRawIds.insert(netId.mRawId);
        maxNetRawId = std::max(maxNetRawId, netId.mRawId);
    }
    for (auto const& item : reg->mCreativeItems.get()) {
        maxNetRawId = std::max(maxNetRawId, item.mCreativeNetId.get().mRawId);
    }

    std::unordered_set<uint> removedNetRawIds;
    auto&                    categories = reg->mCreativeGroupCategories.get();

    // Phase 1: remove tacz_* groups that are no longer present in the reloaded gun packs.
    for (auto const categoryId :
         {SharedTypes::CreativeItemCategory::Equipment, SharedTypes::CreativeItemCategory::Construction}) {
        CreativeItemGroupCategory* categoryPtr = findCreativeCategory(categories, categoryId);
        if (!categoryPtr) continue;

        auto const& desiredMap = (categoryId == SharedTypes::CreativeItemCategory::Construction)
                                   ? desiredConstruction
                                   : desiredEquipment;

        CreativeItemGroupCategory& category      = *categoryPtr;
        auto&                      groupIndexes  = category.mGroupIndexes.get();
        auto&                      groups        = reg->mCreativeGroups.get();
        auto const&                creativeItems = reg->mCreativeItems.get();
        std::unordered_set<uint>   removedGroupIndexes;

        for (uint const groupIdx : groupIndexes) {
            if (groupIdx >= groups.size()) continue;
            CreativeGroupInfo&     group     = groups[groupIdx];
            std::string_view const groupName = group.mName.get().getString();
            if (!isTaczCreativeGroupName(groupName)) continue;
            if (desiredMap.contains(std::string(groupName))) continue;

            auto& itemIndexes = group.mItemIndexes.get();
            for (uint const entryIdx : itemIndexes) {
                if (entryIdx < creativeItems.size()) {
                    removedNetRawIds.insert(creativeItems[entryIdx].mCreativeNetId.get().mRawId);
                }
            }
            stats.removedItems += itemIndexes.size();
            itemIndexes.clear();
            removedGroupIndexes.insert(groupIdx);
            removedGroupIndexes.insert(group.mIndex);
            ++stats.removedGroups;
        }

        if (!removedGroupIndexes.empty()) {
            // Keep removed tacz_* groups in mNamedGroupIndex so re-adding a pack reuses the
            // existing CreativeGroupInfo slot instead of allocating duplicate group entries.
            std::erase_if(groupIndexes, [&](uint idx) { return removedGroupIndexes.contains(idx); });
        }
    }

    // Phase 2: create missing groups and reconcile items inside each desired tacz_* group.
    bool const              canMutateNetIdIndex = unorderedMapHashMatches(reg->mCreativeNetIdIndex.get());
    CreativeItemInitializer initializer{itemReg, Bedrock::NotNullNonOwnerPtr<CreativeItemRegistry>{regPtr}};
    for (auto const& src : prepared) {
        auto const categoryId = src.isConstructionGroup
                                  ? SharedTypes::CreativeItemCategory::Construction
                                  : SharedTypes::CreativeItemCategory::Equipment;
        CreativeItemGroupCategory* categoryPtr = findCreativeCategory(categories, categoryId);
        if (!categoryPtr) continue;

        CreativeItemGroupCategory& category = *categoryPtr;
        HashedString const         groupHash{src.name};
        CreativeGroupInfo*         groupPtr = category.getChildGroup(groupHash);
        bool                       created  = false;
        if (!groupPtr) {
            ItemInstance iconInst{static_cast<ItemStackBase const&>(src.icon)};
            groupPtr = category.addChildGroup(groupHash, iconInst);
            if (!groupPtr) {
                logger.warn("[creative] addChildGroup returned null for {}", src.name);
                continue;
            }
            created = true;
            ++stats.addedGroups;
        }
        uint const groupIdx = groupPtr->mIndex;
        if (groupIdx >= reg->mCreativeGroups.get().size()) continue;
        // Re-list a previously removed group that was preserved in mNamedGroupIndex.
        {
            auto& gIndexes = category.mGroupIndexes.get();
            if (std::find(gIndexes.begin(), gIndexes.end(), groupIdx) == gIndexes.end()) {
                gIndexes.push_back(groupIdx);
                ++stats.addedGroups;
            }
        }

        if (!created) {
            auto& group = reg->mCreativeGroups.get()[groupIdx];
            if (creativeStackKey(group.mIcon.get()) != creativeStackKey(src.icon)) {
                ItemInstance& icon = group.mIcon.get();
                icon.~ItemInstance();
                new (&icon) ItemInstance(static_cast<ItemStackBase const&>(src.icon));
                ++stats.updatedIcons;
            }
        }

        std::vector<std::string> desiredKeys;
        desiredKeys.reserve(src.items.size());
        for (auto const& stack : src.items) {
            desiredKeys.push_back(creativeStackKey(stack));
        }

        auto const currentIndexes = reg->mCreativeGroups.get()[groupIdx].mItemIndexes.get();
        auto const plan           = planCreativeGroupSync(
            currentIndexes,
            [&](uint32_t entryIdx) -> std::optional<std::string> {
                auto const& items = reg->mCreativeItems.get();
                if (entryIdx >= items.size()) return std::nullopt;
                auto const& entry = items[entryIdx];
                if (!activeNetRawIds.contains(entry.mCreativeNetId.get().mRawId)) return std::nullopt;
                return creativeStackKey(entry.mItemInstance.get());
            },
            desiredKeys
        );

        if (plan.changed) {
            std::vector<uint> newItemIndexes;
            newItemIndexes.reserve(plan.slots.size());
            for (auto const& slot : plan.slots) {
                if (slot.reusedEntryIndex) {
                    newItemIndexes.push_back(*slot.reusedEntryIndex);
                } else {
                    size_t const beforeSize = reg->mCreativeItems.get().size();
                    ItemInstance itemInst{static_cast<ItemStackBase const&>(src.items[slot.desiredItemIndex])};
                    initializer._addCreativeItemServer(reg->mCreativeGroups.get()[groupIdx], itemInst);
                    auto& itemsAfter = reg->mCreativeItems.get();
                    if (itemsAfter.size() > beforeSize) {
                        uint const addedIdx = static_cast<uint>(itemsAfter.size() - 1);
                        auto&      entry    = itemsAfter[addedIdx];
                        uint const origNet  = entry.mCreativeNetId.get().mRawId;
                        if (origNet == 0 || activeNetRawIds.contains(origNet)) {
                            entry.mCreativeNetId.get().mRawId = ++maxNetRawId;
                        } else {
                            maxNetRawId = std::max(maxNetRawId, origNet);
                        }
                        uint const finalNet = entry.mCreativeNetId.get().mRawId;
                        if (canMutateNetIdIndex) {
                            reg->mCreativeNetIdIndex.get()[entry.mCreativeNetId.get()] = static_cast<uint64>(addedIdx);
                        }
                        activeNetRawIds.insert(finalNet);
                        newItemIndexes.push_back(addedIdx);
                        ++stats.addedItems;
                    }
                }
            }

            {
                auto const& items = reg->mCreativeItems.get();
                for (uint32_t const removedIdx : plan.removedEntryIndexes) {
                    if (removedIdx < items.size()) {
                        removedNetRawIds.insert(items[removedIdx].mCreativeNetId.get().mRawId);
                    }
                }
            }
            stats.removedItems += plan.removedEntryIndexes.size();
            reg->mCreativeGroups.get()[groupIdx].mItemIndexes.get() = std::move(newItemIndexes);
        }
    }

    eraseCreativeNetIds(*reg, removedNetRawIds, "server");
    if (!removedNetRawIds.empty()) {
        hasPrunedCreativeEntries.store(true, std::memory_order_release);
    }

    // Collect live NetIds and counts across ALL categories so CreativeContentPacket never
    // resurrects pruned entries left behind in mCreativeItems.
    std::unordered_set<uint> liveNetRawIds;
    {
        auto const& groups        = reg->mCreativeGroups.get();
        auto const& creativeItems = reg->mCreativeItems.get();
        for (auto const& [catId, category] : categories) {
            for (uint const groupIdx : category.mGroupIndexes.get()) {
                if (groupIdx >= groups.size()) continue;
                auto const& group   = groups[groupIdx];
                bool const  isTacz  = isTaczCreativeGroupName(group.mName.get().getString());
                if (isTacz) ++stats.remainingGroups;
                for (uint const entryIdx : group.mItemIndexes.get()) {
                    if (entryIdx >= creativeItems.size()) continue;
                    liveNetRawIds.insert(creativeItems[entryIdx].mCreativeNetId.get().mRawId);
                    if (isTacz) ++stats.liveItems;
                }
            }
        }
    }

    // Build and broadcast updated CreativeContentPacket to all online players.
    CreativeContentPacketPayload payload{Bedrock::NonOwnerPointer<CreativeItemRegistry const>{regPtr}};
    auto&                        payloadEntries = payload.mEntries.get();
    std::erase_if(payloadEntries, [&](CreativeItemEntryPayload const& entry) {
        return !liveNetRawIds.contains(entry.mCreativeItemNetId.get().mRawId);
    });
    stats.packetGroups    = payload.mGroups.get().size();
    stats.packetEntries   = payloadEntries.size();
    stats.filteredEntries = reg->mCreativeItems.get().size() > payloadEntries.size()
                              ? (reg->mCreativeItems.get().size() - payloadEntries.size())
                              : 0;

    CreativeContentPacket pkt{std::move(payload)};
    level.forEachPlayer([&](Player& player) {
        pkt.sendTo(player);
        ++stats.sentPlayers;
        return true;
    });

    logger.info(
        "[creative] server sync: +groups={} -groups={} +items={} -items={} icons={} taczGroups={} taczItems={} "
        "regGroups={} regItems={} pktGroups={} pktEntries={} filtered={} sentPlayers={}",
        stats.addedGroups,
        stats.removedGroups,
        stats.addedItems,
        stats.removedItems,
        stats.updatedIcons,
        stats.remainingGroups,
        stats.liveItems,
        reg->mCreativeGroups.get().size(),
        reg->mCreativeItems.get().size(),
        stats.packetGroups,
        stats.packetEntries,
        stats.filteredEntries,
        stats.sentPlayers
    );
    return stats;
}

std::string describeCreativeRegistry(CreativeItemRegistry const* reg, char const* side) {
    if (!reg) return fmt::format("[creative][{}] registry=null", side);
    auto const& categories    = reg->mCreativeGroupCategories.get();
    auto const& groups        = reg->mCreativeGroups.get();
    auto const& creativeItems = reg->mCreativeItems.get();
    auto const& netIdIndex    = reg->mCreativeNetIdIndex.get();

    size_t      taczGroups = 0;
    size_t      taczItems  = 0;
    std::string groupList;
    for (auto const& [catId, category] : categories) {
        for (uint const groupIdx : category.mGroupIndexes.get()) {
            if (groupIdx >= groups.size()) continue;
            auto const& group = groups[groupIdx];
            auto const  name  = group.mName.get().getString();
            if (!isTaczCreativeGroupName(name)) continue;
            ++taczGroups;
            size_t const count = group.mItemIndexes.get().size();
            taczItems += count;
            if (!groupList.empty()) groupList += ", ";
            std::string_view shortName = name;
            constexpr std::string_view prefix = "itemGroup.name.";
            if (shortName.starts_with(prefix)) shortName.remove_prefix(prefix.size());
            groupList += fmt::format("{}={}", shortName, count);
        }
    }
    return fmt::format(
        "[creative][{}] taczGroups={} taczItems={} regGroups={} regItems={} netIds={} [{}]",
        side,
        taczGroups,
        taczItems,
        groups.size(),
        creativeItems.size(),
        netIdIndex.size(),
        groupList
    );
}

} // namespace

void load() {
    if (!hooked) hooked = CreativeCatalogHook::hook() == 0;
    if (!looseHooked) looseHooked = SuppressLooseTaczItemsHook::hook() == 0;
    if (!packetPayloadHook) packetPayloadHook = FilterPrunedCreativePacketHook::hook() == 0;
    TaczMod::getInstance().getSelf().getLogger().debug(
        "[creative] hooks catalog={} loose={} packetPayload={}",
        hooked,
        looseHooked,
        packetPayloadHook
    );
}

void disable() {
    if (packetPayloadHook) {
        FilterPrunedCreativePacketHook::unhook();
        packetPayloadHook = false;
    }
    if (looseHooked) {
        SuppressLooseTaczItemsHook::unhook();
        looseHooked = false;
    }
    if (hooked) {
        CreativeCatalogHook::unhook();
        hooked = false;
    }
}

CreativeSyncStats onGunPacksReloadedServer(Level& level) {
    try {
        return syncCreativeRegistryServer(level);
    } catch (std::exception const& e) {
        TaczMod::getInstance().getSelf().getLogger().warn("[creative] server reload sync failed: {}", e.what());
    } catch (...) {
        TaczMod::getInstance().getSelf().getLogger().warn("[creative] server reload sync failed with unknown error");
    }
    return {};
}

std::string describeServerCreativeRegistry(Level& level) {
    auto reg = level.getItemRegistry().getCreativeItemRegistry();
    return describeCreativeRegistry(reg.get(), "server");
}

#ifdef TACZ_CLIENT
void onGunPacksReloadedClient(IClientInstance& client) {
    try {
        auto reg = client.getItemRegistry().getCreativeItemRegistry();
        pruneCreativeRegistry(reg.get(), "client");
    } catch (std::exception const& e) {
        TaczMod::getInstance().getSelf().getLogger().warn("[creative] client reload prune failed: {}", e.what());
    } catch (...) {
        TaczMod::getInstance().getSelf().getLogger().warn("[creative] client reload prune failed with unknown error");
    }
}

std::string describeClientCreativeRegistry(IClientInstance& client) {
    auto reg = client.getItemRegistry().getCreativeItemRegistry();
    return describeCreativeRegistry(reg.get(), "client");
}
#endif

} // namespace tacz::server::creative
