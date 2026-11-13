#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace tacz::model {

// Numeric values mirror the typed SDK ArmSizeType; no game types in policy tests.
enum class SkinArmSize : uint8_t { Slim = 0, Wide = 1, Count = 2, Unknown = 3 };

enum class SkinAssociation { Unrelated, Match, Conflict };
inline SkinAssociation armSkinAssociation(bool sameOwner, bool sameFullId) {
    if (sameOwner != sameFullId) return SkinAssociation::Conflict;
    return sameOwner ? SkinAssociation::Match : SkinAssociation::Unrelated;
}

inline bool skinGeometryEquals(std::string_view value, std::string_view expected) {
    if (value.size() != expected.size()) return false;
    for (size_t i = 0; i < value.size(); ++i) {
        auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c; };
        if (lower(value[i]) != lower(expected[i])) return false;
    }
    return true;
}

// Geometry is authoritative: observed imported slim skins can report ArmSizeType::Wide.
inline std::optional<bool> classicArmWidth(SkinArmSize, std::string_view geometry) {
    if (skinGeometryEquals(geometry, "geometry.humanoid.customslim")) return true;
    if (skinGeometryEquals(geometry, "geometry.humanoid.custom")) return false;
    return {};
}

inline bool armEnumMismatch(SkinArmSize arm, std::string_view geometry) {
    auto layout = classicArmWidth(arm, geometry);
    return layout && arm != (*layout ? SkinArmSize::Slim : SkinArmSize::Wide);
}

struct ArmSkinEvidence {
    bool associated = false, initialized = false, loadingGeometry = true, geometryPresent = false;
    bool valid = false, loaded = false, missing = true, handle = false, unsupported = true;
    uint32_t width = 0, height = 0;
    SkinArmSize arm = SkinArmSize::Unknown;
    std::string_view geometry;
    // updateSkin marks metadata valid before frameUpdate publishes the replacement texture.
    bool dirty = true;
};

inline char const* armSkinRejection(ArmSkinEvidence const& e) {
    if (!e.associated) return "association-unverified";
    if (e.unsupported) return "nonclassic-or-animated";
    if (!classicArmWidth(e.arm, e.geometry)) return "nonclassic-or-animated";
    if (!e.initialized || e.loadingGeometry || !e.geometryPresent) return "geometry-pending";
    if (!e.valid) return "skin-invalid";
    if (e.dirty) return "skin-publication-pending";
    if (e.missing) return "texture-missing";
    if (!e.loaded) return "texture-pending";
    if (!e.handle) return "texture-no-handle";
    // Existing modern left-arm and sleeve islands cannot sample a legacy 64x32 atlas.
    if ((e.width != 64 && e.width != 128) || e.height != e.width) return "texture-layout-unsupported";
    return nullptr;
}

// Deliberately stateless: never authorize reuse of a preceding frame's native skin.
struct ArmSkinSelection {
    bool native = false, slim = false;
    char const* reason = "association-unverified";
};
inline ArmSkinSelection selectArmSkin(ArmSkinEvidence const& e) {
    auto layout = classicArmWidth(e.arm, e.geometry);
    auto reason = armSkinRejection(e);
    return {!reason, layout.value_or(false), reason ? reason : "native"};
}

} // namespace tacz::model
