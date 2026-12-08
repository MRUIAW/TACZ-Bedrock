#include "client/compat/PlaybackCompat.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

#include "client/animation/GunAnimation.h"
#include "client/animation/ViewTurnInertia.h"
#include "client/compat/playback_sdk.hpp"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientRecoil.h"
#include "client/sound/GunSound.h"
#include "debug/RenderDebug.h"
#include "ll/api/io/Logger.h"
#include "lua/AnimationStateMachine.h"
#include "mod/TaczMod.h"

namespace playback::sdk {

template <>
struct Schema<tacz::client::playback_compat::FpState> {
    using T = tacz::client::playback_compat::FpState;
    static constexpr uint32_t version = 3;
    static constexpr auto fields = std::tuple{
        field(&T::gunId),
        field(&T::displayId),
        field(&T::slot).varint(),
        field(&T::aimProgress).lerp(),
        field(&T::isAiming),
        field(&T::ammo).varint(),
        field(&T::barrel),
        field(&T::overHeat),
        field(&T::heatProgress).lerp(),
        field(&T::magExtent).varint(),
        field(&T::fireMode).varint(),
        field(&T::reloadState).varint(),
        field(&T::crouching),
        field(&T::sprinting),
        field(&T::crawling),
        field(&T::onGround),
        field(&T::walkDist).lerp(),
        field(&T::moveMagnitude).lerp(),
        field(&T::inputMask),
        field(&T::lastTrigger).since(2, std::string{}),
        field(&T::lastTriggerTime).since(2, -1.0).step(),
        field(&T::lastTriggerSeq).since(2, uint32_t{0}).varint(),
        field(&T::moveInput).since(3, std::string{}),
        field(&T::shootCooldownMs).since(3, int32_t{0}).varint(),
        field(&T::viewPitch).since(3, 0.f).lerp(),
        field(&T::viewYaw).since(3, 0.f).lerpAngleDeg(),
        field(&T::bodyYaw).since(3, 0.f).lerpAngleDeg(),
        field(&T::hasViewAngles).since(3, false),
    };
};

template <>
struct Schema<tacz::client::playback_compat::FpTrigger> {
    using T = tacz::client::playback_compat::FpTrigger;
    static constexpr uint32_t version = 1;
    static constexpr auto fields = std::tuple{
        field(&T::input),
    };
};

template <>
struct Schema<tacz::client::playback_compat::FpSound> {
    using T = tacz::client::playback_compat::FpSound;
    static constexpr uint32_t version = 1;
    static constexpr auto fields = std::tuple{
        field(&T::soundId),
        field(&T::volume),
        field(&T::pitch),
        field(&T::category),
        field(&T::temporaryBase),
    };
};

} // namespace playback::sdk

namespace tacz::client::playback_compat {
namespace {

using SteadyClock = std::chrono::steady_clock;

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

static_assert(model::ReplayClock::SecondsPerTick == playback::sdk::TimelineClock::kSecondsPerTick);

bool viewingRecordedFirstPerson(playback::sdk::State const& state) {
    return state.isReplaying() && state.isFirstPerson() && state.recordedPlayerRuntimeId != 0
        && state.followedActorRuntimeId == state.recordedPlayerRuntimeId;
}

void resetRecording();
void clearFrame();

struct Channels {
    playback::sdk::LocalVar<FpState>   fpState;
    playback::sdk::Effect<FpTrigger>   fpTrigger;
    playback::sdk::Effect<FpSound>     fpSound;
    playback::sdk::SessionSubscription sessionSub;

    Channels()
        : fpState(
              "tacz:fp_state",
              playback::sdk::VarOptions<FpState>{
                  .onReplayChange = nullptr,
                  .onReset        = []() { clearFrame(); anim::clear(); },
                  .interpolate    = true,
              }
          )
        , fpTrigger(
              "tacz:fp_trigger",
              [](int64_t actorId, FpTrigger const& ev) {
                  auto const pb = playback::sdk::state();
                   if (!pb || !pb->isReplaying() || pb->isCatchingUp()) return;
                  if (pb->recordedPlayerRuntimeId != 0 && actorId != pb->recordedPlayerRuntimeId) return;
                   if (!viewingRecordedFirstPerson(*pb)) return;
                   auto const frame = currentReplayFrame();
                   if (!frame.viewingRecordedFirstPerson || frame.seekGeneration != pb->seekGeneration) return;
                  if (!ev.input.empty()) {
                      anim::replayTrigger(ev.input);
                  }
              },
              playback::sdk::EffectOptions{
                  .onReset        = nullptr,
                  .deliverCatchUp = false,
                  .retainHistory  = false,
              }
          )
        , fpSound(
              "tacz:fp_sound",
              [](int64_t actorId, FpSound const& ev) {
                  auto const pb = playback::sdk::state();
                  if (!pb || !pb->isReplaying()) return;
                  if (pb->recordedPlayerRuntimeId != 0 && actorId != pb->recordedPlayerRuntimeId) return;
                  if (!playback::sdk::shouldPlayEffects(*pb)) return;
                   if (!viewingRecordedFirstPerson(*pb)) return;
                  auto id = pack::ResourceId::parse(ev.soundId);
                  if (!id) return;
                  auto const cat = ev.category == static_cast<uint8_t>(tacz::sound::Category::HighFrequency)
                                     ? tacz::sound::Category::HighFrequency
                                     : tacz::sound::Category::Default;
                  sound::playFromReplay(*id, ev.volume, ev.pitch, cat, ev.temporaryBase);
              },
              playback::sdk::EffectOptions{
                  .onReset        = []() { sound::stopTemporary(); },
                  .deliverCatchUp = false,
                  .retainHistory  = false,
              }
          )
         , sessionSub(playback::sdk::observeSession(playback::sdk::SessionCallbacks{
               .onRecordingStart = resetRecording,
               .onRecordingStop = resetRecording,
               .onReplayEnter = []() {
                   sound::stopTemporary();
                   recoil::clear();
                   aim::clear();
                   anim::clear();
                   turn::clear();
               },
               .onReplayExit = []() {
                   clearFrame();
                   sound::stopTemporary();
                   recoil::clear();
                   aim::clear();
                   anim::clear();
                   turn::clear();
               },
               .onSeek = [](int64_t, uint64_t generation) {
                   sound::stopTemporary();
                   auto const frame = currentReplayFrame();
                   if (!frame.inReplay || frame.seekGeneration != generation || frame.catchingUp) {
                       anim::clear();
                       aim::onReplaySeek();
                   }
               },
          })) {}
};

std::unique_ptr<Channels> channels;
std::optional<SteadyClock::time_point> lastFrameAt;
std::optional<SteadyClock::time_point> lastDiagnosticAt;
model::ReplayClock replayClock;
int64_t stateTickOffset = 1;
std::mutex frameMutex;
ReplayFrame publishedFrame;
std::optional<FpState> publishedFp;
uint64_t frameSerial = 0;

struct RecordedSelection {
    int64_t actorId = 0;
    int32_t slot = -1;
    std::string gunId;
    bool operator==(RecordedSelection const&) const = default;
};
struct RecordedStateKey {
    int64_t tick;
    RecordedSelection selection;
    uint32_t triggerSeq;
    bool operator==(RecordedStateKey const&) const = default;
};
struct RecordedState {
    RecordedStateKey key;
    FpState value;
    bool tickBoundary;
};
std::optional<RecordedState> lastRecordedState;
RecordedSelection recordedSelection;
std::string recordedLastTrigger;
double recordedLastTriggerTime = -1.0;
uint32_t recordedLastTriggerSeq = 0;

void clearFrame() {
    replayClock = {};
    stateTickOffset = 1;
    lastFrameAt.reset();
    std::lock_guard lock(frameMutex);
    publishedFrame = {};
    publishedFp.reset();
}

void resetRecording() {
    if (channels) channels->fpState.channel().resetWriteCache();
    lastRecordedState.reset();
    recordedSelection = {};
    recordedLastTrigger.clear();
    recordedLastTriggerTime = -1.0;
    recordedLastTriggerSeq = 0;
    anim::resetPlaybackRecording();
}

void updateRecordedSelection(RecordedSelection const& selection) {
    if (recordedSelection == selection) return;
    recordedSelection = selection;
    recordedLastTrigger.clear();
    recordedLastTriggerTime = -1.0;
}

double liveNowSeconds() noexcept {
    return std::chrono::duration<double>(SteadyClock::now().time_since_epoch()).count();
}

} // namespace

void enable() {
    if (!channels) {
        channels = std::make_unique<Channels>();
    }
    resetWorld();
    if (playback::sdk::available()) {
        logger().debug("[playback] Playback SDK connected (channels registered)");
    }
}

void disable() {
    channels.reset();
    resetWorld();
}

void resetWorld() {
    clearFrame();
    resetRecording();
}

bool tick() {
    if (!channels) return false;
    playback::sdk::tick();
    return playback::sdk::isReplaying();
}

bool available() noexcept { return playback::sdk::available(); }

bool isRecording() noexcept { return playback::sdk::isRecording(); }

bool isReplaying() noexcept { return currentReplayFrame().inReplay; }

bool isCatchingUp() noexcept { return currentReplayFrame().catchingUp; }

bool shouldRenderModHud() noexcept { return playback::sdk::shouldRenderModHud(); }

bool shouldPlayEffects() noexcept { return playback::sdk::shouldPlayEffects(); }

bool allowsPlayerInput() noexcept { return playback::sdk::allowsPlayerInput(); }

bool allowsCameraControl() noexcept { return playback::sdk::allowsCameraControl(); }

bool isViewingRecordedFirstPerson() noexcept {
    return currentReplayFrame().viewingRecordedFirstPerson;
}

void advanceFrameClock(float nativeFrameAlpha) {
    auto const now = SteadyClock::now();
    double realDt = lastFrameAt ? std::chrono::duration<double>(now - *lastFrameAt).count() : 0.0;
    if (!std::isfinite(realDt) || realDt < 0.0) realDt = 0.0;
    realDt = std::min(realDt, 0.25);
    lastFrameAt = now;

    auto const pb = playback::sdk::state();
    ReplayFrame frame;
    frame.serial = ++frameSerial;
    frame.inReplay = pb && pb->isReplaying();
    std::optional<FpState> fp;
    if (frame.inReplay) {
        frame.paused = pb->isReplayPaused();
        frame.exporting = pb->isExporting();
        frame.catchingUp = pb->isCatchingUp();
        frame.cameraMode = pb->cameraMode;
        frame.recordedPlayerRuntimeId = pb->recordedPlayerRuntimeId;
        frame.seekGeneration = pb->seekGeneration;
        frame.hasTickAlpha = pb->hasTickAlpha();
        frame.tick = pb->currentTick;
        frame.viewingRecordedFirstPerson = viewingRecordedFirstPerson(*pb);
        auto const previous = currentReplayFrame();
        if (previous.inReplay && (previous.seekGeneration != frame.seekGeneration
            || (frame.catchingUp && !previous.catchingUp))) {
            anim::clear();
            aim::onReplaySeek();
            turn::clear();
        }
        static_cast<model::ReplayClock::Frame&>(frame) = replayClock.advance({
            .tick = frame.tick,
            .seekGeneration = frame.seekGeneration,
            .paused = frame.paused,
            .catchingUp = frame.catchingUp,
            .exporting = frame.exporting,
            .tickAlpha = frame.hasTickAlpha && std::isfinite(pb->tickAlpha) ? std::optional{pb->tickAlpha} : std::nullopt,
            .nativeAlpha = nativeFrameAlpha,
            .speed = pb->replaySpeed,
        }, realDt);
        if (channels && frame.recordedPlayerRuntimeId && !frame.catchingUp) {
            auto const latest = channels->fpState.channel().latestAt(frame.recordedPlayerRuntimeId, frame.tick);
            stateTickOffset = model::resolveStateTickOffset(
                stateTickOffset,
                frame.tick,
                latest ? std::optional{latest->tick} : std::nullopt,
                latest ? latest->isBaseline : false
            );
            frame.stateTickOffset = stateTickOffset;
            frame.stateSampleTick = model::stateSampleTickFor(frame.sampleTick, stateTickOffset);
            frame.stateTick = static_cast<int64_t>(std::floor(frame.stateSampleTick));
            if (auto sample = channels->fpState.channel().sample(frame.recordedPlayerRuntimeId, frame.stateSampleTick)) {
                auto const& current = sample->current.value;
                auto const* previous = sample->previous ? &sample->previous->value : nullptr;
                frame.stateBlended = previous != nullptr;
                fp = previous ? playback::sdk::blend(*previous, current, sample->alpha) : current;
                if (previous && (previous->gunId != current.gunId || previous->slot != current.slot)) {
                    fp->aimProgress = current.aimProgress;
                    fp->heatProgress = current.heatProgress;
                }
                if (previous && !previous->hasViewAngles) {
                    fp->viewPitch = current.viewPitch;
                    fp->viewYaw = current.viewYaw;
                    fp->bodyYaw = current.bodyYaw;
                }
            }
        } else {
            frame.stateTickOffset = stateTickOffset;
            frame.stateSampleTick = model::stateSampleTickFor(frame.sampleTick, stateTickOffset);
            frame.stateTick = static_cast<int64_t>(std::floor(frame.stateSampleTick));
        }
    } else {
        replayClock = {};
        stateTickOffset = 1;
        frame.dtSeconds = static_cast<float>(realDt);
    }

    if (frame.inReplay && debug::debugMode.load(std::memory_order_acquire)
        && (!lastDiagnosticAt || now - *lastDiagnosticAt >= std::chrono::seconds(1))) {
        lastDiagnosticAt = now;
        logger().debug(
            "[playback-diag] hasTickAlpha={} paused={} exporting={} tick={} stateTick={} blended={} alpha={:.9f} dtMs={:.3f} "
            "walkDist={:.4f} aimProgress={:.4f} moveInput={} thirdPersonAim={:.4f}",
            frame.hasTickAlpha, frame.paused, frame.exporting, frame.tick, frame.stateTick, frame.stateBlended,
            frame.alpha, frame.dtSeconds * 1000,
            fp ? fp->walkDist : 0.f, fp ? fp->aimProgress : 0.f,
            fp ? replayMovementInput(*fp) : "-", fp ? fp->aimProgress : 0.f
        );
    }
    std::lock_guard lock(frameMutex);
    publishedFrame = frame;
    publishedFp = std::move(fp);
}

ReplayFrame currentReplayFrame() noexcept {
    std::lock_guard lock(frameMutex);
    return publishedFrame;
}

double animationTimeSeconds() noexcept {
    auto const frame = currentReplayFrame();
    return frame.inReplay ? frame.replayTimeSeconds : liveNowSeconds();
}

float frameDtSeconds() noexcept { return currentReplayFrame().dtSeconds; }

void recordFpState(int64_t liveLocalActorId, FpState const& state, bool tickBoundary) {
    if (!channels || !liveLocalActorId) return;
    auto const pb = playback::sdk::state();
    if (!pb || !pb->isRecording() || pb->isRecordingPaused()) return;
    RecordedSelection const selection{liveLocalActorId, state.slot, state.gunId};
    updateRecordedSelection(selection);
    RecordedStateKey key{pb->currentTick, selection, recordedLastTriggerSeq};
    bool const hasTickSnapshot = lastRecordedState && lastRecordedState->tickBoundary
        && lastRecordedState->key.tick == key.tick && lastRecordedState->key.selection == selection;
    if (lastRecordedState && key == lastRecordedState->key && (!tickBoundary || hasTickSnapshot)) return;

    // A trigger after the tick can add metadata without replacing its movement or ADS snapshot.
    FpState copy = !tickBoundary && hasTickSnapshot ? lastRecordedState->value : state;
    if (!copy.gunId.empty()) {
        copy.lastTrigger = recordedLastTrigger;
        copy.lastTriggerTime = recordedLastTriggerTime;
        copy.lastTriggerSeq = recordedLastTriggerSeq;
    }
    // Every tick needs its own sample so the SDK interpolates from the adjacent tick.
    channels->fpState.channel().resetWriteCache();
    if (channels->fpState.sync(liveLocalActorId, copy)) {
        lastRecordedState = RecordedState{std::move(key), std::move(copy), tickBoundary || hasTickSnapshot};
    }
}

void recordFpTrigger(int64_t liveLocalActorId, FpState const& state, std::string const& input) {
    if (!channels || !liveLocalActorId || state.gunId.empty() || input.empty()) return;
    auto const pb = playback::sdk::state();
    if (!pb || !pb->isRecording() || pb->isRecordingPaused()) return;
    if (!channels->fpTrigger.recordOnly(liveLocalActorId, FpTrigger{input})) return;
    updateRecordedSelection({liveLocalActorId, state.slot, state.gunId});
    recordedLastTrigger = input;
    recordedLastTriggerTime = static_cast<double>(pb->currentTick) * model::ReplayClock::SecondsPerTick;
    ++recordedLastTriggerSeq;
    recordFpState(liveLocalActorId, state);
}

void recordLocalSound(
    int64_t                 liveLocalActorId,
    pack::ResourceId const& soundId,
    float                   volume,
    float                   pitch,
    tacz::sound::Category   category,
    bool                    temporaryBase
) {
    if (!channels || liveLocalActorId == 0) return;
    if (!playback::sdk::isRecording()) return;
    channels->fpSound.recordOnly(
        liveLocalActorId,
        FpSound{
            .soundId       = soundId.toString(),
            .volume        = volume,
            .pitch         = pitch,
            .category      = static_cast<uint8_t>(category),
            .temporaryBase = temporaryBase,
        }
    );
}

std::optional<FpState> sampleFpState() {
    std::lock_guard lock(frameMutex);
    return publishedFp;
}

std::optional<FpState> sampleFpStateAtTick(int64_t actorRuntimeId, int64_t tick) {
    if (!channels || !actorRuntimeId) return std::nullopt;
    auto sample = channels->fpState.channel().sample(actorRuntimeId, static_cast<double>(tick));
    return sample ? std::optional{sample->current.value} : std::nullopt;
}

std::optional<float> sampleFpWalkDistAtBoundary(int64_t actorRuntimeId, int64_t tick) {
    if (!channels || !actorRuntimeId) return std::nullopt;
    auto sample = channels->fpState.channel().sample(actorRuntimeId, static_cast<double>(tick));
    if (!sample) return std::nullopt;
    return sample->previous ? sample->previous->value.walkDist : sample->current.value.walkDist;
}

std::string_view replayMovementInput(FpState const& state) {
    if (!state.moveInput.empty()) return state.moveInput;
    lua::AnimationContext movement;
    movement.inputAvailable = true;
    movement.movingSlowly = state.crouching || state.crawling;
    movement.sprinting = state.sprinting;
    movement.moveMagnitude = state.moveMagnitude;
    return lua::movementInput(movement);
}

std::optional<float> replayAimProgressFor(int64_t actorRuntimeId) {
    std::lock_guard lock(frameMutex);
    if (!publishedFrame.inReplay || publishedFrame.recordedPlayerRuntimeId != actorRuntimeId || !publishedFp)
        return std::nullopt;
    return publishedFp->aimProgress;
}

} // namespace tacz::client::playback_compat
