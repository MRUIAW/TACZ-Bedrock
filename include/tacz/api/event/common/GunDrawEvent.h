#pragma once

#include "ll/api/event/Event.h"

#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;
class ItemStack;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.GunDrawEvent.
class GunDrawEvent final
    : public ll::event::Event
    , public KubeJSGunEventPoster<GunDrawEvent> {
    Actor&           mEntity;
    ItemStack const& mPreviousGunItem;
    ItemStack const& mCurrentGunItem;
    LogicalSide      mLogicalSide;

public:
    TACZ_API GunDrawEvent(
        Actor&           entity,
        ItemStack const& previousGunItem,
        ItemStack const& currentGunItem,
        LogicalSide      side
    );

    [[nodiscard]] Actor&           getEntity() const noexcept { return mEntity; }
    [[nodiscard]] ItemStack const& getPreviousGunItem() const noexcept { return mPreviousGunItem; }
    [[nodiscard]] ItemStack const& getCurrentGunItem() const noexcept { return mCurrentGunItem; }
    [[nodiscard]] LogicalSide      getLogicalSide() const noexcept { return mLogicalSide; }
};

} // namespace tacz::api::event::common
