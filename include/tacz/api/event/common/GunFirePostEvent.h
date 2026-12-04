#pragma once

#include "ll/api/event/Event.h"

#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;
class ItemStack;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.GunFirePostEvent.
// Fired immediately after each individual round is spawned.
class GunFirePostEvent final
    : public ll::event::Event
    , public KubeJSGunEventPoster<GunFirePostEvent> {
    Actor&           mShooter;
    ItemStack const& mGunItemStack;
    LogicalSide      mLogicalSide;

public:
    TACZ_API GunFirePostEvent(Actor& shooter, ItemStack const& gunItemStack, LogicalSide side);

    [[nodiscard]] Actor&           getShooter() const noexcept { return mShooter; }
    [[nodiscard]] ItemStack const& getGunItemStack() const noexcept { return mGunItemStack; }
    [[nodiscard]] LogicalSide      getLogicalSide() const noexcept { return mLogicalSide; }
};

} // namespace tacz::api::event::common
