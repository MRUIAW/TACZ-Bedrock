#pragma once

#include <algorithm>
#include <map>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/attachment/AttachmentType.h"

class ItemStack;

namespace tacz::api::item::builder {

// Mirrors com.tacz.guns.api.item.builder.GunItemBuilder.
class GunItemBuilder {
    int                                              mCount          = 1;
    int                                              mAmmoCount      = 0;
    bool                                             mHeatData       = false;
    ResourceLocation                                 mGunId;
    FireMode                                         mFireMode       = FireMode::UNKNOWN;
    bool                                             mBulletInBarrel = false;
    std::map<AttachmentType, ResourceLocation>       mAttachments;
    std::map<AttachmentType, ResourceLocation>       mVirtualAttachments;

    GunItemBuilder() = default;

public:
    [[nodiscard]] static GunItemBuilder create() { return GunItemBuilder{}; }

    GunItemBuilder& setCount(int count) {
        mCount = (std::max)(count, 1);
        return *this;
    }

    GunItemBuilder& setAmmoCount(int count) {
        mAmmoCount = (std::max)(count, 0);
        return *this;
    }

    GunItemBuilder& setId(ResourceLocation id) {
        mGunId = std::move(id);
        return *this;
    }

    GunItemBuilder& setFireMode(FireMode fireMode) {
        mFireMode = fireMode;
        return *this;
    }

    GunItemBuilder& setAmmoInBarrel(bool ammoInBarrel) {
        mBulletInBarrel = ammoInBarrel;
        return *this;
    }

    GunItemBuilder& putAttachment(AttachmentType type, ResourceLocation attachmentId) {
        if (type != AttachmentType::NONE) {
            mAttachments[type] = std::move(attachmentId);
        }
        return *this;
    }

    GunItemBuilder& putAllAttachment(std::map<AttachmentType, ResourceLocation> attachments) {
        mAttachments = std::move(attachments);
        return *this;
    }

    GunItemBuilder& putAllVirtualAttachment(std::map<AttachmentType, ResourceLocation> attachments) {
        mVirtualAttachments = std::move(attachments);
        return *this;
    }

    GunItemBuilder& setHeatData(bool heatData) {
        mHeatData = heatData;
        return *this;
    }

    // Builds the gun ItemStack after verifying gunId exists in the loaded gun pack registry.
    // Returns an empty ItemStack if gunId is not registered.
    TACZ_NDAPI ItemStack build() const;

    // Builds the gun ItemStack without verifying gunId in the loaded gun pack registry.
    TACZ_NDAPI ItemStack forceBuild() const;
};

} // namespace tacz::api::item::builder
