#pragma once

#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class ItemStackBase;

namespace tacz::api::item {

// Mirrors com.tacz.guns.api.item.IAmmo.
class IAmmo {
public:
    TACZ_NDAPI static bool                            isAmmo(ItemStackBase const& stack);
    TACZ_NDAPI static std::optional<ResourceLocation> getAmmoId(ItemStackBase const& ammo);
    TACZ_API static void                              setAmmoId(ItemStackBase& ammo, ResourceLocation const& ammoId);
    TACZ_NDAPI static bool                            isAmmoOfGun(ItemStackBase const& gun, ItemStackBase const& ammo);
};

} // namespace tacz::api::item
