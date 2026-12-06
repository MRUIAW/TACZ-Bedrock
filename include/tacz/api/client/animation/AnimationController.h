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
#include "tacz/api/client/animation/DiscreteTrackArray.h"

namespace tacz::api::client::animation {

// Mirrors com.tacz.guns.api.client.animation.AnimationController + DiscreteTrackArray.
// Wraps TaCZ's multi-track skeletal animation controller with a stable ABI.
// Like Java it runs on its own monotonic clock (System.nanoTime): runAnimation and resumeAnimation
// start from "now", and update() advances every track to "now".
// Invalid arguments (unknown line/track, non-finite numbers) are ignored instead of throwing.
// The track-line methods (addTrackLine ... getAsSingletonTrack) are a TaCZ extension backed by a
// track array built into the controller. A statemachine::AnimationStateContext brings its own
// DiscreteTrackArray instead, as in Java; do not mix the two on one controller.
class AnimationController {
public:
    using SoundCallback = std::function<void(std::string const& animation, double fromSec, double toSec)>;

    TACZ_API ~AnimationController();
    AnimationController(AnimationController const&)            = delete;
    AnimationController& operator=(AnimationController const&) = delete;
    TACZ_API AnimationController(AnimationController&&) noexcept;
    TACZ_API AnimationController& operator=(AnimationController&&) noexcept;

    TACZ_API int               addTrackLine();
    TACZ_API void              ensureTrackLineSize(int size);
    [[nodiscard]] TACZ_API int getTrackLineSize() const;

    TACZ_API int               assignNewTrack(int line);
    TACZ_API int               findIdleTrack(int line, bool interruptHolding);
    TACZ_API void              ensureTracksAmount(int line, int amount);
    [[nodiscard]] TACZ_API int getTrack(int line, int index) const;
    TACZ_API int               getAsSingletonTrack(int line);

    // AnimationController.setUpdatingTrackArray: when set, update() advances exactly these tracks in
    // the array's order instead of the built-in track lines. The array must outlive the binding.
    TACZ_API void                                   setUpdatingTrackArray(DiscreteTrackArray const* array);
    [[nodiscard]] TACZ_API DiscreteTrackArray const* getUpdatingTrackArray() const;

    // Any track number >= 0 may be used, as in Java; the controller grows its runner list on demand.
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
    [[nodiscard]] TACZ_API TrackStatus getTrackStatus(int track) const;
    // True when the track has no runner, its runner is stopped, or (interruptHolding) holding;
    // the test AnimationStateContext.findIdleTrack makes on AnimationController.getAnimation(track).
    [[nodiscard]] TACZ_API bool isTrackIdle(int track, bool interruptHolding) const;
    // AnimationController.update: advances the tracks line by line, pushes each track's values to the
    // AnimationListeners (rotation is Euler radians, or a quaternion [x, y, z, w] while a track is
    // transitioning, as in Java) and plays sound keys. Also returns the composed pose (TaCZ extension).
    TACZ_API std::vector<BonePoseEntry> update();
    // AnimationController.updateSoundOnly: advances every track (in track number order, ignoring the
    // updating track array, as in Java) and plays sound keys, no listener updates.
    TACZ_API void updateSoundOnly();
    TACZ_API void clear();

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
    // `listeners` plays the role of Java's AnimationListenerSupplier: each runAnimation asks it for a
    // listener per channel of the started animation (nullptr = none). Returns nullptr when the JSON is
    // not valid or has no "animations" object.
    [[nodiscard]] TACZ_API static std::unique_ptr<AnimationController> createControllerFromJson(
        std::string_view                           animationJson,
        std::shared_ptr<AnimationListenerSupplier> listeners = {},
        AnimationController::SoundCallback         onSound   = {}
    );

    // Sends a raw state-machine input trigger (e.g. "shoot", "reload", "inspect") to the local player's gun animator.
    TACZ_API static void triggerLocalGunAnimation(std::string const& input);

    // Returns true if the local client currently holds an active gun animation state machine.
    [[nodiscard]] TACZ_API static bool hasLocalGunStateMachine();

    // Captures a thread-safe snapshot of the local client's current first-person gun animation pose.
    [[nodiscard]] TACZ_API static LocalGunAnimationSnapshot getLocalGunAnimationSnapshot();
};

} // namespace tacz::api::client::animation
