#pragma once

#include <algorithm>
#include <cmath>
#include <string_view>

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace tacz::model {

struct ArmPoseDeg {
    glm::vec3 rightArm{0}, leftArm{0};
    bool valid = false;
    glm::vec3 body{0}; // ModelPart body; arms and body are root-relative, as Java's sibling ModelParts
};

// Java's ModelParts are siblings, but in the Bedrock player geometry head and arms are children of
// body. Taking the body's change off a child keeps its Java rotation; its pivot then follows the
// body turn, which is what MINI_GUN does by hand with rightArm.x/z and leftArm.x/z.
inline glm::vec3 bodyChildRotation(glm::vec3 rotation, glm::vec3 bodyBefore, glm::vec3 bodyAfter) {
    return rotation - (bodyAfter - bodyBefore);
}

inline ArmPoseDeg computeThirdPersonArmPose(
    std::string_view animationName, float headPitchDeg, float headYawDeg, float aimProgress,
    glm::vec3 bodyDeg = glm::vec3{0}
) {
    auto clampFinite = [](float value, float min, float max) {
        return std::isfinite(value) ? std::clamp(value, min, max) : 0.f;
    };
    auto headYaw = clampFinite(headYawDeg, -180.f, 180.f);
    glm::vec3 body{clampFinite(bodyDeg.x, -180.f, 180.f), clampFinite(bodyDeg.y, -180.f, 180.f),
        clampFinite(bodyDeg.z, -180.f, 180.f)};
    if (animationName == "minigun") {
        // TaCZ ThirdPersonManager.MINI_GUN, same for hold and aim: body.yRot = head.yRot + 0.8 and the
        // arms add body.yRot. Java also adds body.xRot to the arms; Bedrock arms inherit the body's
        // pitch from the hierarchy, so it is left out here.
        body.y = headYaw + glm::degrees(0.8f);
        return {
            {-glm::degrees(0.1f), body.y - glm::degrees(1.0f), 0.f},
            {-glm::degrees(1.0f), body.y - glm::degrees(0.1f), 0.f},
            true,
            body
        };
    }

    auto headPitch = clampFinite(headPitchDeg, -90.f, 90.f);
    auto aim = clampFinite(aimProgress, 0.f, 1.f);

    // TaCZ ThirdPersonManager.DEFAULT, converted to Bedrock Euler degrees.
    auto armPitch = headPitch - glm::degrees(std::lerp(1.4f, 1.6f, aim));
    auto rightYaw = headYaw - glm::degrees(std::lerp(0.3f, 0.35f, aim));
    auto leftYaw = headYaw + glm::degrees(0.8f);
    return {{armPitch, rightYaw, 0.f}, {armPitch, leftYaw, 0.f}, true, body};
}

} // namespace tacz::model
