#pragma once

#include <string_view>

#include "tacz/api/item/IGun.h"

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.GunItemDataAccessor.
struct GunItemDataAccessor : public IGun {
    static constexpr std::string_view GUN_ID_TAG                = "GunId";
    static constexpr std::string_view GUN_FIRE_MODE_TAG         = "GunFireMode";
    static constexpr std::string_view GUN_HAS_BULLET_IN_BARREL  = "HasBulletInBarrel";
    static constexpr std::string_view GUN_CURRENT_AMMO_COUNT_TAG = "GunCurrentAmmoCount";
    static constexpr std::string_view GUN_ATTACHMENT_BASE       = "Attachment";
    static constexpr std::string_view GUN_ATTACHMENT_LOCK       = "AttachmentLock";
    static constexpr std::string_view GUN_DISPLAY_ID_TAG        = "GunDisplayId";
    static constexpr std::string_view GUN_EXP_TAG               = "GunLevelExp";
    static constexpr std::string_view GUN_DUMMY_AMMO            = "DummyAmmo";
    static constexpr std::string_view GUN_MAX_DUMMY_AMMO        = "MaxDummyAmmo";
    static constexpr std::string_view GUN_OVERHEAT_TAG          = "HeatAmount";
    static constexpr std::string_view GUN_OVERHEAT_LOCK_TAG     = "OverHeated";
    // Earlier SDK names, kept as aliases of the Java keys above.
    static constexpr std::string_view GUN_DUMMY_AMMO_AMOUNT     = GUN_DUMMY_AMMO;
    static constexpr std::string_view GUN_MAX_DUMMY_AMMO_AMOUNT = GUN_MAX_DUMMY_AMMO;
    static constexpr std::string_view GUN_HEAT_AMOUNT_TAG       = GUN_OVERHEAT_TAG;
    static constexpr std::string_view LASER_COLOR_TAG           = "LaserColor";
};

} // namespace tacz::api::item::nbt
