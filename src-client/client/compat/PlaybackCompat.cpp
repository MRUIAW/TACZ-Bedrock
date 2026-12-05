#include "client/compat/PlaybackCompat.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <utility>

#include "client/animation/GunAnimation.h"
#include "client/compat/playback_sdk.hpp"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientRecoil.h"
#include "client/sound/GunSound.h"
#include "ll/api/io/Logger.h"
#include "mod/TaczMod.h"

namespace playback::sdk {

template <>
struct Schema<tacz::client::playback_compat::FpState> {
    using T = tacz::client::playback_compat::FpState;
    static constexpr uint32_t version = 2;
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
                  .onReset        = []() { anim::clear(); },
                  .interpolate    = true,
              }
          )
        , fpTrigger(
              "tacz:fp_trigger",
              [](int64_t actorId, FpTrigger const& ev) {
                  auto const pb = playback::sdk::state();
                  if (!pb || !pb->isReplaying()) return;
                  if (pb->recordedPlayerRuntimeId != 0 && actorId != pb->recordedPlayerRuntimeId) return;
                  if (!isViewingRecordedFirstPerson()) return;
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
                  if (!isViewingRecordedFirstPerson()) return;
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
              .onReplayEnter = []() {
                  sound::stopTemporary();
                  recoil::clear();
                  aim::clear();
                  anim::clear();
              },
              .onReplayExit = []() {
                  sound::stopTemporary();
                  recoil::clear();
                  aim::clear();
                  anim::clear();
              },
              .onSeek = [](int64_t, uint64_t) {
                  sound::stopTemporary();
                  anim::clear();
              },
          })) {}
};

std::unique_ptr<Channels>          channels;
std::optional<SteadyClock::time_point> lastFrameAt;
std::atomic<bool>                  clockInReplay{false};
std::atomic<double>                clockReplaySeconds{0.0};
std::atomic<float>                 clockDtSeconds{0.0f};
std::atomic<float>                 clockReplayAlpha{0.0f};
bool                               clockWasInReplay    = false;
uint64_t                           clockLastSeekGen    = 0;
int64_t                            clockLastReplayTick = -1;
double                             clockSubTickSec     = 0.0;
double                             clockLastReplayTime = 0.0;
int64_t                            lastRecordedStateTick = -1;
std::string                        recordedLastTrigger;
double                             recordedLastTriggerTime = -1.0;
uint32_t                           recordedLastTriggerSeq  = 0;

double liveNowSeconds() noexcept {
    return std::chrono::duration<double>(SteadyClock::now().time_since_epoch()).count();
}

} // namespace

void enable() {
    if (!channels) {
        channels = std::make_unique<Channels>();
    }
    lastFrameAt.reset();
    clockWasInReplay    = false;
    clockLastSeekGen    = 0;
    clockLastReplayTick = -1;
    clockSubTickSec     = 0.0;
    clockLastReplayTime = 0.0;
    clockInReplay.store(false, std::memory_order_relaxed);
    clockDtSeconds.store(0.0f, std::memory_order_relaxed);
    clockReplayAlpha.store(0.0f, std::memory_order_relaxed);
    if (playback::sdk::available()) {
        logger().info("[playback] Playback SDK connected (channels registered)");
    }
}

void disable() {
    channels.reset();
    lastFrameAt.reset();
    clockWasInReplay    = false;
    clockLastSeekGen    = 0;
    clockLastReplayTick = -1;
    clockSubTickSec     = 0.0;
    clockLastReplayTime = 0.0;
    clockInReplay.store(false, std::memory_order_relaxed);
    clockDtSeconds.store(0.0f, std::memory_order_relaxed);
    clockReplayAlpha.store(0.0f, std::memory_order_relaxed);
}

void tick() {
    if (!channels) return;
    playback::sdk::tick();
}

bool available() noexcept { return playback::sdk::available(); }

bool isRecording() noexcept { return playback::sdk::isRecording(); }

bool isReplaying() noexcept { return playback::sdk::isReplaying(); }

bool isReplayPaused() noexcept {
    auto const pb = playback::sdk::state();
    return pb && pb->isReplaying() && pb->isReplayPaused();
}

bool isCatchingUp() noexcept { return playback::sdk::isCatchingUp(); }

bool shouldRenderModHud() noexcept { return playback::sdk::shouldRenderModHud(); }

bool shouldPlayEffects() noexcept { return playback::sdk::shouldPlayEffects(); }

bool allowsPlayerInput() noexcept { return playback::sdk::allowsPlayerInput(); }

bool allowsCameraControl() noexcept { return playback::sdk::allowsCameraControl(); }

bool isViewingRecordedFirstPerson() noexcept {
    auto const pb = playback::sdk::state();
    if (!pb || !pb->isReplaying()) return false;
    if (!pb->isFirstPerson()) return false;
    if (pb->recordedPlayerRuntimeId == 0) return false;
    return pb->followedActorRuntimeId == pb->recordedPlayerRuntimeId;
}

int64_t recordedPlayerRuntimeId() noexcept {
    auto const pb = playback::sdk::state();
    if (!pb || !pb->isReplaying()) return 0;
    return pb->recordedPlayerRuntimeId;
}

void advanceFrameClock(float nativeFrameAlpha) {
    auto const now = SteadyClock::now();
    double     realDt = 0.0;
    if (lastFrameAt) {
        realDt = std::chrono::duration<double>(now - *lastFrameAt).count();
        if (!std::isfinite(realDt) || realDt < 0.0 || realDt > 0.25) realDt = 0.0;
    }
    lastFrameAt = now;

    auto const pb = playback::sdk::state();
    bool const inReplay = pb.has_value() && pb->isReplaying();
    if (!inReplay) {
        clockWasInReplay    = false;
        clockLastReplayTick = -1;
        clockSubTickSec     = 0.0;
        clockInReplay.store(false, std::memory_order_relaxed);
        clockDtSeconds.store(static_cast<float>(realDt), std::memory_order_relaxed);
        clockReplayAlpha.store(0.0f, std::memory_order_relaxed);
        return;
    }

    constexpr double kSecPerTick = playback::sdk::TimelineClock::kSecondsPerTick;
    bool const       paused      = pb->isReplayPaused();
    bool const       catchingUp  = pb->isCatchingUp();
    bool const       exporting   = pb->isExporting();
    bool const       entered     = !clockWasInReplay;
    bool const       seeked      = !entered && (pb->seekGeneration != clockLastSeekGen);
    double const     speed       = (paused || catchingUp)
                                     ? 0.0
                                     : ((std::isfinite(pb->replaySpeed) && pb->replaySpeed >= 0.0f)
                                            ? static_cast<double>(pb->replaySpeed)
                                            : 1.0);

    double replayTime = clockLastReplayTime;
    float  alpha      = 0.0f;
    float  dt         = 0.0f;

    if (entered || seeked || catchingUp) {
        clockLastReplayTick = pb->currentTick;
        clockSubTickSec     = 0.0;
        if (pb->hasTickAlpha() && std::isfinite(pb->tickAlpha)) {
            alpha = std::clamp(pb->tickAlpha, 0.0f, 1.0f);
        } else if (exporting && std::isfinite(nativeFrameAlpha)) {
            alpha = std::clamp(nativeFrameAlpha, 0.0f, 1.0f);
        }
        replayTime = (static_cast<double>(pb->currentTick) + static_cast<double>(alpha)) * kSecPerTick;
        dt         = 0.0f;
    } else if (paused) {
        if (pb->hasTickAlpha() && std::isfinite(pb->tickAlpha)) {
            alpha      = std::clamp(pb->tickAlpha, 0.0f, 1.0f);
            replayTime = (static_cast<double>(pb->currentTick) + static_cast<double>(alpha)) * kSecPerTick;
        } else {
            alpha = static_cast<float>(std::clamp(clockSubTickSec / kSecPerTick, 0.0, 1.0));
        }
        dt = 0.0f;
    } else if (pb->hasTickAlpha() && std::isfinite(pb->tickAlpha)) {
        alpha              = std::clamp(pb->tickAlpha, 0.0f, 1.0f);
        double const cand  = (static_cast<double>(pb->currentTick) + static_cast<double>(alpha)) * kSecPerTick;
        replayTime         = std::max(clockLastReplayTime, cand);
        dt                 = static_cast<float>(replayTime - clockLastReplayTime);
        clockLastReplayTick = pb->currentTick;
    } else if (exporting && std::isfinite(nativeFrameAlpha)) {
        alpha              = std::clamp(nativeFrameAlpha, 0.0f, 1.0f);
        double const cand  = (static_cast<double>(pb->currentTick) + static_cast<double>(alpha)) * kSecPerTick;
        replayTime         = std::max(clockLastReplayTime, cand);
        dt                 = static_cast<float>(replayTime - clockLastReplayTime);
        clockLastReplayTick = pb->currentTick;
    } else {
        if (pb->currentTick != clockLastReplayTick) {
            clockLastReplayTick = pb->currentTick;
            clockSubTickSec     = 0.0;
        } else {
            clockSubTickSec = std::min(clockSubTickSec + realDt * speed, kSecPerTick);
        }
        alpha             = static_cast<float>(std::clamp(clockSubTickSec / kSecPerTick, 0.0, 1.0));
        double const cand = static_cast<double>(pb->currentTick) * kSecPerTick + clockSubTickSec;
        replayTime        = std::max(clockLastReplayTime, cand);
        dt                = static_cast<float>(replayTime - clockLastReplayTime);
    }

    clockWasInReplay    = true;
    clockLastSeekGen    = pb->seekGeneration;
    clockLastReplayTime = replayTime;
    clockInReplay.store(true, std::memory_order_relaxed);
    clockReplaySeconds.store(replayTime, std::memory_order_relaxed);
    clockDtSeconds.store(dt, std::memory_order_relaxed);
    clockReplayAlpha.store(alpha, std::memory_order_relaxed);
}

float replayFrameAlpha() noexcept { return clockReplayAlpha.load(std::memory_order_relaxed); }

double animationTimeSeconds() noexcept {
    if (clockInReplay.load(std::memory_order_relaxed)) {
        return clockReplaySeconds.load(std::memory_order_relaxed);
    }
    return liveNowSeconds();
}

float frameDtSeconds() noexcept { return clockDtSeconds.load(std::memory_order_relaxed); }

void clearRecordedTrigger() noexcept {
    recordedLastTrigger.clear();
    recordedLastTriggerTime = -1.0;
}

void recordFpState(int64_t liveLocalActorId, FpState const& state) {
    if (!channels || liveLocalActorId == 0) return;
    auto const pb = playback::sdk::state();
    if (!pb || !pb->isRecording()) {
        lastRecordedStateTick = -1;
        return;
    }
    // Write once per Playback simulation tick (or immediately when gunId changes)
    // so every recorded tick has a record with zero 1-tick gaps for sub-tick blending.
    static std::string lastRecordedGunId;
    if (pb->currentTick == lastRecordedStateTick && state.gunId == lastRecordedGunId) {
        return;
    }
    lastRecordedStateTick = pb->currentTick;
    lastRecordedGunId     = state.gunId;
    FpState copy          = state;
    if (!copy.gunId.empty()) {
        copy.lastTrigger     = recordedLastTrigger;
        copy.lastTriggerTime = recordedLastTriggerTime;
        copy.lastTriggerSeq  = recordedLastTriggerSeq;
    } else {
        recordedLastTrigger.clear();
        recordedLastTriggerTime = -1.0;
    }
    channels->fpState.sync(liveLocalActorId, copy);
}

void recordFpTrigger(int64_t liveLocalActorId, std::string const& input) {
    if (!channels || liveLocalActorId == 0 || input.empty()) return;
    auto const pb = playback::sdk::state();
    if (!pb || !pb->isRecording()) return;
    recordedLastTrigger     = input;
    recordedLastTriggerTime = static_cast<double>(pb->currentTick) * playback::sdk::TimelineClock::kSecondsPerTick;
    ++recordedLastTriggerSeq;
    lastRecordedStateTick = -1; // ensure FpState updates on this tick with the new trigger
    channels->fpTrigger.recordOnly(liveLocalActorId, FpTrigger{input});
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

std::optional<FpState> sampleFpState(float frameAlpha) {
    if (!channels) return std::nullopt;
    return channels->fpState.sampleLocal(frameAlpha);
}

} // namespace tacz::client::playback_compat
