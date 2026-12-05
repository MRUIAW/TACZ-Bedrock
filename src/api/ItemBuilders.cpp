#include "tacz/api/item/builder/AmmoBoxItemBuilder.h"
#include "tacz/api/item/builder/AmmoItemBuilder.h"
#include "tacz/api/item/builder/AttachmentItemBuilder.h"
#include "tacz/api/item/builder/BlockItemBuilder.h"
#include "tacz/api/item/builder/GunItemBuilder.h"

#include "mc/deps/nbt/ByteTag.h"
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
    if (type == AttachmentType::NONE || attachmentId.empty()) return;
    auto const typeName = attachmentTypeToName(type);
    if (typeName.empty()) return;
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
    for (auto const& [type, id] : mAttachments) {
        writeAttachmentCompound(gun, type, id, false);
    }
    for (auto const& [type, id] : mVirtualAttachments) {
        writeAttachmentCompound(gun, type, id, true);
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
    IAmmoBox::setAmmoLevel(stack, mAmmoLevel);
    if (mAllTypeCreative) {
        IAmmoBox::setCreative(stack, true);
    } else if (mCreative) {
        IAmmoBox::setCreative(stack, false);
    }
    if (mAmmoId && !mAmmoId->empty()) {
        IAmmoBox::setAmmoId(stack, *mAmmoId);
    }
    if (mAmmoCount > 0) {
        IAmmoBox::setAmmoCount(stack, mAmmoCount);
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
