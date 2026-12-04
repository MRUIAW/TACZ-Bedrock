#pragma once

#include <string_view>

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.ItemDataAccessor.
struct ItemDataAccessor {
    static constexpr std::string_view CUSTOM_DISPLAY_ID_TAG = "GunDisplayId";
};

} // namespace tacz::api::item::nbt
