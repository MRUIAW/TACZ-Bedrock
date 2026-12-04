#pragma once

#include <string_view>

#include "tacz/api/item/IAttachment.h"

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.AttachmentItemDataAccessor.
struct AttachmentItemDataAccessor : public IAttachment {
    static constexpr std::string_view ATTACHMENT_ID_TAG = "AttachmentId";
    static constexpr std::string_view SKIN_ID_TAG       = "Skin";
    static constexpr std::string_view ZOOM_NUMBER_TAG   = "ZoomNumber";
    static constexpr std::string_view LASER_COLOR_TAG   = "LaserColor";
};

} // namespace tacz::api::item::nbt
