#include "client/render/ThirdPersonProbe.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <type_traits>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/memory/Hook.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/actor/ActorRenderData.h"
#include "mc/client/renderer/actor/DataDrivenRenderer.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "client/gameplay/ClientShooter.h"
#include "model/ActorRenderProbe.h"
#include "mod/TaczMod.h"
#include "nbt/GunItem.h"

namespace tacz::client::render {
// Command reflection requires external linkage.
struct ThirdPersonProbeParams { int on; };
namespace {
namespace probe = model::actorprobe;
using Render = void (DataDrivenRenderer::*)(BaseActorRenderContext&, ActorRenderData&);
static_assert(std::is_same_v<decltype(&DataDrivenRenderer::$render), Render>);

using Clock = std::chrono::steady_clock;
constexpr int64_t ReportIntervalMs = 2000;
bool hooked = false;
std::atomic<bool> armed{false};
std::atomic<uint64_t> entries{0}; // every call, armed or not: proves the hook is reached
std::mutex mutex;
probe::Counts counts;
probe::Throttle throttle;
std::thread::id firstThread;
thread_local int depth = 0;
ll::event::ListenerPtr commandListener;
auto& log() { return TaczMod::getInstance().getSelf().getLogger(); }
int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count(); }

// Everything below runs after the native render has returned and reads only. The actor and item
// pointers belong to the native call and are not kept.
probe::Sample observe(BaseActorRenderContext& context, ActorRenderData& data, bool nested) {
    probe::Sample s;
    s.nested = nested;
    s.inUi = data.mIsInUI.get();
    auto* actor = data.mActor.get();
    s.hasActor = actor != nullptr;
    if (!actor) return s;
    s.isPlayer = actor->isPlayer();
    if (!s.isPlayer) return s;
    auto& player = static_cast<Player&>(*actor);
    auto& client = context.mClientInstance.get();
    s.isLocal = shooter::ownsClient(&client) && client.getLocalPlayer() == &player;
    if (s.isLocal) s.firstPerson = client.getOptions().getPlayerViewPerspective() == 0;
    if (auto const* stack = data.mItemStack.get()) {
        s.hasItemStack = true;
        s.itemIsGun = nbt::readGun(*stack).has_value();
    }
    s.selectedIsGun = nbt::readGun(player.getSelectedItem()).has_value();
    if (firstThread == std::thread::id{}) firstThread = std::this_thread::get_id();
    s.sameThreadAsHand = firstThread == std::this_thread::get_id();
    return s;
}

void report(bool force) {
    probe::Counts c;
    {
        std::lock_guard lock(mutex);
        if (!force && !throttle.due(nowMs(), counts.calls, ReportIntervalMs)) return;
        c = counts;
    }
    log().info(
        "[3p-probe] entries={} calls={} noActor={} players={} local={} remote={} localFirst={} localThird={} "
        "localThirdGun={} remoteGun={} withItemStack={} itemGun={} selectedGun={} inUi={} nested={} otherThread={} "
        "verdictLocal={} verdictRemote={} handBone=unread",
        entries.load(), c.calls, c.noActor, c.players, c.local, c.remote, c.localFirstPerson, c.localThirdPerson,
        c.localThirdPersonGun, c.remoteGun, c.withItemStack, c.itemGun, c.selectedGun, c.inUi, c.nested, c.otherThread,
        probe::verdictLocal(c), probe::verdictRemote(c));
}

LL_TYPE_INSTANCE_HOOK(
    ThirdPersonActorProbe,
    ll::memory::HookPriority::Normal,
    DataDrivenRenderer,
    &DataDrivenRenderer::$render,
    void,
    BaseActorRenderContext& renderContext,
    ActorRenderData&        actorRenderData
) {
    entries.fetch_add(1, std::memory_order_relaxed);
    bool nested = depth > 0;
    ++depth;
    origin(renderContext, actorRenderData);
    --depth;
    if (!armed.load(std::memory_order_relaxed) || !shooter::worldToken()) return;
    try {
        auto sample = observe(renderContext, actorRenderData, nested);
        {
            std::lock_guard lock(mutex);
            probe::add(counts, sample);
        }
        report(false);
    } catch (...) {
        armed.store(false); // a probe fault must never repeat every frame
        log().warn("[3p-probe] observation failed; probe disarmed");
    }
}

void arm(bool on, CommandOutput& output) {
    if (!hooked) return output.error("Third-person probe hook is not installed");
    if (on) {
        std::lock_guard lock(mutex);
        counts = {};
        throttle = {};
        firstThread = {};
    }
    armed.store(on);
    if (!on) report(true);
    log().info("[3p-probe] {} (hook installed, entries so far {})", on ? "armed" : "stopped", entries.load());
    output.success(on ? "Third-person probe armed; look at yourself in third person and at other players holding a gun"
                      : "Third-person probe stopped; summary logged");
}
} // namespace

void enableThirdPersonProbe() {
    hooked = ThirdPersonActorProbe::hook() == 0;
    log().info("[3p-probe] DataDrivenRenderer::$render hook={}", hooked);
    commandListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) {
        auto& cmd = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("tacz3p", "TACZ third-person render probe (read only)");
        cmd.overload<ThirdPersonProbeParams>().text("probe").required("on")
            .execute([](CommandOrigin const&, CommandOutput& output, ThirdPersonProbeParams const& params) {
                if (params.on < 0 || params.on > 1) return output.error("probe: 0 stops and logs the summary, 1 starts");
                arm(params.on != 0, output);
            });
        cmd.overload().text("status").execute([](CommandOrigin const&, CommandOutput& output) {
            report(true);
            output.success("Third-person probe status logged");
        });
    });
}

void disableThirdPersonProbe() {
    if (commandListener) ll::event::EventBus::getInstance().removeListener(commandListener);
    commandListener = nullptr;
    armed.store(false);
    if (hooked) ThirdPersonActorProbe::unhook();
    hooked = false;
}
} // namespace tacz::client::render
