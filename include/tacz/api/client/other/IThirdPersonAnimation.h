#pragma once

#include <array>

class Actor;

namespace tacz::api::client::other {

// Bedrock third-person pose context (Euler degrees in Bedrock bone space), standing in for Java's
// rightArm / leftArm / body / head ModelParts. As in Java, all rotations are relative to the model
// root, not to the parent bone: TaCZ takes the body's change off the head and the arms (children
// of body in the Bedrock player geometry), so they keep these values and their pivots follow the body.
struct ThirdPersonPoseContext {
    float                headPitchDeg = 0.0f; // head.xRot (input)
    float                headYawDeg   = 0.0f; // head.yRot, relative to the body (input)
    std::array<float, 3> rightArmDeg  = {0.0f, 0.0f, 0.0f};
    std::array<float, 3> leftArmDeg   = {0.0f, 0.0f, 0.0f};
    bool                 valid        = false;
    std::array<float, 3> bodyDeg      = {0.0f, 0.0f, 0.0f}; // body rotation: the current value in, the pose's out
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
