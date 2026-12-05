#pragma once

#include <array>

class Actor;

namespace tacz::api::client::other {

// Bedrock third-person arm rotation context (Euler degrees in Bedrock bone space).
struct ThirdPersonPoseContext {
    float                headPitchDeg = 0.0f;
    float                headYawDeg   = 0.0f;
    std::array<float, 3> rightArmDeg  = {0.0f, 0.0f, 0.0f};
    std::array<float, 3> leftArmDeg   = {0.0f, 0.0f, 0.0f};
    bool                 valid        = false;
};

// Mirrors com.tacz.guns.api.client.other.IThirdPersonAnimation.
class IThirdPersonAnimation {
public:
    virtual ~IThirdPersonAnimation() = default;

    // Computes arm pose while holding a gun (hipfire / non-aiming).
    virtual void animateGunHold(Actor const* entity, ThirdPersonPoseContext& ctx) const = 0;

    // Computes arm pose while aiming a gun (`aimProgress` in [0, 1]).
    virtual void animateGunAim(Actor const* entity, ThirdPersonPoseContext& ctx, float aimProgress) const = 0;
};

} // namespace tacz::api::client::other
