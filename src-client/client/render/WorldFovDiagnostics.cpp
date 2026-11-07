#include "client/render/WorldFovDiagnostics.h"

#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include "ll/api/io/Logger.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/GuiData.h"
#include "mc/deps/renderer/Camera.h"
#include "client/gameplay/ClientShooter.h"
#include "debug/RenderDebug.h"
#include "debug/WorldFovDiagnostics.h"
#include "mod/TaczMod.h"
#include "model/Aiming.h"

namespace tacz::client::fovdiag {
namespace {
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::atomic<uint64_t> frameSerial{0};
std::mutex mutex;
struct Session {
    uint64_t revision=0;
    aim::Snapshot identity;
    std::array<debug::fov::CallWindow,2> calls;
    debug::fov::CallWindow projections;
    debug::fov::StableEndpoint stable;
    std::optional<double> hip, model, modelAt;
    std::optional<float> base, returned;
    std::optional<double> resultAt;
} session;
bool prepare(aim::Snapshot const& state) {
    if (!debug::adsFovDiagnostics || !state.world || !state.gun) return false;
    auto const& old=session.identity;
    auto revision=debug::adsFovRevision.load();
    if (session.revision!=revision || old.world!=state.world || old.client!=state.client || old.gun!=state.gun
        || old.resources!=state.resources || old.resetSerial!=state.resetSerial) {
        session={}; session.revision=revision; session.identity=state;
    }
    return true;
}
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
}
void frame() { if (debug::adsFovDiagnostics) ++frameSerial; }
void modelFov(aim::Snapshot const& state, float value) {
    if (!debug::adsFovDiagnostics) return;
    std::lock_guard lock(mutex);
    if (!prepare(state)) return;
    session.model=value; session.modelAt=seconds();
}
void result(IClientInstance& client, aim::Snapshot const& state, bool variable, float base, float returned, float frozenBase) {
    if (!debug::adsFovDiagnostics || !shooter::ownsClient(&client)) return;
    std::lock_guard lock(mutex);
    if (!prepare(state) || state.client!=reinterpret_cast<uintptr_t>(&client)) return;
    auto now=seconds();
    auto& window=session.calls[variable ? 1 : 0];
    if (window.sample(now,frameSerial.load())) {
        auto gui=client.getGuiData();
        auto size=gui->mScreenSizeDataValid ? gui->mScreenSizeData->clientScreenSize.get() : Vec2{};
        logger().info("[world-fov] state={} progress={:.5f} variable={} base={:.5f} returned={:.5f} screen={:.0f}x{:.0f} aspect={:.6f} frame={} calls={} frames={} maxCallsPerFrame={} windowSeconds={:.3f} world={} gunId={}",
            state.aiming || state.progress>0 ? "ads" : "hip",state.progress,variable,base,returned,size.x,size.y,
            size.y>0 ? size.x/size.y : 0,frameSerial.load(),window.calls,window.frames,window.maxFrameCalls,now-*window.since,state.world,state.gun->toString());
        window.restart(now);
    }
    if (!variable) return;
    session.base=base; session.returned=returned; session.resultAt=now;
    if (auto endpoint=session.stable.sample(now,state.progress)) {
        bool modelFresh=session.modelAt && now-*session.modelAt<=.5;
        if (*endpoint==0) {
            session.hip=returned;
            logger().info("[ads-fov-hip] base={:.5f} world={:.5f} gun={:.5f} gunValid={} progress=0 heldSeconds>0.5 gunId={}",
                base,returned,modelFresh ? *session.model : -1,modelFresh,state.gun->toString());
        } else {
            auto curve=state.ads.fov ? state.ads.fov->world : std::nullopt;
            auto target=model::worldAimFov(frozenBase,state.ironZoom,state.progress,curve);
            auto ratio=session.hip ? debug::fov::magnification(*session.hip,returned) : std::nullopt;
            logger().info("[ads-fov-steady] base={:.5f} frozenBase={:.5f} world={:.5f} target={:.5f} smoothed={:.5f} gun={:.5f} gunValid={} ironZoom={:.5f} hipWorld={:.5f} magnification={:.6f} ratioValid={} progress=1 heldSeconds>0.5 gunId={}",
                base,frozenBase,returned,target,returned,modelFresh ? *session.model : -1,modelFresh,state.ironZoom,session.hip.value_or(-1),ratio.value_or(-1),ratio.has_value(),state.gun->toString());
        }
    }
}
void projection(IClientInstance& client, mce::Camera const& camera, bool firstPerson) {
    if (!debug::adsFovDiagnostics || firstPerson || !shooter::ownsClient(&client)) return;
    auto state=aim::snapshot();
    std::lock_guard lock(mutex);
    if (!prepare(state) || state.client!=reinterpret_cast<uintptr_t>(&client)) return;
    auto now=seconds();
    auto& window=session.projections;
    if (!window.sample(now,frameSerial.load())) return;
    window.restart(now);
    if (camera.projectionMatrixStack->stack->empty()) {
        logger().info("[world-projection] source=renderEntityEffects-after-origin valid=false reason=empty-stack");
        return;
    }
    auto const& p=camera.projectionMatrixStack->top()._m.get();
    auto fov=debug::fov::fovFromProjection(p[0][0],p[1][1]);
    bool perspective=std::abs(p[3][3])<1e-5f && std::abs(p[2][3])>1e-5f;
    bool fresh=session.resultAt && now-*session.resultAt<=.5;
    logger().info("[world-projection] source=renderEntityEffects-after-origin state={} progress={:.5f} frame={} valid={} p00={:.9g} p11={:.9g} p23={:.9g} p33={:.9g} vertical={:.5f} horizontal={:.5f} aspect={:.6f} base={:.5f} returned={:.5f} resultAgeMs={:.3f} resultValid={} cameraFov={:.5f} cameraAspect={:.6f} world={} gunId={}",
        state.aiming || state.progress>0 ? "ads" : "hip",state.progress,frameSerial.load(),fov.has_value() && perspective,
        p[0][0],p[1][1],p[2][3],p[3][3],fov ? fov->vertical : -1,fov ? fov->horizontal : -1,fov ? fov->aspect : -1,
        fresh ? *session.base : -1,fresh ? *session.returned : -1,session.resultAt ? (now-*session.resultAt)*1000 : -1,fresh,
        camera.mFov,camera.mAspectRatio,state.world,state.gun->toString());
}
} // namespace tacz::client::fovdiag
