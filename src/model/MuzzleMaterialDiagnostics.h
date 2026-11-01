#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tacz::model::muzzle {
inline constexpr char BackgroundMaterial[]="entity_alphablend";
inline constexpr char EnergyMaterial[]="charged_creeper";
inline constexpr char MaterialGroupName[]="switchable";
// Entity definitions are in fancy/sad.json, not common.json. Share the actual
// group selection with synthetic tests without depending on native SDK types.
template<class Groups> decltype(auto) materialGroup() { return Groups::switchable(); }
inline char const* materialName(bool glow) { return glow ? EnergyMaterial : BackgroundMaterial; }
// Native UV_ANIM = (offsetU,offsetV,scaleU,scaleV). TACZ requests Java's fixed
// energySwirl(texture,1,1), not the vanilla creeper's time-scrolling animation.
inline std::array<float,4> uvAnimation(bool glow) {
    return {glow ? 1.f : 0.f,glow ? 1.f : 0.f,1.f,1.f};
}
enum class DiagnosticLayer { Both,Background,Energy };
inline std::optional<DiagnosticLayer> parseDiagnosticLayer(std::string_view value) {
    if (value=="both") return DiagnosticLayer::Both;
    if (value=="background") return DiagnosticLayer::Background;
    if (value=="energy") return DiagnosticLayer::Energy;
    return {};
}
inline std::string_view diagnosticLayerName(DiagnosticLayer layer) {
    switch (layer) {
    case DiagnosticLayer::Both: return "both";
    case DiagnosticLayer::Background: return "background";
    case DiagnosticLayer::Energy: return "energy";
    }
    return "invalid";
}
// Client-local draw selection only; independent of shot state and GPU-resource reloads.
struct LayerDiagnostic {
    DiagnosticLayer layer=DiagnosticLayer::Both;
    bool draws(bool glow) const {
        return layer==DiagnosticLayer::Both || layer==(glow ? DiagnosticLayer::Energy : DiagnosticLayer::Background);
    }
    bool reset() {
        bool changed=layer!=DiagnosticLayer::Both;
        layer=DiagnosticLayer::Both;
        return changed;
    }
};
enum class RtxMaterial { Blend,Cutout,Entity };
inline std::optional<RtxMaterial> parseRtxMaterial(std::string_view value) {
    if (value=="blend") return RtxMaterial::Blend;
    if (value=="cutout") return RtxMaterial::Cutout;
    if (value=="entity") return RtxMaterial::Entity;
    return {};
}
inline std::string_view rtxMaterialName(RtxMaterial material) {
    switch (material) {
    case RtxMaterial::Blend: return "blend";
    case RtxMaterial::Cutout: return "cutout";
    case RtxMaterial::Entity: return "entity";
    }
    return "invalid";
}
struct RtxMaterialSelection {
    RtxMaterial material=RtxMaterial::Blend;
    bool reset() {
        bool changed=material!=RtxMaterial::Blend;
        material=RtxMaterial::Blend;
        return changed;
    }
};
struct MaterialChoice {
    int blockIndex=-1; // -1: the original per-layer entity materials
    bool cutoutTexture() const { return blockIndex==6; }
    std::array<float,4> uv(bool glow) const {
        // Block materials follow the gun's unshifted UV setup for BOTH layers.
        return uvAnimation(blockIndex<0 && glow);
    }
};
inline MaterialChoice selectMaterial(int lighting,RtxMaterial material) {
    if (lighting!=1 || material==RtxMaterial::Entity) return {};
    return {material==RtxMaterial::Cutout ? 6 : 7};
}
// Bounded actual-draw evidence: once per world/option/layer, including when the
// options are compared in one world. Not reset by gun or GPU-resource changes.
class RtxMaterialDiagnostic {
    uint64_t world=0;
    std::array<uint8_t,3> drawn{};
    uint8_t failed=0;
    bool begin(uint64_t current) {
        if (!current) return false;
        if (current!=world) { clear(); world=current; }
        return true;
    }
public:
    void clear() { world=0; drawn={}; failed=0; }
    bool takeDraw(uint64_t current,RtxMaterial material,bool glow) {
        if (!begin(current)) return false;
        auto& mask=drawn[static_cast<std::size_t>(material)];
        uint8_t bit=glow ? 2 : 1;
        if (mask&bit) return false;
        mask|=bit;
        return true;
    }
    bool takeFailure(uint64_t current,RtxMaterial material) {
        if (!begin(current)) return false;
        uint8_t bit=static_cast<uint8_t>(1u<<static_cast<unsigned>(material));
        if (failed&bit) return false;
        failed|=bit;
        return true;
    }
};
enum class MaterialResolution { MissingInfo,MissingNative,Resolved };
inline MaterialResolution materialResolution(bool info,bool native) {
    return !info ? MaterialResolution::MissingInfo : !native ? MaterialResolution::MissingNative : MaterialResolution::Resolved;
}
inline std::string_view resolutionName(MaterialResolution resolution) {
    switch (resolution) {
    case MaterialResolution::MissingInfo: return "missing-info";
    case MaterialResolution::MissingNative: return "missing-native";
    case MaterialResolution::Resolved: return "resolved";
    }
    return "invalid";
}
// Three results are emitted together once per world, not per gun, frame or resource
// reload. Backend-specific failures still use the separate backend-open diagnostic.
class ResolutionDiagnostic {
    uint64_t reportedWorld=0;
public:
    bool take(uint64_t world) {
        if (!world || world==reportedWorld) return false;
        reportedWorld=world;
        return true;
    }
};
} // namespace tacz::model::muzzle
