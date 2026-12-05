#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "pack/ResourceId.h"
#include "sound/SoundConcurrency.h"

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

    bool operator==(FpState const&) const = default;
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
void tick(); // Call once per ClientLevelTickEvent on the client thread.

// Policy queries (pure read-only, lock-free, thread-safe).
[[nodiscard]] bool available() noexcept;
[[nodiscard]] bool isRecording() noexcept;
[[nodiscard]] bool isReplaying() noexcept;
[[nodiscard]] bool isReplayPaused() noexcept;
[[nodiscard]] bool isCatchingUp() noexcept;
[[nodiscard]] bool shouldRenderModHud() noexcept;
[[nodiscard]] bool shouldPlayEffects() noexcept;
[[nodiscard]] bool allowsPlayerInput() noexcept;
[[nodiscard]] bool allowsCameraControl() noexcept;

// True during replay when the camera is in first-person mode attached to the
// recorded local player.
[[nodiscard]] bool isViewingRecordedFirstPerson() noexcept;

// Runtime ID of the recorded local player during replay (0 when not replaying).
[[nodiscard]] int64_t recordedPlayerRuntimeId() noexcept;

// Advances the unified animation timeline clock once per rendered frame on the
// client thread.
void advanceFrameClock(float nativeFrameAlpha);

// Smooth [0, 1] sub-tick interpolation fraction for Playback replay sampling.
[[nodiscard]] float replayFrameAlpha() noexcept;

// Current animation time in seconds: wall-clock steady time in live gameplay,
// Playback timeline time during replay (freezes on pause, scales with speed).
[[nodiscard]] double animationTimeSeconds() noexcept;

// Delta time in seconds from the most recent advanceFrameClock() step
// (0 when paused or on seek discontinuity).
[[nodiscard]] float frameDtSeconds() noexcept;

// Recording hooks (called during live gameplay; no-op when not recording).
void recordFpState(int64_t liveLocalActorId, FpState const& state);
void recordFpTrigger(int64_t liveLocalActorId, std::string const& input);
void clearRecordedTrigger() noexcept;
void recordLocalSound(
    int64_t                 liveLocalActorId,
    pack::ResourceId const& soundId,
    float                   volume,
    float                   pitch,
    tacz::sound::Category   category,
    bool                    temporaryBase
);

// Replay sampling (called on the client thread during replay).
[[nodiscard]] std::optional<FpState> sampleFpState(float frameAlpha);

} // namespace tacz::client::playback_compat
