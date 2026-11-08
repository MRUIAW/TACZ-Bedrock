#include "server/RecoilSync.h"
#include "debug/RecoilSync.h"
#include "nbt/InventorySync.h"
#include "mod/TaczMod.h"
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <sstream>
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/player/PlayerMovementSettings.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Tick.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/entity/components/ServerPlayerMovementComponent.h"
#include "mc/entity/components/ServerPlayerCurrentMovementComponent.h"
#include "mc/entity/components/ReplayStateComponent.h"
#include "mc/entity/components/UserEntityIdentifierComponent.h"
#include "mc/network/packet/SetActorMotionPacket.h"
#include "mc/network/packet/CorrectPlayerMovePredictionPacket.h"
#include "mc/network/packet/MovePlayerPacket.h"

namespace tacz::server::recoilsync {
static_assert(int(MinecraftPacketIds::SetActorMotion)==40);
static_assert(int(MinecraftPacketIds::CorrectPlayerMovePredictionPacket)==161);
static_assert(int(MinecraftPacketIds::MovePlayer)==19);
static_assert(int(MinecraftPacketIds::InventorySlot)==50 && int(MinecraftPacketIds::InventoryContent)==49);
namespace {
namespace diag = debug::recoilsync;
std::mutex mutex;
diag::State state;
struct Received { diag::Scope scope; uint64_t tick; };
std::map<int64_t,Received> inputs;
struct Summary { int64_t key; diag::Window window; std::string reason; };
diag::Queue<Summary,128> summaries;
diag::Rate summaryRate;
auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }
uint64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::string thread() { std::ostringstream out; out << std::this_thread::get_id(); return out.str(); }
diag::Scope scope(Player const& p) {
    return {reinterpret_cast<uintptr_t>(&p.getLevel()),reinterpret_cast<uintptr_t>(&p),int(p.getDimensionId()),p.isAlive() && !p.isDead()};
}
uint64_t tickOf(Player const& p) { return p.getLevel().getCurrentTick().tickID; }
std::string currentTick(Player const& p) {
    auto c=p.getEntityContext().tryGetComponent<ServerPlayerCurrentMovementComponent>();
    return c ? std::to_string(c->mCurrentUpdate->mClientTick->mValue) : "absent";
}
void flush() {
    while (!summaries.entries.empty() && summaryRate.take(now(),64)) {
        auto s=std::move(summaries.entries.front()); summaries.entries.pop_front(); auto const& w=s.window;
        logger().info("[recoil-sync-summary] player={} dim={} shot={} startTick={} counts{{motion={},correct={},move={},inventory={}}} auth={} calls={} suppressed={} summaryDropped={} reason={} revision={} thread={}",
            s.key,w.scope.dimension,w.shot,w.start,w.counts[0],w.counts[1],w.counts[2],w.counts[3],w.counts[4],w.counts[5],w.suppressed,summaries.dropped,s.reason,w.revision,thread());
    }
}
void retire(int64_t key,diag::Window& w,char const* reason) {
    if (!w.active) return;
    summaries.push({key,w,reason}); w.active=false;
    flush();
}
diag::Window* window(Player const& p,uint64_t tick) {
    auto key=p.getOrCreateUniqueID().rawID;
    auto s=scope(p);
    if (auto w=state.current(key,s,tick)) return w;
    if (auto it=state.players.find(key); it!=state.players.end()) retire(key,it->second.window,"expired-or-scope");
    return nullptr;
}
}
bool setEnabled(bool value) {
    diag::enabled.store(false);
    {
        std::lock_guard lock(mutex);
        for (auto& [key,p]:state.players) retire(key,p.window,"toggle");
        flush(); state.reset(false,state.revision); inputs.clear();
    }
    auto rev=++diag::revision;
    // Installation/removal may synchronize native dispatch: never hold the
    // diagnostic lock across either operation, just as across hook origin.
    bool installed=nbt::retainRecoilSyncSend(value);
    bool active=value && installed;
    std::lock_guard lock(mutex);
    state.reset(active,rev); inputs.clear();
    diag::enabled.store(active);
    logger().info("[recoil-sync-control] enabled={} hookOperationOk={} pendingSummaries={} summaryDropped={} revision={} thread={}",active,installed,summaries.entries.size(),summaries.dropped,rev,thread());
    return !value || active;
}
std::optional<uint64_t> arm(Player& p) {
    if (!diag::enabled.load(std::memory_order_relaxed)) return {};
    std::lock_guard lock(mutex); if (!diag::enabled) return {};
    auto tick=tickOf(p); auto key=p.getOrCreateUniqueID().rawID;
    window(p,tick);
    if (auto w=state.arm(key,scope(p),tick)) return w->shot;
    return {};
}
void call(Player& p,uint64_t shot,Vec3 const& requested,Vec3 const& lerp,Vec3 const& send,
    char const* explicitPacket,std::optional<gun::recoilmotion::TickSelection> const& packetTick) {
    if (!diag::enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex); auto tick=tickOf(p); auto w=window(p,tick);
    if (!w || w->shot!=shot || !state.take(*w,diag::Kind::Call,tick,now())) return;
    logger().info("[recoil-sync-call] player={} shot={} requested=({:.6f},{:.6f},{:.6f}) afterLerpReadback=({:.6f},{:.6f},{:.6f}) afterSendReadback=({:.6f},{:.6f},{:.6f}) explicitPacket={} packetTick={} tickSource={} nativeInputTick={} replayCurrentTick={} tick={} revision={} thread={}",
        p.getOrCreateUniqueID().rawID,shot,requested.x,requested.y,requested.z,lerp.x,lerp.y,lerp.z,send.x,send.y,send.z,
        explicitPacket,packetTick ? std::to_string(packetTick->value) : "absent",packetTick ? packetTick->source : "absent",
        packetTick ? std::to_string(packetTick->native) : "absent",
        packetTick && packetTick->replay ? std::to_string(*packetTick->replay) : "absent",tick,w->revision,thread());
}
void sent(Player const& p,Packet const& packet) {
    if (!diag::enabled.load(std::memory_order_relaxed)) return;
    auto id=packet.getId(); diag::Kind kind;
    switch(id) {
    case MinecraftPacketIds::SetActorMotion: kind=diag::Kind::Motion; break;
    case MinecraftPacketIds::CorrectPlayerMovePredictionPacket: kind=diag::Kind::Correct; break;
    case MinecraftPacketIds::MovePlayer: kind=diag::Kind::Move; break;
    case MinecraftPacketIds::InventorySlot:
    case MinecraftPacketIds::InventoryContent: kind=diag::Kind::Inventory; break;
    default: return;
    }
    std::lock_guard lock(mutex); if (!diag::enabled) return;
    auto tick=tickOf(p); auto w=window(p,tick);
    if (!w || !state.take(*w,kind,tick,now())) return;
    std::string name,data,packetTick="absent",runtime="absent";
    if (kind==diag::Kind::Motion) {
        auto const& v=static_cast<SetActorMotionPacket const&>(packet);
        name="SetActorMotionPacket"; data=fmt::format("motion=({:.6f},{:.6f},{:.6f})",v.mMotion->x,v.mMotion->y,v.mMotion->z);
        packetTick=std::to_string(v.mTick->mValue); runtime=std::to_string(v.mRuntimeId->rawID);
    } else if (kind==diag::Kind::Correct) {
        auto const& v=static_cast<CorrectPlayerMovePredictionPacket const&>(packet);
        name="CorrectPlayerMovePredictionPacket"; data=fmt::format("pos=({:.6f},{:.6f},{:.6f}) motion=({:.6f},{:.6f},{:.6f})",v.mPos->x,v.mPos->y,v.mPos->z,v.mPosDelta->x,v.mPosDelta->y,v.mPosDelta->z);
        packetTick=std::to_string(v.mTick->mValue);
    } else if (kind==diag::Kind::Move) {
        auto const& v=static_cast<MovePlayerPacket const&>(packet);
        name="MovePlayerPacket"; data=fmt::format("pos=({:.6f},{:.6f},{:.6f}) mode={}",v.mPos->x,v.mPos->y,v.mPos->z,int(v.mResetPosition));
        packetTick=std::to_string(v.mTick->mValue); runtime=std::to_string(v.mPlayerID->rawID);
    } else { name=id==MinecraftPacketIds::InventorySlot ? "InventorySlotPacket" : "InventoryContentPacket"; data="positiveControl=1"; }
    auto identity=p.getEntityContext().tryGetComponent<UserEntityIdentifierComponent>();
    auto subclient=identity ? std::to_string(int(identity->mClientSubId)) : "absent";
    logger().info("[recoil-sync-send] player={} dim={} pktId={} pktName={} {} packetTick={} entityInputTick={} entityInputTickSource=currentUpdate serverTick={} shot={} windowAge={} revision={} thread={} ownerRuntime={} packetRuntime={} ownerSubclient={} packetSenderSubclient={}",
        p.getOrCreateUniqueID().rawID,w->scope.dimension,int(id),name,data,packetTick,currentTick(p),tick,w->shot,tick-w->start,w->revision,thread(),p.getRuntimeID().rawID,runtime,subclient,int(packet.mSenderSubId));
    // Lock is released before AmmoSyncSend calls origin. Never write/re-send packets.
}
void tick(Player& p) {
    if (!diag::enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex); if (!diag::enabled) return; flush();
    auto tick=tickOf(p); auto w=window(p,tick);
    if (!w || !state.take(*w,diag::Kind::Auth,tick,now())) return;
    auto const& ec=p.getEntityContext();
    auto movement=ec.tryGetComponent<ServerPlayerMovementComponent>();
    auto replay=ec.tryGetComponent<ReplayStateComponent>();
    std::string authority="absent",accept="absent";
    if (movement) {
        authority=movement->mServerHasMovementAuthority->to_string();
        if (auto const& v=movement->mAcceptClientPosIfWithinDistanceSq.get()) accept=std::to_string(*v);
    }
    auto const& config=p.getMovementSettings().mReplay.get(); // existing virtual getter; no MCNAPI thunk
    auto const& thresholds=config.mSupportedThresholds.get();
    auto input=inputs.find(p.getOrCreateUniqueID().rawID);
    auto last=input!=inputs.end() && input->second.scope==scope(p) ? std::to_string(input->second.tick) : "absent";
    auto pos=p.getPosition(),v=p.getPosDelta();
    logger().info("[recoil-sync-auth] player={} tick={} serverHasMovementAuthority={} acceptClientPosDistSq={} replayMode={} replayHistory={} replayDelay=({},{}) thresholds=({},{},{}) currentUpdateTick={} lastReceivedAuthInputTick={} replayCurrentTick={} serverPos=({:.6f},{:.6f},{:.6f}) serverPosDelta=({:.6f},{:.6f},{:.6f}) phase=pre-native-subTick revision={} thread={}",
        p.getOrCreateUniqueID().rawID,tick,authority,accept,int(config.mMode),config.mHistorySize,unsigned(config.mMinCorrectionDelay),unsigned(config.mMaxCorrectionDelay),
        thresholds.mPositionThreshold,thresholds.mPositionAcceptance,thresholds.mPositionPersuasion,currentTick(p),last,replay ? std::to_string(replay->mCurrentTick) : "absent",
        pos.x,pos.y,pos.z,v.x,v.y,v.z,w->revision,thread());
}
void received(Player const& p,uint64_t inputTick) {
    if (!diag::enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex); if (!diag::enabled) return;
    auto key=p.getOrCreateUniqueID().rawID;
    if (inputs.contains(key) || inputs.size()<diag::State::Players) inputs[key]={scope(p),inputTick};
}
void erase(Player const& p) {
    if (!diag::enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex); auto key=p.getOrCreateUniqueID().rawID;
    if (auto it=state.players.find(key); it!=state.players.end()) { retire(key,it->second.window,"lifecycle"); state.players.erase(it); }
    inputs.erase(key);
}
void clear() {
    if (!diag::enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex);
    for (auto& [key,p]:state.players) retire(key,p.window,"world-stop");
    state.players.clear(); inputs.clear(); flush();
}
}
