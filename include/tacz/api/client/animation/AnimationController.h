#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/client/animation/AnimationListener.h"

namespace tacz::api::client::animation {

// Mirrors com.tacz.guns.api.client.animation.AnimationController + DiscreteTrackArray.
// Wraps TaCZ's multi-track skeletal animation controller with a stable ABI.
class AnimationController {
public:
    using SoundCallback = std::function<void(std::string const& animation, double fromSec, double toSec)>;

    TACZ_API ~AnimationController();
    AnimationController(AnimationController const&)            = delete;
    AnimationController& operator=(AnimationController const&) = delete;
    TACZ_API AnimationController(AnimationController&&) noexcept;
    TACZ_API AnimationController& operator=(AnimationController&&) noexcept;

    TACZ_API void setTime(double seconds);

    TACZ_API int               addTrackLine();
    TACZ_API void              ensureTrackLineSize(int size);
    [[nodiscard]] TACZ_API int getTrackLineSize() const;

    TACZ_API int               assignNewTrack(int line);
    TACZ_API int               findIdleTrack(int line, bool interruptHolding);
    TACZ_API void              ensureTracksAmount(int line, int amount);
    [[nodiscard]] TACZ_API int getTrack(int line, int index) const;
    TACZ_API int               getAsSingletonTrack(int line);

    TACZ_API void runAnimation(
        std::string const& animationName,
        int                track,
        bool               blending,
        PlayType           playType,
        float              transitionSeconds = 0.0f
    );
    TACZ_API void stopAnimation(int track);
    TACZ_API void holdAnimation(int track);
    TACZ_API void pauseAnimation(int track);
    TACZ_API void resumeAnimation(int track);
    TACZ_API void setAnimationProgress(int track, float progress, bool normalized);
    TACZ_API void adjustAnimationProgress(int track, float progress, bool normalized);

    [[nodiscard]] TACZ_API bool                       hasAnimationPrototype(std::string const& name) const;
    [[nodiscard]] TACZ_API TrackStatus                getTrackStatus(int track) const;
    [[nodiscard]] TACZ_API std::vector<BonePoseEntry> update(double seconds);
    TACZ_API void                                     clear();

private:
    friend class Animations;
    struct Impl;
    std::unique_ptr<Impl> mImpl;
    explicit AnimationController(std::unique_ptr<Impl> impl) noexcept;
};

// Snapshot of the client local player's active first-person gun animation state.
struct LocalGunAnimationSnapshot {
    uint64_t                        frame         = 0;
    std::optional<ResourceLocation> gunId;
    bool                            puttingAway   = false;
    bool                            hideCrosshair = false;
    bool                            cameraAllowed = false;
    float                           cameraAim     = 0.0f;
    float                           cameraZoom    = 1.0f;
    int                             ammoCount     = 0;
    std::vector<BonePoseEntry>      bonePoses;
};

// Mirrors com.tacz.guns.api.client.animation.Animations.
class Animations {
public:
    // Creates a standalone multi-track AnimationController from Bedrock/TaCZ animation JSON text.
    [[nodiscard]] TACZ_API static std::unique_ptr<AnimationController> createControllerFromJson(
        std::string_view                   animationJson,
        AnimationController::SoundCallback onSound = {}
    );

    // Sends a raw state-machine input trigger (e.g. "shoot", "reload", "inspect") to the local player's gun animator.
    TACZ_API static void triggerLocalGunAnimation(std::string const& input);

    // Returns true if the local client currently holds an active gun animation state machine.
    [[nodiscard]] TACZ_API static bool hasLocalGunStateMachine();

    // Captures a thread-safe snapshot of the local client's current first-person gun animation pose.
    [[nodiscard]] TACZ_API static LocalGunAnimationSnapshot getLocalGunAnimationSnapshot();
};

} // namespace tacz::api::client::animation
