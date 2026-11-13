#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace tacz::model {

// Equality is established with thread::id / shared_ptr, never inferred from hashes.
struct SkinThreadMarkers {
    bool present = false;
    long useCount = 0;
    bool initialized = false;
    uint64_t ownerHash = 0;
    uint32_t checkIndex = 0;
    bool sameCommand = false;
    bool renderObserved = false;
    bool sameRender = false;
};

inline std::string_view skinThreadState(SkinThreadMarkers const& m) {
    if (!m.present) return "owner-missing";
    if (!m.initialized) return "owner-uninitialized";
    return m.sameCommand ? "same-as-command-thread" : "different-thread";
}

inline std::string_view skinThreadRenderState(SkinThreadMarkers const& m) {
    if (!m.present) return "owner-missing";
    if (!m.initialized) return "owner-uninitialized";
    if (!m.renderObserved) return "render-unobserved";
    return m.sameRender ? "same-as-render-thread" : "different-from-render-thread";
}

inline std::string_view skinThreadOwnerRelation(bool bothPresent, bool sameControlBlock, bool samePointer) {
    if (!bothPresent) return "owner-comparison-unavailable";
    if (sameControlBlock && samePointer) return "same-owner-object-as-path1";
    if (sameControlBlock) return "same-control-block-different-pointer";
    if (samePointer) return "same-pointer-different-control-block";
    return "different-owner-object";
}

inline std::string formatSkinThreadMarkers(SkinThreadMarkers const& m) {
    return "implPresent=" + std::to_string(m.present) + " useCount=" + std::to_string(m.useCount)
        + " initialized=" + std::to_string(m.initialized) + " ownerThreadHash=" + std::to_string(m.ownerHash)
        + " threadCheckIndex=" + std::to_string(m.checkIndex) + " sameCommand=" + std::to_string(m.sameCommand)
        + " state=" + std::string(skinThreadState(m)) + " renderObserved=" + std::to_string(m.renderObserved)
        + " sameRender=" + std::to_string(m.sameRender) + " renderState=" + std::string(skinThreadRenderState(m));
}

} // namespace tacz::model
