#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "tacz/api/client/animation/AnimationController.h"
#include "tacz/api/client/animation/AnimationListener.h"
#include "tacz/api/client/animation/DiscreteTrackArray.h"

namespace tacz::api::client::animation::statemachine {

// Mirrors com.tacz.guns.api.client.animation.statemachine.TrackArrayMismatchException.
class TrackArrayMismatchException : public std::runtime_error {
public:
    TrackArrayMismatchException() : std::runtime_error("track array mismatch") {}
    explicit TrackArrayMismatchException(std::string const& msg) : std::runtime_error(msg) {}
};

class AnimationStateContext;

// The part of AnimationStateMachine<T> that does not depend on T (Java's AnimationStateMachine<?>).
class AnimationStateMachineBase {
public:
    explicit AnimationStateMachineBase(AnimationController& animationController) noexcept
    : mAnimationController(&animationController) {}
    AnimationStateMachineBase(AnimationStateMachineBase const&)            = delete;
    AnimationStateMachineBase& operator=(AnimationStateMachineBase const&) = delete;
    virtual ~AnimationStateMachineBase();

    virtual void trigger(std::string const& condition) = 0;

    [[nodiscard]] AnimationController& getAnimationController() const noexcept { return *mAnimationController; }

protected:
    friend class AnimationStateContext;
    AnimationStateContext* mContext = nullptr;

private:
    AnimationController* mAnimationController;
};

// Mirrors com.tacz.guns.api.client.animation.statemachine.AnimationStateContext.
// It owns its DiscreteTrackArray; binding it to a state machine hands that array to the machine's
// AnimationController (setUpdatingTrackArray). Methods that need the machine throw std::logic_error
// when the context is not bound, and the track methods throw TrackArrayMismatchException when the
// controller is updating another array, as in Java.
class AnimationStateContext {
public:
    AnimationStateContext() = default;
    AnimationStateContext(AnimationStateContext const&)            = delete;
    AnimationStateContext& operator=(AnimationStateContext const&) = delete;
    virtual ~AnimationStateContext() {
        if (mStateMachine) {
            mStateMachine->mContext = nullptr;
            setStateMachine(nullptr);
        }
    }

    [[nodiscard]] AnimationStateMachineBase* getStateMachine() const noexcept { return mStateMachine; }
    [[nodiscard]] DiscreteTrackArray&        getTrackArray() noexcept { return mTrackArray; }
    [[nodiscard]] DiscreteTrackArray const&  getTrackArray() const noexcept { return mTrackArray; }

    int addTrackLine() {
        checkTrackArray();
        return mTrackArray.addTrackLine();
    }
    void ensureTrackLineSize(int size) {
        checkTrackArray();
        mTrackArray.ensureCapacity(size);
    }
    [[nodiscard]] int getTrackLineSize() const {
        checkTrackArray();
        return mTrackArray.getTrackLineSize();
    }
    int assignNewTrack(int index) {
        checkTrackArray();
        return mTrackArray.assignNewTrack(index);
    }
    int findIdleTrack(int index, bool interruptHolding) {
        auto& stateMachine = checkStateMachine();
        checkTrackArray();
        auto& controller = stateMachine.getAnimationController();
        for (int track : mTrackArray.getByIndex(index)) {
            if (controller.isTrackIdle(track, interruptHolding)) return track;
        }
        return mTrackArray.assignNewTrack(index);
    }
    void ensureTracksAmount(int index, int amount) {
        checkTrackArray();
        mTrackArray.ensureTrackAmount(index, amount);
    }
    [[nodiscard]] int getTrack(int trackLineIndex, int trackIndex) const {
        checkTrackArray();
        if (trackLineIndex < 0 || trackLineIndex >= mTrackArray.getTrackLineSize()) return -1;
        auto const& tracks = mTrackArray.getByIndex(trackLineIndex);
        if (trackIndex < 0 || trackIndex >= static_cast<int>(tracks.size())) return -1;
        return tracks[trackIndex];
    }
    int getAsSingletonTrack(int index) {
        checkTrackArray();
        auto const& tracks = mTrackArray.getByIndex(index);
        return tracks.empty() ? mTrackArray.assignNewTrack(index) : tracks.front();
    }

    // `playType` is the ObjectAnimation.PlayType ordinal; throws std::out_of_range for another value.
    void runAnimation(std::string const& name, int track, bool blending, int playType, float transitionTime) {
        auto& stateMachine = checkStateMachine();
        if (playType < 0 || playType > static_cast<int>(PlayType::LOOP)) throw std::out_of_range("play type");
        stateMachine.getAnimationController()
            .runAnimation(name, track, blending, static_cast<PlayType>(playType), transitionTime);
    }
    void stopAnimation(int track) { checkStateMachine().getAnimationController().stopAnimation(track); }
    void holdAnimation(int track) { checkStateMachine().getAnimationController().holdAnimation(track); }
    void pauseAnimation(int track) { checkStateMachine().getAnimationController().pauseAnimation(track); }
    void resumeAnimation(int track) { checkStateMachine().getAnimationController().resumeAnimation(track); }
    void setAnimationProgress(int track, float progress, bool normalization) {
        checkStateMachine().getAnimationController().setAnimationProgress(track, progress, normalization);
    }
    void adjustAnimationProgress(int track, float progress, bool normalization) {
        checkStateMachine().getAnimationController().adjustAnimationProgress(track, progress, normalization);
    }
    // isHolding / isStopped / isPause look at the transition target while the track is transitioning.
    [[nodiscard]] bool isHolding(int track) const {
        auto status = checkStateMachine().getAnimationController().getTrackStatus(track);
        return status.exists && status.holding;
    }
    [[nodiscard]] bool isStopped(int track) const {
        auto status = checkStateMachine().getAnimationController().getTrackStatus(track);
        return !status.exists || status.stopped;
    }
    // Java returns !isPausing() here (true while the animation is NOT paused); kept as is.
    [[nodiscard]] bool isPause(int track) const {
        auto status = checkStateMachine().getAnimationController().getTrackStatus(track);
        return status.exists && !status.pausing;
    }
    [[nodiscard]] bool hasAnimationPrototype(std::string const& name) const {
        return checkStateMachine().getAnimationController().hasAnimationPrototype(name);
    }
    void trigger(std::string const& input) { checkStateMachine().trigger(input); }

    [[nodiscard]] bool shouldHideCrossHair() const noexcept { return mShouldHideCrossHair; }
    void               setShouldHideCrossHair(bool shouldHideCrossHair) noexcept {
        mShouldHideCrossHair = shouldHideCrossHair;
    }

private:
    template <typename>
    friend class AnimationStateMachine;
    friend class AnimationStateMachineBase;

    void setStateMachine(AnimationStateMachineBase* stateMachine) {
        if (mStateMachine) mStateMachine->getAnimationController().setUpdatingTrackArray(nullptr);
        if (stateMachine) stateMachine->getAnimationController().setUpdatingTrackArray(&mTrackArray);
        mStateMachine = stateMachine;
    }
    void checkTrackArray() const {
        if (mStateMachine && mStateMachine->getAnimationController().getUpdatingTrackArray() != &mTrackArray) {
            throw TrackArrayMismatchException();
        }
    }
    [[nodiscard]] AnimationStateMachineBase& checkStateMachine() const {
        if (!mStateMachine) throw std::logic_error("This context has not been bound to a state machine.");
        return *mStateMachine;
    }

    bool                       mShouldHideCrossHair = false;
    AnimationStateMachineBase* mStateMachine        = nullptr;
    DiscreteTrackArray         mTrackArray;
};

inline AnimationStateMachineBase::~AnimationStateMachineBase() {
    if (mContext) {
        mContext->setStateMachine(nullptr);
        mContext = nullptr;
    }
}

// Mirrors com.tacz.guns.api.client.animation.statemachine.AnimationState<T>.
template <typename ContextT>
class AnimationState {
public:
    virtual ~AnimationState() = default;

    virtual void update(ContextT& context) { (void)context; }
    virtual void entryAction(ContextT& context) { (void)context; }
    virtual void exitAction(ContextT& context) { (void)context; }

    [[nodiscard]] virtual std::shared_ptr<AnimationState<ContextT>> transition(
        ContextT&          context,
        std::string const& condition
    ) {
        (void)context;
        (void)condition;
        return nullptr;
    }
};

// Mirrors com.tacz.guns.api.client.animation.statemachine.AnimationStateMachine<T>.
// The controller and the bound context must outlive the machine's use of them; destroying either
// side unbinds it.
template <typename ContextT>
class AnimationStateMachine : public AnimationStateMachineBase {
public:
    using StatePtr       = std::shared_ptr<AnimationState<ContextT>>;
    using StatesSupplier = std::function<std::vector<StatePtr>()>;

    explicit AnimationStateMachine(AnimationController& animationController) noexcept
    : AnimationStateMachineBase(animationController) {}

    // Updates the current states, then AnimationController::update().
    void update() {
        updateStates();
        (void)getAnimationController().update();
    }

    // Updates the current states, then AnimationController::updateSoundOnly().
    void visualUpdate() {
        updateStates();
        getAnimationController().updateSoundOnly();
    }

    void trigger(std::string const& condition) override {
        auto* context = getContext();
        if (!context || !mInitialized) return;
        for (auto& state : mCurrentStates) {
            auto next = state->transition(*context, condition);
            if (next) {
                state->exitAction(*context);
                state = std::move(next);
                state->entryAction(*context);
            }
        }
    }

    // Throws std::logic_error if there is no context or the machine is already initialized.
    // The states come from a fresh call to the states supplier.
    void initialize() {
        auto* context = getContext();
        if (!context) throw std::logic_error("Context must not be null before initialization");
        if (mInitialized) throw std::logic_error("State machine is already initialized");
        mCurrentStates.clear();
        mInitialized = true;
        if (!mStatesSupplier) return;
        for (auto& state : mStatesSupplier()) {
            if (!state) continue;
            mCurrentStates.push_back(state);
            state->entryAction(*context);
        }
    }

    // Throws std::logic_error if there is no context or the machine is not initialized.
    void exit() {
        auto* context = getContext();
        if (!context) throw std::logic_error("Context has not been initialized");
        if (!mInitialized) throw std::logic_error("State machine has not been initialized");
        for (auto& state : mCurrentStates) state->exitAction(*context);
        mCurrentStates.clear();
        mInitialized = false;
    }

    // GunTime.nowMillis() + keepTime. GunTime here is a steady clock in milliseconds, which never
    // restarts, so the GunTime epoch check of getExitingTime always passes.
    void setExitingTime(int64_t keepTime) noexcept { mExitingTime = nowMillis() + keepTime; }
    [[nodiscard]] int64_t getExitingTime() const noexcept { return mExitingTime; }

    [[nodiscard]] bool isInitialized() const noexcept { return mInitialized; }
    [[nodiscard]] ContextT* getContext() const noexcept { return static_cast<ContextT*>(mContext); }
    [[nodiscard]] std::vector<StatePtr> const& getCurrentStates() const noexcept { return mCurrentStates; }

    void processContextIfExist(std::function<void(ContextT&)> const& consumer) {
        if (auto* context = getContext()) consumer(*context);
    }

    // Throws std::logic_error if the context is bound to another machine, or this machine is
    // initialized (call exit() first). The previous context is unbound.
    void setContext(ContextT& context) {
        auto* stateMachine = context.getStateMachine();
        if (stateMachine && stateMachine != this) throw std::logic_error("Context is already used");
        if (mInitialized) throw std::logic_error("State machine is already initialized, call exit() first");
        if (mContext) mContext->setStateMachine(nullptr);
        context.setStateMachine(this);
        mContext = &context;
    }

    void setStatesSupplier(StatesSupplier statesSupplier) { mStatesSupplier = std::move(statesSupplier); }

    // The clock behind setExitingTime, in milliseconds.
    [[nodiscard]] static int64_t nowMillis() noexcept {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }

private:
    void updateStates() {
        auto* context = getContext();
        if (!context || !mInitialized) return;
        for (auto& state : mCurrentStates) state->update(*context);
    }

    std::vector<StatePtr> mCurrentStates;
    bool                  mInitialized = false;
    StatesSupplier        mStatesSupplier;
    int64_t               mExitingTime = -1;
};

} // namespace tacz::api::client::animation::statemachine
