#include "tacz/api/item/builder/AmmoBoxItemBuilder.h"
#include "tacz/api/item/builder/AmmoItemBuilder.h"
#include "tacz/api/item/builder/AttachmentItemBuilder.h"
#include "tacz/api/item/builder/BlockItemBuilder.h"
#include "tacz/api/item/builder/GunItemBuilder.h"

#include "mc/deps/nbt/ByteTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/deps/nbt/IntTag.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/StringTag.h"
#include "mc/world/item/ItemStack.h"

#include "mod/TaczMod.h"
#include "nbt/PackItem.h"
#include "pack/PackItems.h"
#include "pack/ResourceId.h"
#include "tacz/api/item/IAmmo.h"
#include "tacz/api/item/IAmmoBox.h"
#include "tacz/api/item/IAttachment.h"
#include "tacz/api/item/IBlock.h"
#include "tacz/api/item/IGun.h"
#include "tacz/api/item/nbt/AmmoBoxItemDataAccessor.h"

#include <limits>

namespace tacz::api::item::builder {
namespace {

CompoundTag& ensureUserData(ItemStack& stack) {
    if (!stack.mUserData) {
        stack.setUserData(std::make_unique<CompoundTag>());
    }
    return *stack.mUserData;
}

void writeAttachmentCompound(
    ItemStack&              gun,
    AttachmentType          type,
    ResourceLocation const& attachmentId,
    bool                    virtualOem
) {
    // GunItemDataAccessor.installAttachment: only attachments the gun allows, stored under Attachment<TYPE>.
    if (type == AttachmentType::NONE || attachmentId.empty()) return;
    ItemStack attachmentStack = AttachmentItemBuilder::create().setId(attachmentId).build();
    if (attachmentStack.isNull() || !IGun::allowAttachment(gun, attachmentStack)) return;
    if (IAttachment::getType(attachmentStack) != type) return;
    auto const typeName = attachment::attachmentTypeToTagSuffix(type);
    auto& root = ensureUserData(gun);

    CompoundTag attCompound{};
    attCompound["id"]    = StringTag{std::string(pack::itemType(pack::ItemKind::Attachment))};
    attCompound["Count"] = ByteTag{1};
    CompoundTag attTag{};
    attTag["AttachmentId"] = StringTag{attachmentId.toString()};
    if (virtualOem) {
        attTag["VirtualOemAttachment"] = ByteTag{1};
    }
    attCompound["tag"] = std::move(attTag);
    root["Attachment" + std::string(typeName)] = std::move(attCompound);
}

} // namespace

ItemStack GunItemBuilder::forceBuild() const {
    ItemStack gun{};
    gun.reinit(std::string(pack::itemType(pack::ItemKind::Gun)), mCount, 0);
    if (gun.isNull()) return {};
    IGun::setGunId(gun, mGunId);
    IGun::setFireMode(gun, mFireMode);
    IGun::setCurrentAmmoCount(gun, mAmmoCount);
    IGun::setBulletInBarrel(gun, mBulletInBarrel);
    if (mHeatData) {
        IGun::setHeatAmount(gun, 0.0f);
    }
    // GunItemBuilder.installAttachments: virtual OEM first, skipped where a real attachment is given.
    for (auto const& [type, id] : mVirtualAttachments) {
        if (mAttachments.contains(type)) continue;
        writeAttachmentCompound(gun, type, id, true);
    }
    for (auto const& [type, id] : mAttachments) {
        writeAttachmentCompound(gun, type, id, false);
    }
    return gun;
}

ItemStack GunItemBuilder::build() const {
    if (mGunId.empty()) return {};
    auto packs = TaczMod::getInstance().gunPacksSnapshot();
    if (!packs) return {};
    auto const* entry = packs->gun(pack::ResourceId{mGunId.getNamespace(), mGunId.getPath()});
    if (!entry) return {};
    ItemStack gun = forceBuild();
    if (gun.isNull()) return {};
    if (mFireMode == FireMode::UNKNOWN && !entry->data.fireModes.empty() && entry->data.fireModes.front()) {
        // Bedrock NBT cannot hold UNKNOWN; use the gun's first mode like a freshly given gun.
        auto const mode = *entry->data.fireModes.front();
        IGun::setFireMode(gun, mode == pack::FireMode::Auto ? FireMode::AUTO
            : mode == pack::FireMode::Burst ? FireMode::BURST : FireMode::SEMI);
    }
    tacz::nbt::applyDefaultBuiltInAttachments(ensureUserData(gun), *packs, entry->data);
    return gun;
}

ItemStack AmmoItemBuilder::build() const {
    if (mAmmoId.empty()) return {};
    ItemStack stack{};
    stack.reinit(std::string(pack::itemType(pack::ItemKind::Ammo)), mCount, 0);
    if (stack.isNull()) return {};
    IAmmo::setAmmoId(stack, mAmmoId);
    return stack;
}

ItemStack AttachmentItemBuilder::build() const {
    if (mAttachmentId.empty()) return {};
    ItemStack stack{};
    stack.reinit(std::string(pack::itemType(pack::ItemKind::Attachment)), mCount, 0);
    if (stack.isNull()) return {};
    IAttachment::setAttachmentId(stack, mAttachmentId);
    return stack;
}

ItemStack AmmoBoxItemBuilder::build() const {
    ItemStack stack{};
    stack.reinit("tacz:ammo_box", mCount, 0);
    if (stack.isNull()) return {};
    // Written once with the AmmoBoxItemDataAccessor keys, so a plain box keeps its id and count.
    auto& tag = ensureUserData(stack);
    tag[std::string(nbt::AmmoBoxItemDataAccessor::LEVEL_TAG)] = IntTag{mAmmoLevel};
    if (mAllTypeCreative) {
        tag[std::string(nbt::AmmoBoxItemDataAccessor::ALL_TYPE_CREATIVE_TAG)] = ByteTag{1};
    } else if (mCreative) {
        tag[std::string(nbt::AmmoBoxItemDataAccessor::CREATIVE_TAG)] = ByteTag{1};
    }
    if (mAmmoId && !mAmmoId->empty()) {
        tag[std::string(nbt::AmmoBoxItemDataAccessor::AMMO_ID_TAG)] = StringTag{mAmmoId->toString()};
    }
    if (mAllTypeCreative || mCreative) {
        tag[std::string(nbt::AmmoBoxItemDataAccessor::AMMO_COUNT_TAG)] = IntTag{std::numeric_limits<int>::max()};
    } else if (mAmmoCount > 0) {
        tag[std::string(nbt::AmmoBoxItemDataAccessor::AMMO_COUNT_TAG)] = IntTag{mAmmoCount};
    }
    return stack;
}

ItemStack BlockItemBuilder::build() const {
    if (mBlockId.empty()) return {};
    ItemStack stack{};
    stack.reinit("tacz:gun_smith_table", mCount, 0);
    if (stack.isNull()) return {};
    IBlock::setBlockId(stack, mBlockId);
    return stack;
}

} // namespace tacz::api::item::builder
