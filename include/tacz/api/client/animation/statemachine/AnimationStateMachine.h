#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "tacz/api/client/animation/AnimationListener.h"

namespace tacz::api::client::animation::statemachine {

// Mirrors com.tacz.guns.api.client.animation.statemachine.AnimationStateContext.
class AnimationStateContext {
public:
    virtual ~AnimationStateContext() = default;

    [[nodiscard]] int64_t getCurrentTimestamp() const noexcept { return mTimestampMs; }
    void                  setCurrentTimestamp(int64_t timestampMs) noexcept { mTimestampMs = timestampMs; }

private:
    int64_t mTimestampMs = 0;
};

// Mirrors com.tacz.guns.api.client.animation.statemachine.AnimationState<T>.
template <typename ContextT>
class AnimationState {
public:
    virtual ~AnimationState() = default;

    virtual void update(ContextT& context) {}
    virtual void entryAction(ContextT& context) {}
    virtual void exitAction(ContextT& context) {}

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
template <typename ContextT>
class AnimationStateMachine {
public:
    using StatePtr = std::shared_ptr<AnimationState<ContextT>>;

    virtual ~AnimationStateMachine() = default;

    void setContext(ContextT* context) noexcept { mContext = context; }
    [[nodiscard]] ContextT* getContext() const noexcept { return mContext; }

    void setInitialStates(std::vector<StatePtr> states) { mInitialStates = std::move(states); }

    void initialize() {
        if (mInitialized || !mContext) return;
        mCurrentStates = mInitialStates;
        for (auto& state : mCurrentStates) {
            if (state) state->entryAction(*mContext);
        }
        mInitialized = true;
    }

    void update() {
        if (!mInitialized || !mContext) return;
        for (auto& state : mCurrentStates) {
            if (state) state->update(*mContext);
        }
    }

    void trigger(std::string const& condition) {
        if (!mInitialized || !mContext) return;
        for (auto& state : mCurrentStates) {
            if (!state) continue;
            if (auto next = state->transition(*mContext, condition)) {
                state->exitAction(*mContext);
                state = std::move(next);
                state->entryAction(*mContext);
            }
        }
    }

    void exit() {
        if (!mInitialized || !mContext) return;
        for (auto& state : mCurrentStates) {
            if (state) state->exitAction(*mContext);
        }
        mCurrentStates.clear();
        mInitialized = false;
    }

    [[nodiscard]] bool isInitialized() const noexcept { return mInitialized; }
    [[nodiscard]] std::vector<StatePtr> const& getCurrentStates() const noexcept { return mCurrentStates; }

private:
    ContextT*             mContext = nullptr;
    std::vector<StatePtr> mInitialStates;
    std::vector<StatePtr> mCurrentStates;
    bool                  mInitialized = false;
};

} // namespace tacz::api::client::animation::statemachine
