#pragma once

#include "tacz/api/item/IGun.h"

namespace tacz::api::item::gun {

// Documented stub mirroring com.tacz.guns.api.item.gun.AbstractGunItem.
//
// In Java TaCZ (Forge), guns can subclass net.minecraft.world.item.Item via AbstractGunItem.
// In Bedrock Edition (LeviLamina), all TaCZ guns share the single data-driven item type
// "tacz:modern_kinetic_gun" differentiated by NBT (GunId) and gun pack JSON/Lua scripts.
//
// Use tacz::api::item::IGun for all gun queries/mutations and tacz::api::item::builder::GunItemBuilder
// for constructing gun ItemStacks.
class AbstractGunItem : public IGun {
protected:
    AbstractGunItem() = default;
};

} // namespace tacz::api::item::gun
