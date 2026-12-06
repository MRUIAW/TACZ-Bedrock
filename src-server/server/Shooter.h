#pragma once

#include <cstdint>
#include <optional>

#include "gun/ChargeRules.h"
#include "gun/SyncedShooterData.h"
#include "tacz/api/entity/ShootResult.h"

class Actor;
class Player;

// Server-side gun operation for players, after TACZ's LivingEntityShoot / LivingEntityFireSelect
// / LivingEntityReload and ModernKineticGunScriptAPI.shootOnce:
// - trigger packets are checked against the fire-rate cooldown, the client clock, reloading and
//   the gun's ammo; each round consumes ammo and spawns bullets (bursts over server ticks);
// - fire-select packets cycle the fire mode;
// - reload packets start a reload that the gun's Lua script (or TACZ's default logic) advances
//   every server tick; the state is sent to the client on every change. Ammo comes from items
//   carrying TACZ's AmmoId NBT; creative players reload for free.
//
// Not yet: bolt action, draw/sprint/melee locks, heat, Lua `shoot` overrides, attachments
// (extended magazines), inventory-fed ammo, third-person sounds for other players.
namespace tacz::server::shooter {

void enable();
void disable();
void onPackReload();
void diagnosticShot(int64_t shooterKey);
void setShootNetworkCheck(bool enabled, bool persist = true);
bool shootNetworkCheck();
void setShootCooldownCheck(bool enabled, bool persist = true);
bool shootCooldownCheck();
// Thread-safe read-only snapshot of an actor's synchronized shooter state (for IGunOperator).
std::optional<gun::sync::Snapshot> syncedSnapshot(Actor const& actor);

std::optional<gun::ChargeState> chargeStateForApiTest(Player const& player);
bool failReloadTickForApiTest(Player& player);

// Server-side operator actions for tacz::api::entity::IGunOperator.
// AttachmentPropertyManager.postChangeEvent after a successful refit change (server cache).
void onRefitChanged(Player& player);
void                          apiInitialData(Actor& actor);
void                          apiDraw(Actor& actor);
void                          apiBolt(Actor& actor);
void                          apiReload(Actor& actor);
void                          apiUnloadAmmo(Actor& actor);
void                          apiCancelReload(Actor& actor);
void                          apiFireSelect(Actor& actor);
void                          apiZoom(Actor& actor);
void                          apiMelee(Actor& actor);
api::entity::ShootResult      apiShoot(Actor& actor, float pitch, float yaw, int64_t timestamp);
bool                          apiNeedCheckAmmo(Actor const& actor);
bool                          apiConsumesAmmoOrNot(Actor const& actor);
bool                          apiGetProcessedSprintStatus(Actor const& actor, bool sprint);
void                          apiAim(Actor& actor, bool isAim);
void                          apiCrawl(Actor& actor, bool isCrawl);
bool                          apiNextBulletIsTracer(Actor& actor, int tracerCountInterval);

} // namespace tacz::server::shooter
