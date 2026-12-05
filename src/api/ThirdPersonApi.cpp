#include "tacz/api/client/other/KeepingItemRenderer.h"
#include "tacz/api/client/other/ThirdPersonManager.h"

#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>

#include "model/ThirdPersonPose.h"
#include "nbt/GunItem.h"

namespace tacz::api::client::other {

namespace {

class BuiltinThirdPersonAnimation final : public IThirdPersonAnimation {
public:
    explicit BuiltinThirdPersonAnimation(std::string name) : mName(std::move(name)) {}

    void animateGunHold(Actor const* /*entity*/, ThirdPersonPoseContext& ctx) const override {
        apply(ctx, 0.0f);
    }

    void animateGunAim(Actor const* /*entity*/, ThirdPersonPoseContext& ctx, float aimProgress) const override {
        apply(ctx, aimProgress);
    }

private:
    void apply(ThirdPersonPoseContext& ctx, float aimProgress) const {
        auto pose = ::tacz::model::computeThirdPersonArmPose(mName, ctx.headPitchDeg, ctx.headYawDeg, aimProgress);
        ctx.valid = pose.valid;
        if (pose.valid) {
            ctx.rightArmDeg = {pose.rightArm.x, pose.rightArm.y, pose.rightArm.z};
            ctx.leftArmDeg  = {pose.leftArm.x, pose.leftArm.y, pose.leftArm.z};
        }
    }

    std::string mName;
};

struct ThirdPersonRegistry {
    std::mutex                                                              mutex;
    std::unordered_map<std::string, std::shared_ptr<IThirdPersonAnimation>> animations;
    bool                                                                    initialized = false;

    void ensureInitializedLocked() {
        if (initialized) return;
        initialized           = true;
        animations["default"] = std::make_shared<BuiltinThirdPersonAnimation>("default");
        animations["empty"]   = std::make_shared<BuiltinThirdPersonAnimation>("empty");
        animations["hold"]    = std::make_shared<BuiltinThirdPersonAnimation>("hold");
        animations["minigun"] = std::make_shared<BuiltinThirdPersonAnimation>("minigun");
    }
};

ThirdPersonRegistry& thirdPersonRegistry() {
    static ThirdPersonRegistry reg;
    return reg;
}

int64_t steadyNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()
    )
        .count();
}

struct KeepingState {
    std::mutex                      mutex;
    std::optional<ResourceLocation> gunId;
    int64_t                         endTimeMs = 0;
};

KeepingState& keepingState() {
    static KeepingState state;
    return state;
}

} // namespace

void ThirdPersonManager::registerAnimation(
    std::string const&                     name,
    std::shared_ptr<IThirdPersonAnimation> animation
) {
    if (name.empty() || !animation) return;
    auto&           reg = thirdPersonRegistry();
    std::lock_guard lock(reg.mutex);
    reg.ensureInitializedLocked();
    reg.animations[name] = std::move(animation);
}

bool ThirdPersonManager::unregisterAnimation(std::string_view name) {
    auto&           reg = thirdPersonRegistry();
    std::lock_guard lock(reg.mutex);
    reg.ensureInitializedLocked();
    return reg.animations.erase(std::string(name)) > 0;
}

std::shared_ptr<IThirdPersonAnimation> ThirdPersonManager::getAnimation(std::string_view name) {
    auto&           reg = thirdPersonRegistry();
    std::lock_guard lock(reg.mutex);
    reg.ensureInitializedLocked();
    auto it = reg.animations.find(std::string(name));
    if (it != reg.animations.end()) return it->second;
    auto def = reg.animations.find("default");
    return def != reg.animations.end() ? def->second : nullptr;
}

bool ThirdPersonManager::hasAnimation(std::string_view name) {
    auto&           reg = thirdPersonRegistry();
    std::lock_guard lock(reg.mutex);
    reg.ensureInitializedLocked();
    return reg.animations.contains(std::string(name));
}

std::vector<std::string> ThirdPersonManager::getRegisteredNames() {
    auto&                    reg = thirdPersonRegistry();
    std::lock_guard          lock(reg.mutex);
    reg.ensureInitializedLocked();
    std::vector<std::string> names;
    names.reserve(reg.animations.size());
    for (auto const& [k, _] : reg.animations) {
        names.push_back(k);
    }
    return names;
}

ThirdPersonPoseContext ThirdPersonManager::computeArmPose(
    std::string_view animationName,
    Actor const*     entity,
    float            headPitchDeg,
    float            headYawDeg,
    float            aimProgress
) {
    ThirdPersonPoseContext ctx;
    ctx.headPitchDeg = headPitchDeg;
    ctx.headYawDeg   = headYawDeg;
    if (animationName.empty() || animationName == "empty") {
        ctx.valid = false;
        return ctx;
    }

    auto anim = getAnimation(animationName);
    if (!anim) {
        ctx.valid = false;
        return ctx;
    }
    if (aimProgress > 0.001f) {
        anim->animateGunAim(entity, ctx, aimProgress);
    } else {
        anim->animateGunHold(entity, ctx);
    }
    return ctx;
}

void KeepingItemRenderer::keep(ItemStackBase const& stack, int64_t timeMs) {
    auto gun = ::tacz::nbt::readGun(stack);
    if (!gun) {
        clear();
        return;
    }
    keepById(ResourceLocation{gun->gunId.ns, gun->gunId.path}, timeMs);
}

void KeepingItemRenderer::keepById(ResourceLocation const& gunId, int64_t timeMs) {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    if (timeMs <= 0) {
        st.gunId.reset();
        st.endTimeMs = 0;
        return;
    }
    st.gunId     = gunId;
    st.endTimeMs = steadyNowMs() + timeMs;
}

void KeepingItemRenderer::clear() {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    st.gunId.reset();
    st.endTimeMs = 0;
}

bool KeepingItemRenderer::isKeeping() {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    if (!st.gunId) return false;
    if (steadyNowMs() >= st.endTimeMs) {
        st.gunId.reset();
        st.endTimeMs = 0;
        return false;
    }
    return true;
}

int64_t KeepingItemRenderer::getKeepEndTimeMs() {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    return st.endTimeMs;
}

std::optional<ResourceLocation> KeepingItemRenderer::getCurrentGunId() {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    if (!st.gunId || steadyNowMs() >= st.endTimeMs) {
        st.gunId.reset();
        st.endTimeMs = 0;
        return std::nullopt;
    }
    return st.gunId;
}

} // namespace tacz::api::client::other
