#pragma once

#include <cstdint>
#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class ItemStackBase;

namespace tacz::api::client::other {

// Mirrors com.tacz.guns.api.client.other.KeepingItemRenderer.
// Tracks a temporarily kept held-item visual state during client draw/put-away transitions.
class KeepingItemRenderer {
public:
    TACZ_API static void keep(ItemStackBase const& stack, int64_t timeMs);
    TACZ_API static void keepById(ResourceLocation const& gunId, int64_t timeMs);
    TACZ_API static void clear();

    [[nodiscard]] TACZ_API static bool                            isKeeping();
    [[nodiscard]] TACZ_API static int64_t                         getKeepEndTimeMs();
    [[nodiscard]] TACZ_API static std::optional<ResourceLocation> getCurrentGunId();
};

} // namespace tacz::api::client::other
