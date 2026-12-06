#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tacz::api::client::animation {

// Mirrors com.tacz.guns.api.client.animation.ObjectAnimationChannel.ChannelType.
enum class ChannelType : uint8_t {
    TRANSLATION = 0,
    ROTATION    = 1,
    SCALE       = 2
};

// Mirrors com.tacz.guns.api.client.animation.ObjectAnimation.PlayType.
enum class PlayType : uint8_t {
    PLAY_ONCE_HOLD = 0,
    PLAY_ONCE_STOP = 1,
    LOOP           = 2
};

// Mirrors com.tacz.guns.api.client.animation.AnimationListener.
class AnimationListener {
public:
    virtual ~AnimationListener() = default;

    virtual void update(std::vector<float> const& values, bool blend) = 0;

    [[nodiscard]] virtual std::vector<float> initialValue() const = 0;
    [[nodiscard]] virtual ChannelType        getType() const      = 0;
};

// Mirrors com.tacz.guns.api.client.animation.AnimationListenerSupplier.
class AnimationListenerSupplier {
public:
    virtual ~AnimationListenerSupplier() = default;

    [[nodiscard]] virtual std::shared_ptr<AnimationListener> supplyListeners(
        std::string_view nodeName,
        ChannelType      type
    ) = 0;
};

// Evaluated bone transform in TaCZ animation space.
struct BonePose {
    std::optional<std::array<float, 3>> translation;
    std::optional<std::array<float, 3>> rotation; // radians (Rz * Ry * Rx)
    std::optional<std::array<float, 3>> scale;
};

struct BonePoseEntry {
    std::string boneName;
    BonePose    pose;
};

struct TrackStatus {
    std::string animationName;
    double      progress      = 0.0;
    bool        holding       = false;
    bool        stopped       = true;
    bool        pausing       = false;
    bool        transitioning = false;
    bool        exists        = false; // the track has a runner
};

} // namespace tacz::api::client::animation
