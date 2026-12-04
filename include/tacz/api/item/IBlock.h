#pragma once

#include <optional>

#include "tacz/api/Macro.h"
#include "tacz/api/ResourceLocation.h"

class ItemStackBase;

namespace tacz::api::item {

// Mirrors com.tacz.guns.api.item.IBlock.
class IBlock {
public:
    TACZ_NDAPI static bool                            isTaczBlock(ItemStackBase const& stack);
    TACZ_NDAPI static std::optional<ResourceLocation> getBlockId(ItemStackBase const& block);
    TACZ_API static void                              setBlockId(ItemStackBase& block, ResourceLocation const& blockId);
};

} // namespace tacz::api::item
