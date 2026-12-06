#include "tacz/api/client/other/KeepingItemRenderer.h"
#include "tacz/api/client/other/ThirdPersonManager.h"

#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>

#include "model/ThirdPersonPose.h"
#include "nbt/GunItem.h"

#ifdef TACZ_CLIENT
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

#include "client/animation/GunAnimation.h"
#include "client/gameplay/ClientShooter.h"
#endif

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
        auto pose = ::tacz::model::computeThirdPersonArmPose(
            mName, ctx.headPitchDeg, ctx.headYawDeg, aimProgress, {ctx.bodyDeg[0], ctx.bodyDeg[1], ctx.bodyDeg[2]}
        );
        ctx.valid = pose.valid;
        if (pose.valid) {
            ctx.rightArmDeg = {pose.rightArm.x, pose.rightArm.y, pose.rightArm.z};
            ctx.leftArmDeg  = {pose.leftArm.x, pose.leftArm.y, pose.leftArm.z};
            ctx.bodyDeg     = {pose.body.x, pose.body.y, pose.body.z};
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
        // ThirdPersonManager.registerDefault: only DEFAULT and MINI_GUN.
        animations["default"] = std::make_shared<BuiltinThirdPersonAnimation>("default");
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
    if (name.empty() || name == "default" || !animation) return; // RESERVED_DEFAULT_NAME cannot be replaced
    auto&           reg = thirdPersonRegistry();
    std::lock_guard lock(reg.mutex);
    reg.ensureInitializedLocked();
    reg.animations[name] = std::move(animation);
}

bool ThirdPersonManager::unregisterAnimation(std::string_view name) {
    if (name == "default") return false;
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
    float            aimProgress,
    std::array<float, 3> const& bodyDeg
) {
    ThirdPersonPoseContext ctx;
    ctx.headPitchDeg = headPitchDeg;
    ctx.headYawDeg   = headYawDeg;
    ctx.bodyDeg      = bodyDeg;
    // CACHE.getOrDefault(name, DEFAULT): "empty" (the display default) also gets DEFAULT.
    auto anim = getAnimation(animationName);
    if (!anim) {
        ctx.valid = false;
        return ctx;
    }
    // A registered animation always applies, as in Java; it may still clear `valid` itself.
    ctx.valid = true;
    // InnerThirdPersonManager.playVanillaAnimation: hold when aimingProgress <= 0.
    if (aimProgress > 0) {
        anim->animateGunAim(entity, ctx, aimProgress);
    } else {
        anim->animateGunHold(entity, ctx);
    }
    return ctx;
}

namespace {
// Caller holds st.mutex. An expired keep is dropped on read, as ItemInHandRendererMixin does.
bool keepActiveLocked(KeepingState& st) {
    if (st.gunId && steadyNowMs() < st.endTimeMs) return true;
    st.gunId.reset();
    st.endTimeMs = 0;
    return false;
}

// What the hand renderer shows when nothing is kept: the put-away gun while TaCZ's own put-away
// animation runs, else the main-hand gun (Java getCurrentItem -> mainHandItem).
std::optional<ResourceLocation> rendererGunId(bool* puttingAway) {
    if (puttingAway) *puttingAway = false;
#ifdef TACZ_CLIENT
    auto const hud = ::tacz::client::anim::hudState();
    if (hud.world && hud.puttingAway && hud.gun) {
        if (puttingAway) *puttingAway = true;
        return ResourceLocation{hud.gun->ns, hud.gun->path};
    }
    if (!::tacz::client::shooter::worldToken()) return std::nullopt;
    auto client = ll::service::getClientInstance();
    auto* player = client ? client->getLocalPlayer() : nullptr;
    if (!player) return std::nullopt;
    if (auto gun = ::tacz::nbt::readGun(player->getSelectedItem())) return ResourceLocation{gun->gunId.ns, gun->gunId.path};
#endif
    return std::nullopt;
}
} // namespace

void KeepingItemRenderer::keep(ItemStackBase const& stack, int64_t timeMs) {
    auto gun = ::tacz::nbt::readGun(stack);
    if (!gun) return; // only gun stacks can be kept here
    keepById(ResourceLocation{gun->gunId.ns, gun->gunId.path}, timeMs);
}

void KeepingItemRenderer::keepById(ResourceLocation const& gunId, int64_t timeMs) {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    // ItemInHandRendererMixin.keep: a running keep is not replaced or extended.
    if (keepActiveLocked(st) || timeMs <= 0) return;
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
    {
        auto&           st = keepingState();
        std::lock_guard lock(st.mutex);
        if (keepActiveLocked(st)) return true;
    }
    bool puttingAway = false;
    (void)rendererGunId(&puttingAway);
    return puttingAway;
}

int64_t KeepingItemRenderer::getKeepEndTimeMs() {
    auto&           st = keepingState();
    std::lock_guard lock(st.mutex);
    return keepActiveLocked(st) ? st.endTimeMs : 0;
}

std::optional<ResourceLocation> KeepingItemRenderer::getCurrentGunId() {
    {
        auto&           st = keepingState();
        std::lock_guard lock(st.mutex);
        if (keepActiveLocked(st)) return st.gunId;
    }
    return rendererGunId(nullptr);
}

} // namespace tacz::api::client::other
