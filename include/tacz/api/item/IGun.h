#pragma once

#include <optional>
#include <string>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/item/FireMode.h"
#include "tacz/api/item/attachment/AttachmentType.h"

class Actor;
class ItemStackBase;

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

    TACZ_NDAPI static std::optional<ResourceLocation> getAttachmentId(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static std::optional<ResourceLocation> getBuiltInAttachmentId(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static bool                            allowAttachmentType(ItemStackBase const& gun, AttachmentType type);
    TACZ_NDAPI static bool                            allowAttachment(ItemStackBase const& gun, ItemStackBase const& attachmentItem);
    TACZ_NDAPI static bool                            hasAttachmentLock(ItemStackBase const& gun);
    TACZ_API static void                              setAttachmentLock(ItemStackBase& gun, bool locked);

    TACZ_NDAPI static bool  useInventoryAmmo(ItemStackBase const& gun);
    TACZ_NDAPI static int   getRPM(ItemStackBase const& gun);
    TACZ_NDAPI static bool  isCanCrawl(ItemStackBase const& gun);

    TACZ_NDAPI static bool  hasHeatData(ItemStackBase const& gun);
    TACZ_NDAPI static float getHeatAmount(ItemStackBase const& gun);
    TACZ_API static void    setHeatAmount(ItemStackBase& gun, float amount);
    TACZ_NDAPI static bool  isOverheatLocked(ItemStackBase const& gun);
    TACZ_API static void    setOverheatLocked(ItemStackBase& gun, bool locked);
};

} // namespace tacz::api::item
