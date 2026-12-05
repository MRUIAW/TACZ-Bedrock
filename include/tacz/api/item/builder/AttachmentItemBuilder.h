#pragma once

#include <algorithm>

#include "tacz/api/Macro.h"
#include "tacz/api/DefaultAssets.h"
#include "tacz/api/ResourceLocation.h"

class ItemStack;

namespace tacz::api::item::builder {

// Mirrors com.tacz.guns.api.item.builder.AttachmentItemBuilder.
class AttachmentItemBuilder {
    int              mCount = 1;
    ResourceLocation mAttachmentId = DefaultAssets::defaultAttachmentId();

    AttachmentItemBuilder() = default;

public:
    [[nodiscard]] static AttachmentItemBuilder create() { return AttachmentItemBuilder{}; }

    AttachmentItemBuilder& setCount(int count) {
        mCount = (std::max)(count, 1);
        return *this;
    }

    AttachmentItemBuilder& setId(ResourceLocation id) {
        mAttachmentId = std::move(id);
        return *this;
    }

    TACZ_NDAPI ItemStack build() const;
};

} // namespace tacz::api::item::builder
