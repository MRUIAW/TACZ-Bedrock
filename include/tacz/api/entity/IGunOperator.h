#pragma once

#include <cstdint>
#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/entity/ReloadState.h"
#include "tacz/api/entity/ShootResult.h"
#include "tacz/api/modifier/AttachmentCacheProperty.h"

class Actor;

namespace tacz::api::entity {

// Mirrors com.tacz.guns.api.entity.IGunOperator.
// Provides synchronized read-only state queries (getSyn*) on both client and server,
// plus server-authoritative weapon actions (draw, reload, bolt, shoot, melee, aim, crawl, etc.).
class IGunOperator {
    Actor* mActor = nullptr;

    explicit constexpr IGunOperator(Actor* actor) noexcept : mActor(actor) {}

public:
    [[nodiscard]] static constexpr IGunOperator fromLivingEntity(Actor& entity) noexcept {
        return IGunOperator(&entity);
    }

    [[nodiscard]] static constexpr IGunOperator fromLivingEntity(Actor* entity) noexcept {
        return IGunOperator(entity);
    }

    [[nodiscard]] constexpr bool   valid() const noexcept { return mActor != nullptr; }
    [[nodiscard]] constexpr Actor* getActor() const noexcept { return mActor; }

    TACZ_NDAPI int64_t     getSynShootCoolDown() const;
    TACZ_NDAPI int64_t     getSynMeleeCoolDown() const;
    TACZ_NDAPI int64_t     getSynDrawCoolDown() const;
    TACZ_NDAPI bool        getSynIsBolting() const;
    TACZ_NDAPI ReloadState getSynReloadState() const;
    TACZ_NDAPI float       getSynAimingProgress() const;
    TACZ_NDAPI bool        getSynIsAiming() const;
    TACZ_NDAPI float       getSynSprintTime() const;

    TACZ_API void        initialData() const;
    TACZ_API void        draw() const;
    TACZ_API void        bolt() const;
    TACZ_API void        reload() const;
    TACZ_API void        unloadAmmo() const;
    TACZ_API void        cancelReload() const;
    TACZ_API void        fireSelect() const;
    TACZ_API void        zoom() const;
    TACZ_API void        melee() const;
    TACZ_API ShootResult shoot(float pitch, float yaw) const;
    TACZ_API ShootResult shoot(float pitch, float yaw, int64_t timestamp) const;
    TACZ_NDAPI bool      needCheckAmmo() const;
    TACZ_NDAPI bool      consumesAmmoOrNot() const;
    TACZ_NDAPI bool      getProcessedSprintStatus(bool sprint) const;
    TACZ_API void        aim(bool isAim) const;
    TACZ_API void        crawl(bool isCrawl) const;
    TACZ_API bool        nextBulletIsTracer(int tracerCountInterval) const;

    // IGunOperator.getCacheProperty: the attachment cache built by the last
    // AttachmentPropertyManager::postChangeEvent for this actor (draw, fire select, initialData,
    // attachment changes). nullopt before the first one. On a client the local player's own cache.
    TACZ_NDAPI std::optional<modifier::AttachmentCacheProperty> getCacheProperty() const;
    // IGunOperator.updateCacheProperty: replaces the stored cache.
    TACZ_API void updateCacheProperty(modifier::AttachmentCacheProperty cacheProperty) const;
};

} // namespace tacz::api::entity
