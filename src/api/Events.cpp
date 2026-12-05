#include "tacz/api/event/client/BeforeRenderHandEvent.h"
#include "tacz/api/event/client/SwapItemWithOffHand.h"
#include "tacz/api/event/common/AttachmentPropertyEvent.h"
#include "tacz/api/event/common/EntityHurtByGunEvent.h"
#include "tacz/api/event/common/EntityKillByGunEvent.h"
#include "tacz/api/event/common/GunDrawEvent.h"
#include "tacz/api/event/common/GunFinishReloadEvent.h"
#include "tacz/api/event/common/GunFireEvent.h"
#include "tacz/api/event/common/GunFirePostEvent.h"
#include "tacz/api/event/common/GunFireSelectEvent.h"
#include "tacz/api/event/common/GunMeleeEvent.h"
#include "tacz/api/event/common/GunReloadEvent.h"
#include "tacz/api/event/common/GunShootEvent.h"
#include "tacz/api/event/server/AmmoHitBlockEvent.h"

namespace tacz::api::event::common {

AttachmentPropertyEvent::AttachmentPropertyEvent(ItemStackBase const& gunItem, modifier::AttachmentCacheProperty& cacheProperty)
: mGunItem(gunItem),
  mCacheProperty(cacheProperty) {}

GunShootEvent::GunShootEvent(Actor& shooter, ItemStack const& gunItemStack, LogicalSide side)
: mShooter(shooter),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

GunFireEvent::GunFireEvent(Actor& shooter, ItemStack const& gunItemStack, LogicalSide side)
: mShooter(shooter),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

GunFirePostEvent::GunFirePostEvent(Actor& shooter, ItemStack const& gunItemStack, LogicalSide side)
: mShooter(shooter),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

GunReloadEvent::GunReloadEvent(Actor& entity, ItemStack const& gunItemStack, LogicalSide side)
: mEntity(entity),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

GunFinishReloadEvent::GunFinishReloadEvent(Actor& entity, ItemStack const& gunItemStack, LogicalSide side)
: mEntity(entity),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

GunFireSelectEvent::GunFireSelectEvent(Actor& shooter, ItemStack const& gunItemStack, LogicalSide side)
: mShooter(shooter),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

GunDrawEvent::GunDrawEvent(
    Actor&           entity,
    ItemStack const& previousGunItem,
    ItemStack const& currentGunItem,
    LogicalSide      side
)
: mEntity(entity),
  mPreviousGunItem(previousGunItem),
  mCurrentGunItem(currentGunItem),
  mLogicalSide(side) {}

GunMeleeEvent::GunMeleeEvent(Actor& shooter, ItemStack const& gunItemStack, LogicalSide side)
: mShooter(shooter),
  mGunItemStack(gunItemStack),
  mLogicalSide(side) {}

EntityHurtByGunEvent::Pre::Pre(
    Actor*           bullet,
    Actor*           hurtEntity,
    Actor*           attacker,
    ResourceLocation gunId,
    ResourceLocation gunDisplayId,
    float            baseAmount,
    bool             isHeadShot,
    float            headshotMultiplier,
    LogicalSide      logicalSide
)
: Cancellable<EntityHurtByGunEvent>(
      bullet,
      hurtEntity,
      attacker,
      std::move(gunId),
      std::move(gunDisplayId),
      baseAmount,
      isHeadShot,
      headshotMultiplier,
      logicalSide
  ) {}

EntityHurtByGunEvent::Post::Post(
    Actor*           bullet,
    Actor*           hurtEntity,
    Actor*           attacker,
    ResourceLocation gunId,
    ResourceLocation gunDisplayId,
    float            baseAmount,
    bool             isHeadShot,
    float            headshotMultiplier,
    LogicalSide      logicalSide
)
: EntityHurtByGunEvent(
      bullet,
      hurtEntity,
      attacker,
      std::move(gunId),
      std::move(gunDisplayId),
      baseAmount,
      isHeadShot,
      headshotMultiplier,
      logicalSide
  ) {}

EntityKillByGunEvent::EntityKillByGunEvent(
    Actor*           bullet,
    Actor*           killedEntity,
    Actor*           attacker,
    ResourceLocation gunId,
    ResourceLocation gunDisplayId,
    float            baseDamage,
    bool             isHeadShot,
    float            headshotMultiplier,
    LogicalSide      logicalSide
)
: mBullet(bullet),
  mKilledEntity(killedEntity),
  mAttacker(attacker),
  mGunId(std::move(gunId)),
  mGunDisplayId(std::move(gunDisplayId)),
  mBaseDamage(baseDamage),
  mIsHeadShot(isHeadShot),
  mHeadshotMultiplier(headshotMultiplier),
  mLogicalSide(logicalSide) {}

} // namespace tacz::api::event::common

namespace tacz::api::event::server {

AmmoHitBlockEvent::AmmoHitBlockEvent(
    BlockSource&     region,
    Actor&           ammo,
    Block const&     block,
    int              blockX,
    int              blockY,
    int              blockZ,
    float            hitX,
    float            hitY,
    float            hitZ,
    uint8_t          hitFace,
    ResourceLocation gunId,
    ResourceLocation ammoId
)
: mRegion(region),
  mAmmo(ammo),
  mBlock(block),
  mBlockX(blockX),
  mBlockY(blockY),
  mBlockZ(blockZ),
  mHitX(hitX),
  mHitY(hitY),
  mHitZ(hitZ),
  mHitFace(hitFace),
  mGunId(std::move(gunId)),
  mAmmoId(std::move(ammoId)) {}

} // namespace tacz::api::event::server

namespace tacz::api::event::client {

BeforeRenderHandEvent::BeforeRenderHandEvent(
    LocalPlayer*                    player,
    ItemStack const*                gunItemStack,
    std::optional<ResourceLocation> gunId
)
: mPlayer(player),
  mGunItemStack(gunItemStack),
  mGunId(std::move(gunId)) {}

SwapItemWithOffHand::SwapItemWithOffHand(LocalPlayer* player) : mPlayer(player) {}

} // namespace tacz::api::event::client
