#pragma once

#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/item/attachment/AttachmentType.h"

class ItemStackBase;

namespace tacz::api::item {

// Mirrors com.tacz.guns.api.item.IAttachment.
class IAttachment {
public:
    TACZ_NDAPI static bool                            isAttachment(ItemStackBase const& stack);
    TACZ_NDAPI static std::optional<ResourceLocation> getAttachmentId(ItemStackBase const& attachmentStack);
    TACZ_API static void setAttachmentId(ItemStackBase& attachmentStack, ResourceLocation const& attachmentId);

    TACZ_NDAPI static std::optional<ResourceLocation> getSkinId(ItemStackBase const& attachmentStack);
    TACZ_API static void setSkinId(ItemStackBase& attachmentStack, ResourceLocation const& skinId);

    TACZ_NDAPI static int  getZoomNumber(ItemStackBase const& attachmentStack);
    TACZ_API static void   setZoomNumber(ItemStackBase& attachmentStack, int zoomNumber);

    TACZ_NDAPI static AttachmentType getType(ItemStackBase const& attachmentStack);

    TACZ_NDAPI static bool hasCustomLaserColor(ItemStackBase const& attachmentStack);
    TACZ_NDAPI static int  getLaserColor(ItemStackBase const& attachmentStack);
    TACZ_API static void   setLaserColor(ItemStackBase& attachmentStack, int color);
};

} // namespace tacz::api::item
