#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <glm/glm.hpp>
#include "pack/MeleeData.h"

namespace tacz::gun::melee {

// Rejection limits, not balance clamps. No native query/attack is wired in M1.
inline bool validSource(pack::MeleeSourceData const& s) {
    auto between = [](float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; };
    return between(s.distance, 0, 16) && between(s.cooldown, 0, 60)
        && between(s.rangeAngle, 0, 360) && s.rangeAngle > 0
        && between(s.damage, 0, 1024) && between(s.knockback, 0, 4) && between(s.prep, 0, 10);
}
inline bool validBase(pack::GunMeleeData const& b) {
    return std::isfinite(b.distance) && b.distance >= 0 && b.distance <= 16
        && std::isfinite(b.cooldown) && b.cooldown >= 0 && b.cooldown <= 60;
}
enum class Source { Muzzle, Stock, Default };
struct Action {
    Source source;
    pack::MeleeSourceData values;
    float distance; // Java adds two floats before widening to double
    float cooldown;
};
inline std::optional<Action> resolve(std::optional<pack::GunMeleeData> const& base,
    pack::AttachmentMeleeData const* muzzle = nullptr, pack::AttachmentMeleeData const* stock = nullptr) {
    if (!base || !validBase(*base)) return {};
    auto source = muzzle ? Source::Muzzle : stock ? Source::Stock : Source::Default;
    pack::MeleeSourceData const* s = muzzle;
    if (!s) s = stock;
    if (!s && base->defaultMelee) s = &*base->defaultMelee;
    if (!s || !validSource(*s)) return {};
    float distance = base->distance + s->distance;
    float cooldown = base->cooldown + s->cooldown;
    if (!std::isfinite(distance) || distance <= 0 || distance > 16 || !std::isfinite(cooldown) || cooldown > 60) return {};
    return Action{source, *s, distance, cooldown};
}
inline int64_t cooldownRemaining(Action const& action, int64_t acceptedMs, int64_t nowMs) {
    if (!std::isfinite(action.cooldown) || action.cooldown < 0 || action.cooldown > 60) return 0;
    int64_t duration = static_cast<int64_t>(action.cooldown * 1000.f);
    // Caller supplies one monotonic/epoch-bound clock. Saturate pathological
    // timestamps without signed subtraction overflow or reviving an old action.
    uint64_t elapsed = nowMs >= acceptedMs ? static_cast<uint64_t>(nowMs) - static_cast<uint64_t>(acceptedMs) : 0;
    return elapsed >= static_cast<uint64_t>(std::max<int64_t>(0, duration - 5))
        ? 0 : duration - 5 - static_cast<int64_t>(elapsed);
}
inline int prepTicks(float seconds) {
    return std::isfinite(seconds) && seconds >= 0 && seconds <= 10 ? static_cast<int>(seconds * 20.f) : -1;
}
struct Preparation {
    int remaining = -1;
    bool begin(Action const& action) {
        if (remaining >= 0) return false; // prep may outlive cooldown; never overwrite
        remaining = prepTicks(action.values.prep);
        return remaining >= 0;
    }
    bool tick() {
        if (remaining > 0) { --remaining; return false; }
        if (remaining == 0) { remaining = -1; return true; }
        return false;
    }
    void cancel() { remaining = -1; }
};

struct Box { glm::dvec3 min, max; };
inline bool finite(glm::dvec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline bool valid(Box const& box) { return finite(box.min) && finite(box.max) && glm::all(glm::lessThanEqual(box.min, box.max)); }
inline bool intersects(Box const& a, Box const& b) {
    return valid(a) && valid(b) && glm::all(glm::greaterThan(a.max, b.min)) && glm::all(glm::lessThan(a.min, b.max));
}
inline glm::dvec3 forward(float pitch, float yaw) {
    // ModernKineticGunItem.doMelee: float radians -> Vec3.xRot -> yRot -> normalize.
    float x = static_cast<float>(-pitch * std::numbers::pi / 180.0);
    float y = static_cast<float>(-yaw * std::numbers::pi / 180.0);
    return glm::normalize(glm::dvec3{std::cos(x) * std::sin(y), std::sin(x), std::cos(x) * std::cos(y)});
}
template<class LineOfSight>
bool hit(Action const& action, Box const& attackerBox, glm::dvec3 eye,
    float pitch, float yaw, Box const& targetBox, glm::dvec3 targetEye, LineOfSight&& los) {
    if (!validSource(action.values) || !std::isfinite(action.distance) || action.distance <= 0 || action.distance > 16
        || !finite(eye) || !finite(targetEye) || !std::isfinite(pitch) || !std::isfinite(yaw) || !valid(attackerBox)) return false;
    double length = action.distance;
    if (!intersects({attackerBox.min - length, attackerBox.max + length}, targetBox)) return false;
    auto axis = forward(pitch, yaw) * length;
    auto v = targetEye - (eye - axis);
    double r = glm::length(v);
    if (!std::isfinite(r) || r < length) return false;
    double cosine = glm::dot(v, axis) / (r * length);
    if (!std::isfinite(cosine)) return false;
    double degrees = std::acos(std::clamp(cosine, -1.0, 1.0)) * 180.0 / std::numbers::pi;
    return degrees < action.values.rangeAngle / 2.f && los();
}

} // namespace tacz::gun::melee
