#pragma once

#include <string_view>

#include "tacz/api/item/IAmmo.h"

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.AmmoItemDataAccessor.
struct AmmoItemDataAccessor : public IAmmo {
    static constexpr std::string_view AMMO_ID_TAG = "AmmoId";
};

} // namespace tacz::api::item::nbt
