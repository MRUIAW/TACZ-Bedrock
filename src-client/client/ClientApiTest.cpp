#include "client/ClientApiTest.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <nlohmann/json.hpp>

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
#include "mc/world/item/ItemStack.h"

#include "api/AttachmentCacheInternal.h"
#include "client/ApiTestBob.h"
#include "client/animation/GunAnimation.h"
#include "client/gameplay/ClientGamepad.h"
#include "client/gameplay/ClientItemStack.h"
#include "client/gameplay/ClientShooter.h"
#include "config/RuntimeConfig.h"
#include "server/CreativeCatalog.h"
#include "debug/RenderDebug.h"
#include "mod/TaczMod.h"
#include "model/GunDiagram.h"
#include "server/ApiTest.h"
#include "tacz/api/TimelessAPI.h"
#include "tacz/api/client/animation/AnimationController.h"
#include "tacz/api/client/gameplay/IClientPlayerGunOperator.h"
#include "tacz/api/client/other/IThirdPersonAnimation.h"
#include "tacz/api/client/other/KeepingItemRenderer.h"
#include "tacz/api/client/other/ThirdPersonManager.h"
#include "tacz/api/event/client/SwapItemWithOffHand.h"
#include "tacz/api/event/common/AttachmentPropertyEvent.h"
#include "tacz/api/event/common/GunDrawEvent.h"
#include "tacz/api/event/common/GunFireEvent.h"
#include "tacz/api/event/common/GunFirePostEvent.h"
#include "tacz/api/event/common/GunShootEvent.h"
#include "tacz/api/item/IGun.h"
#include "tacz/api/item/builder/GunItemBuilder.h"
#include "tacz/api/modifier/AttachmentPropertyManager.h"

namespace tacz::client::apitest {
namespace {

using api::LogicalSide;
using api::client::gameplay::IClientPlayerGunOperator;
using api::client::other::ThirdPersonManager;
namespace ev = api::event::common;
namespace mods = api::modifier;
namespace gd = model::gundiagram;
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

bool isLocalEvent(Actor const& actor, LogicalSide side) {
    if (side != LogicalSide::CLIENT) return false;
    auto* player = localPlayer();
    return player && static_cast<Actor const*>(player) == &actor;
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

void animationChecks(Report& r) {
    using namespace api::client::animation;
    auto controller = Animations::createControllerFromJson(
        R"({"animations":{"probe":{"bones":{"root":{"position":{"0":[0,0,0],"2":[16,0,0]}}}}}})"
    );
    r.check("create animation controller", controller != nullptr, controller ? "created" : "expected controller, got null");
    if (!controller) return;
    constexpr int track = 7;
    controller->runAnimation("probe", track, false, PlayType::PLAY_ONCE_HOLD);
    auto const before = controller->getTrackStatus(track);
    // The API uses its own steady clock. Give it time to advance past the start timestamp.
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    auto const pose = controller->update();
    auto const after = controller->getTrackStatus(track);
    r.check("update advances track 7 outside every track line", before.exists && after.exists && after.progress > before.progress
        && !pose.empty(), fmt::format("before={:.9f} s, after={:.9f} s, bones={} (expected after > before, bones > 0)",
        before.progress, after.progress, pose.size()));
}

struct DiagramValue {
    double defaultPercent = .5;
    double delta = 0;
};

class DiagramProbe final : public mods::IAttachmentModifier<double, DiagramValue> {
public:
    DiagramProbe(std::string id, std::string title, double sign = 1)
    : mId(std::move(id)), mTitle(std::move(title)), mSign(sign) {}

    std::string getId() const override { return mId; }
    std::vector<std::string> getOptionalFieldList() const override { return {Fields.begin(), Fields.end()}; }

    std::shared_ptr<mods::JsonProperty<double>> readJson(std::string_view json) const override {
        auto raw = nlohmann::json::parse(json, nullptr, false);
        for (auto field : Fields) {
            auto value = raw.find(field);
            if (value == raw.end()) continue;
            if (value->is_object()) {
                if (auto addend = value->find("addend"); addend != value->end() && addend->is_number()) {
                    return std::make_shared<mods::JsonProperty<double>>(addend->get<double>());
                }
            } else if (value->is_number()) {
                return std::make_shared<mods::JsonProperty<double>>(value->get<double>());
            }
        }
        return {};
    }

    mods::CacheValue<DiagramValue> initCache(ItemStackBase const&, api::resource::GunData const&) const override {
        return mods::CacheValue<DiagramValue>{DiagramValue{}};
    }

    void eval(std::vector<double> const& values, mods::CacheValue<DiagramValue>& cache) const override {
        for (double value : values) cache.getValue().delta += mSign * value;
    }

    int getDiagramsDataSize() const override { return 1; }

    std::vector<mods::DiagramsData> getPropertyDiagramsData(
        ItemStackBase const&, api::resource::GunData const&, mods::AttachmentCacheProperty const& cacheProperty
    ) const override {
        auto const* stored = cacheProperty.getCache<DiagramValue>(mId);
        if (!stored) return {};
        auto const [base, delta] = *stored;
        auto const percent = gd::fixed(base * 100, 0) + "%";
        auto const amount = gd::fixed(std::abs(delta), 3);
        return {{base, delta, delta, mTitle,
            percent + " " + gd::GreenCode + "(+" + amount + ")",
            percent + " " + gd::RedCode + "(-" + amount + ")", percent, true}};
    }

private:
    static constexpr std::array Fields{"ads", "ads_addend", "weight_modifier", "weight"};
    std::string mId, mTitle;
    double mSign;
};

constexpr char DiagramProbeId[] = "tacz:apitest_diagram";
std::shared_ptr<DiagramProbe> diagramProbe;

void removeDiagramProbe() {
    if (diagramProbe && mods::AttachmentPropertyManager::getModifier(DiagramProbeId) == diagramProbe) {
        mods::AttachmentPropertyManager::unregisterModifier(DiagramProbeId);
    }
    diagramProbe.reset();
}

void diagramChecks(Report& r) {
    using mods::AttachmentPropertyManager;
    using api::item::AttachmentType;
    using api::item::builder::GunItemBuilder;
    using api::item::IGun;

    ClientItemRegistryScope itemRegistryScope;
    api::ResourceLocation const sight{"tacz", "sight_apm4s"};
    auto testGun = GunItemBuilder::create().setId({"tacz", "ak47"}).setFireMode(api::item::FireMode::SEMI)
        .putAttachment(AttachmentType::SCOPE, sight).forceBuild();
    auto const attachedSight = IGun::getAttachmentId(testGun, AttachmentType::SCOPE);
    bool const built = !testGun.isNull() && attachedSight == sight;
    r.check("construct AK-47 with APM4S scope", built,
        fmt::format("isNull={} scope={}", testGun.isNull(), attachedSight ? attachedSight->toString() : "<none>"));
    if (!built) return;

    constexpr char FirstId[] = "tacz:apitest_diagram_check_first";
    constexpr char SecondId[] = "tacz:apitest_diagram_check_second";
    bool const idsAvailable = !AttachmentPropertyManager::getModifier(FirstId) && !AttachmentPropertyManager::getModifier(SecondId);
    r.check("temporary diagram probe IDs available", idsAvailable);
    if (!idsAvailable) return;
    auto const first = std::make_shared<DiagramProbe>(FirstId, "Check positive");
    auto const second = std::make_shared<DiagramProbe>(SecondId, "Check negative", -1);
    struct Cleanup {
        std::shared_ptr<DiagramProbe> first, second;
        ~Cleanup() {
            for (auto const& probe : {first, second}) {
                auto const id = probe->getId();
                if (AttachmentPropertyManager::getModifier(id) == probe) AttachmentPropertyManager::unregisterModifier(id);
            }
        }
    } cleanup{first, second};
    AttachmentPropertyManager::registerModifier(first);
    AttachmentPropertyManager::registerModifier(second);

    auto const akIndex = api::TimelessAPI::getCommonGunIndex({"tacz", "ak47"});
    r.check("TimelessAPI.getCommonGunIndex returns GunData", akIndex.has_value());
    if (!akIndex) return;
    auto const& gunData = akIndex->getGunData();

    int posted = 0;
    auto listener = ll::event::EventBus::getInstance().emplaceListener<ev::AttachmentPropertyEvent>(
        [&posted](ev::AttachmentPropertyEvent&) { ++posted; });
    mods::AttachmentCacheProperty cache;
    cache.eval(testGun, gunData);
    if (listener) ll::event::EventBus::getInstance().removeListener(listener);
    r.check("AttachmentCacheProperty.eval(gun, gunData) is side-effect free", posted == 0,
        fmt::format("posted={} rpm={} ads={:.3f}", posted, cache.rpm, cache.ads));

    mods::AttachmentCacheProperty incomplete;
    bool const missing = first->getPropertyDiagramsData(testGun, gunData, incomplete).empty();
    incomplete.setCustomCache(FirstId, 0);
    r.check("diagram data skips missing or wrong-type cache entries",
        missing && first->getPropertyDiagramsData(testGun, gunData, incomplete).empty());

    std::vector<mods::DiagramsData> allRows;
    std::vector<mods::DiagramsData> customRows;
    int totalDeclared = 0;
    int customDeclared = 0;
    for (auto const& modifier : AttachmentPropertyManager::getAllModifiers()) {
        auto const id = modifier->getId();
        totalDeclared += modifier->getDiagramsDataSize();
        auto produced = modifier->getPropertyDiagramsData(testGun, gunData, cache);
        for (auto const& row : produced) allRows.push_back(row);
        if (id == FirstId || id == SecondId) {
            customDeclared += modifier->getDiagramsDataSize();
            for (auto& row : produced) customRows.push_back(std::move(row));
        }
    }
    r.check("17 built-in + 2 custom modifiers emit 18 diagram rows",
        totalDeclared == gd::ModifierLines + 2 && allRows.size() == static_cast<size_t>(gd::ModifierLines + 2),
        fmt::format("declared={} rows={}", totalDeclared, allRows.size()));
    r.check("two custom rows in registration order", customRows.size() == 2 && customRows[0].titleKey == "Check positive"
        && customRows[1].titleKey == "Check negative", fmt::format("rows={}", customRows.size()));
    if (customRows.size() == 2) {
        auto hasValues = [](mods::DiagramsData const& row, double delta) {
            return row.defaultPercent == .5 && std::abs(row.modifier - delta) < 1e-9
                && std::abs(row.modifierPercent - delta) < 1e-9;
        };
        r.check("APM4S ADS addend gives +0.035 and -0.035", hasValues(customRows[0], .035) && hasValues(customRows[1], -.035),
            fmt::format("actual={:+.3f}, {:+.3f}", customRows[0].modifier, customRows[1].modifier));
    }
    auto const layout = gd::layout(1000, 600, 1000, false, gd::extraLines(customDeclared, customRows.size()));
    auto const expectedHideY = gd::HideY + 2 * gd::LineStep;
    r.check("two rows extend the panel and move the clickable hide button", customDeclared == 2 && layout.visible
        && layout.toggleButton.y == expectedHideY && layout.panel.h == expectedHideY - gd::PanelY
        && gd::hit(layout, gd::PanelX + 1, expectedHideY + 1) == gd::Target::Toggle);
}

struct FireProbe {
    uint64_t world = 0;
    int rounds = 0;
    int posts = 0;
};
FireProbe fireProbe;
ll::event::ListenerPtr firstShootListener, firstFireListener, firePostListener;

void setFireFirst(bool enabled) {
    fireProbe = {};
    auto& bus = ll::event::EventBus::getInstance();
    if (enabled && !firstFireListener) {
        firstShootListener = bus.emplaceListener<ev::GunShootEvent>([](ev::GunShootEvent& event) {
            if (!event.isCancelled() && debug::debugMode.load(std::memory_order_acquire)
                && isLocalEvent(event.getShooter(), event.getLogicalSide())) fireProbe = {shooter::worldToken()};
        }, ll::event::EventPriority::Lowest);
        firstFireListener = bus.emplaceListener<ev::GunFireEvent>([](ev::GunFireEvent& event) {
            if (!fireProbe.world || fireProbe.world != shooter::worldToken()
                || !debug::debugMode.load(std::memory_order_acquire)
                || !isLocalEvent(event.getShooter(), event.getLogicalSide())) return;
            if (++fireProbe.rounds == 1) event.cancel();
        });
        firePostListener = bus.emplaceListener<ev::GunFirePostEvent>([](ev::GunFirePostEvent& event) {
            if (fireProbe.world && fireProbe.world == shooter::worldToken()
                && isLocalEvent(event.getShooter(), event.getLogicalSide())) ++fireProbe.posts;
        });
    } else if (!enabled && firstFireListener) {
        bus.removeListener(firstShootListener);
        bus.removeListener(firstFireListener);
        bus.removeListener(firePostListener);
        firstShootListener = firstFireListener = firePostListener = nullptr;
        anim::armMuzzleDiagnostics(0);
    }
}

ll::event::ListenerPtr drawListener, drawSwapListener;
uint64_t drawProbeWorld = 0;
int drawCount = 0;
bool drawOnNextSwap = false;

void startDrawProbe(bool onSwap) {
    drawProbeWorld = shooter::worldToken();
    drawCount = 0;
    drawOnNextSwap = onSwap;
    auto& bus = ll::event::EventBus::getInstance();
    if (!drawListener) {
        drawListener = bus.emplaceListener<ev::GunDrawEvent>([](ev::GunDrawEvent& event) {
            if (drawProbeWorld && drawProbeWorld == shooter::worldToken() && !drawOnNextSwap
                && isLocalEvent(event.getEntity(), event.getLogicalSide())) ++drawCount;
        });
    }
    if (onSwap && !drawSwapListener) {
        drawSwapListener = bus.emplaceListener<api::event::client::SwapItemWithOffHand>([](auto& event) {
            if (!drawOnNextSwap || !drawProbeWorld || drawProbeWorld != shooter::worldToken()
                || !debug::debugMode.load(std::memory_order_acquire)) return;
            drawOnNextSwap = false;
            IClientPlayerGunOperator::fromLocalPlayer(event.getPlayer()).draw();
        });
    }
}

void checkDrawCount(Report& r) {
    bool const active = drawProbeWorld && drawProbeWorld == shooter::worldToken();
    r.check("exactly one local CLIENT GunDrawEvent", active && !drawOnNextSwap && drawCount == 1,
        fmt::format("actual={}, expected=1, active={}, waitingForSwap={}", drawCount, active, drawOnNextSwap));
}

using ActionFn = std::string (*)(IClientPlayerGunOperator const&);
struct Action {
    char const* name;
    ActionFn    run;
};
constexpr Action ClientActions[] = {
    {"shoot", [](IClientPlayerGunOperator const& op) { return std::string(shootResultName(op.shoot())); }},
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
    command.overload().text("anim").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        animationChecks(r);
        deliver(output, r, "anim");
    });
    command.overload().text("creative").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        auto client = ll::service::getClientInstance();
        if (!client) return output.error("[apitest] no client instance");
        auto line = server::creative::describeClientCreativeRegistry(*client);
        logger().info("{}", line);
        output.success(line);
    });
    command.overload().text("gamepad").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        auto const& cfg  = config::clientConfig();
        auto const  line = fmt::format(
            "{} | binds: shoot={} aim={} reload={} unload={} fire={} inspect={} melee={} zoom={} interact={} crawl={} refit={} cfg={}",
            gamepad::diagnosticSummary(),
            cfg.gamepadShootKey,
            cfg.gamepadAimKey,
            cfg.gamepadReloadKey,
            cfg.gamepadUnloadKey,
            cfg.gamepadFireSelectKey,
            cfg.gamepadInspectKey,
            cfg.gamepadMeleeKey,
            cfg.gamepadZoomKey,
            cfg.gamepadInteractKey,
            cfg.gamepadCrawlKey,
            cfg.gamepadRefitKey,
            cfg.gamepadOpenConfigKey
        );
        logger().info("{}", line);
        output.success(line);
    });
    for (bool on : {true, false}) {
        command.overload().text("diagram").text(on ? "on" : "off").execute([on](CommandOrigin const&, CommandOutput& output) {
            if (!gate(output)) return;
            auto* player = localPlayer();
            if (!player) return output.error("[apitest] no local player");
            if (on) {
                auto const current = mods::AttachmentPropertyManager::getModifier(DiagramProbeId);
                if (current && current != diagramProbe) return output.error("[apitest] diagram probe ID is already in use");
                if (!diagramProbe) diagramProbe = std::make_shared<DiagramProbe>(DiagramProbeId, "Diagram test");
                mods::AttachmentPropertyManager::registerModifier(diagramProbe);
            } else {
                removeDiagramProbe();
            }
            mods::AttachmentPropertyManager::postChangeEvent(*player, player->getSelectedItem());
            output.success(fmt::format("[apitest] refit diagram probe {}", on ? "on" : "off"));
        });
    }
    command.overload().text("diagram").text("check").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        diagramChecks(r);
        deliver(output, r, "diagram");
    });
    command.overload().text("bob").text("check").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        bobChecks(r);
        deliver(output, r, "bob");
    });
    for (bool on : {true, false}) {
        command.overload().text("bob").text(on ? "on" : "off").execute([on](CommandOrigin const&, CommandOutput& output) {
            if (!gate(output)) return;
            setCancelHandBobView(on);
            auto line = fmt::format("[apitest] {}", bobStatus());
            logger().info("{}", line);
            output.success(line);
        });
    }
    command.overload().text("bob").text("status").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        auto line = fmt::format("[apitest] {}", bobStatus());
        logger().info("{}", line);
        output.success(line);
    });
    command.overload().text("op").text("draw").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        auto* player = localPlayer();
        if (!player) return output.error("[apitest] no local player");
        startDrawProbe(false);
        IClientPlayerGunOperator::fromLocalPlayer(*player).draw();
        Report r;
        checkDrawCount(r);
        deliver(output, r, "draw");
    });
    command.overload().text("op").text("drawswap").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        if (!localPlayer()) return output.error("[apitest] no local player");
        startDrawProbe(true);
        output.success("[apitest] swap a gun into the main hand once, then run /taczapi op drawcount");
    });
    command.overload().text("op").text("drawcount").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        checkDrawCount(r);
        deliver(output, r, "drawcount");
        drawProbeWorld = 0;
        drawOnNextSwap = false;
    });
    command.overload().text("op").text("firecount").execute([](CommandOrigin const&, CommandOutput& output) {
        if (!gate(output)) return;
        Report r;
        bool const active = fireProbe.world && fireProbe.world == shooter::worldToken();
        r.check("burst skips only the first GunFirePostEvent",
            active && fireProbe.rounds > 1 && fireProbe.posts == fireProbe.rounds - 1,
            fmt::format("fire={}, post={} (expected fire > 1 and post = fire - 1), active={}",
                fireProbe.rounds, fireProbe.posts, active));
        deliver(output, r, "firecount");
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
    for (auto kind : {"shoot", "fire", "firefirst", "reload", "fireselect", "melee", "none"}) {
        command.overload().text("cancel").text(kind).execute([kind](CommandOrigin const&, CommandOutput& output) {
            if (!gate(output)) return;
            bool const fireFirst = std::string_view{kind} == "firefirst";
            server::apitest::setCancel(LogicalSide::CLIENT, fireFirst ? "none" : kind);
            setFireFirst(fireFirst);
            if (fireFirst) anim::armMuzzleDiagnostics(64);
            output.success(fmt::format("[apitest] CLIENT cancel = {}", kind));
        });
    }
    logger().debug("[apitest] /taczapi registered");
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
    auto& bus = ll::event::EventBus::getInstance();
    if (commandListener) bus.removeListener(commandListener);
    if (drawListener) bus.removeListener(drawListener);
    if (drawSwapListener) bus.removeListener(drawSwapListener);
    drawListener = drawSwapListener = nullptr;
    drawProbeWorld = 0;
    drawOnNextSwap = false;
    setFireFirst(false);
    removeDiagramProbe();
    disableBobTest();
    commandListener    = nullptr;
    registeredRegistry = nullptr;
}

} // namespace tacz::client::apitest
