#pragma once

#include <string_view>

#include "tacz/api/item/IAttachment.h"

class CompoundTag;

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.AttachmentItemDataAccessor.
struct AttachmentItemDataAccessor : public IAttachment {
    static constexpr std::string_view ATTACHMENT_ID_TAG = "AttachmentId";
    static constexpr std::string_view SKIN_ID_TAG       = "Skin";
    static constexpr std::string_view ZOOM_NUMBER_TAG   = "ZoomNumber";
    static constexpr std::string_view LASER_COLOR_TAG   = "LaserColor";

    // Tag-level helpers, e.g. for IGun::getAttachmentTag. A missing or unparsable id is tacz:empty.
    TACZ_NDAPI static bool             isAttachmentLike(CompoundTag const& tag);
    TACZ_NDAPI static ResourceLocation getAttachmentIdFromTag(CompoundTag const* nbt);
    TACZ_NDAPI static int              getZoomNumberFromTag(CompoundTag const* nbt);
    TACZ_API static void               setZoomNumberToTag(CompoundTag& nbt, int zoomNumber);
};

} // namespace tacz::api::item::nbt
