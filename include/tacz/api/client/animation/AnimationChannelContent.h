#pragma once

#include <cstdint>
#include <vector>

namespace tacz::api::client::animation {

// Mirrors com.tacz.guns.api.client.animation.AnimationChannelContent.
struct AnimationChannelContent {
    // Mirrors AnimationChannelContent.LerpMode; only CustomInterpolator reads it.
    enum class LerpMode : uint8_t {
        LINEAR           = 0,
        SPHERICAL_LINEAR = 1,
        CATMULLROM       = 2,
        SPHERICAL_SQUAD  = 3
    };

    std::vector<float> keyframeTimeS;
    // One entry per keyframe, in keyframeTimeS order. Translation/scale: 3 floats, or 6 as [pre, post].
    // Rotation: 4 (quaternion) or 8 as [pre, post], or Euler 3 / 6.
    std::vector<std::vector<float>> values;
    std::vector<LerpMode>           lerpModes;
};

} // namespace tacz::api::client::animation
