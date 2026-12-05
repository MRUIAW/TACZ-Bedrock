#pragma once

#include <cstdint>

namespace tacz::api::entity {

// Mirrors com.tacz.guns.api.entity.ShootResult.
enum class ShootResult : int32_t {
    SUCCESS            = 0,
    UNKNOWN_FAIL       = 1,
    COOL_DOWN          = 2,
    NO_AMMO            = 3,
    NOT_DRAW           = 4,
    NOT_GUN            = 5,
    ID_NOT_EXIST       = 6,
    NEED_BOLT          = 7,
    IS_RELOADING       = 8,
    IS_DRAWING         = 9,
    IS_BOLTING         = 10,
    IS_MELEE           = 11,
    IS_SPRINTING       = 12,
    NETWORK_FAIL       = 13,
    FORGE_EVENT_CANCEL = 14,
    OVERHEATED         = 15,
};

} // namespace tacz::api::entity
