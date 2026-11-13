#include "client/CrawlIntent.h"
#include "client/CrawlTrial.h"
#include "client/gameplay/ClientShooter.h"
#include "gun/CrawlIntent.h"
#include "debug/CrawlProbe.h"
#include "net/CrawlIntentPacket.h"
#include "nbt/GunItem.h"
#include "mod/TaczMod.h"
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/world/level/Level.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/deps/vanilla_components/AABBShapeComponent.h"
#include "mc/entity/components/MoveInputComponent.h"
#include "mc/legacy/ActorRuntimeID.h"
#include <Windows.h>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>

namespace tacz::client::crawlintent {
struct ToggleParams { int value; };
namespace {
namespace c=gun::crawlintent;
using Scope=gun::crawltrial::Scope;
std::atomic<bool> enabled{false};
std::mutex mutex;
c::Input input;
Scope bound;
bool sent=false;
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
    if (sent || input.desired) send(false,reason);
    sent=false; input.clear(); keys.clear();
}
void feedback(CommandOutput& output) {
    std::lock_guard lock(mutex);
    output.success(fmt::format("crawl intent={} hold={} desired={} sequence={} suppressed={} (C {})",enabled.load(),input.hold,input.desired,sequence,budget.suppressed,input.hold?"hold":"toggle"));
}
} // namespace
bool active() { return enabled.load(std::memory_order_relaxed); }
void registerCommands() {
    auto& command=ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("taczcrawl","TACZ native crawl diagnostics and injection trial");
    command.overload<ToggleParams>().text("intent").required("value").execute([](CommandOrigin const&,CommandOutput& output,ToggleParams const& p) {
        if (p.value<0 || p.value>1) return output.error("intent: 0 or 1");
        if (p.value) crawltrial::disableForIntent();
        { std::lock_guard lock(mutex); release("switch");
          if (enabled.load()) log("summary","reason=switch",true);
          input={}; bound=current(); budget={};
          enabled.store(p.value!=0); log("control",fmt::format("enabled={}",p.value!=0)); }
        feedback(output);
    });
    command.overload().text("intent").text("status").execute([](CommandOrigin const&,CommandOutput& output) { feedback(output); });
    command.overload<ToggleParams>().text("intent").text("hold").required("value").execute([](CommandOrigin const&,CommandOutput& output,ToggleParams const& p) {
        if (p.value<0 || p.value>1) return output.error("intent hold: 0 or 1");
        { std::lock_guard lock(mutex); release("hold-change"); input.hold=p.value!=0; log("hold",fmt::format("value={}",p.value)); }
        feedback(output);
    });
}
void clear() {
    if (!active()) return;
    std::lock_guard lock(mutex); release("lifecycle"); bound={};
}
void refresh() {
    if (!active()) return;
    auto scope=current();
    std::lock_guard lock(mutex);
    if (!scope.valid() || scope!=bound) release("scope-ui-focus-life");
    bound=scope;
}
void key(bool down,bool eligible,gun::crawltrial::diagnostics::Gates gates) {
    if (!active()) return;
    std::lock_guard lock(mutex);
    // Resolve a fast release on the next tick too; never let a second edge erase it.
    if (!eligible || (!down && input.hold)) release("key-release-or-gate");
    if (keys.size()<16) keys.push_back({down,eligible});
    else release("key-queue-limit");
    log("key-event",fmt::format("down={} eligible={} gateReason={}",down,eligible,gates.reason()));
}
void tick(Level& level,uint64_t completed) {
    if (!active()) return;
    auto client=ll::service::getClientInstance();
    auto p=client && shooter::ownsClient(&*client) ? client->getLocalPlayer() : nullptr;
    std::lock_guard lock(mutex); completedTick=completed;
    if (!p || &p->getLevel()!=&level || !bound.valid()) { release("tick-scope"); return; }
    c::Checks rules;
    rules.alive=p->isAlive()&&!p->isDead(); rules.spectator=p->isSpectator(); rules.riding=p->getVehicle()!=nullptr;
    rules.swimming=p->isSwimming(); rules.grounded=p->isOnGround(); rules.sleeping=p->isSleeping(); rules.gliding=p->isGliding();
    if (auto move=p->getEntityContext().tryGetComponent<MoveInputComponent>()) rules.jumping=move->mFlagValues->test(static_cast<int>(MoveInputComponent::Flag::Jumping));
    auto item=nbt::readGun(p->getSelectedItem()); auto gun=item?TaczMod::getInstance().gunPacks().gun(item->gunId):nullptr;
    rules.gunAllowed=!item || (gun && gun->data.canCrawl);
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
    auto shape=p->getEntityContext().tryGetComponent<AABBShapeComponent>();
    log("execute",fmt::format("canCrawl={} reason={} alive={} spectator={} riding={} swimming={} grounded={} sleeping={} gliding={} jumping={} gunAllowed={} nativeCrawl={} aabbHeight={} eyeHeight={}",
        rules.allowed(),rules.reason(),rules.alive,rules.spectator,rules.riding,rules.swimming,rules.grounded,rules.sleeping,rules.gliding,rules.jumping,rules.gunAllowed,p->isCrawling(),
        shape?fmt::format("{}",p->getAABB().max.y-p->getAABB().min.y):"unavailable",shape?fmt::format("{}",p->getEyePos().y-p->getAABB().min.y):"unavailable"));
    if (now()-lastState>=2000 && budget.take(now(),true) && processRate.take(now(),true)) {
        lastState=now();
        logger().info("[crawl-intent] side=client event=state sequence={} world={} runtime={} dim={} clientTick={} desired={} nativeCrawl={} suppressed={}",
            sequence,bound.world,bound.runtime,bound.dim,completed,input.desired,p->isCrawling(),budget.suppressed);
    }
}
} // namespace tacz::client::crawlintent
