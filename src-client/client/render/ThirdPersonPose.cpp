#include "client/render/ThirdPersonPose.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include <fmt/format.h>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/RenderParams.h"
#include "mc/world/actor/animation/ActorSkeletalAnimationPlayer.h"
#include "mc/world/actor/animation/BoneOrientation.h"
#include "mc/world/actor/animation/BoneTransformType.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include "client/compat/PlaybackCompat.h"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"
#include "model/ThirdPersonPose.h"
#include "nbt/GunItem.h"
#include "tacz/api/client/other/ThirdPersonManager.h"

namespace tacz::client::render {
namespace {

using ApplyToPoseSignature = void (ActorSkeletalAnimationPlayer::*)(
    ApplyAnimationContext const&,
    RenderParams&,
    std::unordered_map<SkeletalHierarchyIndex, std::vector<BoneOrientation>>&,
    float
);
static_assert(std::is_same_v<decltype(&ActorSkeletalAnimationPlayer::$applyToPose), ApplyToPoseSignature>);

using BoneOrientationMap = std::unordered_map<SkeletalHierarchyIndex, std::vector<BoneOrientation>>;
constexpr auto Rotation = static_cast<std::size_t>(BoneTransformType::Rotation);
bool hooked = false;
// One log line per world and third-person animation name.
std::mutex loggedMutex;
std::set<std::pair<std::uint64_t, std::string>> logged;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

Vec2 headAngles(Player const& player, std::vector<BoneOrientation> const& bones) {
    auto head = std::ranges::find_if(bones, [](BoneOrientation const& bone) {
        return bone.mName->getString() == "head";
    });
    if (head != bones.end()) {
        auto const& rotation = head->mTransform->mData[Rotation].get();
        return {rotation.x, rotation.y};
    }
    auto relativeYaw = player.getInterpolatedHeadRot(1.f) - player.getInterpolatedBodyRot(1.f);
    return {player.getRotation().x, std::remainder(relativeYaw, 360.f)};
}

bool isArm(std::string_view name, bool right) {
    return right ? name == "rightArm" || name == "rightarm" : name == "leftArm" || name == "leftarm";
}

bool sameName(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) { return std::tolower(x) == std::tolower(y); });
}

int findBone(std::vector<BoneOrientation> const& bones, std::string_view name) {
    for (std::size_t i = 0; i < bones.size(); ++i) {
        if (sameName(bones[i].mName->getString(), name)) return static_cast<int>(i);
    }
    return -1;
}

// applyToPose runs once per animation of the actor (base_pose, look_at_target, move.arms ...) on the
// same destination bones, and most of them add to what is already there. So the body turn is kept
// as an offset: each call first takes off the offset an earlier call of this frame applied, then
// applies the new one. Only the body takes the offset; in the Bedrock player skeleton the arms
// follow the body but the head does not. A frame starts when the first animation player seen for these bones runs
// again (the bones are rebuilt from the rest pose then). Keyed by the bone list; render thread only.
struct BodyTurn {
    void const*                           firstPlayer = nullptr;
    std::chrono::steady_clock::time_point lastSeen{};
    glm::vec3                             applied{0}; // what was added to this list's body
};
thread_local std::unordered_map<void const*, BodyTurn> bodyTurns;

LL_TYPE_INSTANCE_HOOK(
    ThirdPersonPoseHook,
    ll::memory::HookPriority::Normal,
    ActorSkeletalAnimationPlayer,
    &ActorSkeletalAnimationPlayer::$applyToPose,
    void,
    ApplyAnimationContext const& applyContext,
    RenderParams& renderParams,
    BoneOrientationMap& destBoneOrientationMap,
    float blendWeight
) {
    origin(applyContext, renderParams, destBoneOrientationMap, blendWeight);

    auto world = shooter::worldToken();
    auto* actor = renderParams.mActor;
    if (!world || !actor || !actor->isPlayer()) return;
    auto const& player = static_cast<Player const&>(*actor);
    auto gun = nbt::readGun(player.getSelectedItem());
    if (!gun) return;
    // PlayerAnimatorCompat.canPlayAnimation: not while sleeping, climbing, swimming or gliding.
    if (player.isSleeping() || player.onClimbableBlock() || player.isSwimming() || player.isGliding()) return;

    auto client = ll::service::getClientInstance();
    if (!client || !shooter::ownsClient(&*client)) return;
    bool local = client->getLocalPlayer() == &player;

    auto const& packs = TaczMod::getInstance().gunPacks();
    auto const* entry = packs.gun(gun->gunId);
    if (!entry) return;
    auto const* display = gun->displayId && *gun->displayId != pack::ResourceId{"tacz", "default"}
        ? packs.gunDisplay(*gun->displayId) : nullptr;
    if (!display && entry->index.display) display = packs.gunDisplay(*entry->index.display);
    if (!display) return;
    auto const& animation = display->thirdPersonAnimation;

    // InnerThirdPersonManager: operator.getSynAimingProgress() for every player, the local one included.
    auto const actorId = player.getRuntimeID().rawID;
    auto const replayAim = playback_compat::replayAimProgressFor(static_cast<int64_t>(actorId));
    float const aimProgress = replayAim ? *replayAim
        : local ? shooter::syncedAimingProgress() : shooter::syncedAimingProgress(actorId);

    model::ArmPoseDeg appliedPose;
    std::size_t bonesUpdated = 0;
    if (bodyTurns.size() > 512) bodyTurns.clear();
    auto const now = std::chrono::steady_clock::now();
    // Only the player skeleton (the list with a head) is turned. Java's cape, elytra and
    // hotbar/offhand gun layers never read the body ModelPart; Bedrock's cape skeleton (a body bone,
    // no head) is left alone, so the cape stays put as in Java. The elytra still inherits the
    // player's body turn in Bedrock.
    std::optional<glm::vec3> playerOffset;
    for (int pass = 0; pass < 2; ++pass)
    for (auto& [hierarchy, bones] : destBoneOrientationMap) {
        int bodyIndex = findBone(bones, "body");
        int headIndex = findBone(bones, "head");
        if ((pass == 0) != (headIndex >= 0)) continue;
        auto* bodyBone = bodyIndex >= 0 ? &bones[static_cast<std::size_t>(bodyIndex)] : nullptr;
        auto* headBone = headIndex >= 0 ? &bones[static_cast<std::size_t>(headIndex)] : nullptr;
        auto& turn = bodyTurns[&bones];
        bool const stale = now - turn.lastSeen > std::chrono::milliseconds(200);
        if (!turn.firstPlayer || stale) turn.firstPlayer = this;
        if (turn.firstPlayer == this || stale) turn.applied = glm::vec3{0};
        turn.lastSeen = now;
        auto read = [](BoneOrientation* bone) {
            if (!bone) return glm::vec3{0};
            auto const& r = bone->mTransform->mData[Rotation].get();
            return glm::vec3{r.x, r.y, r.z};
        };
        // This frame's vanilla body / head rotations, without our earlier offset.
        glm::vec3 const vanillaBody = read(bodyBone) - turn.applied;
        glm::vec3 const vanillaHead = read(headBone);
        Vec2 head = headBone ? Vec2{vanillaHead.x, vanillaHead.y} : headAngles(player, bones);
        auto apiPose = api::client::other::ThirdPersonManager::computeArmPose(
            animation, &player, head.x, head.y, aimProgress, {vanillaBody.x, vanillaBody.y, vanillaBody.z}
        );
        if (!apiPose.valid) continue;
        model::ArmPoseDeg pose{
            {apiPose.rightArmDeg[0], apiPose.rightArmDeg[1], apiPose.rightArmDeg[2]},
            {apiPose.leftArmDeg[0], apiPose.leftArmDeg[1], apiPose.leftArmDeg[2]},
            true,
            {apiPose.bodyDeg[0], apiPose.bodyDeg[1], apiPose.bodyDeg[2]}
        };
        // Without a body bone there is nothing to turn; the arms still get their Java rotations.
        if (!headBone) bodyBone = nullptr;
        glm::vec3 const offset = headBone ? (bodyBone ? pose.body - vanillaBody : glm::vec3{0})
                                          : playerOffset.value_or(glm::vec3{0});
        if (headBone) playerOffset = offset;
        // Both arms are children of body: take the body's turn off them so they keep Java's
        // root-relative rotations.
        if (bodyBone && (offset != glm::vec3{0} || turn.applied != glm::vec3{0})) {
            auto b = vanillaBody + offset;
            bodyBone->mTransform->mData[Rotation] = Vec3{b.x, b.y, b.z};
        }
        turn.applied = bodyBone ? offset : glm::vec3{0};

        for (auto& bone : bones) {
            auto const& name = bone.mName->getString();
            glm::vec3 const* rotation = nullptr;
            if (isArm(name, true)) {
                rotation = &pose.rightArm;
            } else if (isArm(name, false)) {
                rotation = &pose.leftArm;
            }
            if (!rotation) continue;
            // Java sets only xRot / yRot; the vanilla zRot (arm sway) stays.
            auto& current = bone.mTransform->mData[Rotation].get();
            auto r = glm::vec3{rotation->x, rotation->y, current.z} - offset;
            bone.mTransform->mData[Rotation] = Vec3{r.x, r.y, r.z};
            if (bonesUpdated++ == 0) appliedPose = pose;
        }
    }

    if (!bonesUpdated) return;
    bool first = false;
    {
        std::lock_guard lock(loggedMutex);
        std::erase_if(logged, [world](auto const& key) { return key.first != world; });
        first = logged.emplace(world, animation).second;
    }
    if (first) {
        auto const& right = appliedPose.rightArm;
        auto const& left = appliedPose.leftArm;
        logger().debug(
            "[3p-pose] applied anim={} gun={} local={} right=({:.1f},{:.1f},{:.1f}) left=({:.1f},{:.1f},{:.1f}) "
            "body=({:.1f},{:.1f},{:.1f}) bones={}",
            animation, gun->gunId.toString(), local, right.x, right.y, right.z, left.x, left.y, left.z,
            appliedPose.body.x, appliedPose.body.y, appliedPose.body.z, bonesUpdated
        );
    }
}

} // namespace

void enableThirdPersonPose() {
    if (!hooked) hooked = ThirdPersonPoseHook::hook() == 0;
    logger().debug("[3p-pose] ActorSkeletalAnimationPlayer::$applyToPose hook={}", hooked);
}

void disableThirdPersonPose() {
    if (hooked) hooked = !ThirdPersonPoseHook::unhook();
    logger().debug("[3p-pose] ActorSkeletalAnimationPlayer::$applyToPose hook={}", hooked);
}

} // namespace tacz::client::render
