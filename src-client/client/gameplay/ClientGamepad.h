#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <glm/vec2.hpp>

#include "gun/GamepadKey.h"
#include "model/TaczConfig.h"

class IClientInstance;
class MinecraftUIRenderContext;
class ScreenView;

namespace tacz::client::gamepad {

struct UiButtonEvent {
    gun::gamepad::Input input = gun::gamepad::Input::None;
    bool                down  = false;
};

struct UiCallbacks {
    // Returns true if the active UI consumed this button event (suppressing vanilla button dispatch).
    std::function<bool(UiButtonEvent const&)> onButton;
    // Right-stick scroll delta (positive = up, negative = down, in scroll steps per tick).
    std::function<void(float)> onScroll;
    // Called when SettingsScreen is capturing a new gamepad binding (modifier may be None).
    std::function<void(gun::gamepad::Binding const&)> onCaptureCommit;
    // Returns true while SettingsScreen is actively waiting for a gamepad key capture.
    std::function<bool()> isCapturing;
    // Returns true while any TaCZ custom UI (ModalScene or AmmoStorage overlay) is active.
    std::function<bool()> isUiActive;
};

struct GameplayCallbacks {
    std::function<void(bool down)>            onShoot;
    std::function<bool(bool down)>            onAim; // returns true if consumed (suppresses vanilla use)
    std::function<void(bool down)>            onInteract;
    std::function<void(bool down)>            onCrawl;
    std::function<void(gun::gamepad::Action)> onActionPress;
    std::function<bool()>                     canGameplay;
    std::function<bool()>                     holdingGun;
    std::function<bool()>                     isAiming;
    std::function<bool()>                     allowCrawlWithoutGun;
};

void enable();
void disable();
void clearWorldState();

void applyConfig(model::config::ClientConfig const& cfg);
void setGameplayCallbacks(GameplayCallbacks callbacks);
void registerUiHandler(char const* id, UiCallbacks callbacks);
void unregisterUiHandler(char const* id);
void resetCaptureState();

bool     isGamepadMode();
bool     isGamepadMode(IClientInstance const& client);
uint32_t heldMask();

// Enables Bedrock's native gamepad cursor on a modal ScreenView while in GamePad mode,
// advances it smoothly from the left analog stick when needed, and returns the active pointer in GUI space.
glm::vec2 uiPointer(IClientInstance& client, ScreenView& view, bool enableGamepadCursor = true);

// Draws Bedrock's native gamepad UI cursor texture at the current cursor position when in GamePad mode
// and Bedrock's built-in cursor renderer is not already rendering it.
void drawNativeUiCursor(MinecraftUIRenderContext& ctx, ScreenView& view, float scale = 1.f);

// Native Bedrock sprite path and display name from GamePadRemappingLayout.
std::string spritePathFor(IClientInstance& client, gun::gamepad::Input input, bool smallIcon = true);
std::string displayNameFor(IClientInstance& client, gun::gamepad::Input input);
std::string formatBindingDisplay(IClientInstance& client, gun::gamepad::Binding const& binding);

// Measures and draws native Bedrock controller icons (e.g. [LB] + [X]) in GUI coordinates.
// Returns width drawn (in unscaled coordinates); returns 0 if icons could not be resolved
// (caller may fall back to text keycaps).
float measureBindingIcons(
    MinecraftUIRenderContext&    ctx,
    float                        iconSize,
    gun::gamepad::Binding const& binding
);
bool drawBindingIcons(
    MinecraftUIRenderContext&    ctx,
    float                        x,
    float                        y,
    float                        iconSize,
    gun::gamepad::Binding const& binding,
    float                        scale = 1.f,
    float                        alpha = 1.f
);

std::string diagnosticSummary();

} // namespace tacz::client::gamepad
