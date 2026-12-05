#pragma once

#include "tacz/api/Macro.h"

class Actor;

namespace tacz::api::entity {

// Mirrors com.tacz.guns.api.entity.KnockBackModifier.
// Overrides bullet knockback strength applied to a living entity.
class KnockBackModifier {
    Actor* mActor = nullptr;

    explicit constexpr KnockBackModifier(Actor* actor) noexcept : mActor(actor) {}

public:
    [[nodiscard]] static constexpr KnockBackModifier fromLivingEntity(Actor& entity) noexcept {
        return KnockBackModifier(&entity);
    }

    [[nodiscard]] static constexpr KnockBackModifier fromLivingEntity(Actor* entity) noexcept {
        return KnockBackModifier(entity);
    }

    [[nodiscard]] constexpr bool   valid() const noexcept { return mActor != nullptr; }
    [[nodiscard]] constexpr Actor* getActor() const noexcept { return mActor; }

    // Restores default gun/vanilla bullet knockback behavior.
    TACZ_API void resetKnockBackStrength() const;

    // Returns the overridden knockback strength, or -1.0 when unset (default behavior).
    TACZ_NDAPI double getKnockBackStrength() const;

    // Sets an explicit knockback strength override (>= 0.0). Negative values reset.
    TACZ_API void setKnockBackStrength(double strength) const;
};

} // namespace tacz::api::entity
