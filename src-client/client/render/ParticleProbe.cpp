#include "client/render/ParticleProbe.h"

#include <atomic>
#include <chrono>
#include <map>
#include <limits>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <type_traits>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/particlesystem/particle/CommonParticle.h"
#include "mc/client/particlesystem/particle/ParticleEmitterActual.h"
#include "mc/deps/json/Value.h"
#include "mc/util/MolangScriptArg.h"
#include "mc/util/MolangSerializer.h"
#include "mc/util/MolangVariableMap.h"
#include "mc/world/ParticleSystemInterface.h"
#include "client/gameplay/ClientShooter.h"
#include "model/AmmoVisual.h"
#include "model/ParticleProbe.h"
#include "mod/TaczMod.h"

namespace tacz::client::particleprobe {
// Command reflection requires external linkage.
struct SampleParams {
    float dx,dy,dz,vx,vy,vz,ax,ay,az,life,fade,spread;
    int count;
};
struct DirectionParams { float dx,dy,dz; };
namespace {
namespace p=model::particleprobe;
using Clock=std::chrono::steady_clock;
using E=ParticleSystem::ParticleEmitterActual;
using Named=void(ParticleSystemInterface::*)(HashedString const&,Vec3 const&,MolangVariableMap const&);
static_assert(std::is_same_v<decltype(&ParticleSystemInterface::addParticleEffect),Named>);
static_assert(std::is_copy_constructible_v<MolangVariableMap>);
static_assert(std::is_same_v<decltype(&MolangVariableMap::clear),MolangVariableMap&(MolangVariableMap::*)()>);
struct Record {
    uint64_t world;
    glm::dvec3 position,velocity;
    double life;
    unsigned entries=0,appends=0;
};
struct State {
    p::Budget budget;
    p::Window window;
    std::optional<p::Config> queued,run;
    std::map<uint32_t,Record> records;
    uint64_t world=0,pack=0,tick=0;
    int dimension=0;
    unsigned issued=0;
    glm::dvec3 anchor{};
    Clock::time_point deadline{};
    bool enabled=false,ready=false,reloading=false;
};
State state;
std::recursive_mutex mutex;
std::atomic<bool> observing=false;
ll::event::ListenerPtr command;
std::mt19937_64 random{std::random_device{}()};
auto& log() { return TaczMod::getInstance().getSelf().getLogger(); }
int64_t milliseconds() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
Vec3 native(glm::dvec3 v) { return {float(v.x),float(v.y),float(v.z)}; }
glm::dvec3 vector(Vec3 const& v) { return {v.x,v.y,v.z}; }
void finish(char const* reason) {
    observing=false;
    if (state.run||state.queued||!state.records.empty()) {
        unsigned entries=0,appends=0;
        for (auto const& [token,r]:state.records) { entries+=r.entries; appends+=r.appends; }
        log().info("[particle-probe-summary] reason={} requests={} initializerEntries={} observedAppends={} visibility=unobserved liveEmitters=unknown leases={} cleanup=natural-life-max5s-no-handle",
            reason,state.issued,entries,appends,state.budget.size());
    }
    state.run.reset(); state.queued.reset(); state.records.clear(); state.issued=0; state.window.clear();
}
bool queue(p::Config c,CommandOutput& out) {
    std::lock_guard lock(mutex);
    if (!state.enabled||!state.ready||state.reloading||!state.world||state.world!=shooter::worldToken()) {
        out.error("Probe not ready: wait for an owning client world tick after join/reload"); return false;
    }
    if (!p::valid(c)) {
        out.error("Probe bounds: offset length<=64, velocity<=4 blocks/s, acceleration<=2 blocks/s^2, life .25..5 s, fade .05..life s, Gaussian sigma 0...25 blocks/s, count 1..8"); return false;
    }
    if (c.distance&&glm::length(c.offset)<.001) { out.error("distance direction must be nonzero"); return false; }
    if (state.run||state.queued) { out.error("Probe busy: use /taczparticle stop, then wait for the request leases"); return false; }
    if (!state.budget.available(c.count)) { out.error("Probe budget busy: wait for 160 client ticks AND 8 seconds; process total is limited to 64 requests (restart required after exhaustion)"); return false; }
    state.queued=c;
    state.deadline=Clock::now()+std::chrono::seconds(10);
    log().info("[particle-probe-control] mode={} queued={} world={} pack={} units=blocks-seconds defaultOff=true maxRequests=8 processMaximum=64 window=10s/200ticks visibility=unobserved",
        c.distance?"distance-unfiltered-named-api":"sample-nonglobal-mirrored-gate",c.count,state.world,state.pack);
    out.success("Particle probe queued; see [particle-probe] logs; /taczparticle stop cancels pending requests"); return true;
}
float get(MolangVariableMap const& map,char const* name) {
    HashedString key(name);
    auto const& arg=map.getMolangVariable(key.getHash(),key.c_str());
    return arg.mType==MolangScriptArgType::Float ? arg.mPOD.mFloat : std::numeric_limits<float>::quiet_NaN();
}
void set(MolangVariableMap& map,char const* name,float value) {
    HashedString key(name);
    map.setMolangVariable(key.getHash(),key.c_str(),MolangScriptArg(value),false);
    if (get(map,name)!=value) throw std::runtime_error(std::string("Molang roundtrip failed: ")+name);
}
void issue(ParticleSystemInterface& system,p::Config const& config,glm::dvec3 position,std::unique_lock<std::recursive_mutex>& lock) {
    auto radius=model::ammo::particleRadius(system.getViewDistanceChunks(),system.getParticleViewDistance());
    auto distance=system.getDistanceToCameraSqr(native(position));
    if (!std::isfinite(radius)||!std::isfinite(distance)||radius<0||distance<0) throw std::runtime_error("invalid camera distance probe");
    bool outside=distance>radius*radius;
    if (!config.distance&&outside) {
        log().info("[particle-probe] result=mirrored-distance-reject distanceSqr={} radius={} namedRequested=false position=({},{},{})",distance,radius,position.x,position.y,position.z); return;
    }
    auto token=state.budget.reserve(state.tick,milliseconds());
    if (!token) throw std::runtime_error("probe budget exhausted");
    std::normal_distribution<double> gaussian(0,1);
    glm::dvec3 noise{gaussian(random),gaussian(random),gaussian(random)};
    auto velocity=p::velocity(config,noise);
    // Native deserializer creates an owned, initialized empty map from its
    // array representation verified in the authorized Education copy. Copy/clear operate on owned
    // objects; there is no read of a concurrently mutable actor/render map.
    auto source=MolangSerializer::deserializeVariableMap(Json::Value(Json::ValueType::ArrayValue));
    if (!source||!source->mVariables->empty()) throw std::runtime_error("native empty Molang map creation failed");
    set(*source,p::Token,-123.f); // owned float sentinel tests deep copy/clear isolation
    MolangVariableMap vars(*source);
    vars.clear();
    if (!vars.mVariables->empty()||get(*source,p::Token)!=-123.f) throw std::runtime_error("Molang copy/clear invariant failed");
    set(vars,p::Token,float(token));
    set(vars,"variable.tacz_probe_vx",float(velocity.x));
    set(vars,"variable.tacz_probe_vy",float(velocity.y));
    set(vars,"variable.tacz_probe_vz",float(velocity.z));
    set(vars,"variable.tacz_probe_ax",float(config.acceleration.x));
    set(vars,"variable.tacz_probe_ay",float(config.acceleration.y));
    set(vars,"variable.tacz_probe_az",float(config.acceleration.z));
    set(vars,"variable.tacz_probe_life",float(config.life));
    set(vars,"variable.tacz_probe_fade",float(config.fade));
    if (get(*source,p::Token)!=-123.f) throw std::runtime_error("Molang source sentinel changed");
    state.records.emplace(token,Record{state.world,position,velocity,config.life});
    ++state.issued;
    observing=true;
    log().info("[particle-probe] token={} phase=request mode={} tick={} radius={} distanceSqr={} wouldLevelReject={} position=({},{},{}) velocityBps=({},{},{}) accelerationBps2=({},{},{}) lifeS={} fadeS={} gaussianSigma={} mapRoundtrip=true copyClearSentinel=true source=native-owned-array leases={} append=unobserved render=unobserved",
        token,config.distance?"distance-unfiltered":"sample-gated",state.tick,radius,distance,outside,
        position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,config.acceleration.x,config.acceleration.y,config.acceleration.z,
        config.life,config.fade,config.spread,state.budget.size());
    {
        // A deferred/native worker observation must never wait on a mutex held
        // across the named API. The caller's world tick owns the native inputs.
        struct Unlocked {
            std::unique_lock<std::recursive_mutex>& lock;
            explicit Unlocked(std::unique_lock<std::recursive_mutex>& l):lock(l) { lock.unlock(); }
            ~Unlocked() { lock.lock(); }
        } unlocked(lock);
        system.addParticleEffect(HashedString(p::Effect),native(position),vars);
    }
    log().info("[particle-probe] token={} phase=returned returnType=void success=unknown visibility=unobserved",token);
}
} // namespace
uint32_t capture(E& emitter) noexcept {
    try {
    if (!observing.load(std::memory_order_relaxed)||!shooter::worldToken()||emitter.getEffectName().getString()!=p::Effect) return 0;
    std::lock_guard lock(mutex);
    if (!state.run||state.world!=shooter::worldToken()||Clock::now()>=state.deadline) return 0;
    // Read the emitter's own initialized map only inside its existing initializer
    // invocation. Missing/late/wrong-generation tokens never acquire an identity.
    auto tokenValue=get(emitter.mMolangVariableMap.get(),p::Token);
    if (!std::isfinite(tokenValue)||tokenValue<1||tokenValue>p::LastToken||std::floor(tokenValue)!=tokenValue) return 0;
    auto token=uint32_t(tokenValue);
    auto it=state.records.find(token);
    return it!=state.records.end()&&it->second.world==state.world&&it->second.entries==0 ? token : 0;
    } catch (...) { return 0; } // diagnostics must never prevent native origin
}
void observed(uint32_t token,E& emitter,size_t before) noexcept {
    try {
    if (!token) return;
    std::lock_guard lock(mutex);
    auto it=state.records.find(token);
    if (it==state.records.end()||it->second.world!=shooter::worldToken()||it->second.entries) return;
    auto& r=it->second; ++r.entries;
    auto& particles=emitter.mParticles.get();
    if (particles.size()<=before) {
        log().info("[particle-probe] token={} phase=initializer appended=false liveBefore={} liveAfter={} maximum={} visibility=unobserved",token,before,particles.size(),uint64_t(emitter.mMaxNumParticles)); return;
    }
    ++r.appends;
    auto const& particle=particles[before];
    auto v=vector(particle.mVelocity.get());
    // The automatic tick supplies a zero origin offset; _emitNewParticle writes
    // shape + offset, with conditional attachment transforms. mPosition alone
    // is not an established world position. Log both spaces without subtracting
    // them or inventing an emitter-translation conversion (see probe evidence).
    auto pos=vector(particle.mPosition.get());
    auto const& map=emitter.mMolangVariableMap.get();
    log().info("[particle-probe] token={} phase=initializer appended=true liveBefore={} liveAfter={} maximum={} velocityBps=({},{},{}) expectedBps=({},{},{}) vyJitterExpected=0...04 lifeNs={} expectedLifeS={} initializerPositionRaw=({},{},{}) positionSpace=native-initializer requestWorldPosition=({},{},{}) worldPosition=unobserved emitterParams=({},{},{},{},{}) visibility=unobserved",
        token,before,particles.size(),uint64_t(emitter.mMaxNumParticles),v.x,v.y,v.z,r.velocity.x,r.velocity.y,r.velocity.z,
        particle.mParticleLifetime->count(),r.life,pos.x,pos.y,pos.z,r.position.x,r.position.y,r.position.z,get(map,"variable.tacz_probe_ax"),get(map,"variable.tacz_probe_ay"),get(map,"variable.tacz_probe_az"),get(map,"variable.tacz_probe_life"),get(map,"variable.tacz_probe_fade"));
    } catch (...) {} // observations never change native control flow
}
void tick(LocalPlayer& player,ParticleSystemInterface* system,uint64_t world,int dimension,uint64_t pack) {
    std::unique_lock lock(mutex); if (!state.enabled) return;
    ++state.tick; state.budget.retire(state.tick,milliseconds());
    if (state.reloading) { state.ready=false; finish("resource-reload"); return; }
    if (state.world&&(state.world!=world||state.dimension!=dimension||state.pack!=pack)) { finish("scope-change"); state.ready=false; }
    state.world=world; state.dimension=dimension; state.pack=pack;
    state.ready=world&&system;
    if (!state.ready) { finish("provider-unavailable"); return; }
    if (state.queued) {
        if (Clock::now()>=state.deadline) { finish("queued-window-expired"); return; }
        state.run=state.queued; state.queued.reset(); state.issued=0;
        state.window.arm(state.tick,milliseconds(),state.run->count,state.run->distance);
        state.deadline=Clock::now()+std::chrono::seconds(10);
        state.anchor=vector(player.getPosition()); state.anchor.y+=1;
    }
    if (!state.run) return;
    if (state.window.expired(state.tick,milliseconds())) { finish("window-expired"); return; }
    auto const config=*state.run;
    if (!state.window.due(state.tick,milliseconds())) return;
    auto index=state.window.index++;
    auto offset=config.distance?p::distanceOffset(config.offset,index):config.offset;
    try { issue(*system,config,state.anchor+offset,lock); }
    catch (std::exception const& e) { log().error("[particle-probe] rejected={}",e.what()); finish("request-error"); return; }
}
void clear() {
    std::lock_guard lock(mutex); finish("lifecycle-clear"); state.ready=false; state.world=0;
}
void resourceReload(bool inProgress) {
    std::lock_guard lock(mutex); state.reloading=inProgress;
    finish(inProgress?"resource-reload-begin":"resource-reload-end"); state.ready=false;
}
void enable() {
    { std::lock_guard lock(mutex); state.enabled=true; }
    command=ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) {
        auto& cmd=ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("taczparticle","Bounded opt-in custom particle probe");
        cmd.overload().text("start").execute([](CommandOrigin const&,CommandOutput& out) { queue({},out); });
        cmd.overload<SampleParams>().text("sample").required("dx").required("dy").required("dz")
            .required("vx").required("vy").required("vz").required("ax").required("ay").required("az")
            .required("life").required("fade").required("spread").required("count")
            .execute([](CommandOrigin const&,CommandOutput& out,SampleParams const& a) {
                p::Config c; c.offset={a.dx,a.dy,a.dz}; c.velocity={a.vx,a.vy,a.vz}; c.acceleration={a.ax,a.ay,a.az};
                c.life=a.life; c.fade=a.fade; c.spread=a.spread; c.count=unsigned(a.count); queue(c,out);
            });
        cmd.overload<DirectionParams>().text("distance").required("dx").required("dy").required("dz")
            .execute([](CommandOrigin const&,CommandOutput& out,DirectionParams const& a) {
                p::Config c; c.distance=true; c.offset={a.dx,a.dy,a.dz}; c.spread=0; c.count=4; queue(c,out);
            });
        cmd.overload().text("stop").execute([](CommandOrigin const&,CommandOutput& out) {
            std::lock_guard lock(mutex); finish("command-stop");
            out.success("Probe stopped; existing particles are configured for max 5 native simulation seconds; native cleanup remains unverified; budget retained");
        });
        cmd.overload().text("status").execute([](CommandOrigin const&,CommandOutput& out) {
            std::lock_guard lock(mutex);
            log().info("[particle-probe-status] ready={} active={} queued={} world={} pack={} leases={} requests={} processTotal={} render=unobserved liveEmitters=unknown",state.ready,state.run.has_value(),state.queued.has_value(),state.world,state.pack,state.budget.size(),state.issued,state.budget.total());
            out.success("Particle probe status logged");
        });
    });
}
void disable() {
    if (command) ll::event::EventBus::getInstance().removeListener(command);
    command=nullptr;
    std::lock_guard lock(mutex); clear(); state.enabled=false;
}
} // namespace tacz::client::particleprobe
