#pragma once

#include <cstddef>
#include <vector>

namespace tacz::api::client::animation::interpolator {

// Mirrors com.tacz.guns.api.client.animation.interpolator.Interpolator.
class Interpolator {
public:
    virtual ~Interpolator() = default;

    // Compiles keyframe values (each keyframe has 3, 4, 6, or 8 floats: [pre..., post...]).
    virtual void compile(std::vector<std::vector<float>> const& valueArray) = 0;

    // Interpolates between keyframes `indexFrom` and `indexTo` at factor `alpha` in [0, 1].
    virtual void interpolate(size_t indexFrom, size_t indexTo, float alpha, std::vector<float>& result) const = 0;
};

} // namespace tacz::api::client::animation::interpolator
