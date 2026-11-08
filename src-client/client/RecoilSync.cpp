#include "client/RecoilSync.h"
#include "debug/RecoilSync.h"
#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

namespace tacz::client::recoilsync {
struct ToggleParams { int value; }; // external linkage for LL command reflection
namespace {
std::atomic<bool> enabled{false};
std::mutex mutex;
debug::recoilsync::ClientBudget budget;
std::optional<Vec3> previous;
std::optional<uint64_t> inputTick;
ll::event::ListenerPtr commandListener;
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
uint64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void feedback(CommandOutput& output) {
    auto client=ll::service::getClientInstance();
    if (client && shooter::ownsClient(&*client)) if (auto player=client->getLocalPlayer()) {
        debug::recoilsync::Scope scope{shooter::worldToken(),reinterpret_cast<uintptr_t>(player),int(player->getDimensionId()),player->isAlive() && !player->isDead()};
        if (budget.bind(scope)) { previous.reset(); inputTick.reset(); }
    }
    auto message=fmt::format("client recoil diag={} remaining={} world={} life={} dimension={} alive={} suppressed={} revision={}",
        budget.enabled,budget.remaining,budget.scope.world,budget.life,budget.scope.dimension,budget.scope.alive,budget.suppressed,budget.revision);
    output.success(message);
    logger().info("[recoil-sync-client-control] {}",message);
    if (client && shooter::ownsClient(&*client))
        if (auto player=client->getLocalPlayer()) player->displayClientMessage("[TACZ] "+message,std::nullopt);
}
void registerCommands() {
    auto& command=ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("taczrecoil","TACZ read-only recoil motion diagnostics (client)");
    command.overload<ToggleParams>().text("diag").required("value")
        .execute([](CommandOrigin const&,CommandOutput& output,ToggleParams const& params) {
            if (params.value<0 || params.value>1) return output.error("diag: 0 or 1 (default off); /taczrecoil diag status");
            enabled=false;
            std::lock_guard lock(mutex);
            budget.set(params.value!=0); previous.reset(); inputTick.reset();
            enabled=budget.enabled; feedback(output);
        });
    command.overload().text("diag").text("status").execute([](CommandOrigin const&,CommandOutput& output) {
        std::lock_guard lock(mutex); feedback(output);
    });
}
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
void enable() {
    commandListener=ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) { registerCommands(); });
}
void disable() {
    enabled=false;
    { std::lock_guard lock(mutex); budget.set(false); budget.bind({}); previous.reset(); inputTick.reset(); }
    if (commandListener) ll::event::EventBus::getInstance().removeListener(commandListener);
    commandListener=nullptr;
}
}
