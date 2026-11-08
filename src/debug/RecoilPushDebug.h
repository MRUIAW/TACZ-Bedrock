#pragma once
#include <atomic>
#include <cstdint>

namespace tacz::debug {
// Read-only; integrated server/client share the toggle, remote clients do not.
inline std::atomic<bool> recoilPush{false};
inline std::atomic<uint64_t> recoilPushRevision{0};
inline void setRecoilPush(bool enabled) {
    recoilPush = enabled;
    ++recoilPushRevision;
}
} // namespace tacz::debug
