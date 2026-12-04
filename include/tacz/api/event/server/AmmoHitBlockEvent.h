#pragma once

#include <cstdint>

#include "ll/api/event/Cancellable.h"
#include "ll/api/event/Event.h"

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"
#include "tacz/api/event/common/KubeJSGunEventPoster.h"

class Actor;
class Block;
class BlockSource;

namespace tacz::api::event::server {

// Mirrors com.tacz.guns.api.event.server.AmmoHitBlockEvent (cancellable, server-side).
class AmmoHitBlockEvent final
    : public ll::event::Cancellable<ll::event::Event>
    , public common::KubeJSGunEventPoster<AmmoHitBlockEvent> {
    BlockSource&     mRegion;
    Actor&           mAmmo;
    Block const&     mBlock;
    int              mBlockX;
    int              mBlockY;
    int              mBlockZ;
    float            mHitX;
    float            mHitY;
    float            mHitZ;
    uint8_t          mHitFace;
    ResourceLocation mGunId;
    ResourceLocation mAmmoId;

public:
    TACZ_API AmmoHitBlockEvent(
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
    );

    [[nodiscard]] BlockSource&            getBlockSource() const noexcept { return mRegion; }
    [[nodiscard]] Actor&                  getAmmo() const noexcept { return mAmmo; }
    [[nodiscard]] Block const&            getBlock() const noexcept { return mBlock; }
    [[nodiscard]] int                     getBlockX() const noexcept { return mBlockX; }
    [[nodiscard]] int                     getBlockY() const noexcept { return mBlockY; }
    [[nodiscard]] int                     getBlockZ() const noexcept { return mBlockZ; }
    [[nodiscard]] float                   getHitX() const noexcept { return mHitX; }
    [[nodiscard]] float                   getHitY() const noexcept { return mHitY; }
    [[nodiscard]] float                   getHitZ() const noexcept { return mHitZ; }
    [[nodiscard]] uint8_t                 getHitFace() const noexcept { return mHitFace; }
    [[nodiscard]] ResourceLocation const& getGunId() const noexcept { return mGunId; }
    [[nodiscard]] ResourceLocation const& getAmmoId() const noexcept { return mAmmoId; }

    [[nodiscard]] bool isCanceled() { return isCancelled(); }
    void               setCanceled(bool canceled) { setCancelled(canceled); }
};

} // namespace tacz::api::event::server
