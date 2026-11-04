#include "client/render/ParticleProbe.h"
#include "client/render/ParticleTickObserver.h"

#include <atomic>
#include <chrono>
#include <exception>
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
#include "mc/client/game/IClientInstance.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/resources/ResourcePackManager.h"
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
#include "model/TrailParticle.h"
#include "model/CampfireTrail.h"
#include "client/render/TrailBreadcrumb.h"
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
    uint64_t requestTick=0;
    Clock::time_point requestedAt{};
    bool captured=false;
    unsigned entries=0,appends=0;
    char const* effect=p::Effect;
};
struct State {
    p::Budget budget;
    p::Window window;
    std::optional<p::Config> queued,run;
    std::map<uint32_t,Record> records;
    uint64_t world=0,pack=0,tick=0;
    int dimension=0;
    unsigned issued=0,rejected=0,returned=0,callErrors=0;
    uint64_t windowId=0;
    p::Timing apiTime,initializerDelay;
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
void checkExperimentResources(IClientInstance& client) {
    auto& packs=client.getResourcePackManager();
    for (auto effect:model::trailparticle::Effects) {
        auto name=std::string_view(effect).substr(5); // all eight IDs have tacz: prefix
        auto path="particles/tacz/"+std::string(name)+".particle.json";
        std::string bytes;
        ResourceLocation location(Core::PathView(path),ResourceFileSystem::UserPackage);
        bool loaded=model::campfiretrail::readResource(bytes,[&](std::string& output) { return packs.loadText(location,output); });
        auto error=loaded ? model::trailparticle::validate(nlohmann::json::parse(bytes),effect) : "active RP resource missing: "+path;
        trailbreadcrumb::experiment(0,error.empty() ? "resource.structural-ok" : "resource.invalid",effect);
        if (!error.empty()) throw std::runtime_error(error);
    }
}
void finish(char const* reason) {
    particleboundary::stop(reason);
    observing=false;
    if (state.run||state.queued||!state.records.empty()) {
        unsigned entries=0,completed=0,appends=0;
        for (auto const& [token,r]:state.records) {
            entries+=r.captured; completed+=r.entries; appends+=r.appends;
            if (state.run && state.run->mode==p::Mode::TrailTest)
                trailbreadcrumb::experiment(token,"result",r.effect,r.captured,r.appends!=0);
        }
        auto config=state.run.value_or(state.queued.value_or(p::Config{}));
        log().info("[particle-probe-summary] window={} mode={} reason={} planned={} scheduled={} mirroredRejects={} requests={} apiCalls={} apiReturned={} apiErrors={} apiInFlight={} apiTimed={} apiTotalUs={} apiMeanUs={} apiMaxUs={} initializerEntries={} initializerCompleted={} observedAppends={} initializerMissing={} initializerDelaySamples={} initializerDelayMeanUs={} initializerDelayMaxUs={} elapsedMs={} visibility=unobserved liveEmitters=unknown leases={} cleanup=natural-life-max5s-no-handle frameTime=unmeasured GPU=unmeasured",
            state.windowId,p::modeName(config),reason,config.count,state.run?state.window.index:0,state.rejected,state.issued,state.issued,state.returned,state.callErrors,state.issued-state.returned-state.callErrors,state.apiTime.count,
            double(state.apiTime.totalNs)/1000.,state.apiTime.meanUs(),double(state.apiTime.maxNs)/1000.,entries,completed,appends,state.issued-entries,
            state.initializerDelay.count,state.initializerDelay.meanUs(),double(state.initializerDelay.maxNs)/1000.,
            state.run?milliseconds()-state.window.startMs:0,state.budget.size());
    }
    state.run.reset(); state.queued.reset(); state.records.clear(); state.issued=0; state.rejected=0;
    state.returned=0; state.callErrors=0; state.apiTime={}; state.initializerDelay={}; state.window.clear();
}
bool queue(p::Config c,CommandOutput& out) {
    std::lock_guard lock(mutex);
    if (!state.enabled||!state.ready||state.reloading||!state.world||state.world!=shooter::worldToken()) {
        out.error("Probe not ready: wait for an owning client world tick after join/reload"); return false;
    }
    if (!p::valid(c)) {
        out.error("Probe bounds: offset/direction length<=64 (direction>=.001), velocity<=4 blocks/s, acceleration<=2 blocks/s^2, life .25..5 s, fade .05..life s, Gaussian sigma 0...25 blocks/s, count 1..8; range uses fixed 64/96/160/256 offsets"); return false;
    }
    if (state.run||state.queued) { out.error("Probe busy: use /taczparticle stop, then wait for the request leases"); return false; }
    if (!state.budget.available(c.count)) { out.error("Probe budget busy: wait for 160 client ticks AND 8 seconds; process total is limited to 64 requests (restart required after exhaustion)"); return false; }
    if (c.mode==p::Mode::TrailTest && !trailbreadcrumb::armExperiment()) {
        out.error("trailtest requires healthy breadcrumbs and is limited to one run per process"); return false;
    }
    state.queued=c;
    ++state.windowId;
    state.deadline=Clock::now()+std::chrono::seconds(10);
    particleboundary::arm(state.windowId,state.world,state.dimension,state.pack);
    log().info("[particle-probe-control] window={} mode={} queued={} spacingTicks={} sizeScale={} world={} pack={} units=blocks-seconds defaultOff=true maxRequests=8 processMaximum=64 windowLimit=10s/200ticks visibility=unobserved",
        state.windowId,p::modeName(c),c.count,p::spacing(c),c.sizeScale,state.world,state.pack);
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
void issue(ParticleSystemInterface& system,p::Config const& config,glm::dvec3 position,unsigned index,std::unique_lock<std::recursive_mutex>& lock) {
    bool experiment=config.mode==p::Mode::TrailTest;
    auto effectName=experiment ? model::trailparticle::Effects.at(index) : p::Effect;
    auto radius=model::ammo::particleRadius(system.getViewDistanceChunks(),system.getParticleViewDistance());
    auto distance=system.getDistanceToCameraSqr(native(position));
    if (!std::isfinite(radius)||!std::isfinite(distance)||radius<0||distance<0) throw std::runtime_error("invalid camera distance probe");
    bool outside=distance>radius*radius;
    if (!p::unfiltered(config)&&outside) {
        ++state.rejected;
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
    set(vars,"variable.tacz_probe_size_scale",float(config.sizeScale));
    if (experiment) {
        set(vars,"variable.tacz_trail_vx",float(velocity.x));
        set(vars,"variable.tacz_trail_vy",float(velocity.y));
        set(vars,"variable.tacz_trail_vz",float(velocity.z));
        set(vars,"variable.tacz_trail_ax",float(config.acceleration.x));
        set(vars,"variable.tacz_trail_ay",float(config.acceleration.y));
        set(vars,"variable.tacz_trail_az",float(config.acceleration.z));
        set(vars,"variable.tacz_trail_life",float(config.life));
        set(vars,"variable.tacz_trail_fade",float(config.fade));
        set(vars,"variable.tacz_trail_size_scale",1.f);
        set(vars,"variable.tacz_trail_age_offset",0.f);
    }
    if (get(*source,p::Token)!=-123.f) throw std::runtime_error("Molang source sentinel changed");
    auto [record,inserted]=state.records.emplace(token,Record{state.world,position,velocity,config.life});
    record->second.effect=effectName;
    (void)inserted;
    observing=true;
    auto windowId=state.windowId;
    log().info("[particle-probe] token={} window={} phase=request mode={} tick={} radius={} distanceSqr={} wouldLevelReject={} position=({},{},{}) velocityBps=({},{},{}) accelerationBps2=({},{},{}) lifeS={} fadeS={} gaussianSigma={} sizeScale={} mapRoundtrip=true copyClearSentinel=true source=native-owned-array leases={} append=unobserved render=unobserved",
        token,windowId,p::modeName(config),state.tick,radius,distance,outside,
        position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,config.acceleration.x,config.acceleration.y,config.acceleration.z,
        config.life,config.fade,config.spread,config.sizeScale,state.budget.size());
    // Prepare arguments before timing; exclude map construction and request log.
    HashedString effect(effectName);
    auto pos=native(position);
    record->second.requestTick=state.tick;
    record->second.requestedAt=Clock::now(); // dispatch boundary for initializer delay
    ++state.issued;
    if (experiment) {
        log().info("[trail-experiment] index={} stage={} effect={} token={}",index,model::trailparticle::Stages.at(index),effectName,token);
        trailbreadcrumb::experiment(token,"api.before",effectName);
    }
    int64_t durationNs=0;
    std::exception_ptr error;
    {
        // A deferred/native worker observation must never wait on a mutex held
        // across the named API. The caller's world tick owns the native inputs.
        struct Unlocked {
            std::unique_lock<std::recursive_mutex>& lock;
            explicit Unlocked(std::unique_lock<std::recursive_mutex>& l):lock(l) { lock.unlock(); }
            ~Unlocked() { lock.lock(); }
        } unlocked(lock);
        auto start=Clock::now();
        try { system.addParticleEffect(effect,pos,vars); }
        catch (...) { error=std::current_exception(); }
        durationNs=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
    }
    if (experiment) trailbreadcrumb::experiment(token,error ? "api.exception" : "api.after",effectName);
    bool current=state.windowId==windowId&&state.records.contains(token);
    if (current) {
        state.apiTime.add(durationNs);
        if (error) ++state.callErrors; else ++state.returned;
    }
    log().info("[particle-probe] token={} window={} phase={} apiDurationUs={} windowStillTracked={} returnType=void success=unknown visibility=unobserved frameTime=unmeasured GPU=unmeasured",
        token,windowId,error?"call-error":"returned",double(durationNs)/1000.,current);
    if (error) std::rethrow_exception(error);
}
} // namespace
uint32_t capture(E& emitter) noexcept {
    try {
    if (!observing.load(std::memory_order_relaxed)||!shooter::worldToken()) return 0;
    auto const& name=emitter.getEffectName().getString();
    trailbreadcrumb::effectName(name);
    if (!model::trailparticle::experimentEffect(name)) return 0;
    auto enteredAt=Clock::now(); // matching probe only; before observer-lock contention
    std::lock_guard lock(mutex);
    if (!state.run||state.world!=shooter::worldToken()||Clock::now()>=state.deadline) return 0;
    // Read the emitter's own initialized map only inside its existing initializer
    // invocation. Missing/late/wrong-generation tokens never acquire an identity.
    auto tokenValue=get(emitter.mMolangVariableMap.get(),p::Token);
    if (!std::isfinite(tokenValue)||tokenValue<1||tokenValue>p::LastToken||std::floor(tokenValue)!=tokenValue) return 0;
    auto token=uint32_t(tokenValue);
    auto it=state.records.find(token);
    if (it==state.records.end()||name!=it->second.effect||it->second.world!=state.world||it->second.captured) return 0;
    auto& r=it->second;
    r.captured=true;
    if (state.run->mode==p::Mode::TrailTest) trailbreadcrumb::experiment(token,"capture",r.effect,true);
    auto delay=std::chrono::duration_cast<std::chrono::nanoseconds>(enteredAt-r.requestedAt).count();
    state.initializerDelay.add(delay);
    log().info("[particle-probe] token={} window={} phase=initializer-entry delayUs={} delayClientTicks={} visibility=unobserved",
        token,state.windowId,double(delay)/1000.,state.tick-r.requestTick);
    return token;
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
    if (state.run && state.run->mode==p::Mode::TrailTest) trailbreadcrumb::experiment(token,"append",r.effect,true,true);
    auto const& particle=particles[before];
    auto v=vector(particle.mVelocity.get());
    // The automatic tick supplies a zero origin offset; _emitNewParticle writes
    // shape + offset, with conditional attachment transforms. mPosition alone
    // is not an established world position. Log both spaces without subtracting
    // them or inventing an emitter-translation conversion (see probe evidence).
    auto pos=vector(particle.mPosition.get());
    auto const& map=emitter.mMolangVariableMap.get();
    log().info("[particle-probe] token={} phase=initializer appended=true liveBefore={} liveAfter={} maximum={} velocityBps=({},{},{}) expectedBps=({},{},{}) vyJitterExpected=0...04 lifeNs={} expectedLifeS={} initializerPositionRaw=({},{},{}) positionSpace=native-initializer requestWorldPosition=({},{},{}) worldPosition=unobserved emitterParams=({},{},{},{},{}) emitterSizeScale={} visibility=unobserved",
        token,before,particles.size(),uint64_t(emitter.mMaxNumParticles),v.x,v.y,v.z,r.velocity.x,r.velocity.y,r.velocity.z,
        particle.mParticleLifetime->count(),r.life,pos.x,pos.y,pos.z,r.position.x,r.position.y,r.position.z,get(map,"variable.tacz_probe_ax"),get(map,"variable.tacz_probe_ay"),get(map,"variable.tacz_probe_az"),get(map,"variable.tacz_probe_life"),get(map,"variable.tacz_probe_fade"),get(map,"variable.tacz_probe_size_scale"));
    } catch (...) {} // observations never change native control flow
}
void tick(IClientInstance& client,LocalPlayer& player,ParticleSystemInterface* system,uint64_t world,int dimension,uint64_t pack) {
    std::unique_lock lock(mutex); if (!state.enabled) return;
    ++state.tick; state.budget.retire(state.tick,milliseconds());
    if (state.reloading) { state.ready=false; finish("resource-reload"); return; }
    if (state.world&&(state.world!=world||state.dimension!=dimension||state.pack!=pack)) { finish("scope-change"); state.ready=false; }
    state.world=world; state.dimension=dimension; state.pack=pack;
    state.ready=world&&system;
    if (!state.ready) { finish("provider-unavailable"); return; }
    if (state.queued) {
        if (Clock::now()>=state.deadline) { finish("queued-window-expired"); return; }
        if (state.queued->mode==p::Mode::TrailTest) {
            try { checkExperimentResources(client); }
            catch (std::exception const& e) {
                log().error("[trail-experiment] preflight failed: {}",e.what());
                finish("experiment-resource-invalid"); return;
            }
        }
        state.run=state.queued; state.queued.reset(); state.issued=0;
        state.window.arm(state.tick,milliseconds(),state.run->count,p::spacing(*state.run));
        state.deadline=Clock::now()+std::chrono::seconds(10);
        state.anchor=vector(player.getPosition()); state.anchor.y+=1;
    }
    if (!state.run) return;
    if (state.window.expired(state.tick,milliseconds())) { finish("window-expired"); return; }
    auto const config=*state.run;
    if (!state.window.due(state.tick,milliseconds())) return;
    auto index=state.window.index++;
    auto windowId=state.windowId;
    auto offset=p::offset(config,index);
    try { issue(*system,config,state.anchor+offset,index,lock); }
    catch (std::exception const& e) { log().error("[particle-probe] window={} rejected={}",windowId,e.what()); if (state.windowId==windowId) finish("request-error"); return; }
    catch (...) { log().error("[particle-probe] window={} rejected=unknown-native-exception",windowId); if (state.windowId==windowId) finish("request-error"); return; }
}
void clear() {
    std::lock_guard lock(mutex); finish("lifecycle-clear"); state.ready=false; state.world=0;
}
void resourceReload(bool inProgress) {
    std::lock_guard lock(mutex); state.reloading=inProgress;
    finish(inProgress?"resource-reload-begin":"resource-reload-end"); state.ready=false;
}
void enable() {
    if (!particleboundary::enable()) log().error("[particle-boundary] tick hook unavailable; boundary observations disabled; E/P unread");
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
                p::Config c; c.mode=p::Mode::Distance; c.offset={a.dx,a.dy,a.dz}; c.spread=0; c.count=4; queue(c,out);
            });
        cmd.overload<DirectionParams>().text("range").required("dx").required("dy").required("dz")
            .execute([](CommandOrigin const&,CommandOutput& out,DirectionParams const& a) {
                queue(p::rangeConfig({a.dx,a.dy,a.dz}),out);
            });
        cmd.overload().text("stream").execute([](CommandOrigin const&,CommandOutput& out) { queue(p::streamConfig(),out); });
        cmd.overload().text("trailtest").execute([](CommandOrigin const&,CommandOutput& out) {
            queue(p::trailConfig(),out);
        });
        cmd.overload().text("stop").execute([](CommandOrigin const&,CommandOutput& out) {
            std::lock_guard lock(mutex); finish("command-stop");
            out.success("Probe stopped; existing particles are configured for max 5 native simulation seconds; native cleanup remains unverified; budget retained");
        });
        cmd.overload().text("status").execute([](CommandOrigin const&,CommandOutput& out) {
            std::lock_guard lock(mutex);
            log().info("[particle-probe-status] ready={} active={} queued={} world={} pack={} leases={} requests={} processTotal={} render=unobserved liveEmitters=unknown boundaryHook={} E=unread P=unread drain=unknown",state.ready,state.run.has_value(),state.queued.has_value(),state.world,state.pack,state.budget.size(),state.issued,state.budget.total(),particleboundary::available());
            out.success("Particle probe status logged");
        });
    });
}
void disable() {
    particleboundary::disable();
    if (command) ll::event::EventBus::getInstance().removeListener(command);
    command=nullptr;
    std::lock_guard lock(mutex); clear(); state.enabled=false;
}
} // namespace tacz::client::particleprobe
