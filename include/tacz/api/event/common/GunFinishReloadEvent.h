#pragma once

#include "ll/api/event/Event.h"

#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;
class ItemStack;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.GunFinishReloadEvent.
class GunFinishReloadEvent final
    : public ll::event::Event
    , public KubeJSGunEventPoster<GunFinishReloadEvent> {
    Actor&           mEntity;
    ItemStack const& mGunItemStack;
    LogicalSide      mLogicalSide;

public:
    TACZ_API GunFinishReloadEvent(Actor& entity, ItemStack const& gunItemStack, LogicalSide side);

    [[nodiscard]] Actor&           getEntity() const noexcept { return mEntity; }
    [[nodiscard]] ItemStack const& getGunItemStack() const noexcept { return mGunItemStack; }
    [[nodiscard]] LogicalSide      getLogicalSide() const noexcept { return mLogicalSide; }
};

} // namespace tacz::api::event::common
