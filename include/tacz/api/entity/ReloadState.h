#pragma once

#include <cstdint>

namespace tacz::api::entity {

// Mirrors com.tacz.guns.api.entity.ReloadState.
class ReloadState {
public:
    static constexpr int64_t NOT_RELOADING_COUNTDOWN = -1;

    enum class StateType : int {
        NOT_RELOADING             = 0,
        EMPTY_RELOAD_FEEDING      = 1,
        EMPTY_RELOAD_FINISHING    = 2,
        TACTICAL_RELOAD_FEEDING   = 3,
        TACTICAL_RELOAD_FINISHING = 4,
    };

    [[nodiscard]] static constexpr bool isReloadingEmpty(StateType type) noexcept {
        return type == StateType::EMPTY_RELOAD_FEEDING || type == StateType::EMPTY_RELOAD_FINISHING;
    }

    [[nodiscard]] static constexpr bool isReloadingTactical(StateType type) noexcept {
        return type == StateType::TACTICAL_RELOAD_FEEDING || type == StateType::TACTICAL_RELOAD_FINISHING;
    }

    [[nodiscard]] static constexpr bool isReloading(StateType type) noexcept {
        return isReloadingEmpty(type) || isReloadingTactical(type);
    }

    [[nodiscard]] static constexpr bool isReloadFinishing(StateType type) noexcept {
        return type == StateType::EMPTY_RELOAD_FINISHING || type == StateType::TACTICAL_RELOAD_FINISHING;
    }

    constexpr ReloadState() noexcept = default;
    constexpr ReloadState(StateType stateType, int64_t countDown) noexcept
    : mStateType(stateType),
      mCountDown(countDown) {}

    [[nodiscard]] constexpr StateType getStateType() const noexcept { return mStateType; }
    constexpr void                    setStateType(StateType stateType) noexcept { mStateType = stateType; }

    [[nodiscard]] constexpr int64_t getCountDown() const noexcept {
        return mStateType == StateType::NOT_RELOADING ? NOT_RELOADING_COUNTDOWN : mCountDown;
    }
    constexpr void setCountDown(int64_t countDown) noexcept { mCountDown = countDown; }

    [[nodiscard]] constexpr bool isReloadingEmpty() const noexcept { return isReloadingEmpty(mStateType); }
    [[nodiscard]] constexpr bool isReloadingTactical() const noexcept { return isReloadingTactical(mStateType); }
    [[nodiscard]] constexpr bool isReloading() const noexcept { return isReloading(mStateType); }
    [[nodiscard]] constexpr bool isReloadFinishing() const noexcept { return isReloadFinishing(mStateType); }

    constexpr bool operator==(ReloadState const& other) const noexcept {
        return mStateType == other.mStateType && getCountDown() == other.getCountDown();
    }

private:
    StateType mStateType = StateType::NOT_RELOADING;
    int64_t   mCountDown = NOT_RELOADING_COUNTDOWN;
};

} // namespace tacz::api::entity
