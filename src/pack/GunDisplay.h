#pragma once

#include <map>
#include <algorithm>
#include <array>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "pack/ResourceId.h"
#include "pack/AdsPreset.h"

// assets/<ns>/display/guns/*.json (TACZ client/resource/pojo/display/gun/GunDisplay).
// Only the fields the renderer uses so far; the rest stays in `raw`.
namespace tacz::pack {

struct ShellEjection {
    std::array<float,3> initialVelocity{8.f,5.f,-.5f};
    std::array<float,3> randomVelocity{2.5f,1.5f,.25f};
    std::array<float,3> acceleration{0.f,-20.f,0.f};
    std::array<float,3> angularVelocity{-720.f,-720.f,90.f};
    float livingTime=1.f;
};
struct ShellDisplay {
    std::optional<ResourceId> model, texture;
};
struct MuzzleFlash {
    std::optional<ResourceId> texture;
    float scale=1.f;
};

struct SoundData {
    std::optional<float> volume, pitch;
    float volumeRandomRange = 0, pitchRandomRange = 0;
    // Unit samples in [0,1); caller supplies independent uniform draws.
    float resolveVolume(float fallback, float unit) const {
        return std::max(0.f, volume.value_or(fallback) + (unit * 2 - 1) * volumeRandomRange);
    }
    float resolvePitch(float fallback, float unit) const {
        return std::max(.0001f, pitch.value_or(fallback) + (unit * 2 - 1) * pitchRandomRange);
    }
};

struct GunDisplay {
    std::optional<ResourceId> model;      // geo_models/<path>.json
    std::optional<ResourceId> texture;    // textures/<path>.png
    std::optional<ResourceId> animation;  // animations/<path>.animation.json
    std::optional<ResourceId> defaultAnimation;
    std::optional<ResourceId> stateMachine;
    nlohmann::json            stateMachineParam = nlohmann::json::object();
    std::string               useDefaultAnimation;
    float                     ironZoom           = 1.2f;
    float                     zoomModelFov       = 70.0f;
    float                     modelFov           = 70.0f;
    std::optional<ResourceId> adsPreset;
    AdsPreset                 adsOverrides;
    AdsPreset                 ads=legacyAdsPreset(); // resolved once per registry generation
    bool                      enableTransparency = false;
    bool                      showCrosshair      = false;
    std::optional<ResourceId> hud, hudEmpty;
    bool                      ammoPercent = false;
    // "shoot", "reload_tactical", ... -> sound id; the file is tacz_sounds/<path>.ogg
    std::map<std::string, ResourceId> sounds;
    // Present only for object syntax; string entries retain the exact legacy path.
    std::map<std::string, SoundData> soundData;
    std::optional<ShellEjection>      shell;
    std::optional<MuzzleFlash>        muzzleFlash;
    nlohmann::json                    raw;
};

// "assets/<ns>/<dir>/<path><ext>", the file a resource id points at.
inline std::string assetPath(ResourceId const& id, std::string_view dir, std::string_view ext) {
    return "assets/" + id.ns + "/" + std::string(dir) + "/" + id.path + std::string(ext);
}

} // namespace tacz::pack
