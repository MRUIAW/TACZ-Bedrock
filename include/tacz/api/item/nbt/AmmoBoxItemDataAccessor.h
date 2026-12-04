#pragma once

#include <string_view>

#include "tacz/api/item/IAmmoBox.h"

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.AmmoBoxItemDataAccessor.
struct AmmoBoxItemDataAccessor : public IAmmoBox {
    static constexpr std::string_view AMMO_ID_TAG          = "AmmoId";
    static constexpr std::string_view AMMO_COUNT_TAG       = "AmmoCount";
    static constexpr std::string_view CREATIVE_TAG         = "Creative";
    static constexpr std::string_view ALL_TYPE_CREATIVE_TAG = "AllTypeCreative";
    static constexpr std::string_view LEVEL_TAG            = "Level";
};

} // namespace tacz::api::item::nbt
