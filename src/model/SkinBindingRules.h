#pragma once

#include <cstdint>
#include <string_view>

namespace tacz::model {

// Scalars only: runtime snapshots never construct a native STL object from bytes.
struct SkinOwnerIdentity {
    uintptr_t object = 0, control = 0;
    constexpr bool present() const { return object && control; }
    constexpr bool operator==(SkinOwnerIdentity const&) const = default;
};

constexpr bool skinBindingMatches(SkinOwnerIdentity local, SkinOwnerIdentity observed,
    std::string_view localId, std::string_view observedId) {
    return local.present() && local == observed && !localId.empty() && localId == observedId;
}

// Why one observation does not bind to the local skin. Diagnostic only: the
// decision itself stays skinBindingMatches.
enum class SkinAssociationMiss : uint8_t { None, LocalAbsent, ObjectDiffers, ControlDiffers, IdEmpty, IdDiffers };

constexpr SkinAssociationMiss skinAssociationMiss(SkinOwnerIdentity local, SkinOwnerIdentity observed,
    std::string_view localId, std::string_view observedId) {
    if (!local.present()) return SkinAssociationMiss::LocalAbsent;
    if (local.object != observed.object) return SkinAssociationMiss::ObjectDiffers;
    if (local.control != observed.control) return SkinAssociationMiss::ControlDiffers;
    if (localId.empty() || observedId.empty()) return SkinAssociationMiss::IdEmpty;
    if (localId != observedId) return SkinAssociationMiss::IdDiffers;
    return SkinAssociationMiss::None;
}

constexpr char const* skinAssociationMissName(SkinAssociationMiss miss) {
    switch (miss) {
    case SkinAssociationMiss::None: return "match";
    case SkinAssociationMiss::LocalAbsent: return "local-absent";
    case SkinAssociationMiss::ObjectDiffers: return "object-differs";
    case SkinAssociationMiss::ControlDiffers: return "control-differs";
    case SkinAssociationMiss::IdEmpty: return "id-empty";
    case SkinAssociationMiss::IdDiffers: return "id-differs";
    }
    return "match";
}

constexpr bool skinReferenceCountsValid(int32_t strong, int32_t weak) {
    return strong > 0 && strong < 0x1000000 && weak > 0 && weak < 0x1000000;
}

struct SkinBindingEpoch {
    uint64_t session = 0, lifecycle = 0;
    uintptr_t player = 0;
    bool operator==(SkinBindingEpoch const&) const = default;
};

constexpr bool canPublishSkinObservation(bool updateHook, bool lifetimeHook,
    uint64_t began, uint64_t current, bool shuttingDown) {
    return updateHook && lifetimeHook && began == current && !shuttingDown;
}

constexpr char const* skinBindingGate(bool observers, bool selfcheck, bool updating, bool sameThread) {
    if (!observers) return "skin-lifetime-observer-unavailable";
    if (!selfcheck) return "skin-layout-selfcheck-failed";
    if (updating) return "skin-observer-updating";
    if (!sameThread) return "render-thread-changed";
    return nullptr;
}

constexpr bool classicSkinTextureSize(uint32_t width, uint32_t height) {
    return (width == 64 || width == 128) && height == width;
}

constexpr std::string_view skinFallbackClass(std::string_view reason) {
    if (reason.find("unreadable") != reason.npos || reason.find("seh") != reason.npos
        || reason.find("selfcheck") != reason.npos) return "memory-or-layout";
    if (reason.find("observer") != reason.npos) return "observer";
    if (reason.find("geometry") != reason.npos || reason.find("nonclassic") != reason.npos
        || reason.find("layout-unsupported") != reason.npos) return "unsupported";
    if (reason.find("pending") != reason.npos || reason.find("updating") != reason.npos) return "pending";
    if (reason == "native" || reason == "pixels-ready") return "ready";
    return "identity-or-resource";
}

} // namespace tacz::model
