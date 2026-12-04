#pragma once

#include <string_view>

#include "tacz/api/item/IBlock.h"

namespace tacz::api::item::nbt {

// Mirrors com.tacz.guns.api.item.nbt.BlockItemDataAccessor.
struct BlockItemDataAccessor : public IBlock {
    static constexpr std::string_view BLOCK_ID = "BlockId";
};

} // namespace tacz::api::item::nbt
