#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "tacz/api/Macro.h"
#include "tacz/api/client/other/IThirdPersonAnimation.h"

class Actor;

namespace tacz::api::client::other {

// Mirrors com.tacz.guns.api.client.other.ThirdPersonManager.
// Built-in animations "default" and "minigun" are registered automatically; "default" cannot be
// replaced or unregistered.
class ThirdPersonManager {
public:
    TACZ_API static void registerAnimation(
        std::string const&                     name,
        std::shared_ptr<IThirdPersonAnimation> animation
    );

    TACZ_API static bool unregisterAnimation(std::string_view name);

    [[nodiscard]] TACZ_API static std::shared_ptr<IThirdPersonAnimation> getAnimation(std::string_view name);
    [[nodiscard]] TACZ_API static bool                                   hasAnimation(std::string_view name);
    [[nodiscard]] TACZ_API static std::vector<std::string>               getRegisteredNames();

    // Evaluates the named third-person animation, falling back to "default" for unknown names (as Java).
    [[nodiscard]] TACZ_API static ThirdPersonPoseContext computeArmPose(
        std::string_view animationName,
        Actor const*     entity,
        float            headPitchDeg,
        float            headYawDeg,
        float            aimProgress,
        std::array<float, 3> const& bodyDeg = {0.0f, 0.0f, 0.0f}
    );
};

} // namespace tacz::api::client::other
