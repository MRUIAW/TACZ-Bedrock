#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "pack/ResourceId.h"
#include "model/ReplayClock.h"
#include "sound/SoundConcurrency.h"

namespace playback::sdk {
enum class CameraMode : uint32_t;
}

namespace tacz::client::playback_compat {

// Snapshot of client-only first-person weapon state recorded by Playback and
// sampled back with sub-tick interpolation during replay.
struct FpState {
    std::string gunId;
    std::string displayId;
    int32_t     slot          = -1;
    float       aimProgress   = 0.0f;
    bool        isAiming      = false;
    int32_t     ammo          = 0;
    bool        barrel        = false;
    bool        overHeat      = false;
    float       heatProgress  = 0.0f;
    int32_t     magExtent     = 0;
    int32_t     fireMode      = 0;
    int32_t     reloadState   = 0;
    bool        crouching     = false;
    bool        sprinting     = false;
    bool        crawling      = false;
    bool        onGround      = true;
    float       walkDist      = 0.0f;
    float       moveMagnitude   = 0.0f;
    uint8_t     inputMask       = 0; // bit0=up,1=down,2=left,3=right,4=jump
    std::string lastTrigger;
    double      lastTriggerTime = -1.0;
    uint32_t    lastTriggerSeq  = 0;
    std::string moveInput;
    int32_t     shootCooldownMs = 0;
    float       viewPitch       = 0.0f;
    float       viewYaw         = 0.0f;
    float       bodyYaw         = 0.0f;
    bool        hasViewAngles   = false;

    bool operator==(FpState const&) const = default;
};

struct ReplayFrame : model::ReplayClock::Frame {
    bool inReplay = false;
    bool paused = false;
    bool catchingUp = false;
    bool exporting = false;
    playback::sdk::CameraMode cameraMode{};
    int64_t recordedPlayerRuntimeId = 0;
    uint64_t seekGeneration = 0;
    bool hasTickAlpha = false;
    int64_t tick = 0;
    double stateSampleTick = 0.0;
    int64_t stateTick = 0;
    int64_t stateTickOffset = 1;
    bool stateBlended = false;
    bool viewingRecordedFirstPerson = false;
    uint64_t serial = 0;
};

struct FpTrigger {
    std::string input;
};

struct FpSound {
    std::string soundId;
    float       volume        = 1.0f;
    float       pitch         = 1.0f;
    uint8_t     category      = 0;
    bool        temporaryBase = false;
};

// Lifecycle (client thread only).
void enable();
void disable();
bool tick(); // Call once per ClientLevelTickEvent. Returns whether replay is active.
void resetWorld();

// Policy queries (thread-safe).
[[nodiscard]] bool available() noexcept;
[[nodiscard]] bool isRecording() noexcept;
[[nodiscard]] bool isReplaying() noexcept;
[[nodiscard]] bool isCatchingUp() noexcept;
[[nodiscard]] bool shouldRenderModHud() noexcept;
[[nodiscard]] bool shouldPlayEffects() noexcept;
[[nodiscard]] bool allowsPlayerInput() noexcept;
[[nodiscard]] bool allowsCameraControl() noexcept;

// True during replay when the camera is in first-person mode attached to the
// recorded local player.
[[nodiscard]] bool isViewingRecordedFirstPerson() noexcept;

// Advances the unified animation timeline clock once per rendered frame on the
// client thread.
void advanceFrameClock(float nativeFrameAlpha);

[[nodiscard]] ReplayFrame currentReplayFrame() noexcept;

// Current animation time in seconds: wall-clock steady time in live gameplay,
// Playback timeline time during replay (freezes on pause, scales with speed).
[[nodiscard]] double animationTimeSeconds() noexcept;

// Delta time in seconds from the most recent advanceFrameClock() step
// (0 when paused or on seek discontinuity).
[[nodiscard]] float frameDtSeconds() noexcept;

// Recording hooks (called during live gameplay; no-op when not recording).
void recordFpState(int64_t liveLocalActorId, FpState const& state, bool tickBoundary = false);
void recordFpTrigger(int64_t liveLocalActorId, FpState const& state, std::string const& input);
void recordLocalSound(
    int64_t                 liveLocalActorId,
    pack::ResourceId const& soundId,
    float                   volume,
    float                   pitch,
    tacz::sound::Category   category,
    bool                    temporaryBase
);

// Frame sampling reads the published snapshot. Integer sampling is client-thread only.
[[nodiscard]] std::optional<FpState> sampleFpState();
[[nodiscard]] std::optional<FpState> sampleFpStateAtTick(int64_t actorRuntimeId, int64_t tick);
[[nodiscard]] std::optional<float> sampleFpWalkDistAtBoundary(int64_t actorRuntimeId, int64_t tick);
[[nodiscard]] std::string_view replayMovementInput(FpState const& state);
[[nodiscard]] std::optional<float> replayAimProgressFor(int64_t actorRuntimeId);

} // namespace tacz::client::playback_compat
