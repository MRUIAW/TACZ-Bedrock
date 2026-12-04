#pragma once

#include <cstdint>

namespace tacz::api {

// Mirrors Forge LogicalSide.
enum class LogicalSide : uint8_t {
    CLIENT = 0,
    SERVER = 1,
};

[[nodiscard]] constexpr bool isClient(LogicalSide side) noexcept { return side == LogicalSide::CLIENT; }
[[nodiscard]] constexpr bool isServer(LogicalSide side) noexcept { return side == LogicalSide::SERVER; }

} // namespace tacz::api
