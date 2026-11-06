#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include "pack/GunData.h"

namespace tacz::gun {

// Item NBT, not ShooterDataHolder: survives draw/reload/rejoin. Only the
// cooling timestamp belongs to the shooter and is reset on draw.
struct HeatState {
    float amount = 0;
    bool locked = false;
    auto operator<=>(HeatState const&) const = default;
};

inline float storedHeat(float amount) { return std::isfinite(amount) && amount >= 0 ? amount : 0.f; }
inline float heatRatio(pack::GunHeatData const& data, float amount) {
    return data.max > 0 && std::isfinite(data.max) ? storedHeat(amount) / data.max : 0.f;
}
inline float heatProgress(pack::GunHeatData const& data, float amount) {
    return std::clamp(heatRatio(data, amount), 0.f, 1.f);
}
inline float heatRpmMod(pack::GunHeatData const& data, float amount) {
    return data.minRpmMod + heatRatio(data, amount) * (data.maxRpmMod - data.minRpmMod);
}
inline float heatInaccuracyMod(pack::GunHeatData const& data, float amount) {
    return data.minInaccuracy + heatRatio(data, amount) * (data.maxInaccuracy - data.minInaccuracy);
}
inline int heatRpm(int base, pack::GunHeatData const& data, float amount) {
    float rpm = static_cast<float>(base) * heatRpmMod(data, amount);
    // Java truncates AFTER multiplication and does not re-clamp to 1200.
    // Invalid/zero pack modifiers must not cause division by zero or a C++ cast UB.
    if (!std::isfinite(rpm) || rpm < 1) return 1;
    return static_cast<int>(std::min(rpm, 2147483520.f));
}
inline void addShotHeat(pack::GunHeatData const& data, HeatState& state) {
    state.amount = storedHeat(std::min(state.amount + data.perShot, data.max));
    if (state.amount >= data.max) state.locked = true;
}
inline float heatReduction(pack::GunHeatData const& data, int64_t now, int64_t timestamp) {
    auto elapsed = std::bit_cast<int64_t>(static_cast<uint64_t>(now) - static_cast<uint64_t>(timestamp));
    return (static_cast<float>(elapsed) / 10000.f) * data.coolingMultiplier;
}
inline void coolHeat(pack::GunHeatData const& data, HeatState& state, int64_t now, int64_t timestamp) {
    if (state.amount <= 0) return; // Java also leaves a script-created zero/locked state locked.
    auto elapsed = std::bit_cast<int64_t>(static_cast<uint64_t>(now) - static_cast<uint64_t>(timestamp));
    if (elapsed < (state.locked ? data.overHeatTime : data.coolingDelay)) return;
    // Deliberately subtract TOTAL elapsed on EVERY tick. Do not advance timestamp,
    // subtract the delay, or substitute a tick delta (ModernKineticGunItem:243-263).
    float amount = state.amount - heatReduction(data, now, timestamp);
    state.amount = storedHeat(amount);
    if (state.locked && amount <= 0) state.locked = false;
}

} // namespace tacz::gun
