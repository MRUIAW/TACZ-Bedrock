#include "tacz/api/DefaultAssets.h"
#include "tacz/api/item/IAmmo.h"
#include "tacz/api/item/IAmmoBox.h"
#include "tacz/api/item/IAttachment.h"
#include "tacz/api/item/IBlock.h"
#include "tacz/api/item/IGun.h"
#include "tacz/api/item/nbt/AmmoBoxItemDataAccessor.h"
#include "tacz/api/item/nbt/AmmoItemDataAccessor.h"
#include "tacz/api/item/nbt/AttachmentItemDataAccessor.h"
#include "tacz/api/item/nbt/BlockItemDataAccessor.h"
#include "tacz/api/item/nbt/GunItemDataAccessor.h"

#include <algorithm>
#include <limits>
#include <memory>

#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/FloatTag.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/ItemStackBase.h"
#include "mc/world/item/SaveContext.h"

#include "gun/AttachmentRules.h"
#include "gun/GunStats.h"
#include "gun/SlotAdapters.h"
#include "mod/TaczMod.h"
#include "nbt/AmmoBoxItem.h"
#include "nbt/AmmoItem.h"
#include "nbt/GunItem.h"
#include "nbt/PackItem.h"
#include "pack/AttachmentEffects.h"
#include "pack/GunPackLoader.h"
#include "api/GunScriptInternal.h"
#include "gun/AttachmentVariantRules.h"
#include "tacz/api/item/builder/AttachmentItemBuilder.h"

#include <mutex>

namespace tacz::api::item {
namespace {

pack::ResourceId toPackId(ResourceLocation const& id) { return pack::ResourceId{id.ns, id.path}; }
ResourceLocation fromPackId(pack::ResourceId const& id) { return ResourceLocation{id.ns, id.path}; }

CompoundTag& ensureTag(ItemStackBase& stack) {
    if (!stack.mUserData) {
        stack.mUserData = std::make_unique<CompoundTag>();
    }
    return *stack.mUserData;
}

std::optional<ResourceLocation> readStringId(CompoundTag const* tag, std::string_view key) {
    if (!tag || !tag->contains(key, Tag::String)) return std::nullopt;
    std::string const raw = static_cast<std::string const&>((*tag)[key]);
    return ResourceLocation::parse(raw);
}

int toInternalAttachmentSlot(AttachmentType type) {
    auto const suffix = attachment::attachmentTypeToTagSuffix(type);
    for (size_t i = 0; i < tacz::gun::RenderAttachmentSlots; ++i) {
        if (tacz::gun::AttachmentTypes[i].constant == suffix) return static_cast<int>(i);
    }
    return -1;
}

FireMode fromPackFireMode(std::optional<pack::FireMode> mode) {
    if (!mode) return FireMode::UNKNOWN;
    switch (*mode) {
    case pack::FireMode::Auto:
        return FireMode::AUTO;
    case pack::FireMode::Semi:
        return FireMode::SEMI;
    case pack::FireMode::Burst:
        return FireMode::BURST;
    }
    return FireMode::UNKNOWN;
}

std::string attachmentKey(AttachmentType type) {
    return std::string(nbt::GunItemDataAccessor::GUN_ATTACHMENT_BASE) + std::string(attachment::attachmentTypeToTagSuffix(type));
}

CompoundTag const* savedAttachment(ItemStackBase const& gun, AttachmentType type) {
    if (!IGun::allowAttachmentType(gun, type) || !gun.mUserData) return nullptr;
    auto const key = attachmentKey(type);
    auto const& root = *gun.mUserData;
    return root.contains(key, Tag::Compound) ? &root[key].get<CompoundTag>() : nullptr;
}

CompoundTag const* attachmentTagOf(CompoundTag const* saved) {
    return saved && saved->contains("tag", Tag::Compound) ? &(*saved)["tag"].get<CompoundTag>() : nullptr;
}

std::string_view savedItemName(CompoundTag const& saved) {
    if (saved.contains("Name", Tag::String)) return static_cast<std::string const&>(saved["Name"]);
    if (saved.contains("id", Tag::String)) return static_cast<std::string const&>(saved["id"]);
    return {};
}

int savedItemCount(CompoundTag const& saved) {
    return saved.contains("Count", Tag::Byte) ? static_cast<int>(static_cast<schar>(saved["Count"])) : 0;
}

pack::GunEntry const* gunEntryOf(pack::GunPackRegistry const& packs, ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return s ? packs.gun(s->gunId) : nullptr;
}

std::mutex         gPropertyHookMutex;
internal::PropertyScriptHook gPropertyHook;

} // namespace

namespace internal {
void setPropertyScriptHook(PropertyScriptHook hook) {
    std::lock_guard lock(gPropertyHookMutex);
    gPropertyHook = std::move(hook);
}
} // namespace internal

// --- IGun ---

bool IGun::isGun(ItemStackBase const& stack) { return tacz::nbt::readGun(stack).has_value(); }

bool IGun::mainHandHoldGun(Actor const& livingEntity) { return isGun(livingEntity.getCarriedItem()); }

bool IGun::mainhandHoldGun(Actor const& livingEntity) { return mainHandHoldGun(livingEntity); }

FireMode IGun::getMainHandFireMode(Actor const& livingEntity) {
    return getFireMode(livingEntity.getCarriedItem());
}

FireMode IGun::getMainhandFireMode(Actor const& livingEntity) { return getMainHandFireMode(livingEntity); }

std::optional<ResourceLocation> IGun::getGunId(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return std::nullopt;
    return fromPackId(s->gunId);
}

void IGun::setGunId(ItemStackBase& gun, ResourceLocation const& gunId) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_ID_TAG] = gunId.toString();
}

ResourceLocation IGun::getGunDisplayId(ItemStackBase const& gun) {
    if (auto s = tacz::nbt::readGun(gun); s && s->displayId) return fromPackId(*s->displayId);
    return DefaultAssets::defaultGunDisplayId();
}

void IGun::setGunDisplayId(ItemStackBase& gun, ResourceLocation const& displayId) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_DISPLAY_ID_TAG] = displayId.toString();
}

FireMode IGun::getFireMode(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return FireMode::UNKNOWN;
    return fromPackFireMode(s->fireMode);
}

void IGun::setFireMode(ItemStackBase& gun, FireMode fireMode) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_FIRE_MODE_TAG] = std::string(fireModeToName(fireMode));
}

int IGun::getCurrentAmmoCount(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return s ? s->ammo : 0;
}

int IGun::getMaxAmmoCount(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return 0;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return 0;
    auto const* entry = packs->gun(s->gunId);
    if (!entry) return 0;
    return tacz::nbt::maxAmmoCount(*s, entry->data);
}

void IGun::setCurrentAmmoCount(ItemStackBase& gun, int ammoCount) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_CURRENT_AMMO_COUNT_TAG] = std::max(0, ammoCount);
}

void IGun::reduceCurrentAmmoCount(ItemStackBase& gun) {
    if (gun.isNull()) return;
    // GunItemDataAccessor.reduceCurrentAmmoCount: inventory-fed guns keep no AmmoCount.
    if (useInventoryAmmo(gun)) return;
    setCurrentAmmoCount(gun, getCurrentAmmoCount(gun) - 1);
}

bool IGun::hasBulletInBarrel(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return s ? s->barrel : false;
}

void IGun::setBulletInBarrel(ItemStackBase& gun, bool bulletInBarrel) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_HAS_BULLET_IN_BARREL] = static_cast<uchar>(bulletInBarrel ? 1 : 0);
}

bool IGun::useDummyAmmo(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return s && s->dummyAmmo.has_value();
}

int IGun::getDummyAmmoAmount(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return (s && s->dummyAmmo) ? *s->dummyAmmo : 0;
}

void IGun::setDummyAmmoAmount(ItemStackBase& gun, int amount) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_DUMMY_AMMO] = std::max(0, amount);
}

int IGun::getMaxDummyAmmoAmount(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return (s && s->maxDummyAmmo) ? *s->maxDummyAmmo : 0;
}

void IGun::setMaxDummyAmmoAmount(ItemStackBase& gun, int amount) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_MAX_DUMMY_AMMO] = std::max(0, amount);
}

std::optional<ResourceLocation> IGun::getAttachmentId(ItemStackBase const& gun, AttachmentType type) {
    if (toInternalAttachmentSlot(type) < 0) return std::nullopt;
    auto id = nbt::AttachmentItemDataAccessor::getAttachmentIdFromTag(getAttachmentTag(gun, type));
    if (DefaultAssets::isEmptyAttachmentId(id)) return std::nullopt;
    return id;
}

std::optional<ResourceLocation> IGun::getBuiltInAttachmentId(ItemStackBase const& gun, AttachmentType type) {
    int slot = toInternalAttachmentSlot(type);
    if (slot < 0) return std::nullopt;
    auto s = tacz::nbt::readGun(gun);
    if (!s) return std::nullopt;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return std::nullopt;
    auto const* entry = packs->gun(s->gunId);
    if (!entry) return std::nullopt;
    auto const& spec = entry->data.builtInAttachments[static_cast<size_t>(slot)];
    if (!spec || !spec->displayAttachment) return std::nullopt; // GunItemDataAccessor.getBuiltInAttachmentId
    return fromPackId(*spec->displayAttachment);
}

bool IGun::allowAttachmentType(ItemStackBase const& gun, AttachmentType type) {
    if (type == AttachmentType::NONE) return false;
    auto s = tacz::nbt::readGun(gun);
    if (!s) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(s->gunId);
    if (!entry) return false;
    auto const expected = attachmentTypeToName(type);
    for (auto const& allowed : entry->data.allowAttachmentTypes) {
        if (allowed && attachmentTypeFromName(*allowed) == type) return true;
        if (allowed && *allowed == expected) return true;
    }
    return false;
}

bool IGun::allowAttachment(ItemStackBase const& gun, ItemStackBase const& attachmentItem) {
    auto attId = IAttachment::getAttachmentId(attachmentItem);
    if (!attId) return false;
    auto attType = IAttachment::getType(attachmentItem);
    if (attType == AttachmentType::NONE) return false;
    auto s = tacz::nbt::readGun(gun);
    if (!s) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(s->gunId);
    if (!entry) return false;
    std::string const typeStr(attachment::attachmentTypeToTagSuffix(attType));
    CompoundTag const*     tag  = gun.mUserData.get();
    ::tacz::gun::NbtReader read = [tag](std::vector<std::string> const& path, std::string const& key, int mode) {
        return tacz::nbt::readNbt(tag, path, key, mode);
    };
    return ::tacz::gun::allowAttachment(
        s->gunId.toString(),
        attId->toString(),
        typeStr,
        packs->ruleTags(),
        &entry->data.allowAttachmentTypes,
        ::tacz::gun::adapter::makeAdapterAllow(read, packs->ruleTags(), packs->adapterRules())
    );
}

// GunItemDataAccessor.addDummyAmmoAmount.
void IGun::addDummyAmmoAmount(ItemStackBase& gun, int amount) {
    if (!useDummyAmmo(gun)) return;
    int const maxDummy = hasMaxDummyAmmo(gun) ? getMaxDummyAmmoAmount(gun) : std::numeric_limits<int>::max();
    long long const updated = std::min<long long>(static_cast<long long>(getDummyAmmoAmount(gun)) + amount, maxDummy);
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_DUMMY_AMMO] = static_cast<int>(std::max<long long>(updated, 0));
}

bool IGun::hasMaxDummyAmmo(ItemStackBase const& gun) {
    return gun.mUserData && gun.mUserData->contains(nbt::GunItemDataAccessor::GUN_MAX_DUMMY_AMMO, Tag::Int);
}

// ModernKineticGunItem 1.2.0: no level curve yet.
int IGun::getLevel(int) { return 0; }
int IGun::getExp(int) { return 0; }
int IGun::getMaxLevel() { return 0; }

int IGun::getLevel(ItemStackBase const& gun) {
    auto const& tag = gun.mUserData;
    if (!tag || !tag->contains(nbt::GunItemDataAccessor::GUN_EXP_TAG, Tag::Int)) return 0;
    return getLevel(static_cast<int>((*tag)[nbt::GunItemDataAccessor::GUN_EXP_TAG]));
}

int IGun::getExp(ItemStackBase const& gun) {
    auto const& tag = gun.mUserData;
    if (!tag || !tag->contains(nbt::GunItemDataAccessor::GUN_EXP_TAG, Tag::Int)) return 0;
    return static_cast<int>((*tag)[nbt::GunItemDataAccessor::GUN_EXP_TAG]);
}

int IGun::getExpToNextLevel(ItemStackBase const& gun) {
    int const exp   = getExp(gun);
    int const level = getLevel(exp);
    if (level >= getMaxLevel()) return 0;
    return getExp(level + 1) - exp;
}

int IGun::getExpCurrentLevel(ItemStackBase const& gun) {
    int const exp   = getExp(gun);
    int const level = getLevel(exp);
    return level <= 0 ? exp : exp - getExp(level - 1);
}

float IGun::getAimingZoom(ItemStackBase const& gun) {
    float zoom = 1;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return zoom;
    auto const* saved = savedAttachment(gun, AttachmentType::SCOPE);
    auto const* attachmentTag = attachmentTagOf(saved);
    auto scopeId = nbt::AttachmentItemDataAccessor::getAttachmentIdFromTag(attachmentTag);
    bool const builtin = DefaultAssets::isEmptyAttachmentId(scopeId);
    if (builtin) scopeId = getBuiltInAttachmentId(gun, AttachmentType::SCOPE).value_or(ResourceLocation{});
    if (!DefaultAssets::isEmptyAttachmentId(scopeId)) {
        int const zoomNumber = builtin ? 0 : nbt::AttachmentItemDataAccessor::getZoomNumberFromTag(attachmentTag);
        std::optional<std::vector<float>> const* zooms = nullptr;
        // Java resolves a variant from the reconstructed stack. Check its saved item fields here without creating a stack.
        if (!builtin && attachmentTag && attachmentTag->contains(::tacz::gun::variant::StoreKey, Tag::String)) {
            auto const name = savedItemName(*saved);
            auto const hasScopeStack = savedItemCount(*saved) > 0 && !name.empty() && name != "minecraft:air"
                && (!name.starts_with("tacz:") || name == pack::itemType(pack::ItemKind::Attachment));
            auto const variantId = hasScopeStack ? pack::ResourceId::parse(
                static_cast<std::string const&>((*attachmentTag)[::tacz::gun::variant::StoreKey])) : std::nullopt;
            auto const* variant = variantId ? packs->variant(*variantId) : nullptr;
            auto rule = variantId ? packs->variantRules().find(variantId->toString()) : packs->variantRules().end();
            if (variant && rule != packs->variantRules().end() && variant->index.display
                && ::tacz::gun::variant::appliesTo(rule->second, scopeId.toString(), packs->ruleTags())) {
                if (auto const* display = packs->variantDisplay(*variant->index.display); display && display->zoom)
                    zooms = &display->zoom;
            }
        }
        if (!zooms) {
            auto const* entry = packs->attachment(toPackId(scopeId));
            auto const* display = entry && entry->index.display ? packs->attachmentDisplay(*entry->index.display) : nullptr;
            if (display && display->zoom) zooms = &display->zoom;
        }
        if (zooms && !(*zooms)->empty()) {
            auto const& list = **zooms;
            zoom = list[static_cast<size_t>(std::max(0, zoomNumber)) % list.size()];
        }
    } else {
        // TimelessAPI.getGunDisplay: the stack's GunDisplayId, else the gun index's display.
        auto s = tacz::nbt::readGun(gun);
        auto const* entry = s ? packs->gun(s->gunId) : nullptr;
        pack::GunDisplay const* display = nullptr;
        if (s && s->displayId) display = packs->gunDisplay(*s->displayId);
        if (!display && entry && entry->index.display) display = packs->gunDisplay(*entry->index.display);
        if (display) zoom = display->ironZoom;
    }
    return zoom;
}

CompoundTag const* IGun::getAttachmentTag(ItemStackBase const& gun, AttachmentType type) {
    return attachmentTagOf(savedAttachment(gun, type));
}

CompoundTag* IGun::getAttachmentTag(ItemStackBase& gun, AttachmentType type) {
    return const_cast<CompoundTag*>(getAttachmentTag(static_cast<ItemStackBase const&>(gun), type));
}

// ItemStack.of(Attachment<TYPE>): rebuilt from the saved name, count and tag (ItemStack::fromTag asserts on
// a remote client).
ItemStack IGun::getAttachment(ItemStackBase const& gun, AttachmentType type) {
    auto const* saved = savedAttachment(gun, type);
    if (!saved) return {};
    auto const name = savedItemName(*saved);
    int const count = savedItemCount(*saved);
    if (name.empty() || name == "minecraft:air" || count <= 0) return {};
    ItemStack stack;
    stack.reinit(name, count, 0);
    if (stack.isNull()) return {};
    if (saved->contains("tag", Tag::Compound)) stack.setUserData((*saved)["tag"].get<CompoundTag>().clone());
    return stack;
}

ItemStack IGun::getBuiltinAttachment(ItemStackBase const& gun, AttachmentType type) {
    auto id = getBuiltInAttachmentId(gun, type);
    if (!id) return {};
    return builder::AttachmentItemBuilder::create().setId(*id).build();
}

// GunItemDataAccessor.installAttachment: the whole attachment stack under Attachment<TYPE>.
void IGun::installAttachment(ItemStackBase& gun, ItemStackBase const& attachmentItem) {
    if (gun.isNull() || attachmentItem.isNull() || !allowAttachment(gun, attachmentItem)) return;
    auto const type = IAttachment::getType(attachmentItem);
    if (type == AttachmentType::NONE) return;
    auto saved = attachmentItem.save(SaveContext{});
    if (!saved) return;
    (*saved)["id"]    = StringTag{attachmentItem.getTypeName()};
    (*saved)["Count"] = ByteTag{static_cast<schar>(attachmentItem.mCount)};
    ensureTag(gun)[attachmentKey(type)] = std::move(*saved);
}

// GunItemDataAccessor.unloadAttachment: ItemStack.EMPTY.save = {id:"minecraft:air", Count:0b}.
void IGun::unloadAttachment(ItemStackBase& gun, AttachmentType type) {
    if (gun.isNull() || !allowAttachmentType(gun, type)) return;
    CompoundTag empty{};
    empty["id"]    = StringTag{"minecraft:air"};
    empty["Count"] = ByteTag{0};
    ensureTag(gun)[attachmentKey(type)] = std::move(empty);
}

bool IGun::hasAttachmentLock(ItemStackBase const& gun) {
    auto const& tag = gun.mUserData;
    if (!tag || !tag->contains(nbt::GunItemDataAccessor::GUN_ATTACHMENT_LOCK, Tag::Byte)) return false;
    return static_cast<int>((*tag)[nbt::GunItemDataAccessor::GUN_ATTACHMENT_LOCK]) != 0;
}

void IGun::setAttachmentLock(ItemStackBase& gun, bool locked) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_ATTACHMENT_LOCK] = static_cast<uchar>(locked ? 1 : 0);
}

bool IGun::useInventoryAmmo(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(s->gunId);
    return entry && entry->data.reload.type == pack::FeedType::Inventory;
}

// AbstractGunItem.getRPM: the gun's own RPM for its fire mode (no attachments); with heat data the
// lerped heat modifier is truncated to int before multiplying, exactly as Java's `rpm *= (int) lerpRPM`.
int IGun::getRPM(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return 300;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return 300;
    auto const* entry = packs->gun(s->gunId);
    if (!entry) return 300;
    int rpm = ::tacz::gun::roundsPerMinute(entry->data, s->fireMode);
    if (hasHeatData(gun)) {
        float const lerp = entry->data.heat
            ? entry->data.heat->minRpmMod + getHeatAmount(gun) / entry->data.heat->max
                * (entry->data.heat->maxRpmMod - entry->data.heat->minRpmMod)
            : 1.f;
        rpm *= static_cast<int>(lerp);
    }
    return rpm;
}

bool IGun::hasInventoryAmmo(Actor const& shooter, ItemStackBase const& gun, bool needCheckAmmo) {
    if (!useInventoryAmmo(gun)) return false;
    if (!needCheckAmmo) return true;
    if (useDummyAmmo(gun)) return getDummyAmmoAmount(gun) > 0;
    if (!shooter.isPlayer()) return false; // only players have an item handler here
    auto const& inventory = static_cast<Player const&>(shooter).getInventory();
    for (int slot = 0; slot < inventory.getContainerSize(); ++slot) {
        auto const& stack = inventory.getItem(slot);
        if (IAmmo::isAmmo(stack) && IAmmo::isAmmoOfGun(gun, stack)) return true;
        if (IAmmoBox::isAmmoBox(stack) && IAmmoBox::isAmmoBoxOfGun(gun, stack)) return true;
    }
    return false;
}

// AbstractGunItem.dropAllAmmo, with the rounds returned like GunAmmoUnloadHelper (ammo boxes, then whole stacks).
void IGun::dropAllAmmo(Player& player, ItemStackBase& gun) {
    if (player.isClientSide() || useInventoryAmmo(gun)) return;
    int const ammoCount = getCurrentAmmoCount(gun);
    if (ammoCount <= 0) return;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return;
    auto const* entry = gunEntryOf(*packs, gun);
    if (!entry) return;
    bool const fuel = entry->data.reload.type == pack::FeedType::Fuel;
    if (useDummyAmmo(gun)) {
        setCurrentAmmoCount(gun, 0);
        if (fuel) return;
        addDummyAmmoAmount(gun, ammoCount);
        return;
    }
    if (player.isCreative()) {
        setCurrentAmmoCount(gun, getMaxAmmoCount(gun));
        return;
    }
    if (fuel) {
        setCurrentAmmoCount(gun, 0);
        return;
    }
    if (!entry->data.ammoId || !packs->ammo(*entry->data.ammoId)) return;
    int const returned = tacz::nbt::returnAmmo(player, *entry->data.ammoId, ammoCount);
    setCurrentAmmoCount(gun, ammoCount - std::clamp(returned, 0, ammoCount));
}

bool IGun::isCanCrawl(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(s->gunId);
    return entry && entry->data.canCrawl;
}

bool IGun::hasCustomLaserColor(ItemStackBase const& gun) {
    return gun.mUserData && gun.mUserData->contains(nbt::GunItemDataAccessor::LASER_COLOR_TAG, Tag::Int);
}

int IGun::getLaserColor(ItemStackBase const& gun) {
    if (!hasCustomLaserColor(gun)) return 0xFF0000;
    return static_cast<int>((*gun.mUserData)[nbt::GunItemDataAccessor::LASER_COLOR_TAG]);
}

void IGun::setLaserColor(ItemStackBase& gun, int color) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::LASER_COLOR_TAG] = color;
}

// GunItemDataAccessor.lerpRPM / lerpInaccuracy: Mth.lerp(heat / heat_max, min, max).
float IGun::lerpRPM(ItemStackBase const& gun) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    auto const* entry = packs ? gunEntryOf(*packs, gun) : nullptr;
    if (!entry || !entry->data.heat) return 1.f;
    auto const& heat = *entry->data.heat;
    float const percentage = getHeatAmount(gun) / heat.max;
    return heat.minRpmMod + percentage * (heat.maxRpmMod - heat.minRpmMod);
}

float IGun::lerpInaccuracy(ItemStackBase const& gun) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    auto const* entry = packs ? gunEntryOf(*packs, gun) : nullptr;
    if (!entry || !entry->data.heat) return 1.f;
    auto const& heat = *entry->data.heat;
    float const percentage = getHeatAmount(gun) / heat.max;
    return heat.minInaccuracy + percentage * (heat.maxInaccuracy - heat.minInaccuracy);
}

// ModernKineticGunItem.modifyProperty.
IGun::PropertyValue IGun::modifyPropertyValue(ItemStackBase const& gunItem, Actor& shooter, std::string_view luaMethodName,
    std::string_view id, PropertyValue original) {
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs || !gunEntryOf(*packs, gunItem)) return original;
    // DefaultPropertyModification: an extended magazine in #tacz:intrinsic/slug fires one bullet.
    PropertyValue value = original;
    if (id == "bullet_amount") {
        auto const mag = getAttachmentId(gunItem, AttachmentType::EXTENDED_MAG);
        if (mag && ::tacz::gun::tagContains("tacz:intrinsic/slug", mag->toString(), packs->ruleTags())) {
            value = std::visit([](auto v) -> PropertyValue { return static_cast<decltype(v)>(1); }, original);
        }
    }
    internal::PropertyScriptHook hook;
    {
        std::lock_guard lock(gPropertyHookMutex);
        hook = gPropertyHook;
    }
    if (!hook) return value;
    auto result = hook(shooter, gunItem, std::string(luaMethodName), std::string(id), value);
    return result ? *result : value;
}

// GunItemDataAccessor.hasHeatData: whether the item NBT carries HeatAmount.
bool IGun::hasHeatData(ItemStackBase const& gun) {
    if (gun.isNull() || !gun.mUserData) return false;
    return gun.mUserData->contains(nbt::GunItemDataAccessor::GUN_OVERHEAT_TAG, Tag::Float);
}

float IGun::getHeatAmount(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return (s && s->heat) ? s->heat->amount : 0.f;
}

void IGun::setHeatAmount(ItemStackBase& gun, float amount) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_OVERHEAT_TAG] = std::max(0.f, amount);
}

bool IGun::isOverheatLocked(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    return s && s->heat && s->heat->locked;
}

void IGun::setOverheatLocked(ItemStackBase& gun, bool locked) {
    if (gun.isNull()) return;
    ensureTag(gun)[nbt::GunItemDataAccessor::GUN_OVERHEAT_LOCK_TAG] = static_cast<uchar>(locked ? 1 : 0);
}

// --- IAmmo ---

bool IAmmo::isAmmo(ItemStackBase const& stack) { return tacz::nbt::readAmmoId(stack).has_value(); }

std::optional<ResourceLocation> IAmmo::getAmmoId(ItemStackBase const& ammo) {
    auto id = tacz::nbt::readAmmoId(ammo);
    if (!id) return std::nullopt;
    return fromPackId(*id);
}

void IAmmo::setAmmoId(ItemStackBase& ammo, ResourceLocation const& ammoId) {
    if (ammo.isNull()) return;
    ensureTag(ammo)[nbt::AmmoItemDataAccessor::AMMO_ID_TAG] = ammoId.toString();
}

bool IAmmo::isAmmoOfGun(ItemStackBase const& gun, ItemStackBase const& ammo) {
    auto gunId  = IGun::getGunId(gun);
    auto ammoId = IAmmo::getAmmoId(ammo);
    if (!gunId || !ammoId) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(toPackId(*gunId));
    return entry && entry->data.ammoId && *entry->data.ammoId == toPackId(*ammoId);
}

// --- IAttachment ---

bool IAttachment::isAttachment(ItemStackBase const& stack) { return tacz::nbt::readAttachmentId(stack).has_value(); }

std::optional<ResourceLocation> IAttachment::getAttachmentId(ItemStackBase const& attachmentStack) {
    auto id = tacz::nbt::readAttachmentId(attachmentStack);
    if (!id) return std::nullopt;
    return fromPackId(*id);
}

void IAttachment::setAttachmentId(ItemStackBase& attachmentStack, ResourceLocation const& attachmentId) {
    if (attachmentStack.isNull()) return;
    ensureTag(attachmentStack)[nbt::AttachmentItemDataAccessor::ATTACHMENT_ID_TAG] = attachmentId.toString();
}

std::optional<ResourceLocation> IAttachment::getSkinId(ItemStackBase const& attachmentStack) {
    return readStringId(attachmentStack.mUserData.get(), nbt::AttachmentItemDataAccessor::SKIN_ID_TAG);
}

void IAttachment::setSkinId(ItemStackBase& attachmentStack, ResourceLocation const& skinId) {
    if (attachmentStack.isNull()) return;
    ensureTag(attachmentStack)[nbt::AttachmentItemDataAccessor::SKIN_ID_TAG] = skinId.toString();
}

int IAttachment::getZoomNumber(ItemStackBase const& attachmentStack) {
    return nbt::AttachmentItemDataAccessor::getZoomNumberFromTag(attachmentStack.mUserData.get());
}

void IAttachment::setZoomNumber(ItemStackBase& attachmentStack, int zoomNumber) {
    if (attachmentStack.isNull()) return;
    nbt::AttachmentItemDataAccessor::setZoomNumberToTag(ensureTag(attachmentStack), zoomNumber);
}

AttachmentType IAttachment::getType(ItemStackBase const& attachmentStack) {
    auto id = tacz::nbt::readAttachmentId(attachmentStack);
    if (!id) return AttachmentType::NONE;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return AttachmentType::NONE;
    auto const* entry = packs->attachment(*id);
    if (!entry) return AttachmentType::NONE;
    return attachmentTypeFromName(entry->index.type);
}

bool IAttachment::hasCustomLaserColor(ItemStackBase const& attachmentStack) {
    auto const& tag = attachmentStack.mUserData;
    return tag && tag->contains(nbt::AttachmentItemDataAccessor::LASER_COLOR_TAG, Tag::Int);
}

int IAttachment::getLaserColor(ItemStackBase const& attachmentStack) {
    auto const& tag = attachmentStack.mUserData;
    if (!tag || !tag->contains(nbt::AttachmentItemDataAccessor::LASER_COLOR_TAG, Tag::Int)) return 0xFF0000;
    return static_cast<int>((*tag)[nbt::AttachmentItemDataAccessor::LASER_COLOR_TAG]);
}

void IAttachment::setLaserColor(ItemStackBase& attachmentStack, int color) {
    if (attachmentStack.isNull()) return;
    ensureTag(attachmentStack)[nbt::AttachmentItemDataAccessor::LASER_COLOR_TAG] = color;
}

// --- AttachmentItemDataAccessor ---

bool nbt::AttachmentItemDataAccessor::isAttachmentLike(CompoundTag const& tag) {
    return tag.contains(ATTACHMENT_ID_TAG, Tag::String);
}

ResourceLocation nbt::AttachmentItemDataAccessor::getAttachmentIdFromTag(CompoundTag const* nbt) {
    if (!nbt || !isAttachmentLike(*nbt)) return DefaultAssets::emptyAttachmentId();
    auto const& raw = static_cast<std::string const&>((*nbt)[ATTACHMENT_ID_TAG]);
    auto const normalized = ::tacz::gun::parseAttachmentId(raw);
    auto id = normalized ? ResourceLocation::parse(*normalized) : std::nullopt;
    return id ? *id : DefaultAssets::emptyAttachmentId();
}

int nbt::AttachmentItemDataAccessor::getZoomNumberFromTag(CompoundTag const* nbt) {
    if (!nbt || !nbt->contains(ZOOM_NUMBER_TAG, Tag::Int)) return 0;
    return static_cast<int>((*nbt)[ZOOM_NUMBER_TAG]);
}

void nbt::AttachmentItemDataAccessor::setZoomNumberToTag(CompoundTag& nbt, int zoomNumber) {
    nbt[ZOOM_NUMBER_TAG] = zoomNumber;
}

// --- IAmmoBox ---

bool IAmmoBox::isAmmoBox(ItemStackBase const& stack) { return tacz::nbt::isAmmoBoxItem(stack); }

std::optional<ResourceLocation> IAmmoBox::getAmmoId(ItemStackBase const& ammoBox) {
    auto s = tacz::nbt::readAmmoBox(ammoBox);
    if (!s || s->ammoId.empty()) return std::nullopt;
    return ResourceLocation::parse(s->ammoId);
}

// AmmoBoxItemDataAccessor: every setter writes only its own tag.
void IAmmoBox::setAmmoId(ItemStackBase& ammoBox, ResourceLocation const& ammoId) {
    if (!isAmmoBox(ammoBox)) return;
    ensureTag(ammoBox)[nbt::AmmoBoxItemDataAccessor::AMMO_ID_TAG] = ammoId.toString();
}

int IAmmoBox::getAmmoCount(ItemStackBase const& ammoBox) {
    auto s = tacz::nbt::readAmmoBox(ammoBox);
    return s ? s->ammoCount : 0;
}

void IAmmoBox::setAmmoCount(ItemStackBase& ammoBox, int count) {
    if (!isAmmoBox(ammoBox)) return;
    ensureTag(ammoBox)[nbt::AmmoBoxItemDataAccessor::AMMO_COUNT_TAG] =
        isCreative(ammoBox) ? std::numeric_limits<int>::max() : count;
}

bool IAmmoBox::isAmmoBoxOfGun(ItemStackBase const& gun, ItemStackBase const& ammoBox) {
    auto s = tacz::nbt::readAmmoBox(ammoBox);
    if (!s) return false;
    if (s->allTypeCreative) return IGun::isGun(gun);
    auto boxAmmo = ResourceLocation::parse(s->ammoId);
    auto gunId   = IGun::getGunId(gun);
    if (!boxAmmo || !gunId) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(toPackId(*gunId));
    return entry && entry->data.ammoId && *entry->data.ammoId == toPackId(*boxAmmo);
}

int IAmmoBox::getAmmoLevel(ItemStackBase const& ammoBox) {
    auto const& tag = ammoBox.mUserData;
    if (!isAmmoBox(ammoBox) || !tag || !tag->contains(nbt::AmmoBoxItemDataAccessor::LEVEL_TAG, Tag::Int)) return 0;
    return static_cast<int>((*tag)[nbt::AmmoBoxItemDataAccessor::LEVEL_TAG]);
}

void IAmmoBox::setAmmoLevel(ItemStackBase& ammoBox, int ammoLevel) {
    if (!isAmmoBox(ammoBox)) return;
    ensureTag(ammoBox)[nbt::AmmoBoxItemDataAccessor::LEVEL_TAG] = std::max(ammoLevel, 0);
}

bool IAmmoBox::isCreative(ItemStackBase const& ammoBox) {
    auto s = tacz::nbt::readAmmoBox(ammoBox);
    return s && s->creative;
}

bool IAmmoBox::isAllTypeCreative(ItemStackBase const& ammoBox) {
    auto s = tacz::nbt::readAmmoBox(ammoBox);
    return s && s->allTypeCreative;
}

void IAmmoBox::setCreative(ItemStackBase& ammoBox, bool isAllType) {
    if (!isAmmoBox(ammoBox)) return;
    auto& tag = ensureTag(ammoBox);
    tag.erase(isAllType ? nbt::AmmoBoxItemDataAccessor::CREATIVE_TAG : nbt::AmmoBoxItemDataAccessor::ALL_TYPE_CREATIVE_TAG);
    tag[isAllType ? nbt::AmmoBoxItemDataAccessor::ALL_TYPE_CREATIVE_TAG : nbt::AmmoBoxItemDataAccessor::CREATIVE_TAG] =
        static_cast<uchar>(1);
}

// --- IBlock ---

bool IBlock::isTaczBlock(ItemStackBase const& stack) { return tacz::nbt::readBlockId(stack).has_value(); }

std::optional<ResourceLocation> IBlock::getBlockId(ItemStackBase const& block) {
    auto id = tacz::nbt::readBlockId(block);
    if (!id) return std::nullopt;
    return fromPackId(*id);
}

void IBlock::setBlockId(ItemStackBase& block, ResourceLocation const& blockId) {
    if (block.isNull()) return;
    ensureTag(block)[nbt::BlockItemDataAccessor::BLOCK_ID] = blockId.toString();
}

} // namespace tacz::api::item
