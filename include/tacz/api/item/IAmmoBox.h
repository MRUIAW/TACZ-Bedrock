#pragma once

#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class ItemStackBase;

namespace tacz::api::item {

// Mirrors com.tacz.guns.api.item.IAmmoBox.
class IAmmoBox {
public:
    TACZ_NDAPI static bool                            isAmmoBox(ItemStackBase const& stack);
    TACZ_NDAPI static std::optional<ResourceLocation> getAmmoId(ItemStackBase const& ammoBox);
    TACZ_API static void setAmmoId(ItemStackBase& ammoBox, ResourceLocation const& ammoId);

    TACZ_NDAPI static int  getAmmoCount(ItemStackBase const& ammoBox);
    TACZ_API static void   setAmmoCount(ItemStackBase& ammoBox, int count);

    TACZ_NDAPI static bool isAmmoBoxOfGun(ItemStackBase const& gun, ItemStackBase const& ammoBox);

    TACZ_NDAPI static int  getAmmoLevel(ItemStackBase const& ammoBox);
    TACZ_API static void   setAmmoLevel(ItemStackBase& ammoBox, int ammoLevel);

    TACZ_NDAPI static bool isCreative(ItemStackBase const& ammoBox);
    TACZ_NDAPI static bool isAllTypeCreative(ItemStackBase const& ammoBox);
    TACZ_API static void   setCreative(ItemStackBase& ammoBox, bool isAllType);
};

} // namespace tacz::api::item
