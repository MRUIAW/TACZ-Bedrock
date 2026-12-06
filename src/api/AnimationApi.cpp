#include "tacz/api/client/animation/AnimationController.h"

#include <chrono>
#include <cmath>
#include <exception>
#include <map>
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

// System.nanoTime: the controller's own monotonic clock, in seconds.
double now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

ChannelType toApiChannel(::tacz::animation::ChannelType type) noexcept {
    switch (type) {
    case ::tacz::animation::ChannelType::Translation: return ChannelType::TRANSLATION;
    case ::tacz::animation::ChannelType::Rotation: return ChannelType::ROTATION;
    default: return ChannelType::SCALE;
    }
}

// MathUtil.toQuaternion(pitch, yaw, roll)
std::vector<float> toQuaternion(float pitch, float yaw, float roll) {
    double cy = std::cos(roll * 0.5), sy = std::sin(roll * 0.5);
    double cp = std::cos(yaw * 0.5), sp = std::sin(yaw * 0.5);
    double cr = std::cos(pitch * 0.5), sr = std::sin(pitch * 0.5);
    return {static_cast<float>(cy * cp * sr - sy * sp * cr), static_cast<float>(sy * cp * sr + cy * sp * cr),
        static_cast<float>(sy * cp * cr - cy * sp * sr), static_cast<float>(cy * cp * cr + sy * sp * sr)};
}

// Runs `fn`; the public API never lets an exception out (bad tracks, non-finite numbers...).
template <class Fn>
auto guarded(Fn&& fn, decltype(fn()) fallback) noexcept -> decltype(fn()) {
    try {
        return fn();
    } catch (...) {
        return fallback;
    }
}
template <class Fn>
void guarded(Fn&& fn) noexcept {
    try {
        fn();
    } catch (...) {}
}

} // namespace

struct AnimationController::Impl {
    using ListenerKey = std::pair<std::string, ::tacz::animation::ChannelType>;

    ::tacz::animation::AnimationFile                         file;
    std::unique_ptr<::tacz::animation::Controller>           controller;
    std::shared_ptr<AnimationListenerSupplier>               supplier;
    std::map<ListenerKey, std::shared_ptr<AnimationListener>> listeners;
    DiscreteTrackArray const*                                updatingTrackArray = nullptr;

    Impl(::tacz::animation::AnimationFile animFile, std::shared_ptr<AnimationListenerSupplier> listenerSupplier,
        SoundCallback onSound)
    : file(std::move(animFile)),
      controller(std::make_unique<::tacz::animation::Controller>(file, std::move(onSound))),
      supplier(std::move(listenerSupplier)) {
        controller->setTime(now());
    }

    // ObjectAnimation.applyAnimationListeners, called by AnimationController.run for each new runner.
    void applyListeners(std::string const& animation) {
        if (!supplier) return;
        auto it = file.find(animation);
        if (it == file.end()) return;
        for (auto const& channel : it->second.channels) {
            auto listener = supplier->supplyListeners(channel.bone, toApiChannel(channel.type));
            // ObjectAnimationChannel.addListener rejects a listener of another channel type.
            if (listener && listener->getType() != toApiChannel(channel.type)) listener = nullptr;
            if (listener) listeners[{channel.bone, channel.type}] = std::move(listener);
        }
    }

    // ObjectAnimationChannel.update / ObjectAnimationRunner.updateTransition: one push per runner.
    void push(::tacz::animation::Pose const& values, bool blend, bool transition) {
        if (listeners.empty()) return;
        for (auto const& [bone, pose] : values) {
            for (auto type : {::tacz::animation::ChannelType::Translation, ::tacz::animation::ChannelType::Rotation,
                     ::tacz::animation::ChannelType::Scale}) {
                auto const& v = type == ::tacz::animation::ChannelType::Translation ? pose.translation
                              : type == ::tacz::animation::ChannelType::Rotation    ? pose.rotation
                                                                                    : pose.scale;
                if (!v) continue;
                auto it = listeners.find({bone, type});
                if (it == listeners.end()) continue;
                std::vector<float> out = transition && type == ::tacz::animation::ChannelType::Rotation
                                           ? toQuaternion(v->x, v->y, v->z)
                                           : std::vector<float>{v->x, v->y, v->z};
                it->second->update(out, blend);
            }
        }
    }
};

AnimationController::AnimationController(std::unique_ptr<Impl> impl) noexcept : mImpl(std::move(impl)) {}
AnimationController::~AnimationController()                                                = default;
AnimationController::AnimationController(AnimationController&&) noexcept                   = default;
AnimationController& AnimationController::operator=(AnimationController&&) noexcept        = default;

int AnimationController::addTrackLine() {
    if (!mImpl || !mImpl->controller) return -1;
    return guarded([&] { return mImpl->controller->addTrackLine(); }, -1);
}

void AnimationController::ensureTrackLineSize(int size) {
    if (mImpl && mImpl->controller) guarded([&] { mImpl->controller->ensureTrackLineSize(size); });
}

int AnimationController::getTrackLineSize() const {
    return (mImpl && mImpl->controller) ? mImpl->controller->getTrackLineSize() : 0;
}

int AnimationController::assignNewTrack(int line) {
    if (!mImpl || !mImpl->controller) return -1;
    return guarded([&] { return mImpl->controller->assignNewTrack(line); }, -1);
}

int AnimationController::findIdleTrack(int line, bool interruptHolding) {
    if (!mImpl || !mImpl->controller) return -1;
    return guarded([&] { return mImpl->controller->findIdleTrack(line, interruptHolding); }, -1);
}

void AnimationController::ensureTracksAmount(int line, int amount) {
    if (mImpl && mImpl->controller) guarded([&] { mImpl->controller->ensureTracksAmount(line, amount); });
}

int AnimationController::getTrack(int line, int index) const {
    return (mImpl && mImpl->controller) ? mImpl->controller->getTrack(line, index) : -1;
}

int AnimationController::getAsSingletonTrack(int line) {
    if (!mImpl || !mImpl->controller) return -1;
    return guarded([&] { return mImpl->controller->getAsSingletonTrack(line); }, -1);
}

void AnimationController::runAnimation(
    std::string const& animationName,
    int                track,
    bool               blending,
    PlayType           playType,
    float              transitionSeconds
) {
    if (!mImpl || !mImpl->controller) return;
    guarded([&] {
        // AnimationController.run: the new runner starts now.
        mImpl->controller->setTime(now());
        mImpl->controller->runAnimation(animationName, track, blending, toInternalPlayType(playType), transitionSeconds);
        mImpl->applyListeners(animationName);
    });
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
    if (!mImpl || !mImpl->controller) return;
    guarded([&] {
        mImpl->controller->setTime(now());
        mImpl->controller->resumeAnimation(track);
    });
}

void AnimationController::setAnimationProgress(int track, float progress, bool normalized) {
    if (mImpl && mImpl->controller) {
        guarded([&] { mImpl->controller->setAnimationProgress(track, progress, normalized); });
    }
}

void AnimationController::adjustAnimationProgress(int track, float progress, bool normalized) {
    if (mImpl && mImpl->controller) {
        guarded([&] { mImpl->controller->adjustAnimationProgress(track, progress, normalized); });
    }
}

bool AnimationController::hasAnimationPrototype(std::string const& name) const {
    return (mImpl && mImpl->controller) ? mImpl->controller->hasAnimationPrototype(name) : false;
}

void AnimationController::setUpdatingTrackArray(DiscreteTrackArray const* array) {
    if (mImpl) mImpl->updatingTrackArray = array;
}

DiscreteTrackArray const* AnimationController::getUpdatingTrackArray() const {
    return mImpl ? mImpl->updatingTrackArray : nullptr;
}

bool AnimationController::isTrackIdle(int track, bool interruptHolding) const {
    return (mImpl && mImpl->controller) ? mImpl->controller->idle(track, interruptHolding) : true;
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
    out.exists        = info.exists;
    return out;
}

std::vector<BonePoseEntry> AnimationController::update() {
    if (!mImpl || !mImpl->controller) return {};
    auto* impl = mImpl.get();
    return guarded(
        [&] {
            std::vector<int>        order;
            std::vector<int> const* orderPtr = nullptr;
            if (impl->updatingTrackArray) {
                order    = impl->updatingTrackArray->tracks();
                orderPtr = &order;
            }
            auto hook = [impl](auto const& values, bool blend, bool transition) { impl->push(values, blend, transition); };
            return convertPose(impl->controller->update(now(), hook, orderPtr));
        },
        std::vector<BonePoseEntry>{}
    );
}

void AnimationController::updateSoundOnly() {
    if (!mImpl || !mImpl->controller) return;
    guarded([&] {
        std::vector<int> order(static_cast<size_t>(mImpl->controller->getTrackCount()));
        for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
        (void)mImpl->controller->update(now(), {}, &order);
    });
}

void AnimationController::clear() {
    if (mImpl && mImpl->controller) mImpl->controller->clear();
}

std::unique_ptr<AnimationController> Animations::createControllerFromJson(
    std::string_view                           animationJson,
    std::shared_ptr<AnimationListenerSupplier> listeners,
    AnimationController::SoundCallback         onSound
) {
    auto parsed = nlohmann::json::parse(animationJson.begin(), animationJson.end(), nullptr, false);
    if (parsed.is_discarded()) return nullptr;
    try {
        auto animFile = ::tacz::animation::parseAnimationFile(parsed);
        auto impl = std::make_unique<AnimationController::Impl>(std::move(animFile), std::move(listeners), std::move(onSound));
        return std::unique_ptr<AnimationController>(new AnimationController(std::move(impl)));
    } catch (std::exception const&) {
        return nullptr; // e.g. no "animations" object
    }
}

void Animations::triggerLocalGunAnimation(std::string const& input) {
#ifdef TACZ_CLIENT
    ::tacz::client::anim::triggerInput(input);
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
