#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace tacz::model::heatHud {
inline float scale(float previous, float progress) {
    float target = progress / 8.f + .75f;
    if (previous < target) previous += .05f;
    if (previous > target) previous -= .025f;
    if (previous > target - .03f && previous < target + .055f) previous = target;
    return previous;
}
inline uint32_t color(float progress, bool locked, int tick) {
    if (locked) return tick % 20 < 10 ? 0xFF0000 : 0xFFFF00;
    if (progress < .4f) return 0xFFFFFF;
    if (progress <= .65f) return 0xFFFF00 | static_cast<uint32_t>(255 * (1 - (progress * 4 - 1.6f)));
    auto green = static_cast<uint32_t>(255 * (1 - std::clamp((progress - .65f) / .35f, 0.f, 1.f)));
    return 0xFF0000 | (green << 8);
}
inline std::string label(float progress, bool locked) {
    if (locked) return "!OVERHEAT!";
    int tenths = static_cast<int>(std::round(std::clamp(progress, 0.f, 1.f) * 1000));
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "%";
}
} // namespace tacz::model::heatHud
