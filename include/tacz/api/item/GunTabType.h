#pragma once

#include <cstdint>
#include <string_view>

namespace tacz::api::item {

// Mirrors com.tacz.guns.api.item.GunTabType.
enum class GunTabType : uint8_t {
    PISTOL  = 0,
    SNIPER  = 1,
    RIFLE   = 2,
    SHOTGUN = 3,
    SMG     = 4,
    RPG     = 5,
    MG      = 6,
    DMR     = 7,
};

[[nodiscard]] inline constexpr std::string_view gunTabTypeToName(GunTabType type) noexcept {
    switch (type) {
    case GunTabType::PISTOL:
        return "pistol";
    case GunTabType::SNIPER:
        return "sniper";
    case GunTabType::RIFLE:
        return "rifle";
    case GunTabType::SHOTGUN:
        return "shotgun";
    case GunTabType::SMG:
        return "smg";
    case GunTabType::RPG:
        return "rpg";
    case GunTabType::MG:
        return "mg";
    case GunTabType::DMR:
        return "dmr";
    }
    return "rifle";
}

} // namespace tacz::api::item
