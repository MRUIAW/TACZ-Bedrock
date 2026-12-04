#include "tacz/api/entity/IGunOperator.h"

#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/actor/Actor.h"

#include "gun/SyncedShooterData.h"
#include "server/Shooter.h"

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

} // namespace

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

} // namespace tacz::api::entity
