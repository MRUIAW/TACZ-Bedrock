#pragma once

#include "ll/api/event/Cancellable.h"
#include "ll/api/event/Event.h"

#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;
class ItemStack;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.GunReloadEvent (cancellable).
class GunReloadEvent final
    : public ll::event::Cancellable<ll::event::Event>
    , public KubeJSGunEventPoster<GunReloadEvent> {
    Actor&           mEntity;
    ItemStack const& mGunItemStack;
    LogicalSide      mLogicalSide;

public:
    TACZ_API GunReloadEvent(Actor& entity, ItemStack const& gunItemStack, LogicalSide side);

    [[nodiscard]] Actor&           getEntity() const noexcept { return mEntity; }
    [[nodiscard]] ItemStack const& getGunItemStack() const noexcept { return mGunItemStack; }
    [[nodiscard]] LogicalSide      getLogicalSide() const noexcept { return mLogicalSide; }

    [[nodiscard]] bool isCanceled() { return isCancelled(); }
    void               setCanceled(bool canceled) { setCancelled(canceled); }
};

} // namespace tacz::api::event::common
