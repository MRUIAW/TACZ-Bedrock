#include "tacz/api/client/gameplay/IClientPlayerGunOperator.h"

#ifdef TACZ_CLIENT
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/legacy/ActorRuntimeID.h"

#include "client/CrawlIntent.h"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientShooter.h"
#endif

namespace tacz::api::client::gameplay {

#ifdef TACZ_CLIENT
namespace {
// Only the local player has a client-side operator (Java: LocalPlayerMixin).
bool isLocal(Player const* player) {
    if (!player || !tacz::client::shooter::worldToken()) return false;
    auto client = ll::service::getClientInstance();
    return client && reinterpret_cast<Player const*>(client->getLocalPlayer()) == player;
}
} // namespace
#endif

entity::ShootResult IClientPlayerGunOperator::shoot() const {
#ifdef TACZ_CLIENT
    if (!isLocal(mPlayer)) return entity::ShootResult::UNKNOWN_FAIL;
    return tacz::client::shooter::apiShoot();
#else
    return entity::ShootResult::UNKNOWN_FAIL;
#endif
}

void IClientPlayerGunOperator::draw() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::apiDraw();
#endif
}

void IClientPlayerGunOperator::bolt() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::apiBolt();
#endif
}

void IClientPlayerGunOperator::reload() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::apiReload();
#endif
}

void IClientPlayerGunOperator::unloadAmmo() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::apiUnload();
#endif
}

void IClientPlayerGunOperator::inspect() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::apiInspect();
#endif
}

void IClientPlayerGunOperator::fireSelect() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::requestFireSelect();
#endif
}

void IClientPlayerGunOperator::aim(bool isAim) const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::aim::requestAim(isAim);
#else
    (void)isAim;
#endif
}

void IClientPlayerGunOperator::crawl(bool isCrawl) const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::crawlintent::request(isCrawl);
#else
    (void)isCrawl;
#endif
}

void IClientPlayerGunOperator::melee() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) tacz::client::shooter::apiMelee();
#endif
}

bool IClientPlayerGunOperator::isAim() const {
#ifdef TACZ_CLIENT
    if (!isLocal(mPlayer)) return false; // LocalPlayerAim.isAim: only the local player's clientIsAiming
    auto const aimSnap = tacz::client::aim::snapshot();
    return aimSnap.world && aimSnap.player == reinterpret_cast<uintptr_t>(mPlayer) && aimSnap.aiming;
#else
    return false;
#endif
}

bool IClientPlayerGunOperator::isCrawl() const {
#ifdef TACZ_CLIENT
    // LocalPlayerCrawl.isCrawling: only TaCZ's own crawl of the local player, not vanilla's.
    return isLocal(mPlayer) && tacz::client::crawlintent::isOverrideActive();
#else
    return false;
#endif
}

float IClientPlayerGunOperator::getClientAimingProgress(float partialTicks) const {
#ifdef TACZ_CLIENT
    if (!mPlayer) return 0.f;
    if (isLocal(mPlayer)) return tacz::client::aim::tickProgress(partialTicks);
    // Extension: other players have no LocalPlayerAim; their synced progress.
    return tacz::client::shooter::syncedAimingProgress(mPlayer->getRuntimeID().rawID);
#else
    (void)partialTicks;
    return 0.f;
#endif
}

int64_t IClientPlayerGunOperator::getClientShootCoolDown() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) return tacz::client::shooter::apiShootCoolDown();
#endif
    return -1;
}

entity::ReloadState IClientPlayerGunOperator::getClientReloadState() const {
#ifdef TACZ_CLIENT
    if (!mPlayer) return {};
    if (auto s = tacz::client::shooter::syncedSnapshot(mPlayer->getRuntimeID().rawID)) {
        auto const r = s->reload();
        return entity::ReloadState(static_cast<entity::ReloadState::StateType>(static_cast<int>(r.type)), r.countDown);
    }
#endif
    return {};
}

float IClientPlayerGunOperator::getClientSprintTimeS() const {
#ifdef TACZ_CLIENT
    if (!mPlayer) return 0.f;
    if (auto s = tacz::client::shooter::syncedSnapshot(mPlayer->getRuntimeID().rawID)) {
        return s->sprintTime();
    }
#endif
    return 0.f;
}

bool IClientPlayerGunOperator::isReadyToDraw() const { return false; }

void IClientPlayerGunOperator::resetDraw() const {}

bool IClientPlayerGunOperator::chargeShoot(bool isCharge) const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) return tacz::client::shooter::apiChargeShoot(isCharge);
#else
    (void)isCharge;
#endif
    return false;
}

float IClientPlayerGunOperator::getChargeProgress() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) return tacz::client::shooter::apiChargeProgress();
#endif
    return 0.f;
}

bool IClientPlayerGunOperator::isCharging() const {
#ifdef TACZ_CLIENT
    if (isLocal(mPlayer)) return tacz::client::shooter::apiIsCharging();
#endif
    return false;
}

} // namespace tacz::api::client::gameplay
