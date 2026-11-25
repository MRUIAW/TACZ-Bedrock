#include "server/BulletSystem.h"
#include "server/Shooter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <fmt/format.h>
#include <glm/glm.hpp>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/server/ServerStoppingEvent.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/io/Logger.h"

#include "mc/deps/core/math/Vec2.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/deps/ecs/gamerefs_entity/GameRefsEntity.h"
#include "mc/deps/shared_types/legacy/actor/ActorDamageCause.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/server/commands/CommandUtils.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/world/actor/ActorDamageByChildActorSource.h"
#include "mc/world/actor/ActorDamageSource.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/ActorHurtResult.h"
#include "mc/world/actor/HurtParameters.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/ShapeType.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/TargetBlock.h"
#include "mc/world/phys/AABB.h"
#include "mc/world/phys/HitResult.h"
#include "mc/world/phys/HitResultType.h"

#include "debug/RenderDebug.h"
#include "gun/BulletBlockHit.h"
#include "gun/BulletHit.h"
#include "gun/BulletPhysics.h"
#include "gun/TracerCounter.h"
#include "gun/GunStats.h"
#include "gun/ShootRules.h"
#include "pack/AttachmentEffects.h"
#include "mod/TaczMod.h"
#include "net/HitFeedbackPacket.h"
#include "server/HitInput.h"
#include "gun/BulletExperiment.h"
#include "native/BulletWater.h"
#include "net/BulletPacket.h"
#include "gun/HitCandidates.h"
#include "net/AmmoVisualPacket.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "server/AmmoHitBlockEvent.h"
#include "native/BulletHole.h"
#include "net/BulletDebugHitPacket.h"
#include "net/BulletHolePacket.h"
#include "nbt/GunItem.h"
#include "ll/api/event/EventBus.h"
#include "gun/Explosion.h"
#include "server/AmmoExplosion.h"
#include "server/BulletKnockback.h"
#include "gun/BulletKnockback.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/attribute/SharedAttributes.h"

namespace tacz::server::bullet {
namespace {

using Cause = SharedTypes::Legacy::ActorDamageCause;

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

struct Bullet {
    ActorUniqueID     entity;
    ActorUniqueID     shooter;
    gun::BulletMotion motion;
    glm::dvec3        origin;
    gun::BulletDamage damage;
    int               pierce = 1;
    float             knockback = 0;
    bool              igniteEntity = false;
    int               igniteSeconds = 0;
    int               serial = 0;
    pack::ResourceId  gunId;
    std::string ammoId,displayId;
    bool explosive=false,tracer=false;
    float tracerSize=1;
    pack::ExplosionData explosion;
    int explosionDelay=0;
    uint64_t runtime = 0;
    int dimension = 0;
    std::vector<ActorUniqueID> viewers;
    bool experimentDiagnostic = false, placed = false, water = false;
    unsigned observedTicks = 0, placements = 0;
};

std::mutex          mutex;
std::vector<Bullet> bullets;
std::mutex tracerMutex; // lifecycle resets can run inside native damage callbacks
std::unordered_map<int64_t,uint64_t> tracerCounts;
int                 nextSerial = 1;
gun::DisplacementHistory targetHistory;
Level const* historyLevel = nullptr;

std::array<ll::event::ListenerPtr, 2> listeners;
uint64_t experimentTick = 0;
struct DiagnosticArm { gun::bullet::DiagnosticBudget budget; };
std::unordered_map<int64_t, DiagnosticArm> experimentArms;

Vec3       toVec3(glm::dvec3 v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }
glm::dvec3 toGlm(Vec3 const& v) { return {v.x, v.y, v.z}; }

// Not called: inherits the shooter's full real Bedrock movement (grounded Y
// excluded). This does not match Java server-side getDeltaMovement(), normally
// ~0 horizontally while walking, sprinting or flying. Retained compiled for review.
[[maybe_unused]] glm::dvec3 unusedFullBedrockShooterInheritance(Player& shooter) {
    auto inherited = toGlm(shooter.getPosDelta());
    if (shooter.isOnGround()) inherited.y = 0;
    return inherited;
}

void place(Actor& actor, gun::BulletMotion const& motion) {
    auto rot = motion.rotation();
    if (debug::bulletMoveMode == 1) {
        actor.teleport(toVec3(motion.pos), actor.getDimensionId(), Vec2{rot.x, rot.y});
    } else {
        actor.moveTo(toVec3(motion.pos), Vec2{rot.x, rot.y});
    }
}

void placeBullet(Actor& actor, Bullet& b, bool final = false) {
    if (!gun::bullet::placeDue(b.motion.age, final)) return;
    gun::bullet::Placement stamp;
    stamp.serial = b.serial; stamp.runtime = b.runtime; stamp.unique = b.entity.rawID; stamp.dimension = b.dimension;
    stamp.age = final ? static_cast<int>(b.observedTicks) : b.motion.age;
    stamp.pos = glm::vec3(b.motion.pos);
    // Ordered metadata precedes any native movement caused by this placement.
    // Never infer a position's age from the receiving client's tick phase.
    for (auto id : b.viewers) if (auto* viewer = actor.getLevel().fetchEntity(id,false); viewer && viewer->isPlayer())
        net::BulletPlacementPacket{stamp}.sendTo(*static_cast<Player*>(viewer));
    place(actor, b.motion); b.placed = true; ++b.placements;
}
void removeActor(Actor& actor, Bullet& b) {
    if (!b.placed) placeBullet(actor, b, true); // final authoritative endpoint, even between scheduled placements
    actor.remove();
}
void sendVisual(Level& level,Bullet const& b,bool removed=false,bool moved=false) {
    model::ammo::Message m;
    m.serial=b.serial; m.runtime=b.runtime; m.unique=b.entity.rawID; m.owner=b.shooter.rawID;
    m.dimension=b.dimension; m.age=b.motion.age; m.life=b.motion.life;
    m.velocity=b.motion.vel; m.ammo=b.ammoId; m.gun=b.gunId.toString(); m.display=b.displayId; m.removed=removed;
    m.tracer=b.tracer;
    m.tracerSize=b.tracerSize;
    if (removed && moved) m.tracerEnd=b.motion.pos;
    // A superset of native trackers, including clients joining or entering range
    // later. Metadata alone never creates an actor or extends native residency.
    level.forEachPlayer([&](Player& viewer) {
        if (viewer.getDimensionId()==b.dimension) net::AmmoVisualPacket{m}.sendTo(viewer);
        return true;
    });
}
void sendRemoval(Level& level, Bullet const& b,bool moved) {
    sendVisual(level,b,true,moved);
    gun::bullet::Message m;
    m.kind = gun::bullet::Kind::Remove; m.serial = b.serial; m.runtime = b.runtime;
    m.unique = b.entity.rawID; m.dimension = b.dimension; m.motion = b.motion;
    for (auto id : b.viewers) if (auto* viewer = level.fetchEntity(id, false); viewer && viewer->isPlayer())
        net::BulletPacket{m}.sendTo(*static_cast<Player*>(viewer));
}

void sendDebugHit(Level& level, int dimension, glm::dvec3 pos, bool entityHit, bool headshot) {
    if (level.isClientSide()) return;
    net::BulletDebugHitPacket const packet(
        model::hitboxdebug::HitMessage{dimension, pos, entityHit, headshot}
    );
    level.forEachPlayer([&](Player& player) {
        if (player.getDimensionId() != dimension) return true;
        auto const playerPos = player.getPosition();
        glm::dvec3 const delta{playerPos.x - pos.x, playerPos.y - pos.y, playerPos.z - pos.z};
        if (glm::dot(delta, delta) <= 128.0 * 128.0) {
            packet.sendTo(player);
        }
        return true;
    });
}
void experimentSummary(Bullet& b, char const* reason) {
    if (!b.experimentDiagnostic) return;
    logger().info("[bullet-exp-server-summary] serial={} ticks={} placements={} endpoint=({:.6f},{:.6f},{:.6f}) reason={}",
        b.serial,b.observedTicks,b.placements,b.motion.pos.x,b.motion.pos.y,b.motion.pos.z,reason);
    b.experimentDiagnostic = false;
}
void experimentLog(Bullet& b, Actor const* actor, bool alive) {
    if (!b.experimentDiagnostic) return;
    if (b.observedTicks <= 400) {
        auto p = actor ? toGlm(actor->getPosition()) : b.motion.pos;
        logger().info("[bullet-exp-server] serial={} age={} tick={} sim=({:.6f},{:.6f},{:.6f}) actor=({:.6f},{:.6f},{:.6f}) placed={} sync=every5 moveMode={} water={} alive={}",
            b.serial,b.motion.age,experimentTick,b.motion.pos.x,b.motion.pos.y,b.motion.pos.z,p.x,p.y,p.z,b.placed,
            debug::bulletMoveMode.load(),b.water,alive);
    }
    if (!alive || b.observedTicks >= 400) {
        experimentSummary(b,alive ? "diagnostic-window" : "removed");
    }
}

// TACZ splits each hit into an armour-reduced part and an armour-piercing part. Bedrock has no
// bullet damage type, so the piercing part uses the first cause the game does not reduce by
// armour; it is picked once at runtime instead of assuming which causes bypass armour.
Cause piercingCause() {
    static std::optional<Cause> chosen;
    if (!chosen) {
        for (Cause candidate : {Cause::Magic, Cause::Override, Cause::Void}) {
            ActorDamageSource source(candidate, {});
            if (!source.isReducedByArmorReduction()) {
                chosen = candidate;
                break;
            }
        }
        if (!chosen) {
            chosen = Cause::Projectile;
            logger().warn("No damage cause bypasses armour; armour_ignore has no effect");
        }
        logger().info("Armour-piercing bullet damage uses cause {}", static_cast<int>(*chosen));
    }
    return *chosen;
}

// TACZ BlockRayTrace: blocks tagged tacz:bullet_ignore (iron bars, fences, fence gates, leaves)
// let bullets through. Bedrock has no block tags, so the tag is matched by name.
bool bulletPassesThrough(Block const& block) {
    std::string_view name = block.getTypeName();
    if (auto colon = name.find(':'); colon != std::string_view::npos) name.remove_prefix(colon + 1);
    return name == "iron_bars" || name.ends_with("fence") || name.ends_with("fence_gate")
        || name.find("leaves") != std::string_view::npos;
}

// One hurt() call. TACZ clears the target's hurt cooldown before each part so full-auto fire
// is not swallowed by invulnerability frames.
bool applyDamage(Actor& target, Actor const& bulletActor, Actor const* shooter, float amount, Cause cause, bool knockback) {
    if (amount <= 0) return false;
    target.mInvulnerableTime = 0;
    target.mLastHurt         = 0;
    HurtParameters params(knockback, false);
    if (shooter) {
        ActorDamageByChildActorSource source(bulletActor, *shooter, cause);
        return static_cast<bool>(target.hurt(source, amount, params));
    }
    ActorDamageSource source(cause, {});
    return static_cast<bool>(target.hurt(source, amount, params));
}

// TACZ EntityUtil PROJECTILE_TARGETS plus the owner / same-vehicle exclusions. Bedrock has no
// isPickable, so only mobs and players are targets for now.
bool isTarget(Actor& candidate, Actor const& bulletActor, Actor const* shooter) {
    if (&candidate == &bulletActor || &candidate == shooter) return false;
    if (candidate.getTypeName() == "tacz:bullet") return false;
    if (!candidate.hasCategory(ActorCategory::Mob)) return false;
    if (candidate.isDead() || !candidate.isAlive() || candidate.isSpectator()) return false;
    if (shooter) {
        Actor* vehicle = shooter->getVehicle();
        if (vehicle && (&candidate == vehicle || candidate.getVehicle() == vehicle)) return false;
    }
    return true;
}

struct EntityHit {
    Actor*     actor;
    glm::dvec3 pos;
    double     distance; // from the segment start, for ordering
    bool       headshot;
};

struct PendingExplosion {
    Bullet bullet;
    ActorUniqueID target{};
    bool headshot=false;
};
struct PendingBlockHit {
    Bullet               bullet;
    BlockPos             blockPos;
    glm::dvec3           hitPos;
    model::hole::Message hole;
};
void queueExplosion(Bullet& b,glm::dvec3 position,std::vector<PendingExplosion>& pending,
    ActorUniqueID target={},bool headshot=false) {
    b.motion.pos=position;
    pending.push_back({b,target,headshot});
}

void dispatchBlockHits(
    Level&                          level,
    std::vector<PendingBlockHit>&   hits,
    gun::DisplacementHistory const& explosionHistory
) {
    for (auto& hit : hits) {
        auto& b = hit.bullet;
        auto* actor = level.fetchEntity(b.entity, false);
        if (!actor || actor->mRemoved || actor->getDimensionId() != b.dimension) continue;
        placeBullet(*actor, b, true);
        sendDebugHit(level, b.dimension, hit.hole.hit, false, false);
        auto& region = actor->getDimensionBlockSource();
        bool wasTarget = false;
        if (region.hasChunksAt(hit.blockPos, 0, false)) {
            auto const& struck = region.getBlock(hit.blockPos);
            bool const air = struck.isAir();
            wasTarget = !air && native::holeTarget(struck);
            switch (gun::blockhit::selectCallback(air, wasTarget, region.getLevel().isClientSide())) {
            case gun::blockhit::CallbackKind::TargetBlock:
                static_cast<TargetBlock const&>(struck.getBlockType())
                    ._processHitByProjectileAtPos(toVec3(hit.hitPos), region, hit.blockPos, *actor);
                break;
            case gun::blockhit::CallbackKind::VanillaProjectileHit:
                struck.getBlockType().onProjectileHit(region, hit.blockPos, *actor);
                break;
            case gun::blockhit::CallbackKind::None:
                break;
            }
        }
        if (b.explosive) {
            explodeAmmo(level, {b.entity, b.shooter, {}, b.dimension, hit.hitPos, b.explosion}, explosionHistory);
        } else if (region.hasChunksAt(hit.blockPos, 0, false)) {
            auto const& after = region.getBlock(hit.blockPos);
            bool const airAfter = after.isAir();
            if (gun::blockhit::shouldSendHole(
                    b.explosive, airAfter, wasTarget, !airAfter && native::holeTarget(after), hit.hole.face
                )) {
                level.forEachPlayer([&](Player& viewer) {
                    if (model::hole::recipient(viewer.getDimensionId(), toGlm(viewer.getFeetPos()), hit.hole)) {
                        net::BulletHolePacket{hit.hole}.sendTo(viewer);
                    }
                    return true;
                });
            }
        }
        if (auto* remaining = level.fetchEntity(b.entity, false); remaining && !remaining->mRemoved) {
            removeActor(*remaining, b);
        }
    }
}

std::vector<EntityHit> findEntityHits(
    BlockSource& region,
    Actor const& bulletActor,
    Actor const* shooter,
    glm::dvec3   from,
    glm::dvec3   to,
    Bullet const& bullet
) {
    std::vector<EntityHit> hits;
    auto bounds=gun::bulletScanBox(from,bullet.motion.vel);
    AABB scan{toVec3(bounds.min), toVec3(bounds.max)};
    std::vector<Actor*> candidates;
    for (Actor* candidate : region.getEntities(scan, 1.0f)) gun::appendHitCandidate(candidates, candidate);
    // LL getEntities scans chunk entities, not players. Stay in the bullet's
    // dimension/scan box and merge before the unchanged target/hitbox checks.
    // tickAll already owns mutex; this synchronous callback acquires no locks.
    bulletActor.getLevel().forEachPlayer([&](Player& player) {
        if (player.getDimensionId() == bulletActor.getDimensionId() && scan.intersects(player.getAABB()))
            gun::appendHitCandidate<Actor>(candidates, &player);
        return true;
    });
    for (Actor* candidate : candidates) {
        if (!candidate || !isTarget(*candidate, bulletActor, shooter)) continue;
        AABB const&       aabb = candidate->getAABB();
        gun::HitboxTarget target{
            {toGlm(aabb.min), toGlm(aabb.max)},
            targetHistory.velocity(candidate->getOrCreateUniqueID().rawID, toGlm(candidate->getPosition()), candidate->getDimensionId()),
            candidate->isPlayer(),
            candidate->isSneaking(),
            candidate->getVehicle() != nullptr,
        };
        auto pos = gun::clip(gun::fixedHitbox(target), from, to);
        if (!pos) continue;
        double eyeY = candidate->getHeadPos().y;
        hits.push_back({candidate, *pos, glm::length(*pos - from), gun::isHeadshot(pos->y, eyeY)});
    }
    std::ranges::sort(hits, {}, &EntityHit::distance);
    return hits;
}

void reportHit(Actor const*, std::string const& info) {
    logger().info("{}", info);
}

void hitEntity(Bullet& b, Actor&, Actor* shooter, EntityHit const& hit) {
    Actor& target = *hit.actor;
    double fromMuzzle = glm::length(hit.pos - b.origin);
    auto   split      = b.damage.onHit(fromMuzzle, hit.headshot);
    int    before     = target.getHealth();
    bool modern=gun::bulletknockback::enabled.load(std::memory_order_relaxed);
    auto targetId=target.getOrCreateUniqueID();
    auto& level=target.getLevel();
    auto damagePart=[&](float amount,Cause cause,bool legacyKnockback,char const* part) {
        auto* victim=level.fetchEntity(targetId,false);
        auto* projectile=level.fetchEntity(b.entity,false);
        auto* attacker=level.fetchEntity(b.shooter,false);
        if (!victim || !projectile || victim->getDimensionId()!=b.dimension) return false;
        auto before=toGlm(victim->getPosDelta());
        auto direction=attacker ? toGlm(attacker->getPosition())-toGlm(victim->getPosition()) : glm::dvec3{0};
        bool applied=applyDamage(*victim,*projectile,attacker,amount,cause,!modern && legacyKnockback);
        victim=level.fetchEntity(targetId,false); // native hurt/plugin callbacks may retire it
        if (!victim || victim->getDimensionId()!=b.dimension) return applied;
        bool grounded=victim->isOnGround();
        double resistance=0;
        auto ratio=gun::bulletknockback::ratio(direction,glm::dvec3{0},glm::dvec2{0});
        if (b.knockback>0 && gun::bulletknockback::applyPart(modern,applied,attacker!=nullptr,amount)) {
            auto attribute=victim->getAttribute(SharedAttributes::KNOCKBACK_RESISTANCE());
            if (auto* value=attribute.mPtr) resistance=value->mCurrentValue;
            static std::mt19937 knockbackRng{std::random_device{}()};
            std::uniform_real_distribution<double> unit(0,1);
            while (glm::dot(ratio,ratio)<1.0e-4)
                ratio={(unit(knockbackRng)-unit(knockbackRng))*.01,(unit(knockbackRng)-unit(knockbackRng))*.01};
            if (auto velocity=gun::bulletknockback::velocity(toGlm(victim->getPosDelta()),b.knockback,resistance,ratio,grounded))
                sendBulletMotion(*victim,*velocity);
        }
        if (gun::bulletknockback::takeDiagnostic()) {
            auto after=toGlm(victim->getPosDelta());
            logger().info("[bullet-knockback] serial={} tick={} gun={} target={} part={} modern={} amount={} applied={} strength={} resistance={} ground={} ratio=({},{}) before=({},{},{}) after=({},{},{})",
                b.serial,experimentTick,b.gunId.toString(),targetId.rawID,part,modern,amount,applied,b.knockback,resistance,grounded,
                ratio.x,ratio.y,before.x,before.y,before.z,after.x,after.y,after.z);
        }
        return applied;
    };
    bool normal=damagePart(split.normal,Cause::Projectile,b.knockback>0,"normal");
    bool piercing=damagePart(split.armorPiercing,piercingCause(),false,"piercing");
    auto* remaining=level.fetchEntity(targetId,false);
    if (!remaining || remaining->getDimensionId()!=b.dimension) return;
    if (b.igniteEntity && b.igniteSeconds > 0) remaining->setOnFire(b.igniteSeconds, true);
    int  after  = remaining->getHealth();
    bool killed = remaining->isDead() || !remaining->isAlive();
    shooter=level.fetchEntity(b.shooter,false);
    if ((normal || piercing) && shooter && shooter->isPlayer())
        net::HitFeedbackPacket{b.gunId.toString(),hit.headshot,killed}.sendTo(*static_cast<Player const*>(shooter));

    AABB const& aabb = remaining->getAABB();
    reportHit(
        shooter,
        fmt::format(
            "[bullet #{}] hit {}{} at {:.1f} m: {:.2f} + {:.2f} piercing (applied {}/{}), hp {} -> {}{} "
            "| hit y {:.2f} above feet, eye {:.2f}",
            b.serial,
            remaining->getTypeName(),
            hit.headshot ? " (HEAD)" : "",
            fromMuzzle,
            split.normal,
            split.armorPiercing,
            normal,
            piercing,
            before,
            after,
            killed ? " KILLED" : "",
            hit.pos.y - aabb.min.y,
            remaining->getHeadPos().y - aabb.min.y
        )
    );
}

// Advances one bullet by a tick. Returns false when it should be removed.
bool tick(
    Level&                         level,
    Bullet&                        b,
    std::string&                   reason,
    std::vector<PendingExplosion>& pending,
    std::vector<PendingBlockHit>&  pendingBlockHits
) {
    ++b.observedTicks; b.placed = false; b.water = false;
    Actor* actor = level.fetchEntity(b.entity, false);
    if (!actor) {
        reason = "entity gone";
        return false;
    }
    Actor* shooter = level.fetchEntity(b.shooter, false);
    auto&  region  = actor->getDimensionBlockSource();
    if (b.explosive && gun::explosion::fuseDue(b.explosionDelay)) {
        queueExplosion(b,b.motion.pos,pending);
        reason="explosion fuse";
        return false;
    }
    auto   from    = b.motion.pos;
    auto   to      = b.motion.next();
    if (!region.hasChunksAt(BlockPos{toVec3(to)}, 0, false)) {
        reason = "unloaded chunk";
        removeActor(*actor, b);
        return false;
    }
    // Blocks first (collision shape, fluids ignored: TACZ ClipContext COLLIDER / NONE); entities
    // are then only looked for up to the block hit.
    double distance = glm::length(to - from);
    auto   blockHit = region.clip(
        toVec3(from),
        toVec3(to),
        false,
        ShapeType::Collision,
        (static_cast<int>(distance) + 1) * 2,
        false,
        false,
        nullptr,
        [](BlockSource const&, Block const& block, bool) { return !bulletPassesThrough(block); },
        false
    );
    bool hitBlock = blockHit.mType == HitResultType::Tile;
    auto end      = hitBlock ? toGlm(blockHit.mPos) : to;

    for (auto const& hit : findEntityHits(region, *actor, shooter, from, end, b)) {
        sendDebugHit(actor->getLevel(), b.dimension, hit.pos, true, hit.headshot);
        if (b.explosive) {
            queueExplosion(b,hit.pos,pending,hit.actor->getOrCreateUniqueID(),hit.headshot);
            reason="explosion entity";
            return false;
        }
        hitEntity(b, *actor, shooter, hit);
        if (gun::explosion::stopsAfterEntity(b.explosive,--b.pierce)) {
            b.motion.pos = hit.pos;
            reason = "stopped in " + hit.actor->getTypeName();
            removeActor(*actor, b);
            return false;
        }
    }
    if (hitBlock) {
        model::hole::Message hole;
        hole.dimension=b.dimension; hole.block={blockHit.mBlock.x,blockHit.mBlock.y,blockHit.mBlock.z};
        hole.hit=end; hole.face=static_cast<uint8_t>(blockHit.mFacing);
        hole.gun=b.gunId.toString(); hole.ammo=b.ammoId; hole.display=b.displayId;
        AmmoHitBlockEvent event{*actor,region,hole};
        ll::event::EventBus::getInstance().publish(event);
        // Java cancellation returns before block-hit effects and bullet discard.
        if (event.isCancelled()) {
            b.water=native::bulletInWater(region,b.motion.pos);
            bool alive=b.motion.step(b.water);
            if (alive) placeBullet(*actor,b); else { reason="lifetime"; removeActor(*actor,b); }
            return alive;
        }
        // Defer vanilla block projectile callbacks, explosion/bullet hole, and actor removal
        // until after mutex unlock so block callbacks cannot deadlock on BulletSystem::mutex.
        b.motion.pos = end;
        pendingBlockHits.push_back({b, blockHit.mBlock, end, std::move(hole)});
        reason = b.explosive
            ? "explosion block"
            : fmt::format("hit block ({}, {}, {})", blockHit.mBlock.x, blockHit.mBlock.y, blockHit.mBlock.z);
        return false;
    }
    b.water = native::bulletInWater(region, b.motion.pos);
    bool alive = b.motion.step(b.water);
    if (alive) placeBullet(*actor, b);
    if (!alive) {
        reason = "expired";
        removeActor(*actor, b);
    }
    return alive;
}

void tickAll(Level& level) {
    std::vector<PendingExplosion> pending;
    std::vector<PendingBlockHit>  pendingBlockHits;
    std::unique_lock lock(mutex);
    ++experimentTick;
    std::erase_if(experimentArms, [](auto const& entry) { return experimentTick >= entry.second.budget.until; });
    if (historyLevel != &level) { targetHistory.clear(); historyLevel = &level; }
    // Snapshot this PRE checkpoint before damage can move/kill a target; keep
    // the PRIOR checkpoint available until all bullets have been tested.
    gun::DisplacementHistory::Samples positions;
    auto sample = [&](Actor& actor) {
        if (positions.size() < gun::DisplacementHistory::Limit && actor.hasCategory(ActorCategory::Mob)
            && actor.isAlive() && !actor.isDead())
            positions.emplace(actor.getOrCreateUniqueID().rawID,
                gun::DisplacementHistory::Position{toGlm(actor.getPosition()), actor.getDimensionId()});
    };
    level.forEachPlayer([&](Player& player) { sample(player); return true; });
    for (auto const& entity : level.getEntities()) if (auto actor = entity.tryUnwrap()) sample(*actor);
    for (auto it = bullets.begin(); it != bullets.end();) {
        sendVisual(level,*it); // pre-movement velocity, as Java's particle/pose tick
        auto previous=it->motion.pos;
        std::string reason;
        bool alive = tick(level, *it, reason, pending, pendingBlockHits);
        if (it->experimentDiagnostic) experimentLog(*it, level.fetchEntity(it->entity, true), alive);
        if (alive) {
            ++it;
            continue;
        }
        logger().info(
            "[bullet #{}] {} after {} ticks, {:.1f} blocks from the muzzle",
            it->serial,
            reason,
            it->motion.age,
            glm::length(it->motion.pos - it->origin)
        );
        sendRemoval(level, *it,it->motion.pos!=previous);
        it = bullets.erase(it);
    }
    // Whole-map replacement drops despawned actors at the next checkpoint;
    // getOrCreateUniqueID avoids sharing the unassigned legacy sentinel (-1).
    gun::DisplacementHistory explosionHistory;
    bool const hasExplosiveBlockHit = std::ranges::any_of(
        pendingBlockHits, [](PendingBlockHit const& hit) { return hit.bullet.explosive; }
    );
    if (gun::blockhit::needsExplosionHistory(!pending.empty(), hasExplosiveBlockHit)) {
        explosionHistory = targetHistory;
    }
    targetHistory.sample(std::move(positions));
    lock.unlock();
    // Native explosions, vanilla block projectile callbacks, and their damage/block/plugin
    // callbacks may re-enter fire or shooter state. Only values/IDs cross this boundary;
    // no bullet mutex held.
    for (auto& request:pending) {
        auto& b=request.bullet;
        auto* actor=level.fetchEntity(b.entity,false);
        if (!actor || actor->getDimensionId()!=b.dimension) continue;
        placeBullet(*actor,b,true);
        auto* shooter=level.fetchEntity(b.shooter,false);
        if (auto* target=level.fetchEntity(request.target,false);target && target->getDimensionId()==b.dimension)
            hitEntity(b,*actor,shooter,{target,b.motion.pos,0,request.headshot});
        explodeAmmo(level,{b.entity,b.shooter,request.target,b.dimension,b.motion.pos,b.explosion},explosionHistory);
    }
    dispatchBlockHits(level, pendingBlockHits, explosionHistory);
}

} // namespace

std::string experimentStatus() {
    std::lock_guard lock(mutex);
    return fmt::format("server sync=every5 moveMode={} speedScale={} active={}",debug::bulletMoveMode.load(),
        debug::bulletSpeedScale.load(),bullets.size());
}
void resetTracer(Player& player) {
    std::lock_guard lock(tracerMutex);
    tracerCounts.erase(player.getOrCreateUniqueID().rawID);
}
void armDiagnostic(Player& player, unsigned count) {
    std::lock_guard lock(mutex);
    for (auto& b : bullets) if (b.shooter == player.getOrCreateUniqueID()) experimentSummary(b,"rearm");
    experimentArms[player.getOrCreateUniqueID().rawID].budget.arm(count, experimentTick);
}

RoundAim roundAim(Player& shooter) {
    // Resolve afresh per round, not once per trigger/task. Raw auth input has
    // already arrived but Bedrock has not necessarily applied its queued motion.
    auto input = hitinput::snapshot(shooter);
    auto rotation = shooter.getRotation();
    double eyeHeight = gun::javaEyeHeight(shooter.isSneaking(), shooter.isSwimming(), shooter.isGliding(), shooter.isCrawling());
    auto cycleRotation = input.awaitingTeleportAck || !input.latest ? glm::dvec2{rotation.x, rotation.z} : input.latest->rot;
    return {input, gun::roundAim(input, toGlm(shooter.getFeetPos()), {rotation.x, rotation.z}, eyeHeight), cycleRotation};
}

void fire(Player& shooter,pack::ResourceId const& gunId, pack::GunData const& gun, std::optional<pack::FireMode> mode,
    gun::RoundInaccuracy const& inaccuracy, RoundAim const& round,
    gun::CycleSpread const* scriptedSpread) {
    static std::mt19937 rng{std::random_device{}()};
    auto   origin    = round.aim.origin;
    auto   direction = round.aim.direction;
    // The shooter's AttachmentCacheProperty: the installed attachments' modifiers on speed, damage, pierce and knockback.
    auto held = nbt::readGun(shooter.getSelectedItem());
    auto shot = pack::attachmentShot(TaczMod::getInstance().gunPacks(), gun, held ? held->attachments : gun::InstalledAttachments{}, mode);
    double speed     = shot.speedPerTick * debug::bulletSpeedScale.load();
    auto   damage    = shot.damage;
    int    pellets   = std::max(gun.bullet.bulletAmount, 1);
    // Step 1 decision: zero, not the uncalled full-Bedrock-motion adapter above.
    auto inherited = gun::pendingShooterInheritance();

    for (int i = 0; i < pellets; ++i) {
        if (scriptedSpread && i >= static_cast<int>(scriptedSpread->offsets.size())) break;
        auto offset = scriptedSpread ? scriptedSpread->offsets[i] : std::nullopt;
        auto custom = offset ? gun::scriptedSpreadDirection(round.rotation, *offset) : std::nullopt;
        if (offset && !custom) break;
        bool tracer=false;
        if (gun.bullet.tracerCountInterval>=0) {
            std::lock_guard lock(tracerMutex);
            tracer=gun::tracer::next(tracerCounts[shooter.getOrCreateUniqueID().rawID],gun.bullet.tracerCountInterval);
        }
        auto velocity = custom ? *custom * speed + inherited
            : gun::spreadVelocity(direction, speed, inaccuracy.value, rng) + inherited;
        auto motion   = gun::BulletMotion::launchWithVelocity(gun.bullet, origin, velocity);
        ActorUniqueID id{};
        Actor*        actor = CommandUtils::spawnEntityAt(
            shooter.getDimensionBlockSource(),
            toVec3(origin),
            ActorDefinitionIdentifier("tacz:bullet"),
            id,
            &shooter
        );
        if (!actor) {
            logger().warn("Cannot spawn tacz:bullet; is the TACZ behavior pack loaded?");
            return;
        }
        actor->setOwner(shooter.getOrCreateUniqueID());
        place(*actor, motion);

        std::lock_guard lock(mutex);
        Bullet b;
        b.entity        = actor->getOrCreateUniqueID();
        b.shooter       = shooter.getOrCreateUniqueID();
        b.tracer        = tracer;
        b.tracerSize    = gun.bullet.tracerSize;
        // One observation per cycle after its first projectile exists; reuse UID.
        if (i == 0) tacz::server::shooter::diagnosticShot(b.shooter.rawID);
        b.motion        = motion;
        b.origin        = origin;
        b.damage        = damage;
        b.pierce        = shot.pierce;
        b.knockback     = shot.knockback;
        b.igniteEntity  = gun.bullet.ignite.entity;
        b.igniteSeconds = gun.bullet.igniteEntityTime;
        b.serial        = nextSerial++;
        b.gunId         = gunId;
        b.ammoId=gun.ammoId ? gun.ammoId->toString() : "";
        if (auto state=nbt::readGun(shooter.getSelectedItem());state && state->displayId)
            b.displayId=state->displayId->toString();
        b.explosive=gun.bullet.explosion && gun.bullet.explosion->explode;
        if (b.explosive) {
            b.explosion=*gun.bullet.explosion;
            b.explosionDelay=gun::explosion::delayTicks(b.explosion.delay);
            b.pierce=1;
        }
        b.runtime       = actor->getRuntimeID().rawID;
        b.dimension     = actor->getDimensionId();
        b.placements    = 1;
        if (auto arm = experimentArms.find(b.shooter.rawID); arm != experimentArms.end())
            b.experimentDiagnostic = arm->second.budget.take(experimentTick);
        gun::bullet::Message spawn;
        spawn.serial = b.serial; spawn.runtime = b.runtime; spawn.unique = b.entity.rawID;
        spawn.dimension = b.dimension; spawn.motion = motion;
        shooter.getLevel().forEachPlayer([&](Player& viewer) {
            if (viewer.getDimensionId() == actor->getDimensionId()
                && glm::length(toGlm(viewer.getPosition()) - motion.pos) <= 80.0) {
                b.viewers.push_back(viewer.getOrCreateUniqueID());
                net::BulletPacket{spawn}.sendTo(viewer);
            }
            return true;
        });
        if (b.experimentDiagnostic)
            logger().info("[bullet-exp-server] serial={} age=0 phase=spawn runtime={} placed=true viewers={} sim=({:.6f},{:.6f},{:.6f})",
                b.serial,b.runtime,b.viewers.size(),motion.pos.x,motion.pos.y,motion.pos.z);
        bullets.push_back(std::move(b));
        sendVisual(shooter.getLevel(),bullets.back());
        logger().info(
            "[bullet #{}] fired at {:.2f} blocks/tick (x{:.2f}), inaccuracy {:.2f}, life {} ticks, damage {:.1f} at the muzzle",
            bullets.back().serial,
            glm::length(motion.vel),
            debug::bulletSpeedScale.load(),
            inaccuracy.value,
            motion.life,
            damage.atDistance(0)
        );
    }
}

void enable() {
    auto& bus    = ll::event::EventBus::getInstance();
    listeners[0] = bus.emplaceListener<ll::event::ServerLevelTickEvent>([](ll::event::ServerLevelTickEvent& event) {
        tickAll(event.level());
    });
    // The world is going away: its entities, and with them our handles, are no longer valid.
    listeners[1] = bus.emplaceListener<ll::event::ServerStoppingEvent>([](ll::event::ServerStoppingEvent&) {
        std::lock_guard lock(mutex);
        for (auto& b : bullets) experimentSummary(b,"server-stop");
        bullets.clear();
        { std::lock_guard tracerLock(tracerMutex); tracerCounts.clear(); }
        experimentArms.clear();
        targetHistory.clear(); historyLevel = nullptr;
    });
}

void disable() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    std::lock_guard lock(mutex);
    for (auto& b : bullets) experimentSummary(b,"disable");
    bullets.clear();
    { std::lock_guard tracerLock(tracerMutex); tracerCounts.clear(); }
    experimentArms.clear();
    targetHistory.clear(); historyLevel = nullptr;
}

} // namespace tacz::server::bullet
