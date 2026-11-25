#include "server/CreativeCatalog.h"

#include <exception>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <vector>

#include "ll/api/memory/Hook.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/FloatTag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/deps/shared_types/item/CreativeItemCategory.h"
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

#include "mod/TaczMod.h"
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

bool hooked = false;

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
    out.setUserData(buildUserData(userData));
    return true;
}

struct PreparedGroup {
    std::string            name;
    pack::ItemKind         kind;
    bool                   isWorkbenchGroup = false;
    ItemStack              icon;
    std::vector<ItemStack> items;
};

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
    auto& logger = TaczMod::getInstance().getSelf().getLogger();

    // Never construct or destroy CraftingItemCatalogMergeResult (~CraftingItemCatalogMergeResult
    // is MCNAPI). Borrow the mutable view and roll back every appended Group before returning.
    auto&        catalog         = const_cast<CraftingItemCatalogMergeResult&>(craftingItemCatalogMergeResult);
    auto&        equipmentGroups = catalog.mEquipmentCategory->mGroups.get();
    size_t const originalSize    = equipmentGroups.size();

    GroupsRollbackGuard guard{equipmentGroups, originalSize};

    size_t injectedGroups      = 0;
    size_t injectedGuns        = 0;
    size_t injectedAttachments = 0;
    size_t injectedAmmo        = 0;
    size_t injectedWorkbenches = 0;

    try {
        auto const packs = TaczMod::getInstance().gunPacksSnapshot();
        auto const plan  = pack::buildCreativeCatalog(*packs);

        auto resolveBase = [&](std::string_view itemName) -> WeakPtr<Item> {
            return this->mItemRegistry->getItem(HashedString{itemName});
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
            auto& out            = prepared.emplace_back();
            out.name             = group.name;
            out.kind             = group.kind;
            out.isWorkbenchGroup = group.isWorkbenchGroup;
            out.items.reserve(group.items.size());

            for (auto const& entry : group.items) {
                Item const* base = baseForCatalogItem(entry, group.kind);
                if (!base) continue;
                auto& stack = out.items.emplace_back();
                if (!fillCreativeStack(stack, *base, entry.userData)) {
                    out.items.pop_back();
                }
            }
            if (out.items.empty()) {
                prepared.pop_back();
                continue;
            }
            Item const* iconBase = baseForCatalogItem(group.icon, group.kind);
            if (!iconBase || !fillCreativeStack(out.icon, *iconBase, group.icon.userData)) {
                out.icon = out.items.front();
            }
        }

        if (!prepared.empty()) {
            equipmentGroups.reserve(originalSize + prepared.size());
            for (auto const& src : prepared) {
                auto& dst = equipmentGroups.emplace_back();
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
                else if (src.kind == pack::ItemKind::Gun) injectedGuns += src.items.size();
                else if (src.kind == pack::ItemKind::Attachment) injectedAttachments += src.items.size();
                else injectedAmmo += src.items.size();
            }
        }
    } catch (std::exception const& e) {
        guard.rollback();
        injectedGroups = injectedGuns = injectedAttachments = injectedAmmo = injectedWorkbenches = 0;
        logger.warn("[creative] injection setup failed, falling back to vanilla: {}", e.what());
    } catch (...) {
        guard.rollback();
        injectedGroups = injectedGuns = injectedAttachments = injectedAmmo = injectedWorkbenches = 0;
        logger.warn("[creative] injection setup failed with unknown exception, falling back to vanilla");
    }

    try {
        origin(craftingItemCatalogMergeResult);
        logger.info(
            "[creative] injected groups={} guns={} attachments={} ammo={} workbenches={}",
            injectedGroups,
            injectedGuns,
            injectedAttachments,
            injectedAmmo,
            injectedWorkbenches
        );
    } catch (std::exception const& e) {
        guard.rollback();
        logger.warn("[creative] initializeFromCraftingItemCatalog threw: {}", e.what());
        throw;
    } catch (...) {
        guard.rollback();
        logger.warn("[creative] initializeFromCraftingItemCatalog threw unknown exception");
        throw;
    }
}

static_assert(std::is_same_v<uint, uint32_t>);

// Both Server and Client prune CreativeItemRegistry in-place (filtering group.mItemIndexes,
// erasing pruned mCreativeNetIds, refreshing removed group.mIcon, and removing empty tacz_*
// groups from Equipment). Tail-popping mCreativeItems via CreativeItemInitializer is avoided
// because initializeFromCraftingItemCatalog populates mItemsCategory alongside/after
// mEquipmentCategory (so TACZ items are not guaranteed to be a trailing suffix), pop_back()
// invokes ~CreativeItemEntry() / ~EnableNonOwnerReferences(), and addChildGroup is MCNAPI.
void pruneCreativeRegistry(CreativeItemRegistry* reg, char const* side) {
    if (!reg) return;

    auto& categories = reg->mCreativeGroupCategories.get();
    auto  catIt      = categories.find(SharedTypes::CreativeItemCategory::Equipment);
    if (catIt == categories.end()) return;

    auto const                 packs         = TaczMod::getInstance().gunPacksSnapshot();
    CreativeItemGroupCategory& equipCat      = catIt->second;
    auto&                      groups        = reg->mCreativeGroups.get();
    auto const&                creativeItems = reg->mCreativeItems.get();
    auto&                      groupIndexes  = equipCat.mGroupIndexes.get();

    std::unordered_set<uint> removedNetRawIds;
    std::unordered_set<uint> removedGroupIndexes;
    size_t                   removedItems    = 0;
    size_t                   remainingGroups = 0;

    for (uint const groupIdx : groupIndexes) {
        if (groupIdx >= groups.size()) continue;
        CreativeGroupInfo& group = groups[groupIdx];
        if (!isTaczCreativeGroupName(group.mName.get().getString())) continue;

        auto isStackAlive = [&](ItemStackBase const& stack) -> bool {
            if (auto id = nbt::readItemIdentity(stack)) {
                return isCreativeIdentityAlive(*packs, id);
            }
            if (auto blockId = nbt::readBlockId(stack)) {
                return packs->block(*blockId) != nullptr;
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
                    new (&icon) ItemInstance(static_cast<ItemStackBase const&>(creativeItems[iconIdx].mItemInstance.get()));
                }
            }
        }
    }

    if (!removedGroupIndexes.empty()) {
        std::erase_if(groupIndexes, [&](uint idx) { return removedGroupIndexes.contains(idx); });
        auto& namedGroups = equipCat.mNamedGroupIndex.get();
        for (auto it = namedGroups.begin(); it != namedGroups.end();) {
            if (removedGroupIndexes.contains(it->second)) {
                it = namedGroups.erase(it);
            } else {
                ++it;
            }
        }
    }

    if (!removedNetRawIds.empty()) {
        auto& netIdIndex = reg->mCreativeNetIdIndex.get();
        auto  netIdHashMatches = [](std::unordered_map<CreativeItemNetId, uint64> const& map) {
            if (map.empty() || map.bucket_count() == 0) return false;
            size_t checked = 0;
            for (auto const& [netId, _] : map) {
                size_t const b     = map.bucket(netId);
                bool         found = false;
                for (auto lit = map.begin(b), lend = map.end(b); lit != lend; ++lit) {
                    if (lit->first.mRawId == netId.mRawId) {
                        found = true;
                        break;
                    }
                }
                if (!found) return false;
                if (++checked >= 4) break;
            }
            return true;
        };
        if (netIdHashMatches(netIdIndex)) {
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

    TaczMod::getInstance().getSelf().getLogger().info(
        "[creative] reloaded/pruned side={} removedItems={} remainingGroups={}",
        side,
        removedItems,
        remainingGroups
    );
}

} // namespace

void load() {
    if (hooked) return;
    hooked = CreativeCatalogHook::hook() == 0;
    TaczMod::getInstance().getSelf().getLogger().info(
        "[creative] CreativeItemInitializer::initializeFromCraftingItemCatalog hook={}",
        hooked
    );
}

void disable() {
    if (hooked) {
        CreativeCatalogHook::unhook();
        hooked = false;
    }
}

void onGunPacksReloadedServer(Level& level) {
    try {
        auto reg = level.getItemRegistry().getCreativeItemRegistry();
        pruneCreativeRegistry(reg.get(), "server");
    } catch (std::exception const& e) {
        TaczMod::getInstance().getSelf().getLogger().warn("[creative] server reload prune failed: {}", e.what());
    } catch (...) {
        TaczMod::getInstance().getSelf().getLogger().warn("[creative] server reload prune failed with unknown error");
    }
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
#endif

} // namespace tacz::server::creative
