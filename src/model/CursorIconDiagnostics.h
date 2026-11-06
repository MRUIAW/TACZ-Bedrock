#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

namespace tacz::model {
// Independent quotas keep ordinary slots from consuming cursor/flying evidence.
// Values only; never retain a native object or reset on a texture rebind.
class CursorIconDiagnostics {
public:
    enum Channel { Ordinary, Held, Cursor, Flying, RenderHeld, RenderCursor, Guard, Count };
    bool take(uint64_t generation, Channel channel, std::string const& key) {
        if (!generation) return false;
        if (world!=generation) { clear(); world=generation; }
        auto& samples=seen[channel];
        return samples.size()<Limits[channel] && samples.insert(key).second;
    }
    void clear() { for (auto& samples:seen) samples.clear(); world=0; }
private:
    static constexpr std::array<std::size_t,Count> Limits{24,64,96,32,96,96,8};
    uint64_t world=0;
    std::array<std::set<std::string>,Count> seen;
};
} // namespace tacz::model
