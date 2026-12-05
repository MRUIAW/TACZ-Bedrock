#pragma once

#include <algorithm>
#include <utility>

#include "ll/api/event/Cancellable.h"
#include "ll/api/event/Event.h"

#include "tacz/api/LogicalSide.h"
#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/event/common/GunDamageSourcePart.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.EntityHurtByGunEvent (with ::Pre and ::Post).
class EntityHurtByGunEvent : public ll::event::Event {
protected:
    Actor*           mBullet;
    Actor*           mHurtEntity;
    Actor*           mAttacker;
    ResourceLocation mGunId;
    ResourceLocation mGunDisplayId;
    float            mBaseAmount;
    bool             mIsHeadShot;
    float            mHeadshotMultiplier;
    LogicalSide      mLogicalSide;

    EntityHurtByGunEvent(
        Actor*           bullet,
        Actor*           hurtEntity,
        Actor*           attacker,
        ResourceLocation gunId,
        ResourceLocation gunDisplayId,
        float            baseAmount,
        bool             isHeadShot,
        float            headshotMultiplier,
        LogicalSide      logicalSide
    )
    : mBullet(bullet),
      mHurtEntity(hurtEntity),
      mAttacker(attacker),
      mGunId(std::move(gunId)),
      mGunDisplayId(std::move(gunDisplayId)),
      mBaseAmount(baseAmount),
      mIsHeadShot(isHeadShot),
      mHeadshotMultiplier(headshotMultiplier),
      mLogicalSide(logicalSide) {}

public:
    class Pre;
    class Post;

    [[nodiscard]] Actor*                  getBullet() const noexcept { return mBullet; }
    [[nodiscard]] Actor*                  getHurtEntity() const noexcept { return mHurtEntity; }
    [[nodiscard]] Actor*                  getAttacker() const noexcept { return mAttacker; }
    [[nodiscard]] ResourceLocation const& getGunId() const noexcept { return mGunId; }
    [[nodiscard]] ResourceLocation const& getGunDisplayId() const noexcept { return mGunDisplayId; }
    [[nodiscard]] float                   getBaseAmount() const noexcept { return mBaseAmount; }
    [[nodiscard]] float                   getHeadshotMultiplier() const noexcept { return mHeadshotMultiplier; }
    [[nodiscard]] bool                    isHeadShot() const noexcept { return mIsHeadShot; }
    // Java EntityHurtByGunEvent.getAmount: always baseAmount * headshotMultiplier.
    [[nodiscard]] float                   getAmount() const noexcept { return mBaseAmount * mHeadshotMultiplier; }
    [[nodiscard]] LogicalSide getLogicalSide() const noexcept { return mLogicalSide; }
};

class EntityHurtByGunEvent::Pre final
    : public ll::event::Cancellable<EntityHurtByGunEvent>
    , public KubeJSGunEventPoster<EntityHurtByGunEvent::Pre> {
public:
    TACZ_API Pre(
        Actor*           bullet,
        Actor*           hurtEntity,
        Actor*           attacker,
        ResourceLocation gunId,
        ResourceLocation gunDisplayId,
        float            baseAmount,
        bool             isHeadShot,
        float            headshotMultiplier,
        LogicalSide      logicalSide
    );

    void setHurtEntity(Actor* hurtEntity) noexcept { mHurtEntity = hurtEntity; }
    void setAttacker(Actor* attacker) noexcept { mAttacker = attacker; }
    void setGunId(ResourceLocation gunId) { mGunId = std::move(gunId); }
    void setBaseAmount(float baseAmount) noexcept { mBaseAmount = baseAmount; }
    void setHeadshot(bool headshot) noexcept { mIsHeadShot = headshot; }
    void setHeadshotMultiplier(float multiplier) noexcept { mHeadshotMultiplier = multiplier; }

    [[nodiscard]] bool isCanceled() { return isCancelled(); }
    void               setCanceled(bool canceled) { setCancelled(canceled); }
};

class EntityHurtByGunEvent::Post final
    : public EntityHurtByGunEvent
    , public KubeJSGunEventPoster<EntityHurtByGunEvent::Post> {
public:
    TACZ_API Post(
        Actor*           bullet,
        Actor*           hurtEntity,
        Actor*           attacker,
        ResourceLocation gunId,
        ResourceLocation gunDisplayId,
        float            baseAmount,
        bool             isHeadShot,
        float            headshotMultiplier,
        LogicalSide      logicalSide
    );
};

} // namespace tacz::api::event::common
