#include "client/ClientApiTest.h"

#include <memory>
#include <string>

#include <fmt/format.h>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/service/Bedrock.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandRegistry.h"

#include "debug/RenderDebug.h"
#include "mod/TaczMod.h"
#include "server/ApiTest.h"
#include "tacz/api/client/gameplay/IClientPlayerGunOperator.h"
#include "tacz/api/client/other/IThirdPersonAnimation.h"
#include "tacz/api/client/other/KeepingItemRenderer.h"
#include "tacz/api/client/other/ThirdPersonManager.h"
#include "tacz/api/item/IGun.h"

namespace tacz::client::apitest {
namespace {

using api::LogicalSide;
using api::client::gameplay::IClientPlayerGunOperator;
using api::client::other::ThirdPersonManager;
using server::apitest::Report;
using server::apitest::shootResultName;

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

LocalPlayer* localPlayer() {
    auto client = ll::service::getClientInstance();
    return client ? client->getLocalPlayer() : nullptr;
}

bool gate(CommandOutput& output) {
    if (debug::debugMode.load(std::memory_order_acquire)) return true;
    output.error("[apitest] off by default: enable it with /tacz debug true");
    return false;
}

void deliver(CommandOutput& output, Report const& report, std::string_view what) {
    for (auto const& line : report.lines) {
        logger().info("[apitest] {}", server::apitest::stripColors(line));
        output.success(line);
    }
    auto summary = report.summary(what);
    logger().info("{}", summary);
    if (report.fail) output.error(summary);
    else output.success(summary);
}

struct ProbeAnimation final : api::client::other::IThirdPersonAnimation {
    void animateGunHold(Actor const*, api::client::other::ThirdPersonPoseContext& ctx) const override {
        ctx.rightArmDeg = {-11.f, 0.f, 0.f};
    }
    void animateGunAim(Actor const*, api::client::other::ThirdPersonPoseContext& ctx, float) const override {
        ctx.rightArmDeg = {-22.f, 0.f, 0.f};
    }
};

void clientChecks(Report& r, LocalPlayer& player) {
    auto op      = IClientPlayerGunOperator::fromLocalPlayer(player);
    bool holding = api::item::IGun::mainHandHoldGun(player);
    auto cd      = op.getClientShootCoolDown();
    r.check("getClientShootCoolDown (-1 only without a gun)", holding ? cd >= 0 : cd == -1, fmt::format("{}", cd));
    float p0 = op.getClientAimingProgress(0.f), p1 = op.getClientAimingProgress(1.f);
    r.check("getClientAimingProgress in [0,1]", p0 >= 0.f && p0 <= 1.f && p1 >= 0.f && p1 <= 1.f,
        fmt::format("pt0={:.3f} pt1={:.3f}", p0, p1));
    auto reload = op.getClientReloadState();
    r.info(fmt::format("isAim={} isCrawl={} reload={}/{} sprintS={:.3f} holdingGun={}", op.isAim(), op.isCrawl(),
        static_cast<int>(reload.getStateType()), reload.getCountDown(), op.getClientSprintTimeS(), holding));

    r.check("ThirdPersonManager has default", ThirdPersonManager::hasAnimation("default"));
    r.check("ThirdPersonManager has minigun", ThirdPersonManager::hasAnimation("minigun"));
    r.check("ThirdPersonManager no built-in empty/hold",
        !ThirdPersonManager::hasAnimation("empty") && !ThirdPersonManager::hasAnimation("hold"));
    auto before = ThirdPersonManager::getAnimation("default");
    ThirdPersonManager::registerAnimation("default", std::make_shared<ProbeAnimation>());
    r.check("registerAnimation(default) refused", ThirdPersonManager::getAnimation("default") == before);
    r.check("unregisterAnimation(default) refused",
        !ThirdPersonManager::unregisterAnimation("default") && ThirdPersonManager::hasAnimation("default"));
    auto fallback = ThirdPersonManager::computeArmPose("empty", &player, 0.f, 0.f, 0.f);
    auto def      = ThirdPersonManager::computeArmPose("default", &player, 0.f, 0.f, 0.f);
    r.check("computeArmPose(empty) falls back to default",
        fallback.valid && fallback.rightArmDeg == def.rightArmDeg && fallback.leftArmDeg == def.leftArmDeg);
    ThirdPersonManager::registerAnimation("apitest_probe", std::make_shared<ProbeAnimation>());
    auto hold = ThirdPersonManager::computeArmPose("apitest_probe", &player, 0.f, 0.f, 0.f);
    auto aim  = ThirdPersonManager::computeArmPose("apitest_probe", &player, 0.f, 0.f, 0.01f);
    r.check("custom pose: aimProgress 0 -> hold, >0 -> aim",
        hold.valid && aim.valid && hold.rightArmDeg[0] == -11.f && aim.rightArmDeg[0] == -22.f,
        fmt::format("hold={} aim={}", hold.rightArmDeg[0], aim.rightArmDeg[0]));
    r.check("unregisterAnimation(custom)", ThirdPersonManager::unregisterAnimation("apitest_probe")
        && !ThirdPersonManager::hasAnimation("apitest_probe"));

    auto kept = api::client::other::KeepingItemRenderer::getCurrentGunId();
    r.info(fmt::format("KeepingItemRenderer keeping={} current={}", api::client::other::KeepingItemRenderer::isKeeping(),
        kept ? kept->toString() : std::string("-")));
}

using ActionFn = std::string (*)(IClientPlayerGunOperator const&);
struct Action {
    char const* name;
    ActionFn    run;
};
constexpr Action ClientActions[] = {
    {"shoot", [](IClientPlayerGunOperator const& op) { return std::string(shootResultName(op.shoot())); }},
    {"draw", [](IClientPlayerGunOperator const& op) { op.draw(); return std::string("called"); }},
    {"bolt", [](IClientPlayerGunOperator const& op) { op.bolt(); return std::string("called"); }},
    {"reload", [](IClientPlayerGunOperator const& op) { op.reload(); return std::string("called"); }},
    {"unload", [](IClientPlayerGunOperator const& op) { op.unloadAmmo(); return std::string("called"); }},
    {"inspect", [](IClientPlayerGunOperator const& op) { op.inspect(); return std::string("called"); }},
    {"fireselect", [](IClientPlayerGunOperator const& op) { op.fireSelect(); return std::string("called"); }},
    {"melee", [](IClientPlayerGunOperator const& op) { op.melee(); return std::string("called"); }},
    {"aimon", [](IClientPlayerGunOperator const& op) { op.aim(true); return std::string("called"); }},
    {"aimoff", [](IClientPlayerGunOperator const& op) { op.aim(false); return std::string("called"); }},
    {"crawlon", [](IClientPlayerGunOperator const& op) { op.crawl(true); return std::string("called"); }},
    {"crawloff", [](IClientPlayerGunOperator const& op) { op.crawl(false); return std::string("called"); }},
    {"chargeon", [](IClientPlayerGunOperator const& op) {
         return fmt::format("canShoot={} progress={:.3f} charging={}", op.chargeShoot(true), op.getChargeProgress(), op.isCharging());
     }},
    {"chargeoff", [](IClientPlayerGunOperator const& op) {
         return fmt::format("canShoot={} progress={:.3f} charging={}", op.chargeShoot(false), op.getChargeProgress(), op.isCharging());
     }},
};

void sendLocal(std::string const& line) {
    if (auto* player = localPlayer()) player->displayClientMessage(line, std::nullopt);
}

CommandRegistry const* registeredRegistry = nullptr;
ll::event::ListenerPtr commandListener;

// `force`: every ClientCommandRegisterEvent is a fresh registry, even when it reuses the old address
// (joining a server does), so the pointer guard only stops enable() from registering twice.
void registerCommands(CommandRegistry const* registry, bool force) {
    if (!registry || (!force && registeredRegistry == registry)) return;
    registeredRegistry = registry;
    auto& command = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand(
        "taczapi",
        "TACZ client API self-test (needs /tacz debug true)",
        CommandPermissionLevel::Any,
        CommandFlagValue::NotCheat | CommandFlagValue::SyncLocal
    );
    command.overload().text("client").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        auto* player = localPlayer();
        if (!player) return output.error("[apitest] no local player");
        Report r;
        clientChecks(r, *player);
        deliver(output, r, "client");
    });
    for (auto const& action : ClientActions) {
        command.overload().text("op").text(action.name).execute([&action](CommandOrigin const&, CommandOutput& output) {
            if (!gate(output)) return;
            auto* player = localPlayer();
            if (!player) return output.error("[apitest] no local player");
            auto line = fmt::format("[apitest] IClientPlayerGunOperator.{} -> {}", action.name,
                action.run(IClientPlayerGunOperator::fromLocalPlayer(*player)));
            logger().info("{}", line);
            output.success(line);
        });
    }
    for (bool on : {true, false}) {
        command.overload().text("events").text(on ? "on" : "off").execute([on](CommandOrigin const&, CommandOutput& output) {
            if (!gate(output)) return;
            server::apitest::setMonitor(LogicalSide::CLIENT, on, on ? server::apitest::Sink(sendLocal) : server::apitest::Sink{});
            output.success(fmt::format("[apitest] CLIENT event monitor {}", on ? "on" : "off"));
        });
    }
    for (auto kind : {"shoot", "fire", "reload", "fireselect", "melee", "none"}) {
        command.overload().text("cancel").text(kind).execute([kind](CommandOrigin const&, CommandOutput& output) {
            if (!gate(output)) return;
            server::apitest::setCancel(LogicalSide::CLIENT, kind);
            output.success(fmt::format("[apitest] CLIENT cancel = {}", kind));
        });
    }
    logger().info("[apitest] /taczapi registered");
}

} // namespace

void enable() {
    if (!commandListener) {
        commandListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientCommandRegisterEvent>(
            [](ll::event::ClientCommandRegisterEvent& event) { registerCommands(&event.commandRegistry(), true); },
            ll::event::EventPriority::Low
        );
    }
    if (auto registry = ll::service::getCommandRegistry(true)) registerCommands(&*registry, false);
}

void disable() {
    if (commandListener) ll::event::EventBus::getInstance().removeListener(commandListener);
    commandListener    = nullptr;
    registeredRegistry = nullptr;
}

} // namespace tacz::client::apitest
