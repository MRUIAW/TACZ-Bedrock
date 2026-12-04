#pragma once

#include "ll/api/event/Event.h"

#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/event/common/GunDamageSourcePart.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.EntityKillByGunEvent.
class EntityKillByGunEvent final
    : public ll::event::Event
    , public KubeJSGunEventPoster<EntityKillByGunEvent> {
    Actor*           mBullet;
    Actor*           mKilledEntity;
    Actor*           mAttacker;
    ResourceLocation mGunId;
    ResourceLocation mGunDisplayId;
    float            mBaseDamage;
    bool             mIsHeadShot;
    float            mHeadshotMultiplier;
    LogicalSide      mLogicalSide;

public:
    TACZ_API EntityKillByGunEvent(
        Actor*           bullet,
        Actor*           killedEntity,
        Actor*           attacker,
        ResourceLocation gunId,
        ResourceLocation gunDisplayId,
        float            baseDamage,
        bool             isHeadShot,
        float            headshotMultiplier,
        LogicalSide      logicalSide
    );

    [[nodiscard]] Actor*                  getBullet() const noexcept { return mBullet; }
    [[nodiscard]] Actor*                  getKilledEntity() const noexcept { return mKilledEntity; }
    [[nodiscard]] Actor*                  getAttacker() const noexcept { return mAttacker; }
    [[nodiscard]] ResourceLocation const& getGunId() const noexcept { return mGunId; }
    [[nodiscard]] ResourceLocation const& getGunDisplayId() const noexcept { return mGunDisplayId; }
    [[nodiscard]] float                   getBaseDamage() const noexcept { return mBaseDamage; }
    [[nodiscard]] bool                    isHeadShot() const noexcept { return mIsHeadShot; }
    [[nodiscard]] float                   getHeadshotMultiplier() const noexcept { return mHeadshotMultiplier; }
    [[nodiscard]] LogicalSide             getLogicalSide() const noexcept { return mLogicalSide; }
};

} // namespace tacz::api::event::common
