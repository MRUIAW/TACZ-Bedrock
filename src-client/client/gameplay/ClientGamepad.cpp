#include "client/gameplay/ClientGamepad.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <mutex>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <fmt/format.h>

#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/gui/screens/GamepadCursorData.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/input/GamePadRemappingLayout.h"
#include "mc/client/input/IconSize.h"
#include "mc/client/options/IOptionRegistry.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/core/resource/ResourceFileSystem.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/input/ButtonEventData.h"
#include "mc/deps/input/DirectionEventData.h"
#include "mc/deps/input/GameControllerMapper.h"
#include "mc/deps/input/GamePadMapper.h"
#include "mc/deps/input/InputDeviceMapper.h"
#include "mc/deps/input/InputEvent.h"
#include "mc/deps/input/InputEventQueue.h"
#include "mc/deps/input/InputHandler.h"
#include "mc/deps/input/InputMode.h"
#include "mc/deps/input/RawInputEventData.h"
#include "mc/deps/input/enums/ButtonState.h"
#include "mc/deps/input/enums/DirectionId.h"
#include "mc/deps/input/enums/InputEventType.h"
#include "mc/deps/input/enums/RawInputType.h"
#include "mc/deps/input/interface/GameControllerButtonEvent.h"
#include "mc/deps/input/interface/GameControllerButtonState.h"
#include "mc/deps/input/interface/GameControllerEvent.h"
#include "mc/deps/input/interface/GameControllerEventData.h"
#include "mc/deps/input/interface/GameControllerEventType.h"
#include "mc/deps/input/interface/GameControllerStickEvent.h"
#include "mc/deps/input/interface/GameControllerTriggerEvent.h"
#include "mc/deps/input/interface/IGameController.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTexture.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/IsMissingTexture.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"

#include "client/ui/SettingsWidgets.h"
#include "mod/TaczMod.h"

namespace tacz::client::gamepad {
namespace {

using namespace tacz::gun::gamepad;
using Clock = std::chrono::steady_clock;

auto& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

struct QueueAccess : std::queue<InputEvent, std::deque<InputEvent>> {
    static std::deque<InputEvent>& underlying(std::queue<InputEvent, std::deque<InputEvent>>& q) noexcept {
        return static_cast<QueueAccess&>(q).c;
    }
};

struct RegisteredUi {
    std::string id;
    UiCallbacks cb;
};

struct RawTransition {
    Input input   = Input::None;
    int   rawId   = -1;
    bool  isTrig  = false;
    bool  down    = false;
};

std::recursive_mutex      stateMutex;
BindingSet                activeBindings{};
GameplayCallbacks         gameplayCb{};
std::vector<RegisteredUi> uiHandlers{};

SwallowTracker gameplaySwallow{};
SwallowTracker uiSwallow{};

std::atomic<uint32_t> heldMaskAtomic{0};
std::atomic<bool>     gamepadModeAtomic{false};
std::atomic<uint64_t> rawEventCount{0};
std::atomic<uint64_t> suppressedEventCount{0};
std::atomic<int>      lastSeenInput{0};
std::atomic<int>      lastRawBtnId{-1};

// Runtime-calibrated Bedrock raw button ID <-> Input mapping (auto-populated from GamePadRemappingLayout).
bool                           rawTableCalibrated = false;
std::unordered_map<int, Input> rawBtnToInput;
std::array<int, InputCount>    inputToRawBtn{};

// Analog stick state updated from GameController::getNextEvent StickEvent.
std::atomic<float> leftStickX{0.f};
std::atomic<float> leftStickY{0.f};
std::atomic<float> rightStickY{0.f};

// Modal cursor integration clock & active view tracking.
ScreenView*       lastCursorView = nullptr;
Clock::time_point lastCursorTick{};

bool gpShootHeld    = false;
bool gpAimHeld      = false;
bool gpInteractHeld = false;
bool gpCrawlHeld    = false;

// Per-trigger latch with hysteresis (for TriggerEvent float magnitude).
std::array<bool, 2> lastTriggerDown{false, false};

// SettingsScreen gamepad key capture chord state.
Input capturePending   = Input::None;
bool  captureCommitted = false;

// Thread-local batch collected by GameController::getNextEvent during GamePadMapper::tick.
thread_local bool                        tlInGamepadMapperTick = false;
thread_local std::vector<RawTransition>* tlTickTransitions     = nullptr;

// Hook handles.
bool  inputTickHooked        = false;
void* gpMapperTickTarget     = nullptr;
void* gcGetNextEventTarget   = nullptr;

using GamepadTickFn = bool (*)(
    GameControllerMapper*,
    InputEventQueue&,
    Bedrock::NotNullNonOwnerPtr<ControllerIDtoClientMap> const&
);
GamepadTickFn origGamepadTick = nullptr;

// MSVC x64 member-function ABI for returning GameControllerEvent (sizeof > 8):
//   RCX = this (IGameController*), RDX = hidden sret (GameControllerEvent*), R8 = token (void const*), returns RAX = sret.
static_assert(sizeof(GameControllerEvent) > 8, "GameControllerEvent must use hidden sret");
using GetNextEventFn = GameControllerEvent* (*)(IGameController*, GameControllerEvent*, void const*);
GetNextEventFn origGetNextEvent = nullptr;

Input classifySpritePath(std::string_view p) {
    auto has = [&](std::string_view sub) { return p.find(sub) != std::string_view::npos; };
    if (has("face_button_down") || has("button_a") || has("cross")) return Input::A;
    if (has("face_button_right") || has("button_b") || has("circle")) return Input::B;
    if (has("face_button_left") || has("button_x") || has("square")) return Input::X;
    if (has("face_button_up") || has("button_y") || has("triangle")) return Input::Y;
    if (has("dpad_up")) return Input::DPadUp;
    if (has("dpad_down")) return Input::DPadDown;
    if (has("dpad_left")) return Input::DPadLeft;
    if (has("dpad_right")) return Input::DPadRight;
    if (has("bumper_left") || has("left_bumper") || has("shoulder_left") || has("l1")) return Input::LB;
    if (has("bumper_right") || has("right_bumper") || has("shoulder_right") || has("r1")) return Input::RB;
    if (has("stick_left") || has("left_stick") || has("thumb_left") || has("l3")) return Input::LS;
    if (has("stick_right") || has("right_stick") || has("thumb_right") || has("r3")) return Input::RS;
    if (has("select") || has("view") || has("back") || has("share") || has("minus")) return Input::Back;
    if (has("start") || has("menu") || has("options") || has("plus")) return Input::Start;
    return Input::None;
}

void ensureRawTableCalibrated(IClientInstance& client) {
    if (rawTableCalibrated) return;
    rawTableCalibrated = true;
    inputToRawBtn.fill(-1);
    rawBtnToInput.clear();

    // Seed with 0-based fallback first.
    for (size_t i = 1; i <= 14; ++i) {
        auto const inp = static_cast<Input>(i);
        int const  fb  = toBedrockRaw(inp).rawId;
        inputToRawBtn[i]  = fb;
        rawBtnToInput[fb] = inp;
    }

    try {
        auto&                       layout = client.getOptions().getGamePadRemapping();
        std::unordered_map<int, Input> detected;
        std::array<int, InputCount>    detectedInv{};
        detectedInv.fill(-1);
        std::string diag;
        for (int rawId = 0; rawId <= 20; ++rawId) {
            int const key = layout._rawKeyToKey(rawId, RawInputType::GamepadButton);
            if (key == 0) continue;
            std::string const sprite = layout.getKeySpriteLocation(key, false, false, IconSize::Small);
            Input const       inp    = classifySpritePath(sprite);
            if (inp != Input::None) {
                detected[rawId] = inp;
                if (detectedInv[static_cast<size_t>(inp)] < 0) {
                    detectedInv[static_cast<size_t>(inp)] = rawId;
                }
            }
            if (!sprite.empty()) {
                if (!diag.empty()) diag += " ";
                diag += fmt::format("{}={}({})", rawId, inp == Input::None ? "?" : std::string(inputName(inp)), sprite);
            }
        }
        if (detected.size() >= 8) {
            rawBtnToInput = std::move(detected);
            for (size_t i = 1; i <= 14; ++i) {
                if (detectedInv[i] >= 0) inputToRawBtn[i] = detectedInv[i];
            }
            logger().debug("[gamepad] calibrated {} raw buttons: {}", rawBtnToInput.size(), diag);
        } else {
            logger().warn("[gamepad] partial button calibration ({}): {}", detected.size(), diag);
        }
    } catch (std::exception const& e) {
        logger().warn("[gamepad] raw button calibration exception: {}", e.what());
    } catch (...) {
    }
}

Input resolveButtonFromRaw(int rawId) {
    if (auto it = rawBtnToInput.find(rawId); it != rawBtnToInput.end()) {
        return it->second;
    }
    return fromBedrockButton(rawId);
}

int resolveRawFromButton(Input inp) {
    auto const idx = static_cast<size_t>(inp);
    if (rawTableCalibrated && idx > 0 && idx < InputCount && inputToRawBtn[idx] >= 0) {
        return inputToRawBtn[idx];
    }
    return toBedrockRaw(inp).rawId;
}

UiCallbacks* activeCapturingHandlerLocked() {
    for (auto& h : uiHandlers) {
        if (h.cb.isCapturing && h.cb.isCapturing()) return &h.cb;
    }
    return nullptr;
}

UiCallbacks* activeUiHandlerLocked() {
    for (auto& h : uiHandlers) {
        if (h.cb.isUiActive && h.cb.isUiActive()) return &h.cb;
    }
    return nullptr;
}

void releaseGameplayLatchesLocked() {
    bool const wasShoot    = std::exchange(gpShootHeld, false);
    bool const wasAim      = std::exchange(gpAimHeld, false);
    bool const wasInteract = std::exchange(gpInteractHeld, false);
    bool const wasCrawl    = std::exchange(gpCrawlHeld, false);
    gameplaySwallow.reset();
    if (wasShoot && gameplayCb.onShoot) gameplayCb.onShoot(false);
    if (wasAim && gameplayCb.onAim) gameplayCb.onAim(false);
    if (wasInteract && gameplayCb.onInteract) gameplayCb.onInteract(false);
    if (wasCrawl && gameplayCb.onCrawl) gameplayCb.onCrawl(false);
}

bool isChordModifierOnly(Input input, bool holdingGun, bool allowCrawlWithoutGun) {
    for (size_t i = 0; i < static_cast<size_t>(Action::Count); ++i) {
        auto const  a = static_cast<Action>(i);
        auto const& b = activeBindings.get(a);
        if (!b || !b->hasModifier() || b->modifier != input) continue;
        if (a == Action::OpenConfig) return true;
        if (a == Action::Crawl && (holdingGun || allowCrawlWithoutGun)) return true;
        if (holdingGun) return true;
    }
    return false;
}

GameControllerEvent* gameControllerGetNextEventDetour(
    IGameController*     self,
    GameControllerEvent* out,
    void const*          token
) {
    GameControllerEvent* res = origGetNextEvent(self, out, token);
    if (tlInGamepadMapperTick && tlTickTransitions && out) {
        auto const evType = out->type;
        if (evType == GameControllerEventType::ButtonEvent) {
            auto const& be   = out->data.get().buttonEvent.get();
            bool const  down = (be.state == GameControllerButtonState::Down);
            lastRawBtnId.store(be.id, std::memory_order_relaxed);
            Input const inp = resolveButtonFromRaw(be.id);
            if (inp != Input::None) {
                tlTickTransitions->push_back({inp, be.id, false, down});
                rawEventCount.fetch_add(1, std::memory_order_relaxed);
                lastSeenInput.store(static_cast<int>(inp), std::memory_order_relaxed);
            }
        } else if (evType == GameControllerEventType::TriggerEvent) {
            auto const& te = out->data.get().triggerEvent.get();
            if (te.id == 0 || te.id == 1) {
                size_t const idx  = static_cast<size_t>(te.id);
                bool const   prev = lastTriggerDown[idx];
                bool const   next = prev ? (te.magnitude > 0.25f) : (te.magnitude >= 0.45f);
                if (next != prev) {
                    lastTriggerDown[idx] = next;
                    Input const inp      = fromBedrockTrigger(te.id);
                    tlTickTransitions->push_back({inp, te.id, true, next});
                    rawEventCount.fetch_add(1, std::memory_order_relaxed);
                    lastSeenInput.store(static_cast<int>(inp), std::memory_order_relaxed);
                }
            }
        } else if (evType == GameControllerEventType::StickEvent) {
            auto const& se = out->data.get().stickEvent.get();
            if (se.id == 0) {
                leftStickX.store(se.x, std::memory_order_relaxed);
                leftStickY.store(se.y, std::memory_order_relaxed);
            } else if (se.id == 1) {
                rightStickY.store(se.y, std::memory_order_relaxed);
            }
        }
    }
    return res;
}

void ensureGameControllerHooked(GameControllerMapper* mapper) {
    if (gcGetNextEventTarget || !mapper) return;
    try {
        auto* gpMapper = static_cast<GamePadMapper*>(mapper);
        auto  ctrls    = gpMapper->_getGameControllers();
        for (auto const& weakCtrl : ctrls) {
            auto ctrl = weakCtrl.lock();
            if (!ctrl) continue;
            // IGameController vtable: 0=~dtor, 1=hasEvents, 2=getNextEvent
            void** vtbl = *reinterpret_cast<void***>(ctrl.get());
            if (!vtbl || !vtbl[2]) continue;
            void*     target = vtbl[2];
            void*     orig   = nullptr;
            int const rc     = ll::memory::hook(
                target,
                reinterpret_cast<void*>(&gameControllerGetNextEventDetour),
                &orig,
                ll::memory::HookPriority::Normal
            );
            if (rc == 0 && orig) {
                gcGetNextEventTarget = target;
                origGetNextEvent     = reinterpret_cast<GetNextEventFn>(orig);
                logger().debug("[gamepad] hooked GameController::getNextEvent at {}", target);
            } else {
                logger().warn("[gamepad] failed to hook GameController::getNextEvent rc={}", rc);
            }
            break;
        }
    } catch (std::exception const& e) {
        logger().warn("[gamepad] ensureGameControllerHooked exception: {}", e.what());
    } catch (...) {
    }
}

bool gamepadMapperTickDetour(
    GameControllerMapper*                                       self,
    InputEventQueue&                                            eventQueue,
    Bedrock::NotNullNonOwnerPtr<ControllerIDtoClientMap> const& map
) {
    ensureGameControllerHooked(self);

    auto&                      deque   = QueueAccess::underlying(eventQueue.mQueue.get());
    size_t const               before  = deque.size();
    std::vector<RawTransition> transitions;
    bool                       origRes = false;

    {
        struct TickGuard {
            bool                        prevFlag;
            std::vector<RawTransition>* prevVec;
            ~TickGuard() {
                tlInGamepadMapperTick = prevFlag;
                tlTickTransitions     = prevVec;
            }
        } guard{tlInGamepadMapperTick, tlTickTransitions};

        tlInGamepadMapperTick = true;
        tlTickTransitions     = &transitions;
        origRes               = origGamepadTick(self, eventQueue, map);
    }

    size_t const after = deque.size();

    // Also inspect Direction events in InputEventQueue as fallback for UI right-stick scroll.
    float scrollDelta    = 0.f;
    bool  hasScrollEvent = false;
    float turnYFallback  = 0.f;
    for (size_t i = before; i < after; ++i) {
        auto const& ev = deque[i];
        if (ev.type == InputEventType::Direction) {
            auto const& dir = ev.data.get().direction.get();
            if (dir.id == DirectionId::Scroll) {
                hasScrollEvent = true;
                scrollDelta += dir.y;
            } else if (dir.id == DirectionId::Turn) {
                turnYFallback = dir.y;
            }
        }
    }

    // Fallback trigger check if GameController::getNextEvent wasn't hooked yet.
    if (!gcGetNextEventTarget && self) {
        std::array<bool, 2> observedTrig{false, false};
        std::array<bool, 2> foundTrig{false, false};
        for (auto const& [cid, mappingData] : self->mPerIdMappings.get()) {
            (void)cid;
            for (auto const& [rawTrig, trigState] : mappingData.mTriggerToButtonIdMap.get()) {
                if (rawTrig == 0 || rawTrig == 1) {
                    foundTrig[static_cast<size_t>(rawTrig)] = true;
                    if (trigState.currentState == ButtonState::Down) {
                        observedTrig[static_cast<size_t>(rawTrig)] = true;
                    }
                }
            }
        }
        for (int t = 0; t < 2; ++t) {
            if (!foundTrig[static_cast<size_t>(t)]) continue;
            bool const nowDown = observedTrig[static_cast<size_t>(t)];
            if (nowDown != lastTriggerDown[static_cast<size_t>(t)]) {
                lastTriggerDown[static_cast<size_t>(t)] = nowDown;
                Input const inp                         = fromBedrockTrigger(t);
                transitions.push_back({inp, t, true, nowDown});
                rawEventCount.fetch_add(1, std::memory_order_relaxed);
                lastSeenInput.store(static_cast<int>(inp), std::memory_order_relaxed);
            }
        }
    }

    std::lock_guard lock(stateMutex);
    uint32_t        mask = heldMaskAtomic.load(std::memory_order_relaxed);

    UiCallbacks* capturingUi = activeCapturingHandlerLocked();
    UiCallbacks* activeUi    = capturingUi ? nullptr : activeUiHandlerLocked();
    bool const   capturing   = capturingUi != nullptr;
    bool const   uiActive    = activeUi != nullptr;
    bool const   inGame      = !capturing && !uiActive && gameplayCb.canGameplay && gameplayCb.canGameplay();

    if (!inGame) {
        releaseGameplayLatchesLocked();
    }

    uint32_t frameSwallowedDown = 0;
    uint32_t frameSwallowedUp   = 0;
    bool     suppressAllButtons = false;

    if (capturing) {
        for (auto const& tr : transitions) {
            if (tr.down) {
                mask |= bitOf(tr.input);
                if (capturePending == Input::None) {
                    capturePending   = tr.input;
                    captureCommitted = false;
                } else if (capturePending != tr.input && !captureCommitted) {
                    captureCommitted = true;
                    Binding const combo{capturePending, tr.input};
                    if (capturingUi->onCaptureCommit) capturingUi->onCaptureCommit(combo);
                }
            } else {
                mask &= ~bitOf(tr.input);
                if (tr.input == capturePending) {
                    if (!captureCommitted) {
                        Binding const single{Input::None, capturePending};
                        if (capturingUi->onCaptureCommit) capturingUi->onCaptureCommit(single);
                    }
                    capturePending   = Input::None;
                    captureCommitted = false;
                }
            }
        }
        heldMaskAtomic.store(mask, std::memory_order_relaxed);
        // Suppress every gamepad button/direction event while capturing a binding.
        for (size_t i = before; i < deque.size(); ++i) {
            auto& ev = deque[i];
            if (ev.type == InputEventType::Button) {
                ev.data.get().button.get().id = 0u;
                suppressedEventCount.fetch_add(1, std::memory_order_relaxed);
            } else if (ev.type == InputEventType::Direction) {
                ev.data.get().direction.get().x = 0.f;
                ev.data.get().direction.get().y = 0.f;
                suppressedEventCount.fetch_add(1, std::memory_order_relaxed);
            }
        }
        return origRes;
    }

    capturePending   = Input::None;
    captureCommitted = false;

    if (uiActive) {
        bool anyPassedThrough = false;
        for (auto const& tr : transitions) {
            if (tr.down) mask |= bitOf(tr.input);
            else mask &= ~bitOf(tr.input);

            bool consumed = false;
            if (activeUi->onButton) {
                consumed = activeUi->onButton({tr.input, tr.down});
            }
            if (!consumed) anyPassedThrough = true;
            if (tr.down) {
                if (uiSwallow.onPress(tr.input, consumed)) frameSwallowedDown |= bitOf(tr.input);
            } else {
                if (uiSwallow.onRelease(tr.input)) frameSwallowedUp |= bitOf(tr.input);
            }
        }
        heldMaskAtomic.store(mask, std::memory_order_relaxed);

        // If the UI consumed all buttons this tick (e.g. ModalScene: Settings/Refit/Workbench),
        // suppress all Button events in InputEventQueue so hidden dialog controls never fire.
        if (!transitions.empty() && !anyPassedThrough) {
            suppressAllButtons = true;
        }

        float const rsY             = rightStickY.load(std::memory_order_relaxed);
        float const effectiveScroll = hasScrollEvent
                                        ? scrollDelta
                                        : (std::abs(rsY) > 0.22f ? rsY : (std::abs(turnYFallback) > 0.2f ? turnYFallback : 0.f));
        if (std::abs(effectiveScroll) > 0.15f && activeUi->onScroll) {
            activeUi->onScroll(effectiveScroll);
        }
    } else if (inGame) {
        uiSwallow.reset();
        bool const holdingGun      = gameplayCb.holdingGun && gameplayCb.holdingGun();
        bool const allowCrawlNoGun = gameplayCb.allowCrawlWithoutGun && gameplayCb.allowCrawlWithoutGun();
        bool const aimingNow       = gameplayCb.isAiming && gameplayCb.isAiming();

        for (auto const& tr : transitions) {
            if (tr.down) {
                mask |= bitOf(tr.input);
                bool swallowed = false;

                // Continuous actions
                if (holdingGun && activeBindings.matchesPress(Action::Shoot, tr.input, mask, true)) {
                    gpShootHeld = true;
                    if (gameplayCb.onShoot) gameplayCb.onShoot(true);
                    swallowed = true;
                }
                if (holdingGun && activeBindings.matchesPress(Action::Aim, tr.input, mask, true)) {
                    bool const aimConsumed = !gameplayCb.onAim || gameplayCb.onAim(true);
                    if (aimConsumed) {
                        gpAimHeld = true;
                        swallowed = true;
                    }
                }
                if (holdingGun && activeBindings.matchesPress(Action::Interact, tr.input, mask, true)) {
                    gpInteractHeld = true;
                    if (gameplayCb.onInteract) gameplayCb.onInteract(true);
                    swallowed = true;
                }
                if ((holdingGun || allowCrawlNoGun) && activeBindings.matchesPress(Action::Crawl, tr.input, mask, holdingGun)) {
                    gpCrawlHeld = true;
                    if (gameplayCb.onCrawl) gameplayCb.onCrawl(true);
                    swallowed = true;
                }

                // Zoom takes precedence over Melee when aiming (just like keyboard V).
                bool zoomHandled = false;
                if (holdingGun && aimingNow && activeBindings.matchesPress(Action::Zoom, tr.input, mask, true)) {
                    if (gameplayCb.onActionPress) gameplayCb.onActionPress(Action::Zoom);
                    zoomHandled = true;
                    swallowed   = true;
                }

                // Discrete actions
                constexpr std::array<Action, 7> discreteActions{
                    Action::OpenConfig,
                    Action::Unload,
                    Action::Reload,
                    Action::Inspect,
                    Action::FireSelect,
                    Action::Melee,
                    Action::Refit,
                };
                for (Action const action : discreteActions) {
                    if (action == Action::Melee && zoomHandled) continue;
                    if (action != Action::OpenConfig && !holdingGun) continue;
                    if (activeBindings.matchesPress(action, tr.input, mask, holdingGun)) {
                        if (gameplayCb.onActionPress) gameplayCb.onActionPress(action);
                        swallowed = true;
                    }
                }

                // Suppress Back/Select when used as a chord modifier so holding Back for Back+X / Back+DPadDown
                // does not pop up the vanilla mob-effects screen.
                if (!swallowed && tr.input == Input::Back && isChordModifierOnly(Input::Back, holdingGun, allowCrawlNoGun)) {
                    swallowed = true;
                }

                if (gameplaySwallow.onPress(tr.input, swallowed)) {
                    frameSwallowedDown |= bitOf(tr.input);
                }
            } else {
                mask &= ~bitOf(tr.input);

                auto const& shootB = activeBindings.get(Action::Shoot);
                if (gpShootHeld && (!shootB || !shootB->isActive(mask))) {
                    gpShootHeld = false;
                    if (gameplayCb.onShoot) gameplayCb.onShoot(false);
                }
                auto const& aimB = activeBindings.get(Action::Aim);
                if (gpAimHeld && (!aimB || !aimB->isActive(mask))) {
                    gpAimHeld = false;
                    if (gameplayCb.onAim) gameplayCb.onAim(false);
                }
                auto const& intB = activeBindings.get(Action::Interact);
                if (gpInteractHeld && (!intB || !intB->isActive(mask))) {
                    gpInteractHeld = false;
                    if (gameplayCb.onInteract) gameplayCb.onInteract(false);
                }
                auto const& crawlB = activeBindings.get(Action::Crawl);
                if (gpCrawlHeld && (!crawlB || !crawlB->isActive(mask))) {
                    gpCrawlHeld = false;
                    if (gameplayCb.onCrawl) gameplayCb.onCrawl(false);
                }

                if (gameplaySwallow.onRelease(tr.input)) {
                    frameSwallowedUp |= bitOf(tr.input);
                }
            }
        }
        heldMaskAtomic.store(mask, std::memory_order_relaxed);
    } else {
        uiSwallow.reset();
        for (auto const& tr : transitions) {
            if (tr.down) mask |= bitOf(tr.input);
            else mask &= ~bitOf(tr.input);
        }
        heldMaskAtomic.store(mask, std::memory_order_relaxed);
    }

    // Neutralize vanilla Button events produced by swallowed gamepad inputs so vanilla actions never fire alongside TaCZ.
    if (suppressAllButtons && deque.size() > before) {
        for (size_t i = before; i < deque.size(); ++i) {
            auto& ev = deque[i];
            if (ev.type == InputEventType::Button) {
                ev.data.get().button.get().id = 0u;
                suppressedEventCount.fetch_add(1, std::memory_order_relaxed);
            }
        }
    } else if ((frameSwallowedDown || frameSwallowedUp) && self && deque.size() > before) {
        std::unordered_set<uint> downIds;
        std::unordered_set<uint> upIds;
        for (auto const& [cid, mappingData] : self->mPerIdMappings.get()) {
            (void)cid;
            for (auto const& [rawBtn, attr] : mappingData.mGamePadButtonToButtonIdMap.get()) {
                Input const inp = resolveButtonFromRaw(rawBtn);
                if (inp == Input::None) continue;
                if (frameSwallowedDown & bitOf(inp)) downIds.insert(attr.nameId);
                if (frameSwallowedUp & bitOf(inp)) upIds.insert(attr.nameId);
            }
            for (auto const& [rawTrig, trigState] : mappingData.mTriggerToButtonIdMap.get()) {
                Input const inp = fromBedrockTrigger(rawTrig);
                if (inp == Input::None) continue;
                if (frameSwallowedDown & bitOf(inp)) downIds.insert(trigState.id);
                if (frameSwallowedUp & bitOf(inp)) upIds.insert(trigState.id);
            }
        }
        if (!downIds.empty() || !upIds.empty()) {
            for (size_t i = before; i < deque.size(); ++i) {
                auto& ev = deque[i];
                if (ev.type != InputEventType::Button) continue;
                auto&      btn  = ev.data.get().button.get();
                bool const drop = (btn.state == ButtonState::Down && downIds.contains(btn.id))
                               || (btn.state == ButtonState::Up && upIds.contains(btn.id));
                if (drop) {
                    btn.id = 0u;
                    suppressedEventCount.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    }

    return origRes;
}

void ensureGamepadMapperHooked(InputHandler& handler) {
    if (gpMapperTickTarget) return;
    for (auto const& mapper : handler.mInputDeviceMappers.get()) {
        if (!mapper) continue;
        if (mapper->getInputMode() != InputMode::GamePad) continue;
        void** vtbl = *reinterpret_cast<void***>(mapper.get());
        if (!vtbl || !vtbl[5]) continue;
        void*     target = vtbl[5];
        void*     orig   = nullptr;
        int const rc     = ll::memory::hook(
            target,
            reinterpret_cast<void*>(&gamepadMapperTickDetour),
            &orig,
            ll::memory::HookPriority::Normal
        );
        if (rc == 0 && orig) {
            gpMapperTickTarget = target;
            origGamepadTick    = reinterpret_cast<GamepadTickFn>(orig);
            logger().debug("[gamepad] hooked GamePadMapper::tick at {}", target);
        } else {
            logger().warn("[gamepad] failed to hook GamePadMapper::tick rc={}", rc);
        }
        break;
    }
}

LL_TYPE_INSTANCE_HOOK(
    GamepadInputTickHook,
    ll::memory::HookPriority::Normal,
    InputHandler,
    &InputHandler::tick,
    void,
    IMinecraftGame*                                             mcGame,
    IClientInstance&                                            primaryClientInstance,
    Bedrock::NotNullNonOwnerPtr<ControllerIDtoClientMap> const& controllerClientMap,
    bool                                                        allowMultipleClients
) {
    ensureRawTableCalibrated(primaryClientInstance);
    ensureGamepadMapperHooked(*this);
    bool const isGp = (primaryClientInstance.getCurrentInputMode() == InputMode::GamePad);
    bool const prev = gamepadModeAtomic.exchange(isGp, std::memory_order_relaxed);
    if (prev && !isGp) {
        std::lock_guard lock(stateMutex);
        releaseGameplayLatchesLocked();
    }
    origin(mcGame, primaryClientInstance, controllerClientMap, allowMultipleClients);
}

std::optional<mce::TexturePtr> resolveNativeIconTexture(MinecraftUIRenderContext& ctx, std::string_view path) {
    if (path.empty()) return std::nullopt;
    for (ResourceFileSystem fs : {ResourceFileSystem::UserPackage, ResourceFileSystem::AppPackage}) {
        auto        tex  = ctx.getTexture(ResourceLocation(Core::PathView(path), fs), false);
        auto const& data = tex.mClientTexture;
        if (data && data->mClientTexture.get() && data->mIsMissingTexture != IsMissingTexture::Yes) {
            return tex;
        }
    }
    return std::nullopt;
}

} // namespace

void enable() {
    if (!inputTickHooked) {
        inputTickHooked = GamepadInputTickHook::hook() == 0;
        logger().debug("[gamepad] InputHandler::tick hook={}", inputTickHooked);
    }
}

void disable() {
    if (gcGetNextEventTarget) {
        ll::memory::unhook(gcGetNextEventTarget, reinterpret_cast<void*>(&gameControllerGetNextEventDetour));
        gcGetNextEventTarget = nullptr;
        origGetNextEvent     = nullptr;
    }
    if (gpMapperTickTarget) {
        ll::memory::unhook(gpMapperTickTarget, reinterpret_cast<void*>(&gamepadMapperTickDetour));
        gpMapperTickTarget = nullptr;
        origGamepadTick    = nullptr;
    }
    if (inputTickHooked) {
        GamepadInputTickHook::unhook();
        inputTickHooked = false;
    }
    clearWorldState();
}

void clearWorldState() {
    std::lock_guard lock(stateMutex);
    releaseGameplayLatchesLocked();
    uiSwallow.reset();
    heldMaskAtomic.store(0, std::memory_order_relaxed);
    leftStickX.store(0.f, std::memory_order_relaxed);
    leftStickY.store(0.f, std::memory_order_relaxed);
    rightStickY.store(0.f, std::memory_order_relaxed);
    lastTriggerDown  = {false, false};
    capturePending   = Input::None;
    captureCommitted = false;
    lastCursorView   = nullptr;
}

void applyConfig(model::config::ClientConfig const& cfg) {
    std::lock_guard lock(stateMutex);
    activeBindings.set(Action::Shoot, parseBinding(cfg.gamepadShootKey));
    activeBindings.set(Action::Aim, parseBinding(cfg.gamepadAimKey));
    activeBindings.set(Action::Unload, parseBinding(cfg.gamepadUnloadKey));
    activeBindings.set(Action::Crawl, parseBinding(cfg.gamepadCrawlKey));
    activeBindings.set(Action::Reload, parseBinding(cfg.gamepadReloadKey));
    activeBindings.set(Action::Inspect, parseBinding(cfg.gamepadInspectKey));
    activeBindings.set(Action::FireSelect, parseBinding(cfg.gamepadFireSelectKey));
    activeBindings.set(Action::Melee, parseBinding(cfg.gamepadMeleeKey));
    activeBindings.set(Action::Zoom, parseBinding(cfg.gamepadZoomKey));
    activeBindings.set(Action::Interact, parseBinding(cfg.gamepadInteractKey));
    activeBindings.set(Action::Refit, parseBinding(cfg.gamepadRefitKey));
    activeBindings.set(Action::OpenConfig, parseBinding(cfg.gamepadOpenConfigKey));
}

void setGameplayCallbacks(GameplayCallbacks callbacks) {
    std::lock_guard lock(stateMutex);
    gameplayCb = std::move(callbacks);
}

void registerUiHandler(char const* id, UiCallbacks callbacks) {
    if (!id) return;
    std::lock_guard lock(stateMutex);
    for (auto& h : uiHandlers) {
        if (h.id == id) {
            h.cb = std::move(callbacks);
            return;
        }
    }
    uiHandlers.push_back({std::string(id), std::move(callbacks)});
}

void unregisterUiHandler(char const* id) {
    if (!id) return;
    std::lock_guard lock(stateMutex);
    std::erase_if(uiHandlers, [id](RegisteredUi const& h) { return h.id == id; });
}

void resetCaptureState() {
    std::lock_guard lock(stateMutex);
    capturePending   = Input::None;
    captureCommitted = false;
}

bool isGamepadMode() {
    if (auto ci = ll::service::getClientInstance()) {
        return ci->getCurrentInputMode() == InputMode::GamePad;
    }
    return gamepadModeAtomic.load(std::memory_order_relaxed);
}

bool isGamepadMode(IClientInstance const& client) { return client.getCurrentInputMode() == InputMode::GamePad; }

uint32_t heldMask() { return heldMaskAtomic.load(std::memory_order_relaxed); }

glm::vec2 uiPointer(IClientInstance& client, ScreenView& view, bool enableGamepadCursor) {
    if (client.getCurrentInputMode() == InputMode::GamePad) {
        if (enableGamepadCursor) {
            auto& gc = view.mGamepadCursorData.get();
            if (!gc.mEnabled || gc.mTempDisabled) {
                gc.mEnabled      = true;
                gc.mTempDisabled = false;
                if (!(gc.mSensitivity > 0.f)) gc.mSensitivity = 1.f;
            }
            view.mGamepadCursorFocusModeEnabled = false;
            view.mGamepadCursorMagnetEnabled    = false;

            auto const now = Clock::now();
            auto const sz  = view.mSize.get();
            if (!view.mHasSetInitialPosition || lastCursorView != &view) {
                view.mGamepadCursorPosition.get() = sz * 0.5f;
                view.mHasSetInitialPosition       = true;
                lastCursorView                    = &view;
                lastCursorTick                    = now;
            } else {
                float const dt = std::clamp(
                    std::chrono::duration<float>(now - lastCursorTick).count(),
                    0.f,
                    0.05f
                );
                lastCursorTick = now;
                float const sx  = leftStickX.load(std::memory_order_relaxed);
                float const sy  = leftStickY.load(std::memory_order_relaxed);
                float const mag = std::hypot(sx, sy);
                if (mag > 0.16f && dt > 0.f) {
                    float const norm   = std::clamp((mag - 0.16f) / 0.84f, 0.f, 1.f);
                    float const curved = norm * norm;
                    float const speed  = 340.f * std::max(0.25f, static_cast<float>(gc.mSensitivity));
                    auto&       pos    = view.mGamepadCursorPosition.get();
                    pos.x = std::clamp(pos.x + (sx / mag) * curved * speed * dt, 0.f, std::max(1.f, sz.x));
                    pos.y = std::clamp(pos.y - (sy / mag) * curved * speed * dt, 0.f, std::max(1.f, sz.y));
                }
            }
        }
        if (view.mGamepadCursorData.get().mEnabled) {
            return view.mGamepadCursorPosition.get();
        }
    } else if (enableGamepadCursor) {
        auto& gc = view.mGamepadCursorData.get();
        if (gc.mEnabled) {
            gc.mEnabled = false;
        }
        if (lastCursorView == &view) {
            lastCursorView = nullptr;
        }
    }
    return view.mPointerLocationPrevious.get();
}

void drawNativeUiCursor(MinecraftUIRenderContext& ctx, ScreenView& view, float scale) {
    auto& client = ctx.mClient;
    if (client.getCurrentInputMode() != InputMode::GamePad) return;
    if (!view.mGamepadCursorData.get().mEnabled) return;

    glm::vec2 const pos = view.mGamepadCursorPosition.get();
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y)) return;

    float const cursorSize = 16.f * std::max(0.5f, scale);
    float const half       = cursorSize * 0.5f;

    // Prefer Bedrock's live native UI cursor texture, falling back to textures/ui/controller_cursor.
    std::optional<mce::TexturePtr> tex;
    try {
        auto        native = client.getUICursorTexture();
        auto const& data   = native.mClientTexture;
        if (data && data->mClientTexture.get() && data->mIsMissingTexture != IsMissingTexture::Yes) {
            tex = std::move(native);
        }
    } catch (...) {
    }
    if (!tex) {
        tex = resolveNativeIconTexture(ctx, "textures/ui/controller_cursor");
    }
    if (!tex) {
        tex = resolveNativeIconTexture(ctx, "textures/ui/cursor");
    }
    if (tex) {
        ctx.drawImage(
            tex->mClientTexture->mClientTexture.get(),
            {pos.x - half, pos.y - half},
            {cursorSize, cursorSize},
            {0.f, 0.f},
            {1.f, 1.f},
            false
        );
        ctx.flushImages(mce::Color{1.f, 1.f, 1.f, 1.f}, 1.f, HashedString{"ui_textured_and_glcolor"});
        return;
    }

    // Minimal clean crosshair fallback if cursor texture is somehow missing.
    mce::Color const white{1.f, 1.f, 1.f, 0.95f};
    mce::Color const dark{0.f, 0.f, 0.f, 0.75f};
    ctx.fillRectangle(RectangleArea{pos.x - 5.f, pos.x + 5.f, pos.y - 1.5f, pos.y + 1.5f}, dark, 0.75f);
    ctx.fillRectangle(RectangleArea{pos.x - 1.5f, pos.x + 1.5f, pos.y - 5.f, pos.y + 5.f}, dark, 0.75f);
    ctx.fillRectangle(RectangleArea{pos.x - 4.f, pos.x + 4.f, pos.y - 0.75f, pos.y + 0.75f}, white, 0.95f);
    ctx.fillRectangle(RectangleArea{pos.x - 0.75f, pos.x + 0.75f, pos.y - 4.f, pos.y + 4.f}, white, 0.95f);
    ctx.flushImages(white, 1.f, HashedString{"ui_fillColor"});
}

std::string spritePathFor(IClientInstance& client, Input input, bool smallIcon) {
    ensureRawTableCalibrated(client);
    auto const raw = toBedrockRaw(input);
    if (!raw.valid()) return {};
    try {
        auto&      layout = client.getOptions().getGamePadRemapping();
        int const  rawId  = raw.isTrigger ? raw.rawId : resolveRawFromButton(input);
        auto const type   = raw.isTrigger ? RawInputType::GamepadTrigger : RawInputType::GamepadButton;
        int const  key    = layout._rawKeyToKey(rawId, type);
        if (key == 0) return {};
        return layout.getKeySpriteLocation(key, true, true, smallIcon ? IconSize::Small : IconSize::Default);
    } catch (...) {
        return {};
    }
}

std::string displayNameFor(IClientInstance& client, Input input) {
    ensureRawTableCalibrated(client);
    auto const raw = toBedrockRaw(input);
    if (!raw.valid()) return {};
    try {
        auto&      layout = client.getOptions().getGamePadRemapping();
        int const  rawId  = raw.isTrigger ? raw.rawId : resolveRawFromButton(input);
        auto const type   = raw.isTrigger ? RawInputType::GamepadTrigger : RawInputType::GamepadButton;
        int const  key    = layout._rawKeyToKey(rawId, type);
        if (key != 0) {
            std::string name = layout.getMappedKeyName(key, true);
            if (!name.empty()) return name;
        }
    } catch (...) {
    }
    return std::string(inputShortLabel(input));
}

std::string formatBindingDisplay(IClientInstance& client, Binding const& binding) {
    if (!binding.valid()) return {};
    if (binding.hasModifier()) {
        return displayNameFor(client, binding.modifier) + "+" + displayNameFor(client, binding.key);
    }
    return displayNameFor(client, binding.key);
}

float measureBindingIcons(MinecraftUIRenderContext& ctx, float iconSize, Binding const& binding) {
    if (!binding.valid()) return 0.f;
    float const plusW = binding.hasModifier() ? (settings::ui::textWidth(ctx, "+") + 2.f) : 0.f;
    return iconSize * (binding.hasModifier() ? 2.f : 1.f) + plusW;
}

bool drawBindingIcons(
    MinecraftUIRenderContext& ctx,
    float                     x,
    float                     y,
    float                     iconSize,
    Binding const&            binding,
    float                     scale,
    float                     alpha
) {
    if (!binding.valid() || !(iconSize > 0.f) || !(scale > 0.f)) return false;

    auto&       client = ctx.mClient;
    std::string modPath;
    if (binding.hasModifier()) {
        modPath = spritePathFor(client, binding.modifier, true);
    }
    std::string const keyPath = spritePathFor(client, binding.key, true);

    std::optional<mce::TexturePtr> modTex;
    if (binding.hasModifier()) {
        modTex = resolveNativeIconTexture(ctx, modPath);
        if (!modTex) return false;
    }
    auto const keyTex = resolveNativeIconTexture(ctx, keyPath);
    if (!keyTex) return false;

    mce::Color const white{1.f, 1.f, 1.f, alpha};
    float            cursorX = x;
    if (modTex) {
        ctx.drawImage(
            modTex->mClientTexture->mClientTexture.get(),
            {cursorX * scale, y * scale},
            {iconSize * scale, iconSize * scale},
            {0.f, 0.f},
            {1.f, 1.f},
            false
        );
        cursorX += iconSize + 1.f;
        float const plusW = settings::ui::textWidth(ctx, "+");
        ctx.flushImages(white, alpha, HashedString{"ui_textured_and_glcolor"});
        settings::ui::label(
            ctx,
            cursorX,
            y + std::max(0.f, (iconSize - 8.f) * 0.5f),
            plusW + 2.f,
            "+",
            settings::ui::palette::faint
        );
        cursorX += plusW + 1.f;
    }
    ctx.drawImage(
        keyTex->mClientTexture->mClientTexture.get(),
        {cursorX * scale, y * scale},
        {iconSize * scale, iconSize * scale},
        {0.f, 0.f},
        {1.f, 1.f},
        false
    );
    ctx.flushImages(white, alpha, HashedString{"ui_textured_and_glcolor"});
    return true;
}

std::string diagnosticSummary() {
    auto        ci        = ll::service::getClientInstance();
    bool const  connected = ci && ci->hasConnectedController();
    int const   mode      = ci ? static_cast<int>(ci->getCurrentInputMode()) : -1;
    bool const  cursorOn  = ci && ci->isGamepadCursorEnabled();
    std::string aSprite   = ci ? spritePathFor(*ci, Input::A, true) : "";
    std::string xSprite   = ci ? spritePathFor(*ci, Input::X, true) : "";
    std::string ySprite   = ci ? spritePathFor(*ci, Input::Y, true) : "";
    std::string rtSprite  = ci ? spritePathFor(*ci, Input::RT, true) : "";
    auto const  lastInp   = static_cast<Input>(lastSeenInput.load(std::memory_order_relaxed));
    return fmt::format(
        "[gamepad] tickHook={} mapperHook={} ctrlHook={} cal={} connected={} inputMode={} cursor={} held=0x{:x} rawEvents={} suppressed={} last={} lastRawBtn={} ls=({:.2f},{:.2f}) a='{}' x='{}' y='{}' rt='{}'",
        inputTickHooked,
        gpMapperTickTarget != nullptr,
        gcGetNextEventTarget != nullptr,
        rawTableCalibrated,
        connected,
        mode,
        cursorOn,
        heldMaskAtomic.load(std::memory_order_relaxed),
        rawEventCount.load(std::memory_order_relaxed),
        suppressedEventCount.load(std::memory_order_relaxed),
        lastInp == Input::None ? "none" : std::string(inputName(lastInp)),
        lastRawBtnId.load(std::memory_order_relaxed),
        leftStickX.load(std::memory_order_relaxed),
        leftStickY.load(std::memory_order_relaxed),
        aSprite,
        xSprite,
        ySprite,
        rtSprite
    );
}

} // namespace tacz::client::gamepad
