#pragma once

#include <algorithm>
#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class ItemStack;

namespace tacz::api::item::builder {

// Convenience builder for TaCZ ammo boxes (matches IAmmoBox NBT accessors).
class AmmoBoxItemBuilder {
    int                             mCount           = 1;
    int                             mAmmoCount       = 0;
    int                             mAmmoLevel       = 0;
    bool                            mCreative        = false;
    bool                            mAllTypeCreative = false;
    std::optional<ResourceLocation> mAmmoId;

    AmmoBoxItemBuilder() = default;

public:
    [[nodiscard]] static AmmoBoxItemBuilder create() { return AmmoBoxItemBuilder{}; }

    AmmoBoxItemBuilder& setCount(int count) {
        mCount = (std::max)(count, 1);
        return *this;
    }

    AmmoBoxItemBuilder& setAmmoId(ResourceLocation id) {
        mAmmoId = std::move(id);
        return *this;
    }

    AmmoBoxItemBuilder& setAmmoCount(int count) {
        mAmmoCount = (std::max)(count, 0);
        return *this;
    }

    AmmoBoxItemBuilder& setAmmoLevel(int level) {
        mAmmoLevel = (std::max)(level, 0);
        return *this;
    }

    AmmoBoxItemBuilder& setCreative(bool creative) {
        mCreative = creative;
        return *this;
    }

    AmmoBoxItemBuilder& setAllTypeCreative(bool allTypeCreative) {
        mAllTypeCreative = allTypeCreative;
        return *this;
    }

    TACZ_NDAPI ItemStack build() const;
};

} // namespace tacz::api::item::builder
