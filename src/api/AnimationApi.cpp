#include "tacz/api/client/animation/AnimationController.h"

#include <memory>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "model/Animation.h"
#include "model/AnimationController.h"

#ifdef TACZ_CLIENT
#include "client/animation/GunAnimation.h"
#endif

namespace tacz::api::client::animation {

namespace {

::tacz::animation::PlayType toInternalPlayType(PlayType type) noexcept {
    switch (type) {
    case PlayType::LOOP:
        return ::tacz::animation::PlayType::Loop;
    case PlayType::PLAY_ONCE_HOLD:
        return ::tacz::animation::PlayType::Hold;
    case PlayType::PLAY_ONCE_STOP:
    default:
        return ::tacz::animation::PlayType::Stop;
    }
}

std::vector<BonePoseEntry> convertPose(::tacz::animation::Pose const& pose) {
    std::vector<BonePoseEntry> out;
    out.reserve(pose.size());
    for (auto const& [name, bp] : pose) {
        BonePoseEntry entry;
        entry.boneName = name;
        if (bp.translation) {
            entry.pose.translation = {bp.translation->x, bp.translation->y, bp.translation->z};
        }
        if (bp.rotation) {
            entry.pose.rotation = {bp.rotation->x, bp.rotation->y, bp.rotation->z};
        }
        if (bp.scale) {
            entry.pose.scale = {bp.scale->x, bp.scale->y, bp.scale->z};
        }
        out.push_back(std::move(entry));
    }
    return out;
}

} // namespace

struct AnimationController::Impl {
    ::tacz::animation::AnimationFile               file;
    std::unique_ptr<::tacz::animation::Controller> controller;

    Impl(::tacz::animation::AnimationFile animFile, SoundCallback onSound)
    : file(std::move(animFile)),
      controller(std::make_unique<::tacz::animation::Controller>(file, std::move(onSound))) {}
};

AnimationController::AnimationController(std::unique_ptr<Impl> impl) noexcept : mImpl(std::move(impl)) {}
AnimationController::~AnimationController()                                                = default;
AnimationController::AnimationController(AnimationController&&) noexcept                   = default;
AnimationController& AnimationController::operator=(AnimationController&&) noexcept        = default;

void AnimationController::setTime(double seconds) {
    if (mImpl && mImpl->controller) mImpl->controller->setTime(seconds);
}

int AnimationController::addTrackLine() {
    return (mImpl && mImpl->controller) ? mImpl->controller->addTrackLine() : -1;
}

void AnimationController::ensureTrackLineSize(int size) {
    if (mImpl && mImpl->controller) mImpl->controller->ensureTrackLineSize(size);
}

int AnimationController::getTrackLineSize() const {
    return (mImpl && mImpl->controller) ? mImpl->controller->getTrackLineSize() : 0;
}

int AnimationController::assignNewTrack(int line) {
    return (mImpl && mImpl->controller) ? mImpl->controller->assignNewTrack(line) : -1;
}

int AnimationController::findIdleTrack(int line, bool interruptHolding) {
    return (mImpl && mImpl->controller) ? mImpl->controller->findIdleTrack(line, interruptHolding) : -1;
}

void AnimationController::ensureTracksAmount(int line, int amount) {
    if (mImpl && mImpl->controller) mImpl->controller->ensureTracksAmount(line, amount);
}

int AnimationController::getTrack(int line, int index) const {
    return (mImpl && mImpl->controller) ? mImpl->controller->getTrack(line, index) : -1;
}

int AnimationController::getAsSingletonTrack(int line) {
    return (mImpl && mImpl->controller) ? mImpl->controller->getAsSingletonTrack(line) : -1;
}

void AnimationController::runAnimation(
    std::string const& animationName,
    int                track,
    bool               blending,
    PlayType           playType,
    float              transitionSeconds
) {
    if (mImpl && mImpl->controller) {
        mImpl->controller->runAnimation(
            animationName,
            track,
            blending,
            toInternalPlayType(playType),
            transitionSeconds
        );
    }
}

void AnimationController::stopAnimation(int track) {
    if (mImpl && mImpl->controller) mImpl->controller->stopAnimation(track);
}

void AnimationController::holdAnimation(int track) {
    if (mImpl && mImpl->controller) mImpl->controller->holdAnimation(track);
}

void AnimationController::pauseAnimation(int track) {
    if (mImpl && mImpl->controller) mImpl->controller->pauseAnimation(track);
}

void AnimationController::resumeAnimation(int track) {
    if (mImpl && mImpl->controller) mImpl->controller->resumeAnimation(track);
}

void AnimationController::setAnimationProgress(int track, float progress, bool normalized) {
    if (mImpl && mImpl->controller) mImpl->controller->setAnimationProgress(track, progress, normalized);
}

void AnimationController::adjustAnimationProgress(int track, float progress, bool normalized) {
    if (mImpl && mImpl->controller) mImpl->controller->adjustAnimationProgress(track, progress, normalized);
}

bool AnimationController::hasAnimationPrototype(std::string const& name) const {
    return (mImpl && mImpl->controller) ? mImpl->controller->hasAnimationPrototype(name) : false;
}

TrackStatus AnimationController::getTrackStatus(int track) const {
    TrackStatus out;
    if (!mImpl || !mImpl->controller) return out;
    auto info         = mImpl->controller->info(track);
    out.animationName = std::move(info.name);
    out.progress      = info.progress;
    out.holding       = info.holding;
    out.stopped       = info.stopped;
    out.pausing       = info.pausing;
    out.transitioning = info.transitioning;
    return out;
}

std::vector<BonePoseEntry> AnimationController::update(double seconds) {
    if (!mImpl || !mImpl->controller) return {};
    return convertPose(mImpl->controller->update(seconds));
}

void AnimationController::clear() {
    if (mImpl && mImpl->controller) mImpl->controller->clear();
}

std::unique_ptr<AnimationController> Animations::createControllerFromJson(
    std::string_view                   animationJson,
    AnimationController::SoundCallback onSound
) {
    auto parsed = nlohmann::json::parse(animationJson.begin(), animationJson.end(), nullptr, false);
    if (parsed.is_discarded()) return nullptr;
    auto animFile = ::tacz::animation::parseAnimationFile(parsed);
    auto impl     = std::make_unique<AnimationController::Impl>(std::move(animFile), std::move(onSound));
    return std::unique_ptr<AnimationController>(new AnimationController(std::move(impl)));
}

void Animations::triggerLocalGunAnimation(std::string const& input) {
#ifdef TACZ_CLIENT
    ::tacz::client::anim::replayTrigger(input);
#else
    (void)input;
#endif
}

bool Animations::hasLocalGunStateMachine() {
#ifdef TACZ_CLIENT
    return ::tacz::client::anim::hasStateMachine();
#else
    return false;
#endif
}

LocalGunAnimationSnapshot Animations::getLocalGunAnimationSnapshot() {
    LocalGunAnimationSnapshot out;
#ifdef TACZ_CLIENT
    auto snap         = ::tacz::client::anim::snapshot();
    out.frame         = snap.frame;
    out.puttingAway   = snap.puttingAway;
    out.hideCrosshair = snap.hideCrosshair;
    out.cameraAllowed = snap.cameraAllowed;
    out.cameraAim     = snap.cameraAim;
    out.cameraZoom    = snap.cameraZoom;
    out.ammoCount     = snap.ammoCount;
    if (snap.gun) {
        out.gunId = ResourceLocation{snap.gun->ns, snap.gun->path};
    }
    out.bonePoses = convertPose(snap.pose);
#endif
    return out;
}

} // namespace tacz::api::client::animation
