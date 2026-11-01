#pragma once

#include <cstdint>
#include <string_view>

namespace tacz::model::muzzle {
inline constexpr char BackgroundMaterial[]="entity_alphablend";
inline constexpr char EnergyMaterial[]="charged_creeper";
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
