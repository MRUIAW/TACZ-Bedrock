#include "client/RecoilSync.h"
#include "debug/RecoilSync.h"
#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

namespace tacz::client::recoilsync {
namespace {
std::atomic<bool> enabled{false};
std::mutex mutex;
debug::recoilsync::ClientBudget budget;
std::optional<Vec3> previous;
std::optional<uint64_t> inputTick;
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
uint64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}
void frame(Player const& p,uint64_t world,uint64_t clientTick) {
    if (!enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex); if (!enabled) return;
    debug::recoilsync::Scope scope{world,reinterpret_cast<uintptr_t>(&p),int(p.getDimensionId()),p.isAlive() && !p.isDead()};
    if (budget.bind(scope)) { previous.reset(); inputTick.reset(); }
    auto pos=p.getPosition();
    auto delta=previous ? Vec3{pos.x-previous->x,pos.y-previous->y,pos.z-previous->z} : Vec3{0,0,0};
    previous=pos; // displacement always spans adjacent frames, not every fourth frame
    auto ms=now();
    if (!budget.sample(ms)) return;
    auto v=p.getPosDelta();
    logger().info("[recoil-sync-client] frame={} clientTick={} pos=({:.6f},{:.6f},{:.6f}) velocity(getPosDelta)=({:.6f},{:.6f},{:.6f}) displacement=({:.6f},{:.6f},{:.6f}) lastSentAuthInputTick={} onGround={} world={} life={} revision={} monotonicMs={} suppressed={}",
        budget.frame,clientTick,pos.x,pos.y,pos.z,v.x,v.y,v.z,delta.x,delta.y,delta.z,inputTick ? std::to_string(*inputTick) : "absent",p.isOnGround(),world,budget.life,budget.revision,ms,budget.suppressed);
}
void sentInput(uint64_t world,uint64_t tick) {
    if (!enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex);
    if (enabled && budget.scope.world==world && budget.scope.alive) inputTick=tick;
}
void clear() {
    // Called from existing world teardown. Also clears scope while disabled so
    // status never presents a departed world as the active scope.
    std::lock_guard lock(mutex); budget.bind({}); previous.reset(); inputTick.reset();
}
void enable() {}
void disable() {
    enabled=false;
    { std::lock_guard lock(mutex); budget.set(false); budget.bind({}); previous.reset(); inputTick.reset(); }
}
}
