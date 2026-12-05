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
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/ItemStackBase.h"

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

} // namespace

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
    int slot = toInternalAttachmentSlot(type);
    if (slot < 0) return std::nullopt;
    auto s = tacz::nbt::readGun(gun);
    if (!s) return std::nullopt;
    auto const& raw = s->attachments[static_cast<size_t>(slot)];
    if (raw.empty()) return std::nullopt;
    return ResourceLocation::parse(raw);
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
    std::string const typeStr(attachmentTypeToName(attType));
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

bool IGun::isCanCrawl(ItemStackBase const& gun) {
    auto s = tacz::nbt::readGun(gun);
    if (!s) return false;
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return false;
    auto const* entry = packs->gun(s->gunId);
    return entry && entry->data.canCrawl;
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
    auto const& tag = attachmentStack.mUserData;
    if (!tag || !tag->contains(nbt::AttachmentItemDataAccessor::ZOOM_NUMBER_TAG, Tag::Int)) return 0;
    return static_cast<int>((*tag)[nbt::AttachmentItemDataAccessor::ZOOM_NUMBER_TAG]);
}

void IAttachment::setZoomNumber(ItemStackBase& attachmentStack, int zoomNumber) {
    if (attachmentStack.isNull()) return;
    ensureTag(attachmentStack)[nbt::AttachmentItemDataAccessor::ZOOM_NUMBER_TAG] = std::max(0, zoomNumber);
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
    auto s = tacz::nbt::readAmmoBox(ammoBox);
    return s ? s->level : 0;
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
