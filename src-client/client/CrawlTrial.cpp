#include "client/CrawlTrial.h"
#include "client/gameplay/ClientShooter.h"
#include "gun/CrawlTrial.h"
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/network/packet/PlayerAuthInputPacket.h"
#include <Windows.h>
#include <atomic>
#include <mutex>

namespace tacz::client::crawltrial {
struct ToggleParams { int value; };
namespace {
namespace t=gun::crawltrial;
std::atomic<bool> enabled{false};
std::mutex mutex;
t::Trial trial;
struct Injection { uint64_t tick=0,revision=0,sender=0; int subId=-1; t::Request request=t::Request::None; };
Injection last;
t::Scope current() {
    auto world=shooter::worldToken();
    if (!world) return {};
    auto client=ll::service::getClientInstance();
    if (!client || !shooter::ownsClient(&*client)) return {};
    auto player=client->getLocalPlayer();
    if (!player) return {};
    DWORD process=0;
    auto foreground=GetForegroundWindow();
    if (foreground) GetWindowThreadProcessId(foreground,&process);
    return {world,reinterpret_cast<uintptr_t>(player),reinterpret_cast<uintptr_t>(&*client),
        reinterpret_cast<uintptr_t>(&client->getPacketSender()),player->getRuntimeID().rawID,
        int(player->getDimensionId()),int(client->getClientSubId()),
        foreground && process==GetCurrentProcessId() && client->getScreenName().starts_with("hud_screen"),
        player->isAlive()&&!player->isDead(),player->isSpectator()};
}
void feedback(CommandOutput& output) {
    std::string message;
    { std::lock_guard lock(mutex);
      message=fmt::format("crawl try={} revision={} hold={} desired={} pending={} identity={} (C toggle; diag must be enabled separately)",
          trial.enabled,trial.revision,trial.hold,trial.desired,t::text(trial.pending),trial.scope.valid()); }
    output.success(message);
    auto client=ll::service::getClientInstance();
    if (client && shooter::ownsClient(&*client)) if (auto p=client->getLocalPlayer()) p->displayClientMessage("[TACZ] "+message,std::nullopt);
}
}
void registerCommands() {
    auto& command=ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("taczcrawl","TACZ native crawl diagnostics and injection trial");
    command.overload<ToggleParams>().text("try").required("value").execute([](CommandOrigin const&,CommandOutput& output,ToggleParams const& p) {
        if (p.value<0 || p.value>1) return output.error("try: 0 or 1; /taczcrawl try status");
        enabled.store(false);
        { std::lock_guard lock(mutex); trial.set(p.value!=0); last={}; enabled.store(p.value!=0); }
        feedback(output);
    });
    command.overload().text("try").text("status").execute([](CommandOrigin const&,CommandOutput& output) { feedback(output); });
    command.overload<ToggleParams>().text("try").text("hold").required("value").execute([](CommandOrigin const&,CommandOutput& output,ToggleParams const& p) {
        if (p.value<0 || p.value>1) return output.error("try hold: 0 or 1 (sustained packet requests; C still toggles)");
        { std::lock_guard lock(mutex); trial.setHold(p.value!=0); last={}; }
        feedback(output);
    });
}
void clear() {
    if (!enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard lock(mutex); trial.clear(); last={};
}
void refresh() {
    if (!enabled.load(std::memory_order_relaxed)) return;
    auto scope=current();
    std::lock_guard lock(mutex);
    if (trial.scope!=scope || !scope.valid()) last={};
    trial.observe(scope);
}
void key(bool down,bool eligible) {
    if (!enabled.load(std::memory_order_relaxed)) return;
    auto scope=current();
    std::lock_guard lock(mutex); trial.observe(scope); trial.key(down,eligible);
}
void inject(PacketSender const& sender,Packet& packet) {
    if (!enabled.load(std::memory_order_relaxed)) return;
    if (packet.getId()!=MinecraftPacketIds::PlayerAuthInputPacket) return;
    auto scope=current();
    std::lock_guard lock(mutex);
    if (!enabled.load(std::memory_order_relaxed)) return;
    auto& auth=static_cast<PlayerAuthInputPacket&>(packet);
    auto request=trial.inject(scope,reinterpret_cast<uintptr_t>(&sender),int(packet.mSenderSubId),auth.mInputData->mContainer.test(41));
    t::apply(auth.mInputData->mContainer,request);
    last={auth.mClientTick->mValue,trial.revision,reinterpret_cast<uintptr_t>(&sender),int(packet.mSenderSubId),request};
}
std::string fields(PacketSender const& sender,Packet const& packet) {
    if (!enabled.load(std::memory_order_relaxed)) return "tryRequest=none tryInjected=false tryRevision=0 tryHold=false";
    std::lock_guard lock(mutex);
    auto const& auth=static_cast<PlayerAuthInputPacket const&>(packet);
    auto request=last.revision==trial.revision && last.tick==auth.mClientTick->mValue
        && last.sender==reinterpret_cast<uintptr_t>(&sender) && last.subId==int(packet.mSenderSubId) ? last.request : t::Request::None;
    return fmt::format("tryRequest={} tryInjected={} tryRevision={} tryHold={} trySequence={}",t::text(request),request!=t::Request::None,trial.revision,trial.hold,trial.requestSequence);
}
}
