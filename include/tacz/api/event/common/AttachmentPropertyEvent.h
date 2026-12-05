#pragma once

#include "ll/api/event/Event.h"

#include "tacz/api/Macro.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"
#include "tacz/api/modifier/AttachmentCacheProperty.h"

class ItemStackBase;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.AttachmentPropertyEvent (not cancellable).
// Posted by AttachmentPropertyManager.postChangeEvent after the cache has been evaluated from the
// installed attachments and before the gun script's modify_cached_property hook runs and the cache is
// handed to the shooter. Listeners may edit the cache through getCacheProperty().
// Like Java it carries no LogicalSide: it is posted on the server and, for the local player, on the client.
class AttachmentPropertyEvent final
    : public ll::event::Event
    , public KubeJSGunEventPoster<AttachmentPropertyEvent> {
    ItemStackBase const&               mGunItem;
    modifier::AttachmentCacheProperty& mCacheProperty;

public:
    TACZ_API AttachmentPropertyEvent(ItemStackBase const& gunItem, modifier::AttachmentCacheProperty& cacheProperty);

    [[nodiscard]] ItemStackBase const&               getGunItem() const noexcept { return mGunItem; }
    [[nodiscard]] modifier::AttachmentCacheProperty& getCacheProperty() const noexcept { return mCacheProperty; }
};

} // namespace tacz::api::event::common
