#pragma once

#include <limits>
#include <stdexcept>
#include <vector>

namespace tacz::api::client::animation {

// Mirrors com.tacz.guns.api.client.animation.DiscreteTrackArray: track lines, each holding the
// track numbers assigned to it. Track numbers come from one counter shared by all lines.
// Iteration (tracks()) goes line by line, then in assignment order within a line.
class DiscreteTrackArray {
public:
    void ensureCapacity(int size) {
        if (size > static_cast<int>(mTracks.size())) mTracks.resize(size);
    }

    // Throws std::out_of_range for an unknown line, like Java's IndexOutOfBoundsException.
    void ensureTrackAmount(int index, int amount) {
        checkIndex(index);
        for (int i = static_cast<int>(mTracks[index].size()); i < amount; ++i) assignNewTrack(index);
    }

    int addTrackLine() {
        mTracks.emplace_back();
        return static_cast<int>(mTracks.size()) - 1;
    }

    int assignNewTrack(int index) {
        if (mTop == std::numeric_limits<int>::max()) {
            throw std::overflow_error("Can't assign new track due to overflow");
        }
        checkIndex(index);
        mTracks[index].push_back(mTop++);
        return mTop - 1;
    }

    [[nodiscard]] int getTrackLineSize() const noexcept { return static_cast<int>(mTracks.size()); }

    [[nodiscard]] std::vector<int> const& getByIndex(int index) const {
        checkIndex(index);
        return mTracks[index];
    }

    [[nodiscard]] std::vector<int> tracks() const {
        std::vector<int> result;
        for (auto const& line : mTracks) result.insert(result.end(), line.begin(), line.end());
        return result;
    }

private:
    void checkIndex(int index) const {
        if (index < 0 || index >= static_cast<int>(mTracks.size())) {
            throw std::out_of_range("track line index out of range");
        }
    }

    int                           mTop = 0;
    std::vector<std::vector<int>> mTracks;
};

} // namespace tacz::api::client::animation
