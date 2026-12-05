#include "tacz/api/client/gameplay/IClientPlayerGunOperator.h"

#ifdef TACZ_CLIENT
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/legacy/ActorRuntimeID.h"

#include "client/CrawlIntent.h"
#include "client/animation/GunAnimation.h"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientShooter.h"
#include "net/CrawlIntentPacket.h"
#include "net/GunPackets.h"
#endif

namespace tacz::api::client::gameplay {

entity::ShootResult IClientPlayerGunOperator::shoot() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return entity::ShootResult::UNKNOWN_FAIL;
    auto const snap = tacz::client::shooter::syncedSnapshot(mPlayer->getRuntimeID().rawID);
    if (snap && snap->shootCoolDown() > 0) return entity::ShootResult::COOL_DOWN;
    net::ShootPacket{0, 0}.sendToServer();
    tacz::client::anim::shoot();
    return entity::ShootResult::SUCCESS;
#else
    return entity::ShootResult::UNKNOWN_FAIL;
#endif
}

void IClientPlayerGunOperator::draw() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    net::DrawPacket{}.sendToServer();
#endif
}

void IClientPlayerGunOperator::bolt() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    net::BoltPacket{}.sendToServer();
    tacz::client::anim::bolt();
#endif
}

void IClientPlayerGunOperator::reload() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    net::ReloadPacket{}.sendToServer();
    tacz::client::anim::reload();
#endif
}

void IClientPlayerGunOperator::unloadAmmo() const {
#ifdef TACZ_CLIENT
    // Unload is mediated by server scope/sequence; no-op when not in active client gameplay.
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
#endif
}

void IClientPlayerGunOperator::inspect() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    tacz::client::anim::inspect();
#endif
}

void IClientPlayerGunOperator::fireSelect() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    tacz::client::shooter::requestFireSelect();
#endif
}

void IClientPlayerGunOperator::aim(bool isAim) const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    net::AimPacket{isAim}.sendToServer();
#else
    (void)isAim;
#endif
}

void IClientPlayerGunOperator::crawl(bool isCrawl) const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    net::CrawlIntentPacket{isCrawl, 0}.sendToServer();
#else
    (void)isCrawl;
#endif
}

void IClientPlayerGunOperator::melee() const {
#ifdef TACZ_CLIENT
    if (!mPlayer || !tacz::client::shooter::worldToken()) return;
    tacz::client::anim::meleeStart(gun::melee::Source::Default, false);
#endif
}

bool IClientPlayerGunOperator::isAim() const {
#ifdef TACZ_CLIENT
    if (!mPlayer) return false;
    auto const aimSnap = tacz::client::aim::snapshot();
    if (aimSnap.world && aimSnap.player == reinterpret_cast<uintptr_t>(mPlayer)) {
        return aimSnap.aiming;
    }
    return tacz::client::shooter::syncedIsAiming();
#else
    return false;
#endif
}

bool IClientPlayerGunOperator::isCrawl() const {
#ifdef TACZ_CLIENT
    if (!mPlayer) return false;
    return mPlayer->isCrawling() || tacz::client::crawlintent::isOverrideActive();
#else
    return false;
#endif
}

float IClientPlayerGunOperator::getClientAimingProgress(float partialTicks) const {
    (void)partialTicks;
#ifdef TACZ_CLIENT
    if (!mPlayer) return 0.f;
    auto const aimSnap = tacz::client::aim::snapshot();
    if (aimSnap.world && aimSnap.player == reinterpret_cast<uintptr_t>(mPlayer)) {
        return aimSnap.progress;
    }
    return tacz::client::shooter::syncedAimingProgress(mPlayer->getRuntimeID().rawID);
#else
    return 0.f;
#endif
}

int64_t IClientPlayerGunOperator::getClientShootCoolDown() const {
#ifdef TACZ_CLIENT
    if (!mPlayer) return -1;
    if (auto s = tacz::client::shooter::syncedSnapshot(mPlayer->getRuntimeID().rawID)) {
        return s->shootCoolDown();
    }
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

} // namespace tacz::api::client::gameplay
