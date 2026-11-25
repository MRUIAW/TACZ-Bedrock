# 枪械工作台纯 C++ 方块注册、BlockActor 与动态渲染 0.4.156

本模块移除静态 BP/RP 工作台方块资产（`gun_smith_table.json`、`gun_smith_table_foot/head.geo.json`、`gun_smith_table.png`、`terrain_texture.json`、`blocks.json`），改为在 C++ 层注册 `tacz:gun_smith_table`、绑定 `BlockShape::BlockActorRendererOnly` 与原生 `VanillaBlockActor`，并在客户端动态加载枪包 `display/blocks/*.json` 与对应 GeoModel/PNG/LabPBR，覆盖世界 BlockActor、第一人称/第三人称手持、掉落物、展示框及 128x128 CPU Z-Buffer 等轴测 GUI 图标。

## Hook 清单与升级核对表

| Hook ID | 源码文件 | 类和完整签名 | SDK/MC 版本 | 原声明 | 链接和安装 | CPU 阶段、线程和重入 | GPU | 所有权及恢复 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `LoadWorkbenchBlockDefHook` | `src/block/WorkbenchBlock.cpp` | `void BlockDefinitionGroup::loadResources(ResourcePackManager const&, Experiments const&, Bedrock::NonOwnerPointer<LinkedAssetValidator>)` | LL 26.60.9 / MC 1.26.60，`BlockDefinitionGroup.h:124-128` | `MCAPI`，`LL_TYPE_INSTANCE_HOOK`，Normal 优先级 | 双端 `missing=0`、`weak=0`，日志 `[wb-block] BlockDefinitionGroup::loadResources` | 行为包加载后执行，通过 `iteratePacks` + `PackLoadContext` 解析无几何体定义，分配 `mBlockID = mLastBlockId++` 并存入 `BlockDefinitionGroup::mBlockDefinitions`，由原版 `Level::_loadBlockDefinitions` / `Level::_initializeBlocks` / `ItemRegistry` / `generateServerBlockProperties` 完成注册与 S2C 下发 | 无 | 未进入世界即可加载，disable 卸载 hook | 异常捕获并记录错误日志，保留原生定义 |
| `DigestWorkbenchServerBlocksHook` | `src/block/WorkbenchBlock.cpp` | `void BlockDefinitionGroup::digestServerBlockProperties(std::vector<ServerBlockProperty> const&)` | LL 26.60.9 / MC 1.26.60，`BlockDefinitionGroup.h:106` | `MCAPI`，`LL_TYPE_INSTANCE_HOOK`，Normal 优先级 | 双端 `missing=0`、`weak=0` | 远端 BDS 客户端接收服务端方块属性后同步 `mBlockEntityType` 等标记 | 无 | 修改 `BlockTypeRegistry` 中已有属性，disable 卸载 | 异常捕获记录日志，不影响其他方块 |
| `CacheWorkbenchBlockDataHook` | `src/block/WorkbenchBlock.cpp` | `void BlockPalette::cacheBlockComponentData()` | LL 26.60.9 / MC 1.26.60，`BlockPalette.h:69` | `MCAPI`，`LL_TYPE_INSTANCE_HOOK`，Normal 优先级 | 双端 `missing=0`、`weak=0`，日志 `[wb-block]`/`[wb-render]` | 方块调色板缓存完成后配置 `mBlockEntityType = BlockActorType::DecoratedPot`、`mUseNewTessellation = false`、`mBlockGeometryComponent = nullptr`、`mIsOpaqueFullBlock = false` 及客户端 `ClientBlockData::mBlockGraphics` | 无 | 仅更新已注册 permutation，disable 卸载 | 异常捕获记录日志，保持 `origin()` 结果 |
| `InitWorkbenchBlockGraphicsHook` | `src/block/WorkbenchBlock.cpp` | `void BlockGraphics::initBlocks(ResourcePackManager&, Experiments const&)` | LL 26.60.9 / MC 1.26.60，`BlockGraphics.h:147` | `MCAPI`，`LL_TYPE_STATIC_HOOK`，Normal 优先级，仅 `TACZ_CLIENT` | client `missing=0`、`weak=0`，日志 `[wb-render] BlockGraphics::initBlocks` | 客户端块图形初始化后调用 `registerBlockGraphics(..., BlockShape::BlockActorRendererOnly)`，设置 `mSoundType = "wood"` 与 `setTextureItem("planks", ...)` 破坏粒子 | 无 | 指针在 `disable()` 清零并卸载 hook | 异常捕获记录日志 |
| `CreateWorkbenchBlockActorHook` | `src/block/WorkbenchBlock.cpp` | `std::shared_ptr<BlockActor> VanillaBlockActorFactory::createBlockActor(BlockPos const&, BlockType const&)` | LL 26.60.9 / MC 1.26.60，`VanillaBlockActorFactory.h:15` | `MCAPI`，`LL_TYPE_STATIC_HOOK`，Normal 优先级 | 双端 `missing=0`、`weak=0`，日志 `[wb-actor] createBlockActor` | 放置或新建方块实体时仅拦截 `tacz:gun_smith_table`，返回 `VanillaBlockActor(block.getBlockEntityType(), pos, BlockActorRendererId::DecoratedPot)` 并设 `AABB(pos-{1,0,1}, pos+{2,2,2})` | 无 | `shared_ptr` 交由区块管理，disable 卸载 | 异常时回退 `origin(pos, block)` |
| `LoadWorkbenchBlockActorHook` | `src/block/WorkbenchBlock.cpp` | `std::shared_ptr<BlockActor> BlockActor::loadStatic(BlockType const&, BlockPos const&, ILevel&, CompoundTag const&, DataLoadHelper&)` | LL 26.60.9 / MC 1.26.60，`BlockActor.h:141-147` | `MCAPI`，`LL_TYPE_STATIC_HOOK`，Normal 优先级 | 双端 `missing=0`、`weak=0`，日志 `[wb-actor] loadStatic` | 区块反序列化时仅拦截 `tacz:gun_smith_table`，构建同配置 `VanillaBlockActor` 并调用 `actor->load(level, tag, dataLoadHelper)` | 无 | `shared_ptr` 交由区块管理，disable 卸载 | 异常时回退 `origin(...)` |

## 关键设计说明

1. **`BlockActorType::DecoratedPot` 选型**：
   - `DataDriven`（62）对应 `DataDrivenBlockActor`，未继承 `IVanillaRenderBlockActorComponent` 且不走 `VanillaBlockActorFactory::createBlockActor`。
   - `BlockActorType::DecoratedPot`（53）在 `BlockActorFactory::getClassIdMap()` 中存在稳定映射（`"DecoratedPot"`），存档 `save()` 不会触发缺失 class-id 警告；同时在 `VanillaBlockActor` 上 `getContainer()` 返回 `nullptr`、`hasAlphaLayer()` 返回 `false`，且渲染通过 `BlockActorRendererId::DecoratedPot` 被区块渲染队列稳定调度并由 `WorkbenchRenderer::renderWorldBlockActor` 接管。
2. **工作台放置坐标修复（`WorkbenchCraft.h` + `Workbench.cpp`）**：
   - `PlayerPlacingBlockEvent::pos()` 为点击方块坐标而非落点坐标；通过 `canBeBuiltOver` 判定点击方块是否可替换，按 `workbenchFootPos` 计算真实 `footPos`，再对 `footPos` 与 `partner`（`footPos + footToHeadOffset(cardinal)`）统一做高度、区块加载与可替换校验。
3. **动态渲染与材质链路（`WorkbenchRender.h` + `WorkbenchRenderer.cpp`）**：
   - 世界 BlockActor 在 `tacz:part == 1` 时跳过绘制，在 `tacz:part == 0` 时按 `minecraft:cardinal_direction` 匹配 Java `GunSmithTableRenderer` 朝向并以 `ActorShaderManager::setupShaderParameters` 注入世界光亮度。
   - 材质按渲染管线选择 `mMatAlphaBlock`（Normal / UI PaperDoll）或 `MovingBlockActorRenderer::mBlockMaterials[RenderlayerAlphatest]`（Deferred / RTX / Arke），并自动加载 `_n` / `_normal` 与 `_s` / `_mer` LabPBR 伴随贴图。
   - GUI 槽位图标通过纯 CPU 正交 Z-Buffer 栅格化器离线光栅化为 128x128 RGBA 缓存上传渲染。
