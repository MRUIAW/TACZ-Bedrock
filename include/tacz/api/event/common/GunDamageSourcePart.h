#pragma once

#include <cstdint>

namespace tacz::api::event::common {

// Mirrors com.tacz.guns.api.event.common.GunDamageSourcePart.
enum class GunDamageSourcePart : uint8_t {
    NON_ARMOR_PIERCING = 0,
    ARMOR_PIERCING     = 1,
};

} // namespace tacz::api::event::common
