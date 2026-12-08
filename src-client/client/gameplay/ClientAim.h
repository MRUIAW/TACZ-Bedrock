#pragma once

#include <cstdint>
#include <optional>
#include "pack/GunData.h"
#include "pack/GunDisplay.h"
#include "gun/InstalledAttachments.h"

class IClientInstance;
class LocalPlayer;

namespace tacz::client::playback_compat {
struct ReplayFrame;
}

namespace tacz::client::aim {
struct Snapshot {
    uint64_t world = 0;
    uintptr_t client = 0, player = 0; // comparison-only identities, never dereferenced
    std::optional<pack::ResourceId> gun;
    bool aiming = false;
    float progress = 0, viewProgress = 0, ironZoom = 1, zoomModelFov = 70;
    pack::AdsPreset ads=pack::legacyAdsPreset();
    uint64_t resources=0;
    uint64_t resetSerial=0;
    gun::InstalledAttachments attachments{};
    int scopeZoomNumber = 0;
    int scopeViewIndex = 1;
    int slot = -1;
};
void enable();
void disable();
void clear();
// Input thread writes atomics only. Return true when vanilla use/place must be swallowed.
bool mouse(bool down, bool gameplay, bool gunHeld);
bool gamepadAim(bool down, bool gameplay, bool gunHeld);
void resetPhysical();
// LocalPlayerAim.aim for the public API: drives the next aim tick like the aim key until a physical aim edge.
void requestAim(bool isAim);
void handoff(bool switchedToGun, bool gameplay);
void predictZoom(pack::ResourceId const& gun, int slot, int baseZoomNumber, int nextZoomNumber);
// stopSprint is ShootKey's scoped main-hand-gun/non-spectator/gameplay intent,
// independent of ADS/display readiness and whether a shot succeeds.
// Frame thread only, after world/player validation and before sprint suppression.
bool nativeSprintIntent(LocalPlayer& player);
void frame(IClientInstance& client, LocalPlayer& player, std::optional<pack::ResourceId> gun,
    pack::GunData const* data, pack::GunDisplay const* display, bool selectionChanged, bool allowed, bool stopSprint,
    bool blockAim = false);
void replayFrame(IClientInstance& client, LocalPlayer& player, std::optional<pack::ResourceId> gun,
    pack::GunData const* data, pack::GunDisplay const* display, float progress, bool aiming,
    gun::InstalledAttachments const& attachments, int scopeZoomNumber, int slot,
    playback_compat::ReplayFrame const& frame);
void onReplaySeek();
void tick(); // real client tick; no render-frame-dependent progression
bool isAiming() noexcept;
float tickProgress() noexcept; // exact tick-boundary ADS progress (0..1)
// LocalPlayerAim.getClientAimingProgress: lerp(partialTicks, oldAimingProgress, clientAimingProgress).
float tickProgress(float partialTicks) noexcept;
Snapshot snapshot(); // mutex-protected, rejected automatically outside the matching world
std::optional<float> worldRenderFov(); // read-only last result of the existing variable-FOV hook
} // namespace tacz::client::aim
