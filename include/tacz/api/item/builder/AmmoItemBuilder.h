#pragma once

#include <algorithm>

#include "tacz/api/Macro.h"
#include "tacz/api/DefaultAssets.h"
#include "tacz/api/ResourceLocation.h"

class ItemStack;

namespace tacz::api::item::builder {

// Mirrors com.tacz.guns.api.item.builder.AmmoItemBuilder.
class AmmoItemBuilder {
    int              mCount = 1;
    ResourceLocation mAmmoId = DefaultAssets::defaultAmmoId();

    AmmoItemBuilder() = default;

public:
    [[nodiscard]] static AmmoItemBuilder create() { return AmmoItemBuilder{}; }

    AmmoItemBuilder& setCount(int count) {
        mCount = (std::max)(count, 1);
        return *this;
    }

    AmmoItemBuilder& setId(ResourceLocation id) {
        mAmmoId = std::move(id);
        return *this;
    }

    TACZ_NDAPI ItemStack build() const;
};

} // namespace tacz::api::item::builder
