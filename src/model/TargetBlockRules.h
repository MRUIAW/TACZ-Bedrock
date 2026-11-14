#pragma once

#include <optional>
#include <string_view>

namespace tacz::model {

enum class TargetVftableStatus { Ready, Null, Unreadable, AccessFault };

constexpr std::string_view targetVftableStatusName(TargetVftableStatus status) {
    switch (status) {
    case TargetVftableStatus::Ready: return "ready";
    case TargetVftableStatus::Null: return "null";
    case TargetVftableStatus::Unreadable: return "unreadable";
    case TargetVftableStatus::AccessFault: return "access-fault";
    }
    return "invalid";
}

// Empty means the caller must use the retained name fallback. A healthy table
// mismatch is a final false result, even if a custom block reuses the vanilla ID.
constexpr std::optional<bool> targetBlockIdentity(TargetVftableStatus status,
    void const* observed, void const* expected) {
    if (status != TargetVftableStatus::Ready || !expected) return std::nullopt;
    return observed && observed == expected;
}

} // namespace tacz::model
