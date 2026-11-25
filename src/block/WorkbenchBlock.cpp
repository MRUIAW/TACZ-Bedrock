#include "block/WorkbenchBlock.h"

#include <atomic>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"

#include "mc/deps/core/file/PathBuffer.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core/utility/LinkedAssetValidator.h"
#include "mc/deps/core/utility/NonOwnerPointer.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/shared_types/v1_26_20/block/VanillaBlockData.h"
#include "mc/resources/PackInstance.h"
#include "mc/resources/PackLoadContext.h"
#include "mc/resources/ResourcePackManager.h"
#include "mc/world/level/BlockPalette.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockShape.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorRendererId.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/block/actor/VanillaBlockActor.h"
#include "mc/world/level/block/actor/VanillaBlockActorFactory.h"
#include "mc/world/level/block/definition/BlockDefinition.h"
#include "mc/world/level/block/definition/BlockDefinitionGroup.h"
#include "mc/world/level/block/definition/BlockDescription.h"
#include "mc/world/level/block/definition/ServerBlockProperty.h"
#include "mc/world/level/block/registry/BlockTypeRegistry.h"
#include "mc/world/phys/AABB.h"
#ifdef TACZ_CLIENT
#include "mc/client/renderer/block/BlockGraphics.h"
#include "mc/client/world/level/block/ClientBlockData.h"
#include "mc/deps/json/Value.h"
#endif

#include "mod/TaczMod.h"

namespace tacz::block::workbench {
namespace {

constexpr std::string_view WorkbenchBlockId = "tacz:gun_smith_table";

// Pure-C++ block definition without geometry or material_instances; client renders via BlockActorRendererOnly.
constexpr std::string_view WorkbenchBlockDefinitionJson = R"json({
  "format_version": "1.21.80",
  "minecraft:block": {
    "description": {
      "identifier": "tacz:gun_smith_table",
      "menu_category": {
        "category": "construction"
      },
      "traits": {
        "minecraft:placement_direction": {
          "enabled_states": [
            "minecraft:cardinal_direction"
          ],
          "y_rotation_offset": 180.0
        }
      },
      "states": {
        "tacz:part": [0, 1]
      }
    },
    "components": {
      "minecraft:collision_box": {
        "origin": [-8, 0, -8],
        "size": [16, 16, 16]
      },
      "minecraft:selection_box": {
        "origin": [-8, 0, -8],
        "size": [16, 16, 16]
      },
      "minecraft:destructible_by_mining": {
        "seconds_to_destroy": 2.0
      },
      "minecraft:destructible_by_explosion": {
        "explosion_resistance": 3.0
      },
      "minecraft:light_dampening": 0,
      "minecraft:map_color": "#6B5344"
    }
  }
})json";

static_assert(std::is_same_v<
              decltype(&BlockDefinitionGroup::loadResources),
              void (BlockDefinitionGroup::*)(
                  ResourcePackManager const&,
                  Experiments const&,
                  Bedrock::NonOwnerPointer<LinkedAssetValidator>
              )>);
static_assert(std::is_same_v<
              decltype(&BlockDefinitionGroup::digestServerBlockProperties),
              void (BlockDefinitionGroup::*)(std::vector<ServerBlockProperty> const&)>);
static_assert(std::is_same_v<decltype(&BlockPalette::cacheBlockComponentData), void (BlockPalette::*)()>);
static_assert(std::is_same_v<
              decltype(&VanillaBlockActorFactory::createBlockActor),
              std::shared_ptr<BlockActor> (*)(BlockPos const&, BlockType const&)>);
using LoadStaticFn = std::shared_ptr<BlockActor> (*)(
    BlockType const&,
    BlockPos const&,
    ILevel&,
    CompoundTag const&,
    DataLoadHelper&
);
static_assert(std::is_same_v<decltype(static_cast<LoadStaticFn>(&BlockActor::loadStatic)), LoadStaticFn>);
static_assert(std::is_same_v<
              decltype(&VanillaBlockActor::$load),
              void (VanillaBlockActor::*)(ILevel&, CompoundTag const&, DataLoadHelper&)>);
static_assert(std::is_same_v<decltype(&VanillaBlockActor::$setAABB), void (VanillaBlockActor::*)(AABB const&)>);
#ifdef TACZ_CLIENT
static_assert(std::is_same_v<
              decltype(&BlockGraphics::initBlocks),
              void (*)(ResourcePackManager&, Experiments const&)>);
static_assert(std::is_same_v<
              decltype(&BlockGraphics::registerBlockGraphics),
              BlockGraphics& (*)(BlockGraphics::BlockDataValuesMap&, HashedString const&, BlockShape)>);
static_assert(std::is_same_v<
              decltype(&BlockGraphics::setTextureItem),
              BlockGraphics& (BlockGraphics::*)(
                  std::string const&,
                  std::string const&,
                  std::string const&,
                  std::string const&,
                  std::string const&,
                  std::string const&
              )>);
#endif

ll::io::Logger& logger() { return TaczMod::getInstance().getSelf().getLogger(); }

#ifdef TACZ_CLIENT
BlockGraphics* workbenchBlockGraphics = nullptr;
#endif

bool loadResourcesHooked       = false;
bool digestServerBlocksHooked  = false;
bool cacheBlockDataHooked      = false;
bool createBlockActorHooked    = false;
bool loadStaticBlockActorHooked = false;
#ifdef TACZ_CLIENT
bool initBlockGraphicsHooked   = false;
#endif

void configureWorkbenchBlockType() {
    auto const* typeConst = BlockTypeRegistry::get().lookupByName(HashedString{WorkbenchBlockId});
    if (!typeConst) return;
    auto* blockType             = const_cast<BlockType*>(typeConst);
    blockType->mBlockEntityType = BlockActorType::DecoratedPot;
    blockType->mIsOpaqueFullBlock = false;
    blockType->forEachBlockPermutation([](Block const& permConst) {
        auto& perm                                = const_cast<Block&>(permConst);
        perm.mDirectData->mUseNewTessellation     = false;
        perm.mDirectData->mBlockGeometryComponent = nullptr;
        perm.mDirectData->mIsOpaqueFullBlock      = false;
#ifdef TACZ_CLIENT
        if (workbenchBlockGraphics) {
            if (auto* clientData = dynamic_cast<ClientBlockData*>(perm.mClientData.get())) {
                clientData->mBlockGraphics = workbenchBlockGraphics;
            }
        }
#endif
        return true;
    });
}

std::shared_ptr<VanillaBlockActor> makeWorkbenchBlockActor(BlockType const& block, BlockPos const& pos) {
    auto actor = std::make_shared<VanillaBlockActor>(
        block.getBlockEntityType(),
        pos,
        BlockActorRendererId::DecoratedPot
    );
    actor->setAABB(AABB{
        Vec3{static_cast<float>(pos.x - 1), static_cast<float>(pos.y), static_cast<float>(pos.z - 1)},
        Vec3{static_cast<float>(pos.x + 2), static_cast<float>(pos.y + 2), static_cast<float>(pos.z + 2)}
    });
    return actor;
}

LL_TYPE_INSTANCE_HOOK(
    LoadWorkbenchBlockDefHook,
    ll::memory::HookPriority::Normal,
    BlockDefinitionGroup,
    &BlockDefinitionGroup::loadResources,
    void,
    ResourcePackManager const&                       resourcePackManager,
    Experiments const&                               experiments,
    Bedrock::NonOwnerPointer<LinkedAssetValidator> validator
) {
    origin(resourcePackManager, experiments, validator);
    try {
        if (!this->tryGetBlockDefinition(std::string{WorkbenchBlockId})) {
            bool injected        = false;
            int  assignedBlockId = -1;
            resourcePackManager.iteratePacks([&](PackInstance const& pack) {
                if (injected) return;
                PackLoadContext ctx(pack, experiments, validator);
                Core::PathBuffer<std::string> resPath{"blocks/gun_smith_table.json"};
                if (auto def = this->loadResource(std::string{WorkbenchBlockDefinitionJson}, resPath, "tacz", ctx)) {
                    int& blockId = def->mDescription->mVanillaBlockData->mBlockID;
                    if (blockId < 0) {
                        blockId = this->mLastBlockId++;
                    }
                    assignedBlockId = blockId;
                    std::string key = def->mDescription->mIdentifier.get();
                    if (key.empty()) key = std::string{WorkbenchBlockId};
                    (*this->mBlockDefinitions)[std::move(key)] = std::move(def);
                    injected = true;
                }
            });
            logger().info(
                "[wb-block] BlockDefinitionGroup::loadResources injected={} id={} blockId={} defs={}",
                injected,
                WorkbenchBlockId,
                assignedBlockId,
                this->mBlockDefinitions->size()
            );
        }
        configureWorkbenchBlockType();
    } catch (std::exception const& e) {
        logger().error("[wb-block] loadResources hook failed: {}", e.what());
    } catch (...) {
        logger().error("[wb-block] loadResources hook failed: unknown exception");
    }
}

LL_TYPE_INSTANCE_HOOK(
    DigestWorkbenchServerBlocksHook,
    ll::memory::HookPriority::Normal,
    BlockDefinitionGroup,
    &BlockDefinitionGroup::digestServerBlockProperties,
    void,
    std::vector<ServerBlockProperty> const& blocks
) {
    origin(blocks);
    try {
        configureWorkbenchBlockType();
        bool hasWorkbench = false;
        for (auto const& prop : blocks) {
            if (prop.mName.get() == WorkbenchBlockId) {
                hasWorkbench = true;
                break;
            }
        }
        logger().info(
            "[wb-block] digestServerBlockProperties blocks={} hasWorkbench={} registered={}",
            blocks.size(),
            hasWorkbench,
            BlockTypeRegistry::get().lookupByName(HashedString{WorkbenchBlockId}) != nullptr
        );
    } catch (std::exception const& e) {
        logger().error("[wb-block] digestServerBlockProperties hook failed: {}", e.what());
    } catch (...) {
        logger().error("[wb-block] digestServerBlockProperties hook failed: unknown exception");
    }
}

LL_TYPE_INSTANCE_HOOK(
    CacheWorkbenchBlockDataHook,
    ll::memory::HookPriority::Normal,
    BlockPalette,
    &BlockPalette::cacheBlockComponentData,
    void
) {
    origin();
    try {
        configureWorkbenchBlockType();
        static std::atomic<bool> loggedOnce{false};
        if (!loggedOnce.exchange(true)) {
            bool const found = BlockTypeRegistry::get().lookupByName(HashedString{WorkbenchBlockId}) != nullptr;
#ifdef TACZ_CLIENT
            logger().info(
                "[wb-render] cacheBlockComponentData configured id={} registered={} graphics={}",
                WorkbenchBlockId,
                found,
                workbenchBlockGraphics != nullptr
            );
#else
            logger().info("[wb-block] cacheBlockComponentData configured id={} registered={}", WorkbenchBlockId, found);
#endif
        }
    } catch (std::exception const& e) {
        logger().error("[wb-block] cacheBlockComponentData hook failed: {}", e.what());
    } catch (...) {
        logger().error("[wb-block] cacheBlockComponentData hook failed: unknown exception");
    }
}

#ifdef TACZ_CLIENT
LL_TYPE_STATIC_HOOK(
    InitWorkbenchBlockGraphicsHook,
    ll::memory::HookPriority::Normal,
    BlockGraphics,
    &BlockGraphics::initBlocks,
    void,
    ResourcePackManager& packManager,
    Experiments const&   experiments
) {
    origin(packManager, experiments);
    try {
        BlockGraphics::BlockDataValuesMap emptyDataValues;
        auto& gfx = BlockGraphics::registerBlockGraphics(
            emptyDataValues,
            HashedString{WorkbenchBlockId},
            BlockShape::BlockActorRendererOnly
        );
        gfx.mSoundType = std::string{"wood"};
        gfx.setTextureItem("planks", "planks", "planks", "planks", "planks", "planks");
        workbenchBlockGraphics = &gfx;
        configureWorkbenchBlockType();
        logger().info(
            "[wb-render] BlockGraphics::initBlocks registered {} shape=BlockActorRendererOnly sound=wood",
            WorkbenchBlockId
        );
    } catch (std::exception const& e) {
        logger().error("[wb-render] BlockGraphics::initBlocks failed: {}", e.what());
    } catch (...) {
        logger().error("[wb-render] BlockGraphics::initBlocks failed: unknown exception");
    }
}
#endif

LL_TYPE_STATIC_HOOK(
    CreateWorkbenchBlockActorHook,
    ll::memory::HookPriority::Normal,
    ll::memory::Hook,
    &VanillaBlockActorFactory::createBlockActor,
    std::shared_ptr<BlockActor>,
    BlockPos const&  pos,
    BlockType const& block
) {
    if (block.getTypeName() == WorkbenchBlockId) {
        try {
            auto actor = makeWorkbenchBlockActor(block, pos);
            static std::atomic<bool> loggedOnce{false};
            if (!loggedOnce.exchange(true)) {
                logger().info(
                    "[wb-actor] createBlockActor {} type={} at ({},{},{})",
                    WorkbenchBlockId,
                    static_cast<int>(block.getBlockEntityType()),
                    pos.x,
                    pos.y,
                    pos.z
                );
            }
            return actor;
        } catch (std::exception const& e) {
            logger().error("[wb-actor] createBlockActor failed: {}", e.what());
        } catch (...) {
            logger().error("[wb-actor] createBlockActor failed: unknown exception");
        }
    }
    return origin(pos, block);
}

LL_TYPE_STATIC_HOOK(
    LoadWorkbenchBlockActorHook,
    ll::memory::HookPriority::Normal,
    BlockActor,
    static_cast<LoadStaticFn>(&BlockActor::loadStatic),
    std::shared_ptr<BlockActor>,
    BlockType const&   block,
    BlockPos const&    pos,
    ILevel&            level,
    CompoundTag const& tag,
    DataLoadHelper&    dataLoadHelper
) {
    if (block.getTypeName() == WorkbenchBlockId) {
        try {
            auto actor = makeWorkbenchBlockActor(block, pos);
            actor->load(level, tag, dataLoadHelper);
            static std::atomic<bool> loggedOnce{false};
            if (!loggedOnce.exchange(true)) {
                logger().info(
                    "[wb-actor] loadStatic {} type={} at ({},{},{})",
                    WorkbenchBlockId,
                    static_cast<int>(block.getBlockEntityType()),
                    pos.x,
                    pos.y,
                    pos.z
                );
            }
            return actor;
        } catch (std::exception const& e) {
            logger().error("[wb-actor] loadStatic failed: {}", e.what());
        } catch (...) {
            logger().error("[wb-actor] loadStatic failed: unknown exception");
        }
    }
    return origin(block, pos, level, tag, dataLoadHelper);
}

void installHooks() {
    if (!loadResourcesHooked) loadResourcesHooked = LoadWorkbenchBlockDefHook::hook() == 0;
    if (!digestServerBlocksHooked) digestServerBlocksHooked = DigestWorkbenchServerBlocksHook::hook() == 0;
    if (!cacheBlockDataHooked) cacheBlockDataHooked = CacheWorkbenchBlockDataHook::hook() == 0;
    if (!createBlockActorHooked) createBlockActorHooked = CreateWorkbenchBlockActorHook::hook() == 0;
    if (!loadStaticBlockActorHooked) loadStaticBlockActorHooked = LoadWorkbenchBlockActorHook::hook() == 0;
#ifdef TACZ_CLIENT
    if (!initBlockGraphicsHooked) initBlockGraphicsHooked = InitWorkbenchBlockGraphicsHook::hook() == 0;
#endif
}

} // namespace

void load() {
    installHooks();
    logger().info(
        "[wb-block] load hooks loadResources={} digestServer={} cacheData={}",
        loadResourcesHooked,
        digestServerBlocksHooked,
        cacheBlockDataHooked
    );
#ifdef TACZ_CLIENT
    logger().info("[wb-render] load hook initBlockGraphics={}", initBlockGraphicsHooked);
#endif
    logger().info(
        "[wb-actor] load hooks createBlockActor={} loadStatic={}",
        createBlockActorHooked,
        loadStaticBlockActorHooked
    );
}

void enable() {
    installHooks();
}

void disable() {
#ifdef TACZ_CLIENT
    if (initBlockGraphicsHooked) {
        InitWorkbenchBlockGraphicsHook::unhook();
        initBlockGraphicsHooked = false;
    }
    workbenchBlockGraphics = nullptr;
#endif
    if (loadStaticBlockActorHooked) {
        LoadWorkbenchBlockActorHook::unhook();
        loadStaticBlockActorHooked = false;
    }
    if (createBlockActorHooked) {
        CreateWorkbenchBlockActorHook::unhook();
        createBlockActorHooked = false;
    }
    if (cacheBlockDataHooked) {
        CacheWorkbenchBlockDataHook::unhook();
        cacheBlockDataHooked = false;
    }
    if (digestServerBlocksHooked) {
        DigestWorkbenchServerBlocksHook::unhook();
        digestServerBlocksHooked = false;
    }
    if (loadResourcesHooked) {
        LoadWorkbenchBlockDefHook::unhook();
        loadResourcesHooked = false;
    }
}

} // namespace tacz::block::workbench
