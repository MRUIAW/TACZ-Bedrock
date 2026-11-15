#include "client/ui/RefitScreen.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/input/KeyRegistry.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/game/IMinecraftGame.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/Font.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/FontRepository.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/gui/screens/SceneFactory.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/gui/screens/UIScene.h"
#include "mc/client/gui/screens/interfaces/ISceneStack.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/input/MouseAction.h"
#include "mod/TaczMod.h"

namespace tacz::client::refit {
namespace {
using Clock = std::chrono::steady_clock;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

struct Rect { float x = 0, y = 0, w = 0, h = 0; bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; } };

struct Click { float x, y; };

std::recursive_mutex mutex;
IClientInstance* client = nullptr;
std::shared_ptr<AbstractScene> scene;
std::shared_ptr<AbstractScene> retired;
float inverseScale = 0;
bool closing = false;
std::optional<Click> pendingClick;
bool pendingEscape = false;
Clock::time_point openedAt;

struct Probe {
    int opens = 0, closes = 0, clicks = 0, buttonHits = 0, frames = 0, escapes = 0, keyDowns = 0;
    float lastX = -1, lastY = -1;
    std::string lastExit = "none";
    bool hookExit = false, hookEntrance = false, hookBehind = false;
    int hookCodes[3] = {-1, -1, -1};
    bool keyRegistered = false;
    std::string keyName;
} probe;

std::atomic<bool> hooksReady{false};
ll::event::ListenerPtr listeners[5];

Bedrock::NotNullNonOwnerPtr<ISceneStack> sceneStack(IClientInstance& current) {
    return current.getSceneFactory().mUseClientInstanceStack ? current.getClientSceneStack() : current.getMainSceneStack();
}

bool ownsTop() {
    return client && scene && sceneStack(*client)->getTopScene() == scene.get();
}

void clearState() {
    scene.reset();
    client = nullptr;
    pendingClick.reset();
    pendingEscape = false;
    closing = false;
}

Rect testButton(float width, float height) { return {width / 2 - 40, height / 2 + 10, 80, 16}; }

void fill(MinecraftUIRenderContext& context, Rect r, mce::Color color, float alpha) {
    context.fillRectangle(RectangleArea{r.x, r.x + r.w, r.y, r.y + r.h}, color, alpha);
}

std::shared_ptr<Font> bitmapFont(FontRepository const& repo) {
    auto const& originals = repo.mOriginalMinecraftFonts.get();
    if (auto it = originals.find(repo.mDefaultFontId); it != originals.end() && it->second) return it->second;
    return repo.mFontHandle->mDefaultFont;
}

void text(MinecraftUIRenderContext& context, float x, float y, std::string value, mce::Color color) {
    auto repo = context.mClient.getMinecraftGame_DEPRECATED().getFontRepository();
    auto fontPtr = bitmapFont(*repo);
    if (!fontPtr) return;
    auto& font = *fontPtr;
    TextMeasureData const measure{1.f, 0, true, false, false, ui::TextAlignment::Left};
    CaretMeasureData const caret{-1, false};
    context.drawText(font, RectangleArea{x, x + 260, y, y + 10}, std::move(value), color, 1, ui::TextAlignment::Left, measure, caret);
}

void render(ll::event::UIRenderEvent& event) {
    auto& context = event.uiRenderContext();
    auto& view = event.screenView();
    glm::vec2 size = view.mSize;
    inverseScale = context.mClient.getGuiData()->mInvGuiScale;
    ++probe.frames;
    glm::vec2 pointer = view.mPointerLocationPrevious;
    probe.lastX = pointer.x; probe.lastY = pointer.y;
    if (auto click = std::exchange(pendingClick, std::nullopt)) {
        ++probe.clicks;
        if (testButton(size.x, size.y).contains(click->x, click->y)) ++probe.buttonHits;
    }
    fill(context, {0, 0, size.x, size.y}, mce::Color{0.f, 0.f, 0.f, 1.f}, .45f);
    Rect panel{size.x / 2 - 110, size.y / 2 - 50, 220, 100};
    fill(context, panel, mce::Color{.08f, .08f, .1f, 1.f}, .9f);
    text(context, panel.x + 8, panel.y + 8, "TACZ refit screen probe", mce::Color{1.f, 1.f, 1.f, 1.f});
    text(context, panel.x + 8, panel.y + 22, "pointer " + std::to_string(int(pointer.x)) + "," + std::to_string(int(pointer.y)), mce::Color{.8f, .8f, .8f, 1.f});
    text(context, panel.x + 8, panel.y + 34, "clicks " + std::to_string(probe.clicks) + " button hits " + std::to_string(probe.buttonHits), mce::Color{.8f, .8f, .8f, 1.f});
    Rect button = testButton(size.x, size.y);
    bool over = button.contains(pointer.x, pointer.y);
    fill(context, button, over ? mce::Color{.3f, .55f, .9f, 1.f} : mce::Color{.2f, .35f, .6f, 1.f}, 1.f);
    text(context, button.x + 8, button.y + 4, "test button", mce::Color{1.f, 1.f, 1.f, 1.f});
    text(context, panel.x + 8, panel.y + 84, "Esc closes", mce::Color{.6f, .6f, .6f, 1.f});
    context.flushText(0, std::nullopt);
}

LL_TYPE_INSTANCE_HOOK(RefitWorldBehind, ll::memory::HookPriority::Normal, UIScene, &UIScene::$renderGameBehind, bool) {
    std::lock_guard lock(mutex);
    if (scene.get() == reinterpret_cast<AbstractScene*>(this)) return true;
    return origin();
}

LL_TYPE_INSTANCE_HOOK(RefitSceneExit, ll::memory::HookPriority::Normal, UIScene, &UIScene::$onScreenExit,
    void, bool isPopping, bool doScreenTransitions, std::shared_ptr<AbstractScene> pushedScene) {
    bool owned;
    {
        std::lock_guard lock(mutex);
        owned = scene.get() == reinterpret_cast<AbstractScene*>(this);
    }
    origin(isPopping, owned ? false : doScreenTransitions, std::move(pushedScene));
    if (owned && isPopping) {
        std::lock_guard lock(mutex);
        if (scene.get() == reinterpret_cast<AbstractScene*>(this)) {
            ++probe.closes;
            probe.lastExit = pendingEscape ? "escape" : "popped";
            logger().info("[refit-probe] closed n={} reason={} clicks={} buttonHits={} frames={}", probe.closes, probe.lastExit, probe.clicks, probe.buttonHits, probe.frames);
            retired = scene;
            clearState();
        }
    }
}

LL_TYPE_INSTANCE_HOOK(RefitSceneEntrance, ll::memory::HookPriority::Normal, UIScene, &UIScene::$onScreenEntrance,
    void, bool isRevisiting, bool doScreenTransitions) {
    bool owned;
    {
        std::lock_guard lock(mutex);
        owned = scene.get() == reinterpret_cast<AbstractScene*>(this);
    }
    origin(isRevisiting, owned ? false : doScreenTransitions);
}

bool installHooks() {
    int code = -1;
    try { code = RefitWorldBehind::hook(); } catch (...) { code = -1; }
    probe.hookCodes[0] = code; probe.hookBehind = code == 0;
    code = -1;
    try { code = RefitSceneExit::hook(); } catch (...) { code = -1; }
    probe.hookCodes[1] = code; probe.hookExit = code == 0;
    code = -1;
    try { code = RefitSceneEntrance::hook(); } catch (...) { code = -1; }
    probe.hookCodes[2] = code; probe.hookEntrance = code == 0;
    logger().info("[refit-probe] hooks renderGameBehind={} code={} onScreenExit={} code={} onScreenEntrance={} code={}",
        probe.hookBehind, probe.hookCodes[0], probe.hookExit, probe.hookCodes[1], probe.hookEntrance, probe.hookCodes[2]);
    return probe.hookBehind && probe.hookExit && probe.hookEntrance;
}

void removeHooks() {
    if (probe.hookBehind) RefitWorldBehind::unhook();
    if (probe.hookExit) RefitSceneExit::unhook();
    if (probe.hookEntrance) RefitSceneEntrance::unhook();
    probe.hookBehind = probe.hookExit = probe.hookEntrance = false;
}

bool gameplayAllowed(IClientInstance& current) {
    return current.getLocalPlayer() && current.getScreenName().starts_with("hud_screen");
}

void registerCommand() {
    auto& command = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand("tacz", "TACZ client");
    command.overload().text("refit").execute([](CommandOrigin const&, CommandOutput& output) {
        std::lock_guard lock(mutex);
        if (!hooksReady) return output.error("Refit screen unavailable: required hooks failed (see [refit-probe] in the client log)");
        auto instance = ll::service::getClientInstance();
        if (!instance) return output.error("Refit screen: no client instance");
        open(*instance);
        output.success("TACZ refit: " + status());
    });
}

} // namespace

void open(IClientInstance& current) {
    std::lock_guard lock(mutex);
    if (!hooksReady) { logger().warn("[refit-probe] open refused: hooks not ready"); return; }
    if (scene) return;
    if (!gameplayAllowed(current)) { logger().info("[refit-probe] open refused: screen={} player={}", current.getScreenName(), bool(current.getLocalPlayer())); return; }
    scene = current.getSceneFactory().createCommonDialogInfoScreen("TACZ", "");
    if (!scene) { logger().warn("[refit-probe] createCommonDialogInfoScreen returned null"); return; }
    client = &current;
    closing = false; pendingClick.reset(); pendingEscape = false;
    openedAt = Clock::now();
    ++probe.opens;
    sceneStack(current)->pushScreen(scene, false);
    logger().info("[refit-probe] opened n={} screen={}", probe.opens, current.getScreenName());
}

std::string status() {
    std::lock_guard lock(mutex);
    return "opens=" + std::to_string(probe.opens) + " closes=" + std::to_string(probe.closes) + " clicks=" + std::to_string(probe.clicks)
        + " buttonHits=" + std::to_string(probe.buttonHits) + " frames=" + std::to_string(probe.frames);
}

void load() {
    try {
        auto& key = ll::input::KeyRegistry::getInstance().getOrCreateKey("tacz_refit", {'Z'});
        key.registerButtonDownHandler([](FocusImpact focus, IClientInstance& current) {
            ++probe.keyDowns;
            logger().info("[refit-probe] key down n={} focus={} screen={}", probe.keyDowns, static_cast<int>(focus), current.getScreenName());
            open(current);
        });
        probe.keyRegistered = true;
        probe.keyName = key.getFullName();
    } catch (...) { probe.keyRegistered = false; }
    logger().info("[refit-probe] key at load: registered={} name={} default=Z", probe.keyRegistered, probe.keyName);
}

void enable() {
    hooksReady = installHooks();
    auto& bus = ll::event::EventBus::getInstance();

    listeners[0] = bus.emplaceListener<ll::event::ClientCommandRegisterEvent>([](auto&) { registerCommand(); });

    auto& registry = ll::input::KeyRegistry::getInstance();
    logger().info("[refit-probe] key at enable: registered={} hasKey={} registeredKeys={} hooksReady={}",
        probe.keyRegistered, registry.hasKey("tacz_refit"), registry.getRegisteredKeys().size(), hooksReady.load());

    listeners[1] = bus.emplaceListener<ll::event::BeforeUIRenderEvent>([](ll::event::BeforeUIRenderEvent& event) {
        std::lock_guard lock(mutex);
        if (!scene || !client || &event.uiRenderContext().mClient != client) return;
        if (!ownsTop()) return;
        event.cancel();
        render(event);
    });

    listeners[2] = bus.emplaceListener<ll::event::input::MouseInputEvent>([](ll::event::input::MouseInputEvent& event) {
        std::lock_guard lock(mutex);
        if (!ownsTop()) return;
        if (event.actionButtonId() == MouseAction::ActionMove || event.actionButtonId() == MouseAction::ActionMoveRelative) return;
        if (event.actionButtonId() == MouseAction::ActionLeft && event.buttonData() == MouseAction::DataDown
            && inverseScale > 0 && std::isfinite(inverseScale)) {
            pendingClick = Click{event.x() * inverseScale, event.y() * inverseScale};
            event.cancel();
            return;
        }
        if (event.buttonData() != MouseAction::DataUp) event.cancel();
    });

    listeners[3] = bus.emplaceListener<ll::event::input::KeyInputEvent>([](ll::event::input::KeyInputEvent& event) {
        std::lock_guard lock(mutex);
        if (!ownsTop()) return;
        if (event.isDown() && event.keyCode() == 0x1B) {
            event.cancel();
            if (closing) return;
            ++probe.escapes;
            pendingEscape = true;
            closing = true;
            sceneStack(*client)->schedulePopScreen(1);
        }
    });

    listeners[4] = bus.emplaceListener<ll::event::ClientExitLevelEvent>([](auto&) {
        std::lock_guard lock(mutex);
        clearState();
    });
}

void disable() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : listeners) {
        if (listener) bus.removeListener(listener);
        listener = nullptr;
    }
    std::lock_guard lock(mutex);
    removeHooks();
    hooksReady = false;
    clearState();
    retired.reset();
}
} // namespace tacz::client::refit
