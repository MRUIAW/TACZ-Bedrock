#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace tacz::model {

class ReplayClock {
public:
    static constexpr double SecondsPerTick = 0.05;

    struct Input {
        int64_t tick = 0;
        uint64_t seekGeneration = 0;
        bool paused = false;
        bool catchingUp = false;
        bool exporting = false;
        std::optional<float> tickAlpha;
        float nativeAlpha = 0;
        double speed = 1;
    };

    struct Frame {
        double sampleTick = 0;
        double replayTimeSeconds = 0;
        float dtSeconds = 0;
        float alpha = 0;
    };

    Frame advance(Input const& input, double wallDtSeconds) {
        double const tick = static_cast<double>(input.tick);
        float const maxAlpha = std::nextafter(1.f, 0.f);
        // Clamp the absolute coordinate too: adding a float fraction to a large
        // integral tick can round the result up to the next tick in double.
        double const limit = std::nextafter(tick + 1, tick);
        bool const rebase = !seekGeneration || *seekGeneration != input.seekGeneration || input.catchingUp;
        bool const frozen = input.paused && !input.exporting;
        float const supplied = input.tickAlpha.value_or(input.exporting ? input.nativeAlpha : 0.f);
        double candidate = tick;
        if (rebase || input.exporting || input.tickAlpha) {
            auto const alpha = std::isfinite(supplied) ? std::clamp(supplied, 0.f, maxAlpha) : 0.f;
            candidate = std::min(tick + alpha, limit);
        } else if (!frozen) {
            double const speed = std::isfinite(input.speed) && input.speed >= 0 ? input.speed : 1;
            double const advance = std::max(wallDtSeconds, 0.0) * speed / SecondsPerTick;
            double const projected = lastSampleTick + advance;
            // Follow the simulation tick, carrying any projected surplus across
            // the boundary. Ease toward its end if the next tick arrives late.
            double const easeStart = tick + 0.85;
            candidate = std::max(tick, projected);
            if (candidate > easeStart) {
                double const start = std::max(lastSampleTick, easeStart);
                double const elapsed = std::max(projected - start, 0.0);
                candidate = limit - (limit - start) * std::exp(-elapsed / (limit - easeStart));
                candidate = std::clamp(candidate, tick, limit);
            }
        }

        double const sample = rebase ? candidate : frozen ? lastSampleTick : std::max(lastSampleTick, candidate);
        double const time = sample * SecondsPerTick;
        float const dt = rebase ? 0.f : static_cast<float>(time - lastSampleTick * SecondsPerTick);
        // Catch-up may expose intermediate ticks. Rebase once more when the
        // first settled frame arrives, including when the editor stays paused.
        if (input.catchingUp) seekGeneration.reset();
        else seekGeneration = input.seekGeneration;
        lastSampleTick = sample;
        return {sample, time, dt, std::min(static_cast<float>(sample - std::floor(sample)), maxAlpha)};
    }

private:
    std::optional<uint64_t> seekGeneration;
    double lastSampleTick = 0;
};

// Playback delivers tick T's mod_data records before ActionNextTick advances
// currentTick to T + 1 (matching ReplaySession::getEntityRenderSampleTime()).
// Keep offset = 1 unless the runtime delivers non-baseline records at frameTick.
inline int64_t resolveStateTickOffset(
    int64_t                currentOffset,
    int64_t                frameTick,
    std::optional<int64_t> latestRecordTick,
    bool                   latestIsBaseline
) noexcept {
    if (frameTick > 0 && latestRecordTick && *latestRecordTick >= frameTick && !latestIsBaseline) {
        return 0;
    }
    return currentOffset;
}

inline double stateSampleTickFor(double sampleTick, int64_t stateTickOffset) noexcept {
    return std::max(0.0, sampleTick - static_cast<double>(stateTickOffset));
}

} // namespace tacz::model
