#pragma once
// Called only in the validated level-tick execution domain. Return owned values;
// never retain ECS references in a diagnostic window or across native origin.
#include "debug/CrawlProbe.h"
#include "mc/world/actor/player/Player.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/deps/vanilla_components/ActorDataFlagComponent.h"
#include "mc/deps/vanilla_components/AABBShapeComponent.h"
#include "mc/deps/vanilla_components/OffsetsComponent.h"
#include "mc/entity/components/PlayerInputRequestComponent.h"
#include "mc/entity/components/PlayerActionComponent.h"
#include "mc/entity/components/IsHorizontalPoseFlagComponent.h"
#include "mc/entity/components/ReplayStateComponent.h"
#include "mc/world/actor/provider/SynchedActorDataAccess.h"
#include "mc/network/packet/PlayerAuthInputPacket.h"
#include "mc/legacy/ActorRuntimeID.h"
#include <chrono>
#include <sstream>
#include <thread>

namespace tacz::debug::crawlprobe {
inline uint64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline std::string thread() { std::ostringstream out; out<<std::this_thread::get_id(); return out.str(); }
inline std::string vec(Vec3 const& p) { return fmt::format("({:.6f},{:.6f},{:.6f})",p.x,p.y,p.z); }
template<unsigned N,class T> inline std::string bitString(T const& b) {
    std::string bits; bits.reserve(N);
    for (int i=int(N)-1;i>=0;--i) bits.push_back(b.test(i) ? '1' : '0');
    return bits;
}
inline std::string rawFlags(ActorDataFlagComponent const& c) {
    std::string bits; bits.reserve(131);
    for (int i=130;i>=0;--i) bits.push_back(c.mValue.test(i) ? '1' : '0');
    return bits;
}
struct StateRead {
    std::string data, signature, availability;
    std::optional<uint64_t> replay;
};
inline StateRead read(Player const& p) {
    StateRead out;
    auto const& ec=p.getEntityContext();
    auto flags=ec.tryGetComponent<ActorDataFlagComponent>();
    auto request=ec.tryGetComponent<PlayerInputRequestComponent>();
    auto actions=ec.tryGetComponent<PlayerActionComponent>();
    auto shape=ec.tryGetComponent<AABBShapeComponent>();
    auto offsets=ec.tryGetComponent<OffsetsComponent>();
    auto replay=ec.tryGetComponent<ReplayStateComponent>();
    if (replay) out.replay=replay->mCurrentTick;
    bool crawl=p.isCrawling(),swim=p.isSwimming();
    auto bits=actions ? actions->mPlayerActions->to_string() : "unavailable";
    auto f=flags ? rawFlags(*flags) : "unavailable";
    auto stand=request ? fmt::format("{}",bool(request->mUnblockedToStand)) : "unavailable";
    auto sneak=request ? fmt::format("{}",bool(request->mUnblockedToSneak)) : "unavailable";
    auto low=request ? fmt::format("{}",bool(request->mUnblockedToCrawl)) : "unavailable";
    out.availability=fmt::format("flagsComponent={} requestComponent={} actionsComponent={} aabbComponent={} offsetsComponent={} replayComponent={}",
        flags ? "present":"absent",request ? "present":"absent",actions ? "present":"absent",shape ? "present":"absent",offsets ? "present":"absent",replay ? "present":"absent");
    out.data=fmt::format("poseSource=nativeFlags rawCrawl={} crawl={} swim={} sneak={} sprint={} glide={} sleep={} onGround={} passenger={} gunNativeCrawl={} horizontal={} flagsRaw={} unblockedStand={} unblockedSneak={} unblockedCrawl={} breathingInLiquid={} riding={} actionsRaw={} candidateStart32={} candidateStop33={} actionObservation={} actionMapping=candidate32/33",
        p.getStatusFlag(ActorFlags::Crawling),crawl,swim,p.isSneaking(),p.isSprinting(),p.isGliding(),p.isSleeping(),p.isOnGround(),p.getVehicle()!=nullptr,crawl&&!swim,
        ec.hasComponent<IsHorizontalPoseFlagComponent>(),f,stand,sneak,low,
        request ? fmt::format("{}",bool(request->mBreathingInLiquid)) : "unavailable",request ? fmt::format("{}",bool(request->mIsPlayerRiding)) : "unavailable",bits,
        actions ? fmt::format("{}",actions->mPlayerActions->test(32)) : "unavailable",actions ? fmt::format("{}",actions->mPlayerActions->test(33)) : "unavailable",actions ? (actions->mPlayerActions->any()?"presentAtSample":"notObservedAtSample") : "unavailable");
    auto pos=p.getPosition(),delta=p.getPosDelta(),eye=p.getEyePos(),head=p.getHeadPos();
    out.data+=fmt::format(" pos={} delta={} eye={} head={}",vec(pos),vec(delta),vec(eye),vec(head));
    std::string height="unavailable";
    if (shape) {
        auto const& box=p.getAABB(); height=fmt::format("{:.6f}",box.max.y-box.min.y);
        auto size=SynchedActorDataAccess::getBoundingBoxSize(ec);
        out.data+=fmt::format(" aabbMin={} aabbMax={} aabbHeight={} bbDim=({:.6f},{:.6f}) boundingBoxSize=({:.6f},{:.6f}) eyeFromAabbMin={:.6f}",vec(box.min),vec(box.max),height,shape->mBBDim->x,shape->mBBDim->z,size.x,size.z,eye.y-box.min.y);
    } else out.data+=" aabbMin=unavailable aabbMax=unavailable aabbHeight=unavailable bbDim=unavailable boundingBoxSize=unavailable eyeFromAabbMin=unavailable";
    if (offsets) out.data+=fmt::format(" heightOffset={:.6f} eyeOffset={}",float(offsets->mHeightOffset),vec(*offsets->mEyeOffset));
    else out.data+=" heightOffset=unavailable eyeOffset=unavailable";
    // Keep non-flag pose/geometry changes visible as well. Position is excluded
    // so walking does not consume the transition reserve every sample.
    out.signature=f+bits+stand+sneak+low+height+fmt::format("{}{}{}",p.isSleeping(),p.isOnGround(),p.getVehicle()!=nullptr);
    out.data+=" "+out.availability;
    return out;
}
inline std::string packetData(PlayerAuthInputPacket const& p) {
    auto const& b=p.mInputData->mContainer;
    return fmt::format("authBits={} start={} stop={} swimStart={} swimStop={} sneaking={} sneakDown={} sneakStart={} sneakStop={} sprintDown={} sprinting={} sprintStart={} sprintStop={} jumpDown={} jumping={} jumpStart={} inputMode={} pos={} delta={}",
        bitString<66>(b),b.test(40),b.test(41),b.test(29),b.test(30),b.test(8),b.test(9),b.test(27),b.test(28),b.test(4),b.test(20),b.test(25),b.test(26),b.test(3),b.test(6),b.test(31),int(p.mInputMode),vec(*p.mPos),vec(*p.mPosDelta));
}
inline bool transition(PlayerAuthInputPacket const& p) {
    auto const& b=p.mInputData->mContainer;
    return b.test(40)||b.test(41)||b.test(29)||b.test(30)||b.test(27)||b.test(28);
}
inline std::string common(char const* side,char const* phase,Window const& w,Budget& budget,
    std::optional<uint64_t> serverTick,std::optional<uint64_t> clientTick,std::optional<uint64_t> packetTick,
    std::optional<uint64_t> currentTick,std::optional<uint64_t> replayTick,bool identity=true,bool installed=true) {
    auto const& s=w.scope;
    return fmt::format("side={} phase={} world={} life={} dim={} runtime={} subId={} revision={} sequence={} localMonotonicMs={} serverTick={} clientCompletedTick={} packetInputTick={} currentUpdateTick={} replayTick={} actor={} client={} sender={} thread={} identityMatch={} installed={}",
        side,phase,s.world,w.life,s.dim,s.runtime,s.subId,budget.revision,++budget.sequence,now(),value(serverTick),value(clientTick),value(packetTick),value(currentTick),value(replayTick),s.actor,s.client?std::to_string(s.client):"unavailable",s.sender?std::to_string(s.sender):"unavailable",thread(),identity,installed);
}
} // namespace tacz::debug::crawlprobe
