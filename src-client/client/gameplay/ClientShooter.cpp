#include "client/gameplay/ClientShooter.h"
#include "client/render/BulletHoles.h"
#include "client/BulletExperiment.h"

#include <array>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include <type_traits>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/client/ClientJoinLevelEvent.h"
#include "ll/api/event/client/ClientStartJoinLevelEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/world/ClientLevelTickEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/network/packet/Packet.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/MinecraftGame.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/input/HIDController.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/level/Level.h"

#include "client/sound/GunSound.h"
#include "client/HitDiagnostic.h"
#include "client/HitInput.h"
#include "client/RecoilSync.h"
#include "client/animation/GunAnimation.h"
#include "client/animation/ViewTurnInertia.h"
#include "client/gameplay/ClientAim.h"
#include "client/gameplay/ClientRecoil.h"
#include "client/render/GunRenderer.h"
#include "client/ui/GunHud.h"
#include "gun/ShootRules.h"
#include "gun/Sprint.h"
#include "gun/DrawRules.h"
#include "gun/ClientWorldSession.h"
#include "gun/ClientStateLock.h"
#include "gun/ClientTickGate.h"
#include "gun/ChargeRules.h"
#include "gun/BoltRules.h"
#include "gun/HeatSync.h"
#include "debug/RecoilPushDebug.h"
#include "mod/TaczMod.h"
#include "nbt/AmmoItem.h"
#include "nbt/InventoryAmmo.h"
#include "nbt/StackLimitProbe.h"
#include "nbt/GunItem.h"
#include "net/GunPackets.h"
#include "net/ChargeInputPacket.h"

namespace tacz::client::shooter {
namespace {

using Clock = std::chrono::steady_clock;

int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }
int64_t systemNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

// Written from the window procedure / packet threads, consumed in frame().
std::atomic<bool> triggerDown{false};
std::atomic<bool> triggerReleased{false}; // retain up/down pairs between rendered frames
std::atomic<bool> resetPending{false};
std::atomic<bool> reloadKeyPressed{false};
std::atomic<bool> fireSelectPressed{false};
std::atomic<bool> inspectPressed{false};
std::array<std::atomic<bool>, 3> actionKeyDown{}; // rising edges, not OS key repeat
gun::ClientWorldSession worldSession;
std::atomic<IClientInstance const*> joinedClient{nullptr}; // identity only; input callbacks also read it

using FrameSignature = void (MinecraftGame::*)();
using LeaveSignature = void (ClientInstance::*)(bool, bool);
static_assert(std::is_same_v<decltype(&MinecraftGame::$update), FrameSignature>);
static_assert(std::is_same_v<decltype(&ClientInstance::_requestLeaveGameImpl), LeaveSignature>);

// Packet threads only decode/enqueue. Entity resolution, store and consumers are
// frame-owned, as with ServerMessageUpdateEntityData.java:42-61's main-thread work.
std::mutex serverStateMutex;
struct SyncedReply {
    gun::sync::Message message;
    uint64_t world;
};
std::vector<SyncedReply> serverDataInbox;
gun::sync::EntityStore syncedEntities;
uint64_t localRuntimeId = 0; // frame-owned local-player view, not a cached actor pointer
gun::sync::Snapshot const& localSyncedState() { return syncedEntities.local(worldSession.current(), localRuntimeId); }
gun::ReloadStateType reloadType() { return localSyncedState().reload().type; }
std::optional<gun::SprintIntentScope> sprintLife;
std::optional<gun::HandSelection> sprintSelection;
std::optional<bool> previousAlive;
std::atomic<uint64_t> clientTickCount{0}; // tick listener may run on another thread
gun::ClientTickGate reloadCancelTickGate; // frame-owned; never gates shooting itself
gun::ClientTickGate autoBoltTickGate;
gun::ClientBoltLatch boltLatch;

// ClientLevelTickEvent is synchronous in ClientLevel::$_subTick, whereas frame()
// is after MinecraftGame::update. Do not assume an unproven native call/thread
// relationship: share only pure lock state and a copy of the last applied local
// view. Never hold this mutex across engine/network/sound/Lua calls.
std::mutex stateLockMutex;
gun::ClientStateLock stateLock;
gun::sync::Snapshot lockSyncedState;
uint64_t lockWorld = 0;
void acquireStateLock(gun::LockCondition condition) {
    auto world = worldSession.current();
    auto now = systemNowMs(); // LocalPlayerDataHolder uses System.currentTimeMillis
    std::lock_guard lock(stateLockMutex);
    if (!world || lockWorld != world) return;
    stateLock.lockState(condition, now);
}
bool stateLocked() {
    std::lock_guard lock(stateLockMutex);
    return lockWorld == worldSession.current() && stateLock.clientStateLock;
}
bool pendingNonShootLock() {
    std::lock_guard lock(stateLockMutex);
    return lockWorld == worldSession.current() && stateLock.pendingNonShoot();
}
void resetStateLock(bool newSession = false) {
    auto world = worldSession.current();
    boltLatch.reset(); // existing world/respawn reset path; no extra death cancellation
    std::lock_guard lock(stateLockMutex);
    stateLock.reset();
    if (newSession) lockSyncedState = {};
    lockWorld = world;
}
void tickStateLock() {
    auto world = worldSession.current();
    if (!world) return;
    auto now = systemNowMs();
    std::lock_guard lock(stateLockMutex);
    if (lockWorld != world) return;
    stateLock.tickStateLock(now, lockSyncedState);
}

// LocalPlayerDataHolder, reduced to what is implemented. Main thread only (frame()).
std::optional<int64_t> lastShot;                 // clientShootTimestamp
std::optional<int64_t> shotTimestamp;            // system time, for GunAnimationStateContext
std::optional<int64_t> previousShotTimestamp;    // clientLastShootTimestamp (previous trigger pull)
bool                   lastShotSucceeded = false; // ShootKey.lastTimeShootSuccess
bool                   dryFireArmed      = true;  // SoundPlayManager.DRY_SOUND_TRACK
std::atomic<int>       reloadTypePublished{0};
std::atomic<float> aimingProgressPublished{0}; // sensitivity hook may run outside frame()
std::atomic<bool> isAimingPublished{false};

// Burst follow-up shots. Animation sound keys now belong to ObjectAnimationRunner, not a
// second hard-coded reload timeline that would desynchronise Lua-selected animations.
struct PendingShot {
    Clock::time_point due;
    std::optional<pack::ResourceId> sound;
    float             pitch;
    int64_t triggerTimestamp;
    uint64_t muzzleEpoch=0; // cosmetic scope only; no effect on authoritative rounds
};
std::vector<PendingShot> pendingShots;

struct PredictedMode {
    pack::ResourceId gun;
    int slot;
    std::optional<pack::FireMode> mode;
    Clock::time_point at;
};
std::optional<PredictedMode> predictedMode; // frame thread only, as LocalPlayerFireSelect
std::optional<bool> chargeInputHeld;
bool chargeInputActive = false;
int64_t consumedChargeSequence = 0;
int64_t chargeScope = 1;

void clearChargeView() {
    ++chargeScope;
    chargeInputHeld.reset();
    chargeInputActive = false;
    consumedChargeSequence = 0;
    // Prevent a previously held gun's ready grant from driving this gun's effects.
    auto world = worldSession.current();
    if (world && localRuntimeId) syncedEntities.apply(world, {localRuntimeId, {
        {gun::sync::Key::ChargeProgress, 0.f}, {gun::sync::Key::IsCharging, false},
        {gun::sync::Key::ChargeReady, false}}});
}

std::mt19937& rng() {
    static std::mt19937 engine{std::random_device{}()};
    return engine;
}

float soundPitch() { return 0.9f + std::uniform_real_distribution<float>(0.0f, 0.125f)(rng()); }

struct HeldGun {
    nbt::GunItemState     state;
    pack::GunEntry const* entry;
};

void chargeInput(HeldGun const& gun, int slot, bool active, bool held) {
    if (!chargeInputHeld || *chargeInputHeld != held || chargeInputActive != active) {
        net::ChargeInputPacket{active, held, slot, gun.state.gunId.toString(), chargeScope}.sendToServer();
        chargeInputHeld = held;
        chargeInputActive = active;
    }
}

std::optional<HeldGun> heldGun(bool predict = false) {
    if (!worldSession.current()) return std::nullopt;
    auto client = ll::service::getClientInstance();
    if (!client || &*client != joinedClient.load()) return std::nullopt;
    auto* player = client->getLocalPlayer();
    if (!player) return std::nullopt;
    auto state = nbt::readGun(player->getSelectedItem());
    if (!state) return std::nullopt;
    auto const* entry = TaczMod::getInstance().gunPacks().gun(state->gunId);
    if (!entry) return std::nullopt;
    if (entry->data.heat) state->heat = syncedHeat(state->gunId, player->getSelectedItemSlot(), state->heat.value_or(gun::HeatState{}));
    if (predict && predictedMode) {
        auto const& p = *predictedMode;
        if (p.gun != state->gunId || p.slot != player->getSelectedItemSlot() || p.mode == state->fireMode
            || Clock::now() - p.at > std::chrono::milliseconds(250)) predictedMode.reset();
        else state->fireMode = p.mode;
    }
    return HeldGun{*state, entry};
}

bool inGameplay() {
    if (!worldSession.current()) return false;
    auto client = ll::service::getClientInstance();
    return client && &*client == joinedClient.load() && client->getLocalPlayer() && client->getScreenName().starts_with("hud_screen");
}

// ShootKey tests IGun, not whether its data/display is known or ready to fire.
bool hasMainHandGun() {
    if (!worldSession.current()) return false;
    auto client = ll::service::getClientInstance();
    if (!client || &*client != joinedClient.load()) return false;
    auto* player = client->getLocalPlayer();
    return player && nbt::readGun(player->getSelectedItem()).has_value();
}

std::optional<pack::ResourceId> displaySound(HeldGun const& gun, std::string const& key) {
    auto const& packs = TaczMod::getInstance().gunPacks();
    if (!gun.entry->index.display) return std::nullopt;
    auto const* display = packs.gunDisplay(*gun.entry->index.display);
    if (!display) return std::nullopt;
    auto it = display->sounds.find(key);
    return it == display->sounds.end() ? std::nullopt : std::optional{it->second};
}

void bolt() {
    if (stateLocked() || boltLatch.isBolting) return;
    auto gun = heldGun();
    if (!gun) return;
    auto client = ll::service::getClientInstance();
    auto player = client ? client->getLocalPlayer() : nullptr;
    if (!player) return;
    auto const& data = gun->entry->data;
    gun::BoltCheck check;
    check.hasDisplay = gun->entry->index.display && TaczMod::getInstance().gunPacks().gunDisplay(*gun->entry->index.display);
    check.type = data.bolt;
    check.ammo = {gun->state.ammo, gun->state.barrel};
    check.inventoryFed = data.reload.type == pack::FeedType::Inventory;
    check.needCheckAmmo = !player->isCreative();
    check.inventoryHasAmmo = nbt::gunReserve(*player, gun->state, data, check.needCheckAmmo) > 0;
    if (gun::clientBoltRefusal(check)) return;
    acquireStateLock(gun::LockCondition::Bolt);
    boltLatch.isBolting = true;
    net::BoltPacket{}.sendToServer();
    if (anim::hasStateMachine()) {
        sound::playGunSound(gun->state.gunId, "bolt", 1.f, 1.f, true);
        anim::bolt();
    }
}

void tickAutoBolt(std::optional<nbt::GunItemState> const& mainHand) {
    if (!mainHand) { boltLatch.observeItem(false, false); return; }
    bolt(); // independent of trigger hold, before chamber-based latch clearing (Java)
    boltLatch.observeItem(true, mainHand->barrel);
}

// LocalPlayerReload.reload.
void reload(HeldGun const& gun) {
    auto const& data = gun.entry->data;
    if (data.reload.type == pack::FeedType::Inventory) return;
    if (stateLocked()) return; // LocalPlayerReload.java:70-80, not local cooldown/presentation
    if (lastShot && nowMs() - *lastShot < 100) return;
    // canReload: not full and, outside creative, carrying the ammo.
    auto client = ll::service::getClientInstance();
    auto* player = client ? client->getLocalPlayer() : nullptr;
    if (!player) return;
    if (gun.state.ammo >= data.ammoAmount) return;
    bool creative = player->isCreative();
    if (!creative && !data.reload.infinite && nbt::gunReserve(*player, gun.state, data, true) <= 0) return;

    acquireStateLock(gun::LockCondition::Reload);
    clearChargeView();
    net::ReloadPacket{}.sendToServer();
    bool noAmmo = data.bolt == pack::Bolt::OpenBolt ? gun.state.ammo <= 0 : !gun.state.barrel;
    sound::stopTemporary(); // LocalPlayerReload.java:106, not animation keyframes
    sound::playGunSound(gun.state.gunId, noAmmo ? "reload_empty" : "reload_tactical", 1.f, 1.f, true);
    anim::reload();
}

// LocalPlayerShoot.shoot + doShoot. In continuous fire the shot is stamped one interval after
// the previous one instead of "now", so frame timing jitter does not change the fire rate: a
// frame that comes late is made up by the next one (TACZ gets the same effect by scheduling
// the shot `coolDown` ms after its tick on a timer thread).
bool shoot(HeldGun const& gun, int64_t now, bool chained) {
    auto const& data = gun.entry->data;
    auto        mode = gun.state.fireMode;
    auto heat = gun.state.heat.value_or(gun::HeatState{});
    if (data.heat && heat.locked) return false;
    if (gun::clientCooldownMs(data, mode, now, lastShot, heat.amount) > 0) return false;
    // LocalPlayerShoot.java:136,189-204: no general state-lock check, and never
    // use authoritative shoot cooldown as the cadence clock.
    if (pendingNonShootLock() || !gun::syncedShootPrecheck(localSyncedState())) return false;

    gun::GunAmmo ammo{gun.state.ammo, gun.state.barrel};
    int          rounds = gun::availableRounds(*data.bolt, ammo);
    if (data.reload.type == pack::FeedType::Inventory) {
        auto client = ll::service::getClientInstance();
        auto player = client ? client->getLocalPlayer() : nullptr;
        if (!player) return false;
        rounds = nbt::gunReserve(*player, gun.state, data, !player->isCreative());
        if (gun::hasChamberedRound(data.bolt, ammo.barrel) && rounds < std::numeric_limits<int>::max()) ++rounds;
    }
    if (rounds < 1) {
        if (dryFireArmed) {
            if (displaySound(gun, "dry_fire")) sound::playGunSound(gun.state.gunId, "dry_fire", 1.0f, soundPitch());
            dryFireArmed = false;
        }
        return false;
    }
    if (*data.bolt == pack::Bolt::ManualAction && !ammo.barrel) { bolt(); return false; }
    // Java checks the server-synced value after preCheck, before shot effects.
    if (gun::sprintBlocksShot(localSyncedState().sprintTime())) return false;

    int64_t interval = gun::triggerIntervalMs(data, mode, heat.amount);
    // A stall longer than an interval (loading, alt-tab) restarts the rhythm instead of
    // firing a catch-up double shot.
    bool    keepRhythm = chained && lastShot && now - *lastShot < interval * 2;
    int64_t shotAt     = keepRhythm ? *lastShot + interval : now;
    previousShotTimestamp = shotTimestamp;
    shotTimestamp      = systemNowMs();
    lastShot           = shotAt;
    acquireStateLock(gun::LockCondition::Shoot); // once per packet, not burst presentation round
    auto inputTick = hitinput::lastSentTick();
    hitdiag::shot(shotAt, inputTick);
    auto chargeSequence = data.chargeDataFor(mode) ? localSyncedState().chargeSequence() : 0;
    net::ShootPacket{shotAt, inputTick, chargeSequence}.sendToServer();
    if (chargeSequence) consumedChargeSequence = chargeSequence;
    recoil::shot(data.recoil, gun.state.gunId, shotAt);
    anim::shoot();
    auto muzzleEpoch=anim::presentedShot(gun.state.gunId);

    // Burst: one packet, `count` authoritative rounds; client follow-ups predict only
    // presentation (animation, sound and camera recoil), not damage/ammo consumption.
    auto shootSound = displaySound(gun, "shoot");
    if (auto inspect = displaySound(gun, "inspect")) sound::stopTemporary(*inspect); // Java:302 (not inspect_empty)
    if (shootSound) sound::playGunSound(gun.state.gunId, "shoot", 0.8f, soundPitch());
    int  burst  = mode == pack::FireMode::Burst ? std::min(std::max(data.burst.count, 1), rounds) : 1;
    auto period = std::chrono::milliseconds(gun::burstShootIntervalMs(data));
    for (int i = 1; i < burst; ++i) pendingShots.push_back({Clock::now() + period * i, shootSound, soundPitch(), shotAt,muzzleEpoch});
    return true;
}

// Logs once per world how often the frame hook runs, to confirm it is per frame and not per tick.
void measureFrameRate() {
    static std::optional<Clock::time_point> start;
    static int                              frames = 0;
    static bool                             logged = false;
    if (logged) return;
    if (!start) start = Clock::now();
    ++frames;
    auto elapsed = std::chrono::duration<double>(Clock::now() - *start).count();
    if (elapsed < 3.0) return;
    logger().info("[shoot] frame hook rate: {:.0f} Hz", frames / elapsed);
    logged = true;
}

void applyServerData(LocalPlayer& player) {
    auto world = worldSession.current();
    syncedEntities.begin(world);
    localRuntimeId = player.getRuntimeID().rawID;
    auto exists = [&](uint64_t id) { return id == localRuntimeId || player.getLevel().getRuntimeEntity(ActorRuntimeID{id}, false) != nullptr; };
    syncedEntities.prune(exists);
    std::vector<SyncedReply> replies;
    { std::lock_guard lock(serverStateMutex); replies.swap(serverDataInbox); }
    for (auto const& reply : replies) {
        if (!worldSession.accepts(reply.world) || !exists(reply.message.runtimeId)) continue;
        syncedEntities.apply(reply.world, reply.message);
    }
    // No synthetic cancel_reload on synced idle/refusal: Java's data update only
    // merges. Packs can read getReloadStateType (GunAnimationStateContext:242-248),
    // already supplied by GunAnimation::context; explicit cancel input stays below.
    reloadTypePublished = static_cast<int>(reloadType());
    aimingProgressPublished = localSyncedState().aimingProgress();
    isAimingPublished = localSyncedState().isAiming();
    {
        std::lock_guard lock(stateLockMutex);
        if (lockWorld == world) lockSyncedState = localSyncedState();
    }
}

// ShootKey.autoShoot and the reload / fire-select keys. Runs every rendered frame on the main thread.
void frame() {
    if (resetPending.exchange(false)) {
        triggerDown = false;
        triggerReleased = false;
        reloadKeyPressed = fireSelectPressed = inspectPressed = false;
        for (auto& down : actionKeyDown) down = false;
        {
            std::lock_guard lock(serverStateMutex);
            // A fresh session's initial sync may arrive before its first frame.
            // Keep ALL its entries; discard only retired-world queued work.
            std::erase_if(serverDataInbox, [](auto const& reply) {
                return !worldSession.accepts(reply.world);
            });
        }
        syncedEntities.begin(worldSession.current());
        localRuntimeId = 0;
        sprintLife.reset();
        sprintSelection.reset();
        previousAlive.reset();
        clientTickCount.store(0, std::memory_order_relaxed);
        reloadCancelTickGate.reset();
        autoBoltTickGate.reset();
        lastShot.reset();
        shotTimestamp.reset();
        previousShotTimestamp.reset();
        predictedMode.reset();
        clearChargeView();
        lastShotSucceeded = false;
        dryFireArmed      = true;
        reloadTypePublished = 0;
        aimingProgressPublished = 0;
        isAimingPublished = false;
        resetStateLock(true);
        pendingShots.clear();
        aim::clear();
        recoil::clear();
        anim::clear();
    }
    // LocalPlayer may already exist while its inventory/network is still loading. Draw
    // notifications and session initialization start only after onPlayerLoaded, not merely
    // on the first non-null player observed from MinecraftGame::update.
    if (!worldSession.current()) return;
    auto client = ll::service::getClientInstance();
    if (!client || &*client != joinedClient.load()) return;
    auto* player = client->getLocalPlayer();
    if (!player) return;
    gun::SprintIntentScope life{reinterpret_cast<uintptr_t>(player), static_cast<int>(player->getDimensionId()),
        player->isAlive() && !player->isDead() && !player->isSpectator()};
    // Read-only sampling in the existing frame callback; never adds client motion.
    // Remote BDS commands cannot toggle a separate client process without a packet.
    struct MotionTrace {
        uint64_t world = 0, revision = 0;
        gun::SprintIntentScope life{};
        glm::dvec3 position{0};
    };
    static MotionTrace motionTrace;
    recoilsync::frame(*player,worldSession.current(),clientTickCount.load());
    if (debug::recoilPush && life.usable) {
        auto p = player->getPosition();
        glm::dvec3 position{p.x,p.y,p.z};
        auto revision = debug::recoilPushRevision.load();
        if (motionTrace.world == worldSession.current() && motionTrace.life == life && motionTrace.revision == revision) {
            auto delta = position-motionTrace.position;
            if (glm::length(delta)>0) {
                auto v = player->getPosDelta();
                logger().info("[recoil-push-client] tick={} pos=({:.6f},{:.6f},{:.6f}) displacement=({:.6f},{:.6f},{:.6f}) posDelta=({:.6f},{:.6f},{:.6f})",
                    clientTickCount.load(),p.x,p.y,p.z,delta.x,delta.y,delta.z,v.x,v.y,v.z);
            }
        }
        motionTrace = {worldSession.current(),revision,life,position};
    } else motionTrace = {};
    bool alive = player->isAlive() && !player->isDead();
    // LocalPlayerMixin.java:125-128: reset after respawn, not on death or an
    // ordinary dimension/spectator change. Observe actual life, not usability.
    if (sprintLife && (sprintLife->actor != life.actor || (previousAlive && !*previousAlive && alive))) resetStateLock();
    previousAlive = alive;
    if (sprintLife && *sprintLife != life) {
        triggerDown = false; // no stale press across death/respawn or dimension/player replacement
        clearChargeView();
    }
    sprintLife = life;
    auto mainHand = nbt::readGun(player->getSelectedItem());
    gun::HandSelection selection{mainHand ? std::optional{mainHand->gunId} : std::nullopt, player->getSelectedItemSlot()};
    bool sprintSelectionChanged = !sprintSelection || *sprintSelection != selection;
    sprintSelection = selection; // actual gun identity even if pack data/display is unavailable
    auto gun = heldGun(true);
    bool selectionChanged = anim::held(gun ? std::optional{gun->state.gunId} : std::nullopt, player->getSelectedItemSlot());
    if (selectionChanged) {
        clearChargeView();
        recoil::clear();
        boltLatch.reset(); // LocalPlayerDraw.java:115-116
        acquireStateLock(gun::LockCondition::Draw); // LocalPlayerDraw.java:104-116
        net::DrawPacket{}.sendToServer();
        pendingShots.clear(); // do not kick the newly selected gun with an old burst
        lastShotSucceeded = false;
        lastShot.reset();
        shotTimestamp.reset();
        previousShotTimestamp.reset();
        predictedMode.reset();
    }
    auto const* display = gun && gun->entry->index.display
        ? TaczMod::getInstance().gunPacks().gunDisplay(*gun->entry->index.display) : nullptr;
    applyServerData(*player);
    if (gun::clientSprintCancelsReload(inGameplay() && life.usable, mainHand.has_value() && display,
        aim::nativeSprintIntent(*player), reloadType(), reloadCancelTickGate,
        clientTickCount.load(std::memory_order_relaxed))) {
        net::CancelReloadPacket{}.sendToServer();
        anim::cancelReload();
    }
    aim::frame(*client, *player, gun ? std::optional{gun->state.gunId} : std::nullopt,
        gun ? &gun->entry->data : nullptr, display, selectionChanged || sprintSelectionChanged, anim::aimAllowed(),
        gun::shootStopsSprint(inGameplay(), mainHand.has_value(),
            player->isSpectator(), triggerDown.load() || (chargeInputActive
                && localSyncedState().chargeScope() == chargeScope && localSyncedState().chargeReady())));
    if (gun && gun->entry->data.heat) gun->state.heat = syncedHeat(gun->state.gunId, player->getSelectedItemSlot(), gun->state.heat.value_or(gun::HeatState{}));
    // Observe every frame before shooting can consume a newly synced chambered round.
    boltLatch.observeItem(mainHand.has_value(), mainHand && mainHand->barrel);
    // Completed-tick marker is published AFTER tickStateLock. No engine/item/
    // sound/network work runs in that listener. Java LocalPlayerBolt reads only
    // its post-evaluation lock, local latch and main-hand item, not synced values.
    auto completedTick = clientTickCount.load(std::memory_order_acquire);
    if (completedTick && autoBoltTickGate.tryAcquire(completedTick)) tickAutoBolt(mainHand);
    if (inGameplay()) measureFrameRate();
    anim::movementTick();

    auto clockNow = Clock::now();
    for (size_t i = 0; i < pendingShots.size();) {
        if (pendingShots[i].due > clockNow) {
            ++i;
            continue;
        }
        if (gun) if (auto inspect = displaySound(*gun, "inspect")) sound::stopTemporary(*inspect);
        if (pendingShots[i].sound) {
            if (gun) sound::playGunSound(gun->state.gunId, "shoot", 0.8f, pendingShots[i].pitch);
            else sound::play(*pendingShots[i].sound, 0.8f, pendingShots[i].pitch, sound::Category::HighFrequency);
        }
        if (gun) recoil::shot(gun->entry->data.recoil, gun->state.gunId, pendingShots[i].triggerTimestamp, true);
        anim::shoot();
        if (gun && pendingShots[i].muzzleEpoch) anim::presentedShot(gun->state.gunId,pendingShots[i].muzzleEpoch);
        pendingShots.erase(pendingShots.begin() + static_cast<std::ptrdiff_t>(i));
    }

    bool wantsReload     = reloadKeyPressed.exchange(false);
    bool wantsFireSelect = fireSelectPressed.exchange(false);
    bool wantsInspect = inspectPressed.exchange(false);
    bool releasedSinceFrame = triggerReleased.exchange(false);
    lastShotSucceeded = gun::clientShotSucceededAfterInput(lastShotSucceeded, triggerDown.load(), releasedSinceFrame);
    if (gun && gun->entry->data.chargeDataFor(gun->state.fireMode)) {
        bool active = inGameplay() && life.usable;
        if (!active && chargeInputActive) { clearChargeView(); triggerDown = false; }
        // Forward a retained release before a fast repress, so the existing server
        // semi-auto latch observes both edges too. No progress/grant is invented.
        if (releasedSinceFrame && chargeInputHeld.value_or(false)) chargeInput(*gun, player->getSelectedItemSlot(), active, false);
        chargeInput(*gun, player->getSelectedItemSlot(), active, active && triggerDown.load());
    }
    if (!inGameplay() || player->isSpectator()) return;
    if (!gun) {
        lastShotSucceeded = false;
        return;
    }
    if (wantsFireSelect && !stateLocked()) {
        if (displaySound(*gun, "fire_select")) sound::playGunSound(gun->state.gunId, "fire_select", 1.0f, 1.0f);
        net::FireSelectPacket{}.sendToServer();
        gun->state.fireMode = gun::nextFireMode(gun->entry->data.fireModes, gun->state.fireMode);
        clearChargeView();
        predictedMode = PredictedMode{gun->state.gunId, player->getSelectedItemSlot(), gun->state.fireMode, Clock::now()};
        anim::fireSelect();
    }
    if (wantsReload) reload(*gun);
    // Inspect checks at execution (reload above can acquire), but never acquires.
    if (wantsInspect && !stateLocked()) {
        bool empty = gun->entry->data.bolt == pack::Bolt::OpenBolt ? gun->state.ammo <= 0 : !gun->state.barrel;
        if (gun->entry->data.reload.type == pack::FeedType::Inventory && gun->entry->data.bolt == pack::Bolt::OpenBolt)
            empty = nbt::gunReserve(*player, gun->state, gun->entry->data, !player->isCreative()) <= 0;
        sound::stopTemporary(); // LocalPlayerInspect.java:51
        sound::playGunSound(gun->state.gunId, empty ? "inspect_empty" : "inspect", 1.f, 1.f, true);
        anim::inspect();
    }

    bool chargeGun = gun->entry->data.chargeDataFor(gun->state.fireMode) != nullptr;
    if (chargeGun && triggerDown && dryFireArmed
        && gun::availableRounds(*gun->entry->data.bolt, {gun->state.ammo, gun->state.barrel}) < 1) {
        if (displaySound(*gun, "dry_fire")) sound::playGunSound(gun->state.gunId, "dry_fire", 1.f, soundPitch());
        dryFireArmed = false;
    }
    if (!triggerDown) {
        lastShotSucceeded = false;
        dryFireArmed      = true;
        if (!chargeGun) return;
    }
    bool continuous = gun::firesContinuously(gun->entry->data, gun->state.fireMode);
    auto actions = gun::clientChargeActions(gun->entry->data.chargeDataFor(gun->state.fireMode),
        triggerDown.load(), continuous, lastShotSucceeded, localSyncedState().chargeReady(),
        localSyncedState().chargeScope(), chargeScope, localSyncedState().chargeSequence(), consumedChargeSequence,
        gun::isReloading(reloadType()), reloadCancelTickGate, clientTickCount.load(std::memory_order_relaxed));
    // Java's shoot attempts/cancellation run once per client tick (ShootKey.java:
    // 40-43, LocalPlayerMixin.java:169-172). Only cancel side effects are tick-gated;
    // retain frame-driven shooting and success-only semi-auto press consumption.
    if (actions.cancelReload) {
        net::CancelReloadPacket{}.sendToServer();
        anim::cancelReload();
    }
    if (!actions.attemptShoot) return;
    if (shoot(*gun, nowMs(), continuous && lastShotSucceeded)) lastShotSucceeded = true;
}

class SyncedShooterDataHandler final : public ll::network::PacketHandlerBase<SyncedShooterDataHandler, net::SyncedShooterDataPacket> {
public:
    void handlePacket(NetworkIdentifier const&, NetEventCallback&, ll::network::PacketSide, net::SyncedShooterDataPacket const& packet) const {
        auto world = worldSession.current();
        if (!world) return;
        auto decoded = packet.transportError == gun::sync::DecodeError::None
            ? gun::sync::decode(packet.payload) : gun::sync::DecodeResult{packet.transportError, {}};
        if (!decoded) return; // preserve whole-packet rejection; acceptance sync logs retired
        std::lock_guard lock(serverStateMutex);
        if (worldSession.accepts(world)) serverDataInbox.push_back({std::move(decoded.message), world});
    }
};

void updateCameraRecoil() {
    if (!worldSession.current()) { recoil::clear(); return; }
    auto client = ll::service::getClientInstance();
    if (!client || &*client != joinedClient.load()) { recoil::clear(); return; }
    auto* player = client->getLocalPlayer();
    if (player) recoil::update(*client, *player);
    else recoil::clear();
}

// Main-thread, frame-accurate adapter. This is OUTSIDE MinecraftGame::update's native
// registry scopes; animations must not construct engine inventory objects here.
LL_TYPE_INSTANCE_HOOK(ShooterFrameHook, ll::memory::HookPriority::Normal, MinecraftGame, &MinecraftGame::$update, void) {
    origin();
    try {
        frame();
        updateCameraRecoil();
        anim::update();
        render::diagnoseFrame();
    } catch (std::exception const& e) {
        logger().error("Shooter frame failed: {}", e.what());
    } catch (...) {
        logger().error("Shooter frame failed");
    }
}

void clearSyncedData() {
    {
        std::lock_guard lock(serverStateMutex);
        serverDataInbox.clear();
    }
    syncedEntities.clear();
    localRuntimeId = 0;
    clientTickCount.store(0, std::memory_order_relaxed);
    reloadCancelTickGate.reset();
    autoBoltTickGate.reset();
    boltLatch.reset();
    clearChargeView();
    reloadTypePublished = 0;
    aimingProgressPublished = 0;
    isAimingPublished = false;
    {
        std::lock_guard lock(stateLockMutex);
        stateLock.reset();
        lockSyncedState = {};
        lockWorld = 0;
    }
}

void endWorld(IClientInstance const* client) {
    if (!worldSession.current() || !client || joinedClient.load() != client) return;
    // Do not look up the primary client here: it can already have been detached from the
    // global service when exit callbacks arrive. Request-leave runs before that teardown.
    sound::stopAllTracked(); // SoundPlayManager:315-322, before world token closes
    hitdiag::clear();
    bullet::clear();
    holes::clear();
    hitinput::clear();
    recoilsync::clear();
    worldSession.close();
    clearSyncedData();
    turn::clear();
    nbt::releaseStackLimitProbe();
    hud::releaseWorld(client);
    recoil::requestClear();
    render::releaseWorld(client);
    joinedClient = nullptr;
    triggerDown = false;
    resetPending = true;
    for (auto& down : actionKeyDown) down = false;
    logger().info("[world] exit: queued work invalidated; GPU cache released");
}

// Covers both synchronous and async leave requests before native world/resource teardown;
// ClientExitLevelEvent remains an idempotent fallback (not all leave paths logged it in 0.3.8).
LL_TYPE_INSTANCE_HOOK(LeaveWorldHook, ll::memory::HookPriority::Normal, ClientInstance,
    &ClientInstance::_requestLeaveGameImpl, void, bool switchScreen, bool sync) {
    endWorld(this);
    origin(switchScreen, sync);
}

bool                                  hooked = false;
bool leaveHooked = false;
std::array<ll::event::ListenerPtr, 6> listeners;

} // namespace

gun::ReloadStateType reloadState() { return static_cast<gun::ReloadStateType>(reloadTypePublished.load()); }
float syncedAimingProgress() { return worldSession.current() ? aimingProgressPublished.load() : 0; }
bool syncedIsAiming() { return worldSession.current() && isAimingPublished.load(); }
gun::HeatState syncedHeat(pack::ResourceId const& gunId, int slot, gun::HeatState fallback) {
    auto world = worldSession.current();
    if (!world) return {};
    std::lock_guard lock(stateLockMutex);
    if (lockWorld != world) return {};
    auto const& state = lockSyncedState;
    return state.heatIdentity() == gun::heatIdentity(gunId, slot)
        ? gun::HeatState{state.heatAmount(), state.isOverheatLocked()} : fallback;
}
uint64_t worldToken() { return worldSession.current(); }
bool ownsClient(IClientInstance const* client) { return worldSession.current() && client && joinedClient.load()==client; }

AnimationTiming animationTiming() {
    AnimationTiming result;
    if (auto gun = heldGun(true)) {
        if (auto charge = gun->entry->data.chargeDataFor(gun->state.fireMode)) {
            result.charging = localSyncedState().chargeScope() == chargeScope && localSyncedState().isCharging();
            result.chargeProgress = localSyncedState().chargeScope() == chargeScope ? localSyncedState().chargeProgress() : 0;
            result.maxCharge = charge->maxCharge;
            result.chargeThreshold = charge->fireThreshold;
        }
        auto heat = gun->state.heat.value_or(gun::HeatState{}).amount;
        result.interval = gun::triggerIntervalMs(gun->entry->data, gun->state.fireMode, heat);
        result.cooldown = gun::clientCooldownMs(gun->entry->data, gun->state.fireMode, nowMs(), lastShot, heat);
        result.fireMode = gun->state.fireMode ? static_cast<int>(*gun->state.fireMode) : 3;
    }
    result.lastShootTimestamp = previousShotTimestamp.value_or(-1);
    return result;
}
void adjustShootInterval(int64_t delta) {
    for (auto t : {lastShot, shotTimestamp}) {
        if (t && ((delta > 0 && *t > std::numeric_limits<int64_t>::max() - delta)
            || (delta < 0 && *t < std::numeric_limits<int64_t>::min() - delta))) {
            throw std::overflow_error("animation shoot timestamp overflow");
        }
    }
    if (lastShot) *lastShot += delta;
    if (shotTimestamp) *shotTimestamp += delta;
}

void enable() {
    recoilsync::enable();
    auto& bus = ll::event::EventBus::getInstance();

    listeners[0] = bus.emplaceListener<ll::event::input::MouseInputEvent>([](ll::event::input::MouseInputEvent& event) {
        if (event.actionButtonId() == MouseAction::ActionRight) {
            bool gameplay = inGameplay();
            if (aim::mouse(event.buttonData() == MouseAction::DataDown, gameplay, gameplay && heldGun().has_value())) event.cancel();
            return;
        }
        if (event.actionButtonId() != MouseAction::ActionLeft) return;
        bool down = event.buttonData() == MouseAction::DataDown;
        if (!down) { triggerDown = false; triggerReleased = true; } // retain release even across a fast repress
        if (!inGameplay() || !hasMainHandGun()) return;
        // Both edges are swallowed while a gun is held (verified in 0.1.x: no mining, no attack).
        event.cancel();
        if (down) triggerDown = true;
    });

    // TACZ's default keys: G fire select, R reload, H inspect.
    listeners[1] = bus.emplaceListener<ll::event::input::KeyInputEvent>([](ll::event::input::KeyInputEvent& event) {
        int key = event.keyCode();
        if (key != 'G' && key != 'R' && key != 'H') return;
        bool wasDown = actionKeyDown[key == 'G' ? 0 : key == 'R' ? 1 : 2].exchange(event.isDown());
        if (!event.isDown() || event.controller().mTextboxIsFocused) return;
        if (!inGameplay() || !heldGun()) return;
        event.cancel();
        if (wasDown) return;
        (key == 'G' ? fireSelectPressed : key == 'H' ? inspectPressed : reloadKeyPressed) = true;
    });

    listeners[2] = bus.emplaceListener<ll::event::ClientExitLevelEvent>([](ll::event::ClientExitLevelEvent& event) {
        endWorld(&event.self());
    });
    listeners[3] = bus.emplaceListener<ll::event::ClientLevelTickEvent>([](ll::event::ClientLevelTickEvent&) {
        holes::tick();
        hitdiag::tick();
        aim::tick();
        tickStateLock(); // LocalPlayerMixin.java:109-113; real client tick, never frame cadence
        if (worldSession.current()) clientTickCount.fetch_add(1, std::memory_order_release);
        turn::tick(); // one fixed bob step per real client tick, even without a gun
        anim::captureMovementTick();
    });
    listeners[4] = bus.emplaceListener<ll::event::ClientJoinLevelEvent>([](ll::event::ClientJoinLevelEvent& event) {
        auto client = ll::service::getClientInstance();
        if (!client || &*client != &event.self()) return;
        // Also retire a previous generation if a native transfer bypassed the leave event.
        endWorld(joinedClient.load());
        joinedClient = &event.self();
        uint64_t world;
        {
            std::lock_guard lock(serverStateMutex);
            serverDataInbox.clear();
            world = worldSession.open();
        }
        resetPending = true;
        logger().info("[world] local player loaded: generation {}", world);
    });
    listeners[5] = bus.emplaceListener<ll::event::ClientStartJoinLevelEvent>([](ll::event::ClientStartJoinLevelEvent& event) {
        endWorld(&event.self());
    });

    hooked = ShooterFrameHook::hook() == 0;
    aim::enable();
    recoil::enable();
    sound::enable();
    leaveHooked = LeaveWorldHook::hook() == 0;
    if (!leaveHooked) logger().warn("Cannot hook request-leave; event and GPU-generation fallbacks remain active");
    if (!hooked) logger().warn("Cannot hook MinecraftGame::update; guns cannot fire");
}

void disable() {
    recoilsync::disable();
    aim::disable();
    if (hooked) ShooterFrameHook::unhook();
    if (leaveHooked) LeaveWorldHook::unhook();
    recoil::disable();
    sound::disable();
    hooked = false;
    leaveHooked = false;
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    triggerDown  = false;
    sound::stopAllTracked(); // disable is full sound teardown, not tmpSoundInstance cancellation
    hitdiag::clear();
    hitinput::clear();
    worldSession.close();
    clearSyncedData();
    turn::clear();
    joinedClient = nullptr;
    resetPending = true;
    anim::clear();
}

} // namespace tacz::client::shooter
