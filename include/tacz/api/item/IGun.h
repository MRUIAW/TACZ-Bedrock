#pragma once

#include <concepts>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/attachment/AttachmentType.h"

class Actor;
class CompoundTag;
class ItemStack;
class ItemStackBase;
class Player;

namespace tacz::api::item {

// Mirrors com.tacz.guns.api.item.IGun.
class IGun {
public:
    TACZ_NDAPI static bool isGun(ItemStackBase const& stack);
    TACZ_NDAPI static bool mainHandHoldGun(Actor const& livingEntity);
    TACZ_NDAPI static bool mainhandHoldGun(Actor const& livingEntity);
    TACZ_NDAPI static FireMode getMainHandFireMode(Actor const& livingEntity);
    TACZ_NDAPI static FireMode getMainhandFireMode(Actor const& livingEntity);

    TACZ_NDAPI static std::optional<ResourceLocation> getGunId(ItemStackBase const& gun);
    TACZ_API static void                              setGunId(ItemStackBase& gun, ResourceLocation const& gunId);

    TACZ_NDAPI static ResourceLocation getGunDisplayId(ItemStackBase const& gun);
    TACZ_API static void               setGunDisplayId(ItemStackBase& gun, ResourceLocation const& displayId);

    TACZ_NDAPI static FireMode getFireMode(ItemStackBase const& gun);
    TACZ_API static void       setFireMode(ItemStackBase& gun, FireMode fireMode);

    TACZ_NDAPI static int  getCurrentAmmoCount(ItemStackBase const& gun);
    TACZ_NDAPI static int  getMaxAmmoCount(ItemStackBase const& gun);
    TACZ_API static void   setCurrentAmmoCount(ItemStackBase& gun, int ammoCount);
    TACZ_API static void   reduceCurrentAmmoCount(ItemStackBase& gun);

    TACZ_NDAPI static bool hasBulletInBarrel(ItemStackBase const& gun);
    TACZ_API static void   setBulletInBarrel(ItemStackBase& gun, bool bulletInBarrel);

    TACZ_NDAPI static bool useDummyAmmo(ItemStackBase const& gun);
    TACZ_NDAPI static int  getDummyAmmoAmount(ItemStackBase const& gun);
    TACZ_API static void   setDummyAmmoAmount(ItemStackBase& gun, int amount);
    TACZ_NDAPI static int  getMaxDummyAmmoAmount(ItemStackBase const& gun);
    TACZ_API static void   setMaxDummyAmmoAmount(ItemStackBase& gun, int amount);
    // Adds to DummyAmmo only when the gun uses dummy ammo, capped at MaxDummyAmmo when that is set.
    TACZ_API static void   addDummyAmmoAmount(ItemStackBase& gun, int amount);
    TACZ_NDAPI static bool hasMaxDummyAmmo(ItemStackBase const& gun);

    // Gun level/experience. As in Java 1.2.0 there is no level system yet: the level curve is all zero
    // (ModernKineticGunItem.getLevel/getExp/getMaxLevel), only the GunLevelExp tag is real.
    TACZ_NDAPI static int getLevel(int exp);
    TACZ_NDAPI static int getExp(int level);
    TACZ_NDAPI static int getMaxLevel();
    TACZ_NDAPI static int getLevel(ItemStackBase const& gun);
    TACZ_NDAPI static int getExp(ItemStackBase const& gun);
    TACZ_NDAPI static int getExpToNextLevel(ItemStackBase const& gun);
    TACZ_NDAPI static int getExpCurrentLevel(ItemStackBase const& gun);

    // The zoom of the installed scope (variant zoom first) at its ZoomNumber; a built-in scope always uses
    // its first zoom, and no scope gives the gun display's iron_zoom (GunItemDataAccessor.getAimingZoom).
    TACZ_NDAPI static float getAimingZoom(ItemStackBase const& gun);

    TACZ_NDAPI static std::optional<ResourceLocation> getAttachmentId(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static std::optional<ResourceLocation> getBuiltInAttachmentId(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static bool                            allowAttachmentType(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static bool                            allowAttachment(ItemStackBase const& gun, ItemStackBase const& attachmentItem);
    TACZ_NDAPI static bool                            hasAttachmentLock(ItemStackBase const& gun);
    TACZ_API static void                              setAttachmentLock(ItemStackBase& gun, bool locked);

    // The installed attachment as an item stack, empty when none (or the type is not allowed).
    // getAttachment / getBuiltinAttachment create an ItemStack: call them on the game thread.
    TACZ_NDAPI static ItemStack getAttachment(ItemStackBase const& gun, AttachmentType type);
    // The gun's built-in attachment as a new attachment stack, empty when it has none.
    TACZ_NDAPI static ItemStack getBuiltinAttachment(ItemStackBase const& gun, AttachmentType type);
    // The installed attachment stack's "tag" compound, nullptr when none.
    TACZ_NDAPI static CompoundTag const* getAttachmentTag(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static CompoundTag*       getAttachmentTag(ItemStackBase& gun, AttachmentType type);
    // Writes the whole attachment stack into the gun when allowAttachment passes. Like Java, this neither takes
    // the attachment from an inventory, returns the old one, nor refreshes the attachment cache.
    TACZ_API static void installAttachment(ItemStackBase& gun, ItemStackBase const& attachment);
    // Replaces the attachment of `type` with an empty stack (when the type is allowed).
    TACZ_API static void unloadAttachment(ItemStackBase& gun, AttachmentType type);

    TACZ_NDAPI static bool  useInventoryAmmo(ItemStackBase const& gun);
    // AbstractGunItem.hasInventoryAmmo: false unless the gun feeds from the inventory; then true when
    // !needCheckAmmo, else whether there is dummy ammo or a matching ammo item / ammo box in the
    // shooter's inventory (players only).
    TACZ_NDAPI static bool  hasInventoryAmmo(Actor const& shooter, ItemStackBase const& gun, bool needCheckAmmo);
    // AbstractGunItem.dropAllAmmo (called when an extended magazine changes): empties the magazine back to
    // dummy ammo, or (survival) into the player's ammo boxes and then ammo stacks; creative refills it.
    // Unlike Java, every round is returned (Java loses rounds beyond (count / (stack + 1) + 1) stacks).
    // Server side only; `gun` is changed in place, so write it back to the inventory yourself.
    TACZ_API static void    dropAllAmmo(Player& player, ItemStackBase& gun);
    TACZ_NDAPI static int   getRPM(ItemStackBase const& gun);
    TACZ_NDAPI static bool  isCanCrawl(ItemStackBase const& gun);

    TACZ_NDAPI static bool hasCustomLaserColor(ItemStackBase const& gun);
    TACZ_NDAPI static int  getLaserColor(ItemStackBase const& gun); // 0xFF0000 without a custom colour
    TACZ_API static void   setLaserColor(ItemStackBase& gun, int color);

    // Heat modifiers: lerp(heat / heat_max, min, max) of the gun's heat data, 1 without heat data.
    TACZ_NDAPI static float lerpRPM(ItemStackBase const& gun);
    TACZ_NDAPI static float lerpInaccuracy(ItemStackBase const& gun);

    TACZ_NDAPI static bool  hasHeatData(ItemStackBase const& gun);
    TACZ_NDAPI static float getHeatAmount(ItemStackBase const& gun);
    TACZ_API static void    setHeatAmount(ItemStackBase& gun, float amount);
    TACZ_NDAPI static bool  isOverheatLocked(ItemStackBase const& gun);
    TACZ_API static void    setOverheatLocked(ItemStackBase& gun, bool locked);

    // IGun.modifyProperty: the default modification (an extended magazine tagged #tacz:intrinsic/slug makes
    // "bullet_amount" 1), then the gun script's `luaMethodName` (default "modify_property") called as
    // (api, id, value), whose result is coerced to T like LuaJ (nil gives 0 / false). The script runs only for
    // a server-side player shooter; elsewhere only the default modification applies. A script error keeps
    // the default-modified value. T is bool, int, int64_t, float or double (Java Boolean/Integer/Long/Float/Double).
    using PropertyValue = std::variant<bool, int, int64_t, float, double>;
    TACZ_NDAPI static PropertyValue modifyPropertyValue(ItemStackBase const& gunItem, Actor& shooter,
        std::string_view luaMethodName, std::string_view id, PropertyValue original);

    template <class T>
        requires(std::same_as<T, bool> || std::same_as<T, int> || std::same_as<T, int64_t> || std::same_as<T, float>
                 || std::same_as<T, double>)
    [[nodiscard]] static T modifyProperty(ItemStackBase const& gunItem, Actor& shooter, std::string_view id, T original) {
        return std::get<T>(modifyPropertyValue(gunItem, shooter, "modify_property", id, original));
    }
    template <class T>
        requires(std::same_as<T, bool> || std::same_as<T, int> || std::same_as<T, int64_t> || std::same_as<T, float>
                 || std::same_as<T, double>)
    [[nodiscard]] static T modifyProperty(ItemStackBase const& gunItem, Actor& shooter, std::string_view luaMethodName,
        std::string_view id, T original) {
        return std::get<T>(modifyPropertyValue(gunItem, shooter, luaMethodName, id, original));
    }
};

} // namespace tacz::api::item
