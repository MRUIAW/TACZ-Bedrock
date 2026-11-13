#include "server/CrawlIntent.h"
#include "gun/CrawlIntent.h"
#include "gun/CrawlObservability.h"
#include "debug/CrawlProbe.h"
#include "net/CrawlIntentPacket.h"
#include "nbt/GunItem.h"
#include "mod/TaczMod.h"
#include "ll/api/service/Bedrock.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/server/ServerPlayer.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Tick.h"
#include "mc/world/level/BlockSource.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/deps/vanilla_components/AABBShapeComponent.h"
#include "mc/entity/components/UserEntityIdentifierComponent.h"
#include "mc/entity/components/PlayerInputRequestComponent.h"
#include "mc/entity/components/ServerPlayerCurrentMovementComponent.h"
#include "mc/world/actor/provider/SynchedActorDataAccess.h"
#include "mc/legacy/ActorRuntimeID.h"
#include <chrono>
#include <deque>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace tacz::server::crawlintent {
namespace {
namespace c=gun::crawlintent;
struct Scope {
    uintptr_t world=0,actor=0;
    uint64_t runtime=0,generation=0;
    int dim=0,subId=-1;
    bool operator==(Scope const&) const=default;
};
struct Entry {
    c::State state;
    Scope scope;
    std::optional<NetworkIdentifier> network;
    gun::crawltrial::diagnostics::IntentLogBudget budget;
    uint64_t writtenTick=UINT64_MAX,heldTicks=0,lastState=0;
    float standingHeight=0;
};
struct Pending { NetworkIdentifier network; Scope scope; bool desired; int64_t sequence; };
std::mutex mutex;
std::unordered_map<int64_t,Entry> entries;
std::deque<Pending> pending;
debug::crawlprobe::ProcessRate processRate;
gun::crawltrial::diagnostics::IntentLogBudget rejectedBudget;
uint64_t generation=0;
bool enabled=true,withoutGun=true;
uint64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
void log(Entry& e,char const* event,uint64_t tick,std::string const& fields,bool final=false) {
    if (!(final ? e.budget.finish() : e.budget.take(now()))) return;
    if (!processRate.take(now(),final)) { ++e.budget.suppressed; return; }
    logger().info("[crawl-intent] side=server event={} sequence={} world={} runtime={} dim={} subId={} serverTick={} localMonotonicMs={} desired={} ownedIntent={} heldTicks={} suppressed={} {}",
        event,e.state.sequence,e.scope.world,e.scope.runtime,e.scope.dim,e.scope.subId,tick,now(),e.state.desired,e.state.ownedIntent,e.heldTicks,e.budget.suppressed,fields);
}
bool protectedNative(Player& p,Entry const& e) {
    auto const& ec=p.getEntityContext();
    if (auto request=ec.tryGetComponent<PlayerInputRequestComponent>()) return !bool(request->mUnblockedToStand);
    // The server often has no PlayerInputRequestComponent. Probe collision shapes
    // using the actual height captured before our first write, never a guessed pose size.
    if (!ec.tryGetComponent<AABBShapeComponent>() || e.standingHeight<=0) return true;
    auto box=p.getAABB();
    box.min.y+=.001f; box.max.y=box.min.y+e.standingHeight-.002f;
    auto& source=p.getDimensionBlockSource();
    if (!source.hasChunksAt(box,false)) return true;
    std::vector<AABB> shapes;
    source.fetchCollisionShapes(shapes,box,true,std::nullopt,nullptr);
    for (auto const& shape:shapes) if (shape.intersects(box)) return true;
    return false;
}
c::Checks checks(Player& p) {
    c::Checks result;
    result.enabled=enabled; result.alive=p.isAlive()&&!p.isDead(); result.spectator=p.isSpectator();
    result.riding=p.getVehicle()!=nullptr; result.swimming=p.isSwimming(); result.grounded=p.isOnGround();
    result.sleeping=p.isSleeping(); result.gliding=p.isGliding();
    if (auto movement=p.getEntityContext().tryGetComponent<ServerPlayerCurrentMovementComponent>())
        result.jumping=movement->mCurrentUpdate->mInputData->mContainer.test(6) || movement->mCurrentUpdate->mInputData->mContainer.test(31);
    auto item=nbt::readGun(p.getSelectedItem());
    auto gun=item ? TaczMod::getInstance().gunPacks().gun(item->gunId) : nullptr;
    result.gunAllowed=item ? gun && gun->data.canCrawl : withoutGun;
    return result;
}
void execute(Player& p,Entry& e,uint64_t tick,c::Checks rules) {
    bool before=p.isCrawling();
    if (e.writtenTick!=UINT64_MAX && tick==e.writtenTick+1) {
        e.heldTicks=before ? e.heldTicks+1 : 0;
        log(e,"readback",tick,fmt::format("previousWriteTick={} nextTickCrawl={} result={}",e.writtenTick,before,before?"held":"cleared-by-engine"));
    }
    if (!e.state.ownedIntent && !before) {
        if (p.getEntityContext().tryGetComponent<AABBShapeComponent>()) e.standingHeight=p.getAABB().max.y-p.getAABB().min.y;
    }
    bool protect=protectedNative(p,e);
    auto write=e.state.step(rules,before,protect);
    if (write!=c::Write::None) SynchedActorDataAccess::setActorFlag(p.getEntityContext(),ActorFlags::Crawling,write==c::Write::Set);
    e.writtenTick=write==c::Write::Set ? tick : UINT64_MAX;
    auto const& box=p.getAABB();
    auto shape=p.getEntityContext().tryGetComponent<AABBShapeComponent>();
    log(e,"execute",tick,fmt::format("canCrawl={} reason={} enabled={} alive={} spectator={} riding={} swimming={} grounded={} sleeping={} gliding={} jumping={} gunAllowed={} protectedNative={} write={} before={} after={} aabbHeight={} eyeHeight={}",
        rules.allowed(),rules.reason(),rules.enabled,rules.alive,rules.spectator,rules.riding,rules.swimming,rules.grounded,rules.sleeping,rules.gliding,rules.jumping,rules.gunAllowed,protect,
        write==c::Write::Set?"true":write==c::Write::Clear?"false":"none",before,p.isCrawling(),shape?fmt::format("{}",box.max.y-box.min.y):"unavailable",shape?fmt::format("{}",p.getEyePos().y-box.min.y):"unavailable"));
    if (now()-e.lastState>=2000 && e.budget.take(now(),true) && processRate.take(now(),true)) {
        e.lastState=now();
        // Heartbeats have their own rolling budget so a long trial remains observable.
        logger().info("[crawl-intent] side=server event=state sequence={} world={} runtime={} dim={} subId={} serverTick={} desired={} ownedIntent={} nativeCrawl={} heldTicks={} suppressed={}",
            e.state.sequence,e.scope.world,e.scope.runtime,e.scope.dim,e.scope.subId,tick,e.state.desired,e.state.ownedIntent,p.isCrawling(),e.heldTicks,e.budget.suppressed);
    }
}
class CrawlIntentHandler final : public ll::network::PacketHandlerBase<CrawlIntentHandler,net::CrawlIntentPacket> {
public:
    void handlePacket(NetworkIdentifier const& id,NetEventCallback&,ll::network::PacketSide side,net::CrawlIntentPacket const& packet) const {
        if (side!=ll::network::PacketSide::Server) return;
        // No game/ECS access on dispatch. The existing server tick resolves and
        // authenticates the copied sender again before processing this bounded queue.
        std::lock_guard lock(mutex);
        for (auto& [key,e]:entries) if (e.network && e.scope.subId==int(packet.mSenderSubId) && id.equalsTypeData(*e.network)) {
            auto count=std::count_if(pending.begin(),pending.end(),[&](auto const& value) { return value.scope==e.scope; });
            if (pending.size()>=128 || count>=16) { log(e,"reject",0,"reason=queue-limit"); return; }
            pending.push_back({id,e.scope,packet.desired,packet.sequence}); return;
        }
        if (rejectedBudget.take(now()) && processRate.take(now(),true)) logger().info("[crawl-intent] side=server event=reject reason=unbound-sender packetSequence={} subId={} ecsRead=false",packet.sequence,int(packet.mSenderSubId));
    }
};
} // namespace
void enable() {
    enabled=withoutGun=true;
    try {
        auto path=TaczMod::getInstance().getSelf().getModDir()/"config"/"crawl.json";
        nlohmann::json config=nlohmann::json::object();
        if (std::ifstream input{path};input) config=nlohmann::json::parse(input);
        enabled=config.value("enableCrawl",true); withoutGun=config.value("enableCrawlWithoutGun",true);
        config["enableCrawl"]=enabled; config["enableCrawlWithoutGun"]=withoutGun;
        std::filesystem::create_directories(path.parent_path()); std::ofstream output{path}; output<<config.dump(2)<<'\n';
    } catch (std::exception const& error) { logger().warn("[crawl-intent] config unavailable: {}",error.what()); }
}
void tick(Level& level) {
    std::lock_guard lock(mutex);
    uint64_t tick=level.getCurrentTick().tickID;
    std::unordered_set<int64_t> online;
    level.forEachPlayer([&](Player& p) {
        auto id=p.getEntityContext().tryGetComponent<UserEntityIdentifierComponent>();
        if (!id || p.isClientSide()) return true;
        auto key=p.getOrCreateUniqueID().rawID; online.insert(key);
        auto& e=entries[key];
        Scope scope{reinterpret_cast<uintptr_t>(&level),reinterpret_cast<uintptr_t>(&p),p.getRuntimeID().rawID,e.scope.generation,int(p.getDimensionId()),int(id->mClientSubId)};
        if (!e.scope.world) scope.generation=++generation;
        if (e.scope.world && (e.scope!=scope || !e.network || !id->mNetworkId->equalsTypeData(*e.network))) {
            auto rules=checks(p); rules.sameScope=false; e.state.desired=false;
            if (e.state.ownedIntent) execute(p,e,tick,rules);
            auto replay=e.state.sequence; e={}; e.state.sequence=replay; scope.generation=++generation;
        }
        e.scope=scope; e.network=*id->mNetworkId;
        return true;
    });
    for (auto const& request:pending) {
        auto handler=ll::service::getServerNetworkHandler();
        auto p=handler ? handler->_getServerPlayer(request.network,static_cast<SubClientId>(request.scope.subId)) : nullptr;
        if (!p) continue;
        auto found=entries.find(p->getOrCreateUniqueID().rawID);
        if (found==entries.end()) continue;
        auto& e=found->second;
        log(e,"receive",tick,fmt::format("packetSequence={} packetDesired={}",request.sequence,request.desired));
        if (request.scope!=e.scope || &p->getLevel()!=&level || int(p->getDimensionId())!=request.scope.dim || reinterpret_cast<uintptr_t>(p)!=request.scope.actor) {
            log(e,"reject",tick,"reason=scope-mismatch"); continue;
        }
        char const* reason=request.sequence<=0 ? "sequence" : e.state.accept(request.desired,uint64_t(request.sequence),tick);
        if (std::string_view(reason)!="none") log(e,"reject",tick,fmt::format("reason={} packetSequence={}",reason,request.sequence));
        else if (request.desired && !checks(*p).allowed()) { e.state.desired=false; log(e,"reject",tick,fmt::format("reason={}",checks(*p).reason())); }
    }
    pending.clear();
    level.forEachPlayer([&](Player& p) {
        auto found=entries.find(p.getOrCreateUniqueID().rawID);
        if (found!=entries.end()) {
            auto& e=found->second;
            if (e.state.desired || e.state.ownedIntent || e.writtenTick!=UINT64_MAX) execute(p,e,tick,checks(p));
        }
        return true;
    });
    std::erase_if(entries,[&](auto const& pair) { return !online.contains(pair.first); });
}
void erase(Player& p,bool disconnect) {
    std::lock_guard lock(mutex);
    auto found=entries.find(p.getOrCreateUniqueID().rawID); if (found==entries.end()) return;
    auto& e=found->second; e.state.desired=false;
    auto rules=checks(p); rules.sameScope=false;
    if (e.state.ownedIntent) execute(p,e,p.getLevel().getCurrentTick().tickID,rules);
    log(e,"summary",p.getLevel().getCurrentTick().tickID,"reason=lifecycle",true);
    auto replay=e.state.sequence; e={}; e.state.sequence=replay; e.scope.generation=++generation;
    if (disconnect) entries.erase(found);
}
void clear() {
    if (auto level=ll::service::getLevel()) level->forEachPlayer([](Player& p) { erase(p,true); return true; });
    std::lock_guard lock(mutex); entries.clear(); pending.clear(); ++generation;
}
} // namespace tacz::server::crawlintent
