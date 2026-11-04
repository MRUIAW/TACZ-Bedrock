#include "client/render/CampfireTrail.h"

#include <chrono>
#include <mutex>
#include <stdexcept>
#include <type_traits>
#include "mc/client/game/IClientInstance.h"
#include "mc/client/particlesystem/particle/ParticleEmitterActual.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/json/Value.h"
#include "mc/resources/ResourcePackManager.h"
#include "mc/util/MolangScriptArg.h"
#include "mc/util/MolangSerializer.h"
#include "mc/util/MolangVariableMap.h"
#include "mc/world/ParticleSystemInterface.h"
#include "mod/TaczMod.h"

namespace tacz::client::campfiretrail {
namespace {
namespace c=model::campfiretrail;
using Clock=std::chrono::steady_clock;
using Named=void(ParticleSystemInterface::*)(HashedString const&,Vec3 const&,MolangVariableMap const&);
static_assert(std::is_same_v<decltype(&ParticleSystemInterface::addParticleEffect),Named>);
static_assert(std::is_copy_constructible_v<MolangVariableMap>);
static_assert(std::is_same_v<decltype(&MolangVariableMap::clear),MolangVariableMap&(MolangVariableMap::*)()>);
struct Stats {
    uint64_t requests=0,dropped=0,invalid=0,appends=0,nativeAppends=0,apiNs=0,apiMaxNs=0,peakPerTick=0,thisTick=0;
};
struct State {
    c::Budget budget;
    Stats stats;
    uint64_t tick=0,lastLogTick=0,epoch=0;
    int64_t lastLogMs=0;
    bool failed=false,reported=false,checked=false,reloading=false;
    std::string reason;
};
State state;
// The existing initializer hook only uses this lock, never the ammo lock. No
// observer lock is held over native API dispatch or resource loading.
std::mutex mutex;
auto& log() { return TaczMod::getInstance().getSelf().getLogger(); }
int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
void fail(char const* reason) { if (!state.failed) { state.failed=true; state.reason=reason; } }
void report() {
    if (!state.failed || state.reported) return;
    state.reported=true;
    log().warn("[campfire-trail] named disabled for this scope: {}; future candidates use native enum; no replay of dispatched requests",state.reason);
}
float get(MolangVariableMap const& map,char const* name) {
    HashedString key(name); auto const& value=map.getMolangVariable(key.getHash(),key.c_str());
    return value.mType==MolangScriptArgType::Float ? value.mPOD.mFloat : std::numeric_limits<float>::quiet_NaN();
}
void set(MolangVariableMap& map,char const* name,float value) {
    HashedString key(name); map.setMolangVariable(key.getHash(),key.c_str(),MolangScriptArg(value),false);
    if (get(map,name)!=value) throw std::runtime_error("trail Molang roundtrip failed");
}
void checkResources(IClientInstance& client) {
    auto& packs=client.getResourcePackManager(); std::string bytes;
    if (!packs.loadText(ResourceLocation(Core::PathView(c::Resource),ResourceFileSystem::UserPackage),bytes))
        throw std::runtime_error("trail particle resource missing from active RP stack");
    auto j=nlohmann::json::parse(bytes);
    auto const& effect=j.at("particle_effect");
    if (effect.at("description").at("identifier")!=c::Effect)
        throw std::runtime_error("trail particle identifier mismatch");
    if (!packs.load(ResourceLocation(Core::PathView("textures/particle/campfire_smoke.png"),ResourceFileSystem::UserPackage),bytes) || bytes.empty())
        throw std::runtime_error("trail smoke texture missing from active RP stack");
    // Source presence is not proof that the engine parsed/appended it. The
    // bounded initializer acknowledgment below also catches silent no-appends.
}
} // namespace
c::Route route(model::ammo::ParticleConfig const& config) {
    std::lock_guard lock(mutex);
    auto result=c::route(config.name,config.lifetime,c::Enabled,state.failed||state.reloading);
    if (result==c::Route::Skip) ++state.stats.invalid;
    report(); return result;
}
bool dropRemainingIfFull(unsigned remaining) {
    std::lock_guard lock(mutex);
    if (state.budget.available()) return false;
    state.stats.dropped+=remaining; return true;
}
void rememberNativeAppend(int life) {
    std::lock_guard lock(mutex);
    // The owning ammo tick already passed the same shared capacity gate. Native
    // enum calls are accounted only on their existing synchronous append result.
    state.budget.reserveNative(state.tick,nowMs(),life);
    ++state.stats.nativeAppends;
}
Result submit(IClientInstance& client,ParticleSystemInterface* system,model::ammo::Candidate const& candidate,int life) {
    auto params=c::parameters(candidate.velocity,life);
    if (!params || !c::validPosition(candidate.position)) { std::lock_guard lock(mutex); ++state.stats.invalid; return Result::Dropped; }
    uint64_t epoch; bool checked;
    {
        std::lock_guard lock(mutex);
        if (!state.budget.tokensAvailable()) fail("exact Molang request token space exhausted; restart client to reenable named");
        if (!c::Enabled || state.failed || state.reloading) { report(); return Result::Native; }
        epoch=state.epoch; checked=state.checked;
        if (!state.budget.available()) { ++state.stats.dropped; return Result::Dropped; }
    }
    // No dispatch yet: these failures can safely fall back for this candidate.
    std::optional<MolangVariableMap> vars;
    uint32_t token=0;
    try {
        if (!system) throw std::runtime_error("particle provider unavailable");
        if (!checked) checkResources(client);
        // Same native-owned deserialize/copy/clear route validated by ParticleProbe.
        auto source=MolangSerializer::deserializeVariableMap(Json::Value(Json::ValueType::ArrayValue));
        if (!source || !source->mVariables->empty()) throw std::runtime_error("native empty Molang map creation failed");
        set(*source,c::Token,-123.f);
        vars.emplace(*source); vars->clear();
        if (!vars->mVariables->empty() || get(*source,c::Token)!=-123.f) throw std::runtime_error("Molang copy/clear invariant failed");
        set(*vars,"variable.tacz_trail_vx",float(params->velocity.x));
        set(*vars,"variable.tacz_trail_vy",float(params->velocity.y));
        set(*vars,"variable.tacz_trail_vz",float(params->velocity.z));
        set(*vars,"variable.tacz_trail_life",float(params->life));
        {
            std::lock_guard lock(mutex);
            if (epoch!=state.epoch || state.reloading || state.failed) return Result::Native;
            state.checked=true;
            token=state.budget.reserve(state.tick,nowMs(),life);
            if (!token) { ++state.stats.dropped; return Result::Dropped; }
        }
        set(*vars,c::Token,float(token));
    } catch (std::exception const& e) {
        std::lock_guard lock(mutex); if (token) state.budget.cancelBeforeDispatch(token);
        fail(e.what()); report(); return Result::Native;
    } catch (...) {
        std::lock_guard lock(mutex); if (token) state.budget.cancelBeforeDispatch(token);
        fail("native preparation exception"); report(); return Result::Native;
    }
    HashedString effect(c::Effect);
    Vec3 position{float(candidate.position.x),float(candidate.position.y),float(candidate.position.z)};
    auto start=Clock::now(); bool error=false;
    try { system->addParticleEffect(effect,position,*vars); }
    catch (...) { error=true; }
    auto ns=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count());
    {
        std::lock_guard lock(mutex);
        ++state.stats.requests; ++state.stats.thisTick; state.stats.apiNs+=ns; state.stats.apiMaxNs=std::max(state.stats.apiMaxNs,ns);
        if (error && epoch==state.epoch) { fail("named API exception (possibly dispatched)"); report(); }
    }
    // void return/exception cannot prove no queued emitter. Never replay this
    // token via enum; latch switches following candidates to native instead.
    return Result::Submitted;
}
void tick(uint64_t tick) {
    std::lock_guard lock(mutex); auto ms=nowMs(); state.tick=tick;
    if (state.budget.advance(tick,ms)) fail("no initializer acknowledgment within 20 ticks AND 1 second");
    report();
    state.stats.peakPerTick=std::max(state.stats.peakPerTick,state.stats.thisTick); state.stats.thisTick=0;
    if (tick-state.lastLogTick<20 || ms-state.lastLogMs<1000) return;
    state.lastLogTick=tick; state.lastLogMs=ms;
    auto const& s=state.stats;
    if (s.requests || s.dropped || s.invalid || s.appends || s.nativeAppends)
        log().info("[campfire-trail] tick={} namedRequests={} peakNamedRequestsPerTick={} capDropped={} invalidLifeOrVector={} observedNamedAppends={} nativeFallbackAppends={} localEstimatedLiveRequests={} softCap={} apiTotalUs={} apiMaxUs={} fallback={} nativeCounts=unread visibility=unobserved",
            tick,s.requests,s.peakPerTick,s.dropped,s.invalid,s.appends,s.nativeAppends,state.budget.size(),c::Maximum,double(s.apiNs)/1000.,double(s.apiMaxNs)/1000.,state.failed);
    state.stats={};
}
void clear() {
    std::lock_guard lock(mutex); ++state.epoch; state.budget.settlePending();
    state.failed=false; state.reported=false; state.checked=false; state.reason.clear();
    // Retain leases across scope/reload/stop. No assumption of native cleanup.
}
void resourceReload(bool inProgress) {
    clear(); std::lock_guard lock(mutex); state.reloading=inProgress;
}
uint32_t capture(ParticleSystem::ParticleEmitterActual& emitter) noexcept {
    try {
        if (!c::Enabled || emitter.getEffectName().getString()!=c::Effect) return 0;
        auto value=get(emitter.mMolangVariableMap.get(),c::Token);
        if (!std::isfinite(value) || value<1 || value>c::LastToken || std::floor(value)!=value) return 0;
        return uint32_t(value);
    } catch (...) { return 0; }
}
void observed(uint32_t token,bool appended) noexcept {
    try {
        if (!token) return;
        std::lock_guard lock(mutex);
        if (!state.budget.acknowledge(token)) return;
        if (appended) ++state.stats.appends;
        else fail("initializer appended no particle");
    } catch (...) {}
}
} // namespace tacz::client::campfiretrail
