#include "tacz/api/entity/IGunOperator.h"
#include "tacz/api/entity/ITargetEntity.h"
#include "tacz/api/entity/KnockBackModifier.h"

#include <mutex>
#include <unordered_map>

#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/Actor.h"

#include "gun/SyncedShooterData.h"
#include "api/KnockBackInternal.h"
#include "server/Shooter.h"
#include "api/AttachmentCacheInternal.h"

#ifdef TACZ_CLIENT
#include "client/gameplay/ClientShooter.h"
#endif

namespace tacz::api::entity {
namespace {

ReloadState toApiReloadState(gun::ReloadState const& s) {
    return ReloadState(static_cast<ReloadState::StateType>(static_cast<int>(s.type)), s.countDown);
}

std::optional<gun::sync::Snapshot> snapshotFor(Actor const* actor) {
    if (!actor) return std::nullopt;
    // Prefer authoritative server state when available (dedicated server or integrated server).
    if (auto srv = server::shooter::syncedSnapshot(*actor)) return srv;
#ifdef TACZ_CLIENT
    if (auto cli = client::shooter::syncedSnapshot(actor->getRuntimeID().rawID)) return cli;
#endif
    return std::nullopt;
}

std::mutex                              gKnockBackMutex;
std::unordered_map<int64_t, double>     gKnockBackOverrides;

std::mutex                                                      gTargetEntityMutex;
std::unordered_map<std::string, std::shared_ptr<ITargetEntity>> gTargetEntityHandlers;

} // namespace

namespace detail {
void resetKnockBackStrength(int64_t uniqueId) {
    std::lock_guard lock(gKnockBackMutex);
    gKnockBackOverrides.erase(uniqueId);
}
} // namespace detail

int64_t IGunOperator::getSynShootCoolDown() const {
    if (auto s = snapshotFor(mActor)) return s->shootCoolDown();
    return -1;
}

int64_t IGunOperator::getSynMeleeCoolDown() const {
    if (auto s = snapshotFor(mActor)) return s->meleeCoolDown();
    return -1;
}

int64_t IGunOperator::getSynDrawCoolDown() const {
    if (auto s = snapshotFor(mActor)) return s->drawCoolDown();
    return -1;
}

bool IGunOperator::getSynIsBolting() const {
    if (auto s = snapshotFor(mActor)) return s->isBolting();
    return false;
}

ReloadState IGunOperator::getSynReloadState() const {
    if (auto s = snapshotFor(mActor)) return toApiReloadState(s->reload());
    return {};
}

float IGunOperator::getSynAimingProgress() const {
    if (auto s = snapshotFor(mActor)) return s->aimingProgress();
    return 0.f;
}

bool IGunOperator::getSynIsAiming() const {
    if (auto s = snapshotFor(mActor)) return s->isAiming();
    return false;
}

float IGunOperator::getSynSprintTime() const {
    if (auto s = snapshotFor(mActor)) return s->sprintTime();
    return 0.f;
}

void IGunOperator::initialData() const {
    if (mActor) server::shooter::apiInitialData(*mActor);
}

void IGunOperator::draw() const {
    if (mActor) server::shooter::apiDraw(*mActor);
}

void IGunOperator::bolt() const {
    if (mActor) server::shooter::apiBolt(*mActor);
}

void IGunOperator::reload() const {
    if (mActor) server::shooter::apiReload(*mActor);
}

void IGunOperator::unloadAmmo() const {
    if (mActor) server::shooter::apiUnloadAmmo(*mActor);
}

void IGunOperator::cancelReload() const {
    if (mActor) server::shooter::apiCancelReload(*mActor);
}

void IGunOperator::fireSelect() const {
    if (mActor) server::shooter::apiFireSelect(*mActor);
}

void IGunOperator::zoom() const {
    if (mActor) server::shooter::apiZoom(*mActor);
}

void IGunOperator::melee() const {
    if (mActor) server::shooter::apiMelee(*mActor);
}

ShootResult IGunOperator::shoot(float pitch, float yaw) const {
    // Java default: GunTime.nowMillis() - baseTimestamp, resolved by the server state.
    return shoot(pitch, yaw, -1);
}

ShootResult IGunOperator::shoot(float pitch, float yaw, int64_t timestamp) const {
    if (!mActor) return ShootResult::UNKNOWN_FAIL;
    return server::shooter::apiShoot(*mActor, pitch, yaw, timestamp);
}

bool IGunOperator::needCheckAmmo() const {
    return mActor && server::shooter::apiNeedCheckAmmo(*mActor);
}

bool IGunOperator::consumesAmmoOrNot() const {
    return mActor && server::shooter::apiConsumesAmmoOrNot(*mActor);
}

bool IGunOperator::getProcessedSprintStatus(bool sprint) const {
    return mActor && server::shooter::apiGetProcessedSprintStatus(*mActor, sprint);
}

void IGunOperator::aim(bool isAim) const {
    if (mActor) server::shooter::apiAim(*mActor, isAim);
}

void IGunOperator::crawl(bool isCrawl) const {
    if (mActor) server::shooter::apiCrawl(*mActor, isCrawl);
}

bool IGunOperator::nextBulletIsTracer(int tracerCountInterval) const {
    return mActor && server::shooter::apiNextBulletIsTracer(*mActor, tracerCountInterval);
}

std::optional<modifier::AttachmentCacheProperty> IGunOperator::getCacheProperty() const {
    if (!mActor) return std::nullopt;
    return modifier::internal::cacheOf(*mActor, modifier::internal::sideOf(*mActor));
}

void IGunOperator::updateCacheProperty(modifier::AttachmentCacheProperty cacheProperty) const {
    if (mActor) modifier::internal::update(*mActor, modifier::internal::sideOf(*mActor), std::move(cacheProperty));
}

void KnockBackModifier::resetKnockBackStrength() const {
    if (!mActor) return;
    auto const id = mActor->getOrCreateUniqueID().rawID;
    std::lock_guard lock(gKnockBackMutex);
    gKnockBackOverrides.erase(id);
}

double KnockBackModifier::getKnockBackStrength() const {
    if (!mActor) return -1.0;
    auto const id = mActor->getOrCreateUniqueID().rawID;
    std::lock_guard lock(gKnockBackMutex);
    auto it = gKnockBackOverrides.find(id);
    return it != gKnockBackOverrides.end() ? it->second : -1.0;
}

void KnockBackModifier::setKnockBackStrength(double strength) const {
    if (!mActor) return;
    auto const id = mActor->getOrCreateUniqueID().rawID;
    std::lock_guard lock(gKnockBackMutex);
    if (strength < 0.0) {
        gKnockBackOverrides.erase(id);
    } else {
        gKnockBackOverrides[id] = strength;
    }
}

void TargetEntityRegistry::registerHandler(std::string const& actorTypeId, std::shared_ptr<ITargetEntity> handler) {
    if (actorTypeId.empty()) return;
    std::lock_guard lock(gTargetEntityMutex);
    if (!handler) {
        gTargetEntityHandlers.erase(actorTypeId);
    } else {
        gTargetEntityHandlers[actorTypeId] = std::move(handler);
    }
}

void TargetEntityRegistry::unregisterHandler(std::string const& actorTypeId) {
    std::lock_guard lock(gTargetEntityMutex);
    gTargetEntityHandlers.erase(actorTypeId);
}

std::shared_ptr<ITargetEntity> TargetEntityRegistry::findHandler(std::string const& actorTypeId) {
    std::lock_guard lock(gTargetEntityMutex);
    auto it = gTargetEntityHandlers.find(actorTypeId);
    return it != gTargetEntityHandlers.end() ? it->second : nullptr;
}

} // namespace tacz::api::entity
