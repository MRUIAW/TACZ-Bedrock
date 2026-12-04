#pragma once

#include <cstdint>

#include "tacz/api/Macro.h"
#include "tacz/api/entity/ReloadState.h"

class Actor;

namespace tacz::api::entity {

// Mirrors com.tacz.guns.api.entity.IGunOperator.
// Phase 1 exposes all synchronized read-only state queries (getSyn*) for any entity
// (local player, remote players on client, and server-side players/shooters).
// Phase 2 will add mutating operations (draw, reload, bolt, shoot, melee, etc.).
class IGunOperator {
    Actor* mActor = nullptr;

    explicit constexpr IGunOperator(Actor* actor) noexcept : mActor(actor) {}

public:
    [[nodiscard]] static constexpr IGunOperator fromLivingEntity(Actor& entity) noexcept {
        return IGunOperator(&entity);
    }

    [[nodiscard]] static constexpr IGunOperator fromLivingEntity(Actor* entity) noexcept {
        return IGunOperator(entity);
    }

    [[nodiscard]] constexpr bool   valid() const noexcept { return mActor != nullptr; }
    [[nodiscard]] constexpr Actor* getActor() const noexcept { return mActor; }

    TACZ_NDAPI int64_t     getSynShootCoolDown() const;
    TACZ_NDAPI int64_t     getSynMeleeCoolDown() const;
    TACZ_NDAPI int64_t     getSynDrawCoolDown() const;
    TACZ_NDAPI bool        getSynIsBolting() const;
    TACZ_NDAPI ReloadState getSynReloadState() const;
    TACZ_NDAPI float       getSynAimingProgress() const;
    TACZ_NDAPI bool        getSynIsAiming() const;
    TACZ_NDAPI float       getSynSprintTime() const;
};

} // namespace tacz::api::entity
