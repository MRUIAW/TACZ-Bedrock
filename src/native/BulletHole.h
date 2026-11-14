#pragma once
#include <cstring>
#include "model/BulletHole.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#ifdef TACZ_SERVER
#include "native/TargetBlockIdentity.h"
#endif
#ifndef TACZ_SERVER
#include "mc/world/level/block/TargetBlock.h"
#endif
#include "mc/world/phys/AABB.h"

namespace tacz::native {
#ifdef TACZ_SERVER
inline bool holeTargetLegacyName(Block const& block) {
    // Retained 26.60.3 workaround, used only if the startup table check fails.
    return block.getTypeName()=="minecraft:target";
}
#endif
inline bool holeTarget(Block const& block) {
#ifdef TACZ_SERVER
    return serverHoleTarget(block);
#else
    // Typed native class identity; no block-name/namespace special case or RVA.
    void** table=nullptr;
    auto const& type=block.getBlockType();
    std::memcpy(&table,static_cast<void const*>(&type),sizeof(table));
    return table==TargetBlock::$vftable();
#endif
}
inline model::hole::Removal holeAttachment(BlockSource& region,model::hole::Message const& m) {
    BlockPos pos{m.block.x,m.block.y,m.block.z};
    auto const& block=region.getBlock(pos);
    if (block.isAir()) return model::hole::Removal::Air;
    // Native getCollisionShape already returns enclosing WORLD bounds, including
    // the block-position translation. Verified against approved Education native
    // body 0x10a476060; do NOT add pos twice. Java checks bounds, not stair cavities.
    auto bounds=block.getBlockType().getCollisionShape(block,region,pos,{});
    return model::hole::removal(false,{bounds.min.x,bounds.min.y,bounds.min.z},
        {bounds.max.x,bounds.max.y,bounds.max.z},m.hit);
}
}
