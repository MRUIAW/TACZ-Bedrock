#include "client/render/ParticleTickObserver.h"

#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <type_traits>
#include "ll/api/memory/Hook.h"
#include "mc/client/particlesystem/particle/ParticleSystemEngine.h"
#include "mc/client/particlesystem/particle/ParticleEmitterActual.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "client/gameplay/ClientShooter.h"
#include "mod/TaczMod.h"

namespace tacz::client::particleboundary {
namespace {
namespace b=model::particleboundary;
using TickSignature=void (ParticleSystemEngine::*)(float,bool);
static_assert(std::is_same_v<decltype(&ParticleSystemEngine::tick),TickSignature>);
static_assert(std::is_same_v<decltype(ParticleSystemEngine::mLastTickTimeValid),bool>);
static_assert(offsetof(ParticleSystemEngine,mLastTickTimeValid)==0xb8);
// Only this hook is new. SDK target resolution, never an RVA or opaque handle.
b::Tracker tracker;
std::mutex boundaryMutex;
std::atomic<bool> armed=false,hooked=false;
std::atomic<uint64_t> lostCompletionEpoch=0;
std::atomic<uint64_t> contention=0;
using Clock=std::chrono::steady_clock;
int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
auto& log() { return TaczMod::getInstance().getSelf().getLogger(); }
char const* name(b::Kind kind) {
    switch (kind) {
    case b::Kind::Tick: return "tick";
    case b::Kind::Initializer: return "initializer";
    case b::Kind::Render: return "render";
    }
    return "unknown";
}
uint64_t fingerprint(void const* pointer) noexcept {
    if (!pointer) return 0;
    // A one-way display scalar only. Never converted back or dereferenced;
    // neither address reuse nor hash collisions imply the same native lifetime.
    auto value=uint64_t(reinterpret_cast<uintptr_t>(pointer));
    value^=value>>30; value*=0xbf58476d1ce4e5b9ULL;
    value^=value>>27; value*=0x94d049bb133111ebULL;
    value^=value>>31; return value ? value : 1;
}
void summary(b::Snapshot const& s,char const* reason) noexcept {
    try {
        if (!s.armed) return;
        auto const& t=s.counts[0]; auto const& i=s.counts[1]; auto const& r=s.counts[2];
        log().info("[particle-boundary-summary] window={} epoch={} reason={} world={} dimension={} pack={} tickEnter={} tickExit={} normal={} firstClock={} paused={} tickErrors={} initializerEnter={} initializerExit={} renderEnter={} renderExit={} overlap={} crossThread={} fingerprints={} unfinished={} dropped={} contention={} identity=address-only-unproven concurrency=unproven E=unread P=unread drain=unknown",
            s.window,s.epoch,reason,s.world,s.dimension,s.pack,t.entered,t.exited,t.normal,t.firstClock,t.paused,t.errors,
            i.entered,i.exited,r.entered,r.exited,t.overlap+i.overlap+r.overlap,t.crossThread+i.crossThread+r.crossThread,
            s.engineCount,s.active,s.dropped,contention.load(std::memory_order_relaxed));
    } catch (...) {}
}
void event(b::Ticket const& t,char const* phase,b::Exit exit={},bool returned=false) noexcept {
    try {
        if (!t.sampled) return;
        log().info("[particle-boundary] epoch={} phase={}-{} call={} engine={} thread={} token={} validClock={} paused={} returned={} normal={} sequence={} overlap={} crossThread={} identity=address-only-unproven",
            t.epoch,name(t.kind),phase,t.call,t.engine,t.thread,t.token,t.validClock,t.paused,returned,exit.normal,exit.sequence,t.overlap,t.crossThread);
    } catch (...) {}
}
b::Ticket enter(b::Kind kind,uint64_t engine,bool validClock=false,bool paused=false,uint32_t token=0) noexcept {
    try {
        if (!armed.load(std::memory_order_acquire)) return {};
        auto world=shooter::worldToken(); auto now=nowMs();
        auto thread=uint64_t(std::hash<std::thread::id>{}(std::this_thread::get_id()));
        b::Snapshot closed; b::Ticket ticket;
        {
            // Hooks may run while ammo/probe mutexes are held. They never wait,
            // acquire those mutexes, or hold this lock across native/log calls.
            std::unique_lock lock(boundaryMutex,std::try_to_lock);
            if (!lock) { contention.fetch_add(1,std::memory_order_relaxed); return {}; }
            auto scope=tracker.snapshot();
            if (tracker.expired(now)||(scope.armed&&world!=scope.world)||lostCompletionEpoch.load(std::memory_order_relaxed)==scope.epoch) {
                closed=tracker.stop(); armed.store(false,std::memory_order_release);
            } else ticket=tracker.enter(kind,engine,thread,world,now,validClock,paused,token);
        }
        summary(closed,"deadline-world-or-contention"); event(ticket,"enter"); return ticket;
    } catch (...) { return {}; }
}
LL_TYPE_INSTANCE_HOOK(ParticleEngineTickBoundary,ll::memory::HookPriority::Normal,ParticleSystemEngine,
    &ParticleSystemEngine::tick,void,float a,bool paused) {
    auto observation=Scope::tick(*this,paused);
    b::invoke(observation,[&] { origin(a,paused); });
}
} // namespace

Scope::Scope(b::Ticket value) noexcept:ticket(value),exceptions(std::uncaught_exceptions()) {}
Scope::~Scope() { complete(std::uncaught_exceptions()==exceptions); }
void Scope::complete(bool returned) noexcept {
    try {
        if (!ticket) return;
        auto saved=ticket; ticket={};
        b::Exit result; b::Snapshot closed;
        {
            std::unique_lock lock(boundaryMutex,std::try_to_lock);
            if (!lock) {
                contention.fetch_add(1,std::memory_order_relaxed);
                auto epoch=lostCompletionEpoch.load(std::memory_order_relaxed);
                while (epoch<saved.epoch&&!lostCompletionEpoch.compare_exchange_weak(epoch,saved.epoch,std::memory_order_relaxed)) {}
                return;
            }
            auto s=tracker.snapshot();
            if (!s.armed||s.epoch!=saved.epoch) return;
            if (!shooter::worldToken()||shooter::worldToken()!=s.world||tracker.expired(nowMs())||lostCompletionEpoch.load(std::memory_order_relaxed)==s.epoch) {
                closed=tracker.stop(); armed.store(false,std::memory_order_release);
            } else result=tracker.exit(saved,returned);
        }
        summary(closed,"deadline-world-or-contention");
        if (result.accepted) event(saved,"exit",result,returned);
    } catch (...) {}
}
Scope Scope::tick(ParticleSystemEngine& engine,bool paused) noexcept {
    try {
        if (!armed.load(std::memory_order_acquire)||!shooter::worldToken()) return Scope({});
        // Read only this typed tick invocation's clock-init flag at entry.
        // Windows bool paused skips simulation AFTER updating lastTickTime.
        // No maps/timestamps/native pointer survive this call or origin return.
        bool valid=engine.mLastTickTimeValid;
        return Scope(enter(b::Kind::Tick,fingerprint(&engine),valid,paused));
    } catch (...) { return Scope({}); }
}
Scope Scope::initializer(ParticleSystem::ParticleEmitterActual& emitter,uint32_t token) noexcept {
    try {
        if (!token||!armed.load(std::memory_order_acquire)) return Scope({});
        return Scope(enter(b::Kind::Initializer,fingerprint(&emitter.mParticleSystemEngine),false,false,token));
    } catch (...) { return Scope({}); }
}
Scope Scope::render(BaseActorRenderContext& context) noexcept {
    try {
        if (!armed.load(std::memory_order_acquire)) return Scope({});
        if (!shooter::ownsClient(&context.mClientInstance)) return Scope({});
        // Copy a borrowed pointer's identity while context is live; do not
        // dereference its engine, cast a proxy, or retain the pointer.
        return Scope(enter(b::Kind::Render,fingerprint(context.mParticleSystemEngine)));
    } catch (...) { return Scope({}); }
}
bool available() noexcept { return hooked.load(std::memory_order_acquire); }
bool enable() {
    if (available()) return true;
    bool ok=ParticleEngineTickBoundary::hook()==0;
    hooked.store(ok,std::memory_order_release);
    return ok;
}
void arm(uint64_t window,uint64_t world,int dimension,uint64_t pack) noexcept {
    try {
        if (!available()||!world) return;
        b::Snapshot previous;
        {
            std::lock_guard lock(boundaryMutex);
            if (!available()) return;
            previous=tracker.stop(); contention=0;
            tracker.arm(window,world,dimension,pack,nowMs());
            armed.store(true,std::memory_order_release);
        }
        summary(previous,"rearm");
    } catch (...) { armed.store(false,std::memory_order_release); }
}
void stop(char const* reason) noexcept {
    try {
        armed.store(false,std::memory_order_release);
        b::Snapshot closed;
        { std::lock_guard lock(boundaryMutex); closed=tracker.stop(); }
        summary(closed,reason);
    } catch (...) {}
}
void disable() {
    bool wasHooked=hooked.exchange(false,std::memory_order_acq_rel);
    stop("disable");
    // Never unhook while holding boundary/probe/ammo mutexes.
    if (wasHooked) ParticleEngineTickBoundary::unhook();
}
}
