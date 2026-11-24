#include "client/CrawlIntent.h"
#include "client/CrawlTrial.h"
#include "client/gameplay/ClientShooter.h"
#include "server/CrawlIntent.h"
#include "gun/CrawlIntent.h"
#include "debug/CrawlProbe.h"
#include "net/CrawlIntentPacket.h"
#include "nbt/GunItem.h"
#include "mod/TaczMod.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/world/level/Level.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/deps/ecs/gamerefs_entity/EntityRegistry.h"
#include "mc/deps/vanilla_components/AABBShapeComponent.h"
#include "mc/entity/components/MoveInputComponent.h"
#include "mc/input/MoveInputState.h"
#include "mc/legacy/ActorRuntimeID.h"
#include <Windows.h>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>

namespace tacz::client::crawlintent {
namespace {
namespace c=gun::crawlintent;
using Scope=gun::crawltrial::Scope;
std::atomic<bool> enabled{true};
std::mutex mutex;
c::Input input;
Scope bound;
bool sent=false,withoutGun=true,wasActive=false;
struct Key { bool down,eligible; };
std::deque<Key> keys;
gun::crawltrial::diagnostics::IntentLogBudget budget;
debug::crawlprobe::ProcessRate processRate;
uint64_t sequence=0,completedTick=0,lastState=0;
uint64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
Scope current() {
    auto world=shooter::worldToken(); if (!world) return {};
    auto client=ll::service::getClientInstance(); if (!client || !shooter::ownsClient(&*client)) return {};
    auto p=client->getLocalPlayer(); if (!p) return {};
    DWORD process=0; auto foreground=GetForegroundWindow(); if (foreground) GetWindowThreadProcessId(foreground,&process);
    return {world,reinterpret_cast<uintptr_t>(p),reinterpret_cast<uintptr_t>(&*client),reinterpret_cast<uintptr_t>(&client->getPacketSender()),p->getRuntimeID().rawID,
        int(p->getDimensionId()),int(client->getClientSubId()),foreground && process==GetCurrentProcessId() && client->getScreenName().starts_with("hud_screen"),p->isAlive()&&!p->isDead(),p->isSpectator()};
}
void log(char const* event,std::string const& fields,bool final=false) {
    if (!(final ? budget.finish() : budget.take(now()))) return;
    if (!processRate.take(now(),final)) { ++budget.suppressed; return; }
    logger().info("[crawl-intent] side=client event={} sequence={} world={} runtime={} dim={} subId={} clientTick={} localMonotonicMs={} desired={} hold={} suppressed={} {}",
        event,sequence,bound.world,bound.runtime,bound.dim,bound.subId,completedTick,now(),input.desired,input.hold,budget.suppressed,fields);
}
bool send(bool desired,char const* reason) {
    net::CrawlIntentPacket packet{desired,static_cast<int64_t>(++sequence)};
    if (bound.subId<0) { log("send-skip","reason=no-bound-client"); return false; }
    packet.mSenderSubId=static_cast<SubClientId>(bound.subId);
    if (!packet.canSendToServer()) { log("send-skip","reason=unsupported-or-disconnected"); return false; }
    packet.sendToServer(); sent=desired;
    log("send",fmt::format("packetDesired={} reason={}",desired,reason)); return true;
}
void release(char const* reason) {
    server::crawlintent::setClientCrawlOverride(0,0,false);
    if (sent || input.desired) send(false,reason);
    sent=false; input.clear(); keys.clear();
}
} // namespace

void enable() {
    auto cfg=server::crawlintent::config();
    shooter::configureCrawlKey(cfg.keyText());
    {
        std::lock_guard lock(mutex);
        input={};
        input.hold=cfg.holdToCrawl;
        withoutGun=cfg.enableCrawlWithoutGun;
        keys.clear();
        bound={};
        sent=false;
        wasActive=false;
        budget={};
        lastState=0;
    }
    server::crawlintent::setClientCrawlOverride(0,0,false);
    enabled.store(cfg.enableCrawl && cfg.keyEnabled,std::memory_order_relaxed);
    logger().info("[crawl-intent] client enabled={} withoutGun={} holdToCrawl={} key={}",
        enabled.load(std::memory_order_relaxed),cfg.enableCrawlWithoutGun,cfg.holdToCrawl,cfg.keyText());
}

void disable() {
    enabled.store(false,std::memory_order_relaxed);
    std::lock_guard lock(mutex);
    release("disable");
    bound={};
    wasActive=false;
    budget={};
    server::crawlintent::setClientCrawlOverride(0,0,false);
}

bool active() { return enabled.load(std::memory_order_relaxed); }

void clear() {
    server::crawlintent::setClientCrawlOverride(0,0,false);
    if (!active()) return;
    std::lock_guard lock(mutex);
    release("lifecycle");
    bound={};
    wasActive=false;
    budget={};
}

void refresh() {
    if (!active()) return;
    auto scope=current();
    std::lock_guard lock(mutex);
    if (!scope.valid() || scope!=bound) {
        release("scope-ui-focus-life");
        wasActive=false;
    }
    bound=scope;
}

void key(bool down,bool eligible,gun::crawltrial::diagnostics::Gates gates) {
    if (!active()) return;
    std::lock_guard lock(mutex);
    bool const shouldLog=eligible || input.desired || sent;
    // Resolve a fast release on the next tick too; never let a second edge erase it.
    if (!eligible || (!down && input.hold)) release("key-release-or-gate");
    if (eligible) {
        if (keys.size()<16) keys.push_back({down,eligible});
        else release("key-queue-limit");
    }
    if (shouldLog) log("key-event",fmt::format("down={} eligible={} gateReason={}",down,eligible,gates.reason()));
}

void tick(Level& level,uint64_t completed) {
    if (!active()) return;
    auto client=ll::service::getClientInstance();
    auto p=client && shooter::ownsClient(&*client) ? client->getLocalPlayer() : nullptr;
    std::lock_guard lock(mutex); completedTick=completed;
    if (!p || &p->getLevel()!=&level || !bound.valid()) {
        release("tick-scope");
        wasActive=false;
        return;
    }
    c::Checks rules;
    rules.enabled=active();
    rules.alive=p->isAlive()&&!p->isDead();
    rules.spectator=p->isSpectator();
    rules.riding=p->getVehicle()!=nullptr;
    rules.swimming=p->isSwimming();
    rules.inWater=p->isInWater();
    rules.flying=p->isFlying();
    rules.grounded=p->isOnGround();
    rules.sleeping=p->isSleeping();
    rules.gliding=p->isGliding();
    auto const& ec=p->getEntityContext();
    if (auto move=ec.tryGetComponent<MoveInputComponent>()) {
        rules.jumping=c::hasClientJumpInput(
            move->mFlagValues->test(static_cast<std::size_t>(MoveInputComponent::Flag::Jumping)),
            move->mRawInputState->mFlagValues->test(static_cast<std::size_t>(MoveInputState::Flag::JumpDown)),
            move->mInputState->mFlagValues->test(static_cast<std::size_t>(MoveInputState::Flag::JumpDown))
        );
    }
    auto item=nbt::readGun(p->getSelectedItem());
    auto gun=item ? TaczMod::getInstance().gunPacks().gun(item->gunId) : nullptr;
    rules.gunAllowed=item ? (gun && gun->data.canCrawl) : withoutGun;
    bool const hadKeys=!keys.empty();
    for (auto const& key:keys) {
        if (input.key(key.down,key.eligible&&rules.allowed(),completed)) {
            if (!send(input.desired,"key")) input.clear();
        }
    }
    keys.clear();
    if (input.hold && input.down && input.key(true,rules.allowed(),completed)) {
        if (!send(input.desired,"hold-tick")) input.clear();
    }
    if (input.desired && !rules.allowed()) release(rules.reason());
    bool const activeOverride=input.desired && rules.allowed();
    server::crawlintent::setClientCrawlOverride(
        static_cast<uint32_t>(ec.mRegistry.mId),
        static_cast<uint32_t>(ec.mEntity.mRawId),
        activeOverride
    );
    if (hadKeys || activeOverride || wasActive) {
        auto shape=ec.tryGetComponent<AABBShapeComponent>();
        log("execute",fmt::format("canCrawl={} reason={} alive={} spectator={} riding={} swimming={} inWater={} flying={} grounded={} sleeping={} gliding={} jumping={} gunAllowed={} override={} nativeCrawl={} aabbHeight={} eyeHeight={}",
            rules.allowed(),rules.reason(),rules.alive,rules.spectator,rules.riding,rules.swimming,rules.inWater,rules.flying,rules.grounded,rules.sleeping,rules.gliding,rules.jumping,rules.gunAllowed,activeOverride,p->isCrawling(),
            shape?fmt::format("{}",p->getAABB().max.y-p->getAABB().min.y):"unavailable",shape?fmt::format("{}",p->getEyePos().y-p->getAABB().min.y):"unavailable"));
        if (activeOverride && now()-lastState>=2000 && budget.take(now(),true) && processRate.take(now(),true)) {
            lastState=now();
            logger().info("[crawl-intent] side=client event=state sequence={} world={} runtime={} dim={} clientTick={} desired={} nativeCrawl={} suppressed={}",
                sequence,bound.world,bound.runtime,bound.dim,completed,input.desired,p->isCrawling(),budget.suppressed);
        }
    }
    wasActive=activeOverride;
}
} // namespace tacz::client::crawlintent
