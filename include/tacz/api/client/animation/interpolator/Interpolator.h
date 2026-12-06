#pragma once

#include <memory>
#include <vector>

#include "tacz/api/client/animation/AnimationChannelContent.h"

namespace tacz::api::client::animation::interpolator {

// Mirrors com.tacz.guns.api.client.animation.interpolator.Interpolator.
// compile() keeps the content (shared, as Java keeps the reference); clone() shares it too.
// interpolate() before compile(), or with an index outside the content, returns an empty vector
// (Java throws a NullPointerException / ArrayIndexOutOfBoundsException there).
class Interpolator {
public:
    virtual ~Interpolator() = default;

    virtual void compile(std::shared_ptr<AnimationChannelContent const> content) = 0;

    [[nodiscard]] virtual std::vector<float> interpolate(int indexFrom, int indexTo, float alpha) const = 0;

    [[nodiscard]] virtual std::unique_ptr<Interpolator> clone() const = 0;
};

} // namespace tacz::api::client::animation::interpolator
