#pragma once

#include <cstdint>
#include <string_view>

namespace tacz::api::item::gun {

// Mirrors com.tacz.guns.api.item.gun.FireMode.
enum class FireMode : uint8_t {
    UNKNOWN = 0,
    AUTO    = 1,
    SEMI    = 2,
    BURST   = 3,
};

// FireMode.fromName: case-insensitive (Locale.ENGLISH upper case).
[[nodiscard]] inline constexpr FireMode fireModeFromName(std::string_view name) noexcept {
    auto is = [name](std::string_view upper) {
        if (name.size() != upper.size()) return false;
        for (size_t i = 0; i < name.size(); ++i) {
            char ch = name[i];
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
            if (ch != upper[i]) return false;
        }
        return true;
    };
    if (is("AUTO")) return FireMode::AUTO;
    if (is("SEMI")) return FireMode::SEMI;
    if (is("BURST")) return FireMode::BURST;
    return FireMode::UNKNOWN;
}

[[nodiscard]] inline constexpr std::string_view fireModeToName(FireMode mode) noexcept {
    switch (mode) {
    case FireMode::AUTO:
        return "AUTO";
    case FireMode::SEMI:
        return "SEMI";
    case FireMode::BURST:
        return "BURST";
    default:
        return "UNKNOWN";
    }
}

} // namespace tacz::api::item::gun

namespace tacz::api::item {
using gun::FireMode;
using gun::fireModeFromName;
using gun::fireModeToName;
} // namespace tacz::api::item
