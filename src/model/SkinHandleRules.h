#pragma once

#include <cstdint>

namespace tacz::model {

enum class SkinTextureResourceKind : uint8_t { Unchecked, Empty, Direct, Resolved, Invalid };

// Current draw only. False may mean not reached; the ordered rejection identifies
// the first incomplete gate. Raw 255 means no successful scalar read.
struct SkinHandleEvidence {
    bool attempted = false, textureObjectPresent = false, dataRetained = false;
    bool descriptorValid = false, loaded = false, missing = true;
    uint8_t loadRaw = 255, outerTrackerRaw = 255, resolvedTrackerRaw = 255;
    bool outerHeaderRead = false, outerBlockPresent = false, outerBlockRetained = false, outerTrackerRead = false;
    bool resourcePointerRead = false, resourcePresent = false, resourceReadable = false, variantRead = false;
    SkinTextureResourceKind resourceKind = SkinTextureResourceKind::Unchecked;
    bool resolvedHeaderRead = false, resolvedBlockPresent = false, resolvedBlockRetained = false, resolvedTrackerRead = false;
    bool resolvedResourceRead = false, resolvedResourcePresent = false;
    bool copySucceeded = false, copyIdentityMatches = false, handleConstructed = false;
    bool operator==(SkinHandleEvidence const&) const = default;
};

constexpr char const* skinHandleRejection(SkinHandleEvidence const& e) {
    if (!e.attempted) return "not-attempted";
    if (!e.textureObjectPresent) return "color-data-absent";
    if (!e.dataRetained) return "color-data-retain-failed";
    if (!e.descriptorValid) return "color-descriptor-invalid";
    if (e.missing) return "color-missing";
    if (!e.loaded) return "color-load-pending";
    if (!e.outerHeaderRead) return "client-block-header-unreadable";
    if (!e.outerBlockPresent) return "client-block-absent";
    if (!e.outerBlockRetained) return "client-block-retain-failed";
    if (!e.outerTrackerRead) return "client-tracker-unreadable";
    if (e.outerTrackerRaw != 1) return "client-tracker-invalid";
    if (!e.resourcePointerRead) return "client-resource-pointer-unreadable";
    if (!e.resourcePresent) return "client-resource-absent";
    if (!e.resourceReadable) return "client-resource-unreadable";
    if (!e.variantRead) return "variant-unreadable";
    if (e.resourceKind == SkinTextureResourceKind::Empty) return "variant-empty";
    if (e.resourceKind != SkinTextureResourceKind::Direct && e.resourceKind != SkinTextureResourceKind::Resolved)
        return "variant-invalid";
    if (e.resourceKind == SkinTextureResourceKind::Resolved) {
        if (!e.resolvedHeaderRead) return "resolved-block-header-unreadable";
        if (!e.resolvedBlockPresent) return "resolved-block-absent";
        if (!e.resolvedBlockRetained) return "resolved-block-retain-failed";
        if (!e.resolvedTrackerRead) return "resolved-tracker-unreadable";
        if (e.resolvedTrackerRaw != 1) return "resolved-tracker-invalid";
        if (!e.resolvedResourceRead) return "resolved-resource-pointer-unreadable";
        if (!e.resolvedResourcePresent) return "resolved-resource-absent";
    }
    if (!e.copySucceeded) return "client-copy-failed";
    if (!e.copyIdentityMatches) return "client-copy-identity-changed";
    if (!e.handleConstructed) return "handle-not-constructed";
    return nullptr;
}

constexpr char const* skinTextureResourceKindName(SkinTextureResourceKind kind) {
    switch (kind) {
    case SkinTextureResourceKind::Unchecked: return "unchecked";
    case SkinTextureResourceKind::Empty: return "monostate";
    case SkinTextureResourceKind::Direct: return "mce-texture";
    case SkinTextureResourceKind::Resolved: return "dragon-resolved";
    case SkinTextureResourceKind::Invalid: return "invalid";
    }
    return "invalid";
}

} // namespace tacz::model
