# 瞄具镜片 D0 能力与符号调查（设计编号 0.4.84）

调查基线：TaCZ-Bedrock dev `0aba0fe`；LeviLamina 26.60.7；MC 1.26.60。本文仅记录只读调查，不新增 hook、不修改源码或版本。

## 1. 证据范围与验证方法

调查日期：2026-11-14。工作树从 dev `0aba0fe` 创建，路径 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/design-d0-survey`，分支 `design-d0-survey`；已用 `git worktree list` 核对，未创建到 F:/home。先提交骨架，后续各节 amend 同一提交。

路径约定（下文引用均为真实文件的 1-based 行号）：

- `S/` = `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc/`。
- `G/` = `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/data/`。
- `P/` = `G/resource_packs/vanilla/materials/`。
- `T/` = `C:/Users/MRUIAW/AppData/Local/Temp/opencode/`，调查脚本、实验对象和日志只放这里，不进入提交。
- 仓库相对路径均以本 worktree 为基准；原设计 `docs/SCOPE-LENS-DESIGN-0.4.84.md:225–249,317–330` 为问题清单，不把其中“未核实”重复当作不可用证据。
- 仓库源码短名：`GunRenderer.cpp`、`CameraBones.cpp` = `src-client/client/render/`；`ClientAim.cpp` = `src-client/client/gameplay/ClientAim.cpp`；`GunHud.cpp` = `src-client/client/ui/GunHud.cpp`。LL头路径不带S/时均位于该SDK的include/下。

| 标签 | 含义 | 不能推出 |
| --- | --- | --- |
| L | 本次独立 DLL 链接实验通过，或失败日志明确指出该引用未解析 | GPU 状态生效、渲染时序、三后端等价 |
| E | 导入库/导出表真实检查，未经链接验证 | 运行时函数存在性与语义 |
| H | 仅 SDK 声明/数据字段/原版材质定义 | 链接成功、资源实际已加载、可直接提交 |
| R | 基线项目已有调用/hook 的源码证据 | 本次新增候选已挂接、已实机验证 |

`S/_HeaderOutputPredefine.h:13–17` 中 MCAPI 是导入声明，MCNAPI 是带 unavailable 警告的相同导入声明；两者不是链接器结论。虚函数声明只证明可通过原生对象虚派发，不保证存在可取地址的实现 thunk。尤其纯虚 `ActorRenderer::render` 没有通用可 detour 的基类实现。

`symbol_missing.lua:4–17,62–74,123–147` 在链接前收集对象、依赖静态库、包库和系统库，以 `--no-fail --demangle --report=... @rsp` 扫描未解析引用；`--no-fail` 表示报告非零本身不终止构建，最终仍要看真实 linker 退出码。只读查看 merge-build 的现存 `symbol_missing.json:2–11` 为 missing=0、weak=0、plainObjects=50，不能拿它证明未引用的新候选可用。

LL 游戏符号不都放在 LeviLamina.lib：包 `manifest.txt:13–17` 指向 bedrockdata `v26.60.5-client.14/a895b9d8c9044a6fa8945598d8fd4e75`。`levibuildscript/0.6.2/445c639c2b844227ba2ad8fc0ee60f4c/rules/linkrule.lua:24–25,49–66,69–70` 根据对象引用和 bedrock_runtime_data 生成 bedrock_runtime_api.lib，链接后删除该临时库。因此单查 LeviLamina.lib 没有渲染函数，不能得出 LL 全部未导出的结论。后续实验须复用相同 prelink 数据链。

## 2. 渲染入口与符号清单

### 2.1 真实链接实验及可复查证据

独立目录 `T/d0-link-probe`；仅编译临时 `probe.cpp`，不编译整个项目、不安装 hook、不运行 DLL。引用使用 SDK 原声明的函数地址，由编译器生成符号；**没有手写修饰名，没有调用任何 MCNAPI 实现**。未解析候选从正向 TU 中移除后再次链接。每轮编译前执行 `Get-Process xmake,tacz-tests`；遇其他构建就推迟，该实验未进入 merge-build 或 feat-scope-window 构建目录。

| 项目 | 结果与证据 |
| --- | --- |
| 工具链 | clang-cl（E:/Programs/LLVM/bin），MSVC link/dumpbin 14.51.36252.0；依赖 include 从 SDK manifest 递归读取；未修改 SDK |
| prelink | SDK manifest 选择的 prelink v0.8.8/aa6988194f484f41a283d8f8c5dfea72；client bedrockdata v26.60.5-client.14/a895b9d8c9044a6fa8945598d8fd4e75；`T/d0-link-probe/prelink.log:1` 成功 |
| 全候选 client | **51 个地址引用；25 可解析、26 LNK2019**。`T/d0-link-probe/link.log` 最后一行 LNK1120=26；`symbol_missing.json` summary missing=26、weak=0。逐项表达式/结果为 `entries.json`、`results.json` |
| 正向 client | `positive.cpp` 仅保留 25 个可解析地址；`positive-link.log:1`，link 退出 **0**，产出 positive-tacz.dll；`positive-symbol_missing.json` missing=0。`positive-imports.txt:17–41` 是 DLL 实际 25 项 bedrock_runtime.dll 导入。未载入 DLL，故不证明运行时/GPU |
| server 靶方块 | `T/d0-link-probe-server`；server SDK e2a66964fc4e46b2828b57f414450eb6，bedrockdata v26.60.6-server.14/b2dde7d63392478989ea042a03371241；单独引用 `TargetBlock::$vftable`，`link.log:2–3` LNK2019 + LNK1120=1；symbol_missing missing=1 |
| 实验边界 | 这是 SDK 原声明的**地址可链接性**测试，不是生产 tacz 完整重建，不测试普通 ctor 的实际调用/析构语义，不测试 hook 安装、动态解析、线程、帧顺序或 GPU。最初 CRT/NOENTRY 调试轮的系统库错误已纠正；最终 mixed link 只剩上述 26 个游戏符号，正向 link=0 |

### 2.2 已链接可解析（L）：可调用链与可挂候选

下表签名在类作用域内；`API` 为 MCAPI。每项在正向 DLL 的 `positive-imports.txt:17–41` 中有对应导入。V 阶段按原设计第 4 节；D0/native 表示模板能力关卡，不把 depth-only 当 Java 模板完整替代。

| 类 / 精确声明或重载 | SDK 证据 | 用途 / 阶段 | 项目 typed hook / 调用先例 |
| --- | --- | --- | --- |
| mce::RenderMaterialGroup：`MCAPI static ::mce::RenderMaterialGroup& common();` | `S/client/renderer/RenderMaterialGroup.h:72` | 查 common 原版材质，V3/D0 | GunRenderer.cpp 材质取得；没有挂该函数 |
| 同类：`MCAPI static ::mce::RenderMaterialGroup& switchable();` | 同头 `:74` | 切换组实体材质，V3/D0 | 同上，非 hook |
| mce::MaterialPtr：`MCAPI void* $ctor(::mce::RenderMaterialGroupBase& group, ::HashedString const& name);`；`MCFOLD void $dtor();` | `S/deps/minecraft_renderer/renderer/MaterialPtr.h:34–36,44,52` | 现成材质句柄，V1–V5；本次验证 ctor/dtor thunk 地址；普通 ctor/dtor 已有调用 R | GunRenderer.cpp:564–605；非 hook |
| ItemInHandRenderer：`MCAPI void renderFirstPerson(::BaseActorRenderContext& renderContext, ::Matrix const& prevProj, ::ItemContextFlags itemFlags);` | `S/client/renderer/game/ItemInHandRenderer.h:275–276` | 自有枪体/镜片/分划提交与 CPU 捕获，V1–V5 | **已有** FirstPersonGunHook，GunRenderer.cpp:1294–1317；枪成功时会提前 return，不能仅在 origin 后捕获 |
| LevelRendererPlayer：`MCAPI float getFov(float a, bool enableVariableFOV) const;` | `S/client/renderer/game/LevelRendererPlayer.h:383` | 世界倍率，V1–V6 | **已有** ClientAim.cpp:110–112；无需新增 |
| 同类：`MCAPI void setupCamera(::mce::Camera& camera, float);` | 同头 `:405` | 当帧相机矩阵，V1–V6 | **已有** CameraBones.cpp:113–179 |
| 同类：`MCAPI void bobView(::Matrix& mv, float a);` | 同头 `:367` | 手部 bob/最终投影来源，V1–V3 | **已有** GunRenderer.cpp:1320–1346 |
| InGamePlayScreen：`MCAPI void $render(::ScreenContext& screenContext, ::FrameRenderObject const& renderObj);` | `S/client/gui/screens/InGamePlayScreen.h:81,181`；虚方法 + 导出 thunk | CPU render 作用域，V1–V6 | **已有** CameraBones.cpp:108–112；返回不证明 GPU 世界合成结束 |
| 同类：`MCAPI void $_renderLevelPrep(::ScreenContext& screenContext, ::LevelRenderer& levelRenderer, ::Actor& cameraEntity);` | 同头 `:119–120,219`；虚方法 + 导出 thunk | CPU 世界准备/身份，D0/V1–V6 | **已有** CameraBones.cpp:103–107 |
| 同类：`MCAPI void $_renderLevel(::ScreenContext& screenContext, ::FrameRenderObject const& renderObj);` | 同头 `:122,221`；虚方法 + 导出 thunk | 候选世界作用域边界，V5/V6 | 无同名 hook 先例；可按既有 $render 样式提案 |
| GameRenderer：`MCAPI void renderCurrentFrame(float a);` | `S/client/renderer/game/GameRenderer.h:149`；非虚 | 帧 ID/重载失效边界，D0/V5；不是已验证 overlay 前节点 | 未发现同名 hook |
| LevelRenderer：`MCAPI void renderLevel(::ScreenContext& screenContext, ::FrameRenderObject const& renderObj);` | `S/client/renderer/game/LevelRenderer.h:240`；非虚 | 世界提交范围，V5/V6；非最终颜色保证 | 未发现同名 hook |
| LevelRendererPlayer：`MCAPI void $queueRenderEntities(::LevelRenderPreRenderUpdateParameters const& levelRenderPreRenderUpdateParameters);` | `S/client/renderer/game/LevelRendererPlayer.h:310–312,536`；虚方法 + thunk | 实体排队范围，V6；不等于实体 draw 或 AFTER_PARTICLES | 未发现同名 hook |
| 同类：`MCAPI void $renderEntityEffects(::BaseActorRenderContext& renderContext);` | 同头 `:314,538`；虚方法 + thunk | 实体效果范围，V6；不证明所有粒子之后 | 未发现同名 hook |
| ActorRenderDispatcher：`MCAPI void render(::BaseActorRenderContext& entityRenderContext, ::Actor& entity, ::Vec3 const& cameraTargetPos, ::Vec3 const& pos, ::Vec2 const& rot, bool ignoreLighting);` | `S/client/renderer/actor/ActorRenderDispatcher.h:97–104`；非虚重载 | 可立即提出类型化 hook 的实体 CPU 作用域/热源身份，V6 | 无现成同名 hook；必须 static_cast 消除三参数重载 |
| 同类：`MCAPI ::std::shared_ptr<::ActorRenderer> _getRenderer(::Actor& actor) const;` | 同头 `:60` | 取得真实派生 renderer 供虚派发/类型检查，V6 | 无 hook 先例；取得 renderer 不等于捕获 draw |
| Tessellator：`MCAPI void begin(::Tessellator::DebugContextCallback debugContextCallback, ::mce::PrimitiveMode mode, int reservedVertices, bool buildFaceData);` | `S/client/renderer/Tessellator.h:92–97` | 自有几何构建 V1–V4；候选捕获只覆盖实际走此函数的路径 | GunRenderer 已用；无全局 hook |
| 同类：`MCAPI ::mce::Mesh end(::Tessellator::UploadMode uploadMode, ::std::string_view debugName, ::SupplementaryFieldAutoGenerationMode supplementaryFieldGenerationMode);` | 同头 `:105–108` | 上传/结束构建 V1–V4；并非稳定的所有实体最终顶点 API | 已有调用，无全局 hook |
| 同类：`MCAPI void vertex(float x, float y, float z);` | 同头 `:136` | 自有顶点 V1–V4；全局 hook 有极高逐顶点成本，不能默认采用 | 已有调用，无全局 hook |
| mce::TextureGroup：`MCAPI ::BedrockTexture& uploadTexture(::ResourceLocation const& resourceLocation, ::cg::ImageBuffer imageBuffer);` | `S/client/renderer/TextureGroup.h:167` | CPU 图像上传/遮罩贴图，V3/V4a；不是场景颜色复制 | 未挂该函数；不是 snapshot 退路 |
| mce::Mesh：`MCAPI void renderMesh(::mce::MeshContext& meshContext, ::mce::MaterialPtr const& materialPtr, ::std::variant<::std::monostate, ::mce::TexturePtr, ::mce::ClientTexture, ::mce::ServerTexture> const& texture, uint startOffset, uint count, ::OffscreenCaptureDescription const& offscreenCaptureDescription, ::mce::IndexBufferContainer const* overrideIndexBuffer) const;` | `S/deps/minecraft_renderer/renderer/Mesh.h:127–135` | 已有安全的单纹理几何提交，V1–V5 | GunRenderer.cpp:1291–1293 明确使用此类型；无全局 hook |
| 同类：`MCAPI void renderMesh(::mce::MeshContext& meshContext, ::mce::MaterialPtr const& materialPtr, ::gsl::span<::mce::ClientTexture const*> textures, uint startOffset, uint count, ::OffscreenCaptureDescription const& offscreenCaptureDescription, ::mce::IndexBufferContainer const* overrideIndexBuffer) const;` | 同头 `:137–145` | **多纹理重载已链接**，V5 可作为 scene+mask 采样提交候选；仍缺 scene/shader 来源 | 无同重载 hook；span 有类型，不需调用 _renderMesh 的不透明按值容器 |
| 同类：`MCAPI void renderMesh(::mce::MeshContext& meshContext, ::dragon::RenderMetadata const& renderMetadata, ::mce::MaterialPtr const& materialPtr, ::std::variant<::std::monostate, ::mce::TexturePtr, ::mce::ClientTexture, ::mce::ServerTexture> const& texture, uint startOffset, uint count, ::mce::IndexBufferContainer const* overrideIndexBuffer) const;` | 同头 `:147–155` | 显式 metadata 候选 V5/V6；不承诺 metadata 包含足够排序/RT状态 | 无同重载 hook |
| TargetBlock：`MCAPI static void** $vftable();` | `S/world/level/block/TargetBlock.h:72` | 非镜片；client 可解析，server 本次仍缺 | `src/native/BulletHole.h:14–21` 记录既有 server ID 退路，未修改 |

### 2.3 仅有头文件/虚派发或数据证据（H/R）

| 类、声明/字段 | 修饰与证据 | 能力 / 阶段 / hook 先例 |
| --- | --- | --- |
| RenderMaterialGroup：`virtual ::std::shared_ptr<::mce::RenderMaterialInfo> getMaterialInfo(::HashedString const& name);`、`virtual void clearMaterial(::HashedString const& name);` | `S/client/renderer/RenderMaterialGroup.h:45–47` | 原对象 virtual lookup/清共享材质；不用于创建新组/注册 PSO。对应 $getMaterialInfo 本次 LNK2019，不能直接 typed hook 虚函数 |
| RenderMaterial：`virtual void parseRuntimeStates(::Json::Value const& root);`、`virtual void parseShader(::Json::Value const& root);` | `S/deps/minecraft_renderer/renderer/RenderMaterial.h:62–64` | 原对象可虚派发，但修改共享材质不满足独立所有权；无 PSO重建证据，无 hook 先例 |
| ScreenContext：frameBufferObject、viewport、tessellator、frameBuilder | `S/client/gui/screens/ScreenContext.h:30–41` 数据成员，无 copy/clear/bind 方法 | 可观察当帧上下文，V1–V6；指针不等于可采样 attachment |
| mce::RenderContext：`MCNAPI void setViewportWithFullScissor(::mce::ViewportInfo const& viewportInfo);` | `S/deps/renderer/hal/interface/RenderContext.h:27`；LNK2019 | 只有矩形 viewport/scissor，不能挖孔；无 copy API |
| MeshContext：renderContext/camera/normalizedClipRegion/isDrawingUI/isDrawingFirstPersonObjects | `S/deps/minecraft_renderer/renderer/MeshContext.h:30–49` 数据 | 可验证提交标志，不能创建新 stage；已有渲染作用域使用 R |
| FrameBufferObject、FrameBufferObjectBase、FrameBufferBuilder::Packet、dragon::framerenderer::RenderContext、rendergraph::RenderContext | 对应 `S/deps/renderer/hal/interface/FrameBufferObject.h:7`、`hal/base/FrameBufferObjectBase.h:7`、`S/client/renderer/rendergraph/FrameBufferBuilder.h:15`、各 RenderContext.h:7 空占位 | 没有精确可申请的 copy/clear/attach 函数声明；V5 必须向 LL 申请接口补全，而非杜撰签名 |
| RenderTargetState::StencilOverride、ViewportInfo | `S/deps/renderer/RenderTargetState.h:15–40` 未类型化；`S/deps/renderer/ViewportInfo.h:11–14` 有 size/offset/minDepth/maxDepth | 只提供部分布局；不构成模板清理/状态恢复链 |
| BlendStateDescription.colorWriteMask / RenderState | `S/deps/core_graphics/interface/BlendStateDescription.h:18` 数据；`S/deps/core_graphics/enums/RenderState.h:10–18`明确列出DisableColorWrite/DisableDepthWrite/StencilWrite/EnableStencilTest | 状态描述有证据；不是PSO工厂/安全setter，不能直接写共享字段充作独立材质 |
| FrameBufferDescription / FrameBufferAttachmentDescription / dragon::rendering::RenderTargetTexture / dragon::frameobject::components::RenderTarget | `S/deps/renderer/hal/FrameBufferDescription.h:7`、同目录FrameBufferAttachmentDescription.h:7、`S/external/render_dragon/rendering/RenderTargetTexture.h:7`、frame_object/components/RenderTarget.h:7均空占位 | 已检查target相关头，无可验证的分配/attach/resolve/clear/bind链；不是“缺一个函数导出” |
| ClientTexture | `S/deps/minecraft_renderer/resources/ClientTexture.h:16–24,33–38`；资源指针 variant，ctor MCNAPI | 可以作为 Mesh 参数中的已有资源；不是 framebuffer snapshot 方法；没有 copyTexture/beginRenderTarget 声明 |
| TextureGroup：`virtual ::mce::TexturePtr getTexture(::ResourceLocation const&, bool, ::std::optional<uint>, ::cg::TextureSetLayerType);` | `S/client/renderer/TextureGroup.h:84–89`，getCachedImageOrLoadSync/Async `:124–126` 为 MCAPI（未另做链接） | 资源路径贴图/CPU缓存，不提供世界合成颜色。普通 ctor/其他上传重载未在本次全部验证 |
| FrameBuilder：createExternalTexture/updateExternalTexture/wrapExternalTexture | `S/deps/minecraft_renderer/framebuilder/FrameBuilder.h:257–271`，pure virtual | 外部资源包装，不主动取得当前颜色/depth；使用前需明确 nativeTexture来源、线程和销毁，V5；无 hook 先例 |
| FrameBuilder：`virtual ::dragon::materials::MaterialResourceManager* getMaterialResourceManager() = 0;`；`virtual ::mce::CheckedResourceService<::dragon::ResolvedMaterialResource>* getMaterialResourceService() = 0;` | 同头 `:339,355`；manager 自身 `S/external/render_dragon/materials/MaterialResourceManager.h:7` 空占位 | 能拿 manager 指针不代表有 shader/PSO工厂，D0/V5 |
| FrameBuilder：`virtual void custom(::std::function<void(::mce::framebuilder::bgfxbridge::EntityCreationContext const&)> const& insertCallback) = 0;`；`virtual void queuePreFrameTask(::std::function<void()> const& task) = 0;` | 同头 `:403–407` | entity insertion/帧前任务；不是“合成后镜片 pass”承诺，无先例 |
| FrameBuilder：`virtual ::mce::ClientResourcePointer<::dragon::ResolvedImageResource> readBackTexture(::cg::ImageDescription const& destinationImageDescription, ::std::string const& name) = 0;` | 同头 `:440–441` | **存在纹理 readback 虚入口**，但名字如何映射当前场景、CPU/GPU/延迟、返回资源处理与生命周期均未验证，不能判定实时 V5 已可做 |
| MinecraftUIRenderContext：drawImage(ClientTexture const&, vec2 const& position/size/uv/uvSize,bool)、flushImages(Color const&,float,HashedString const&) | `S/client/renderer/screen/MinecraftUIRenderContext.h:163–175` virtual；GunHud.cpp:230–242,647–668,784–790 现有调用/事件 | V3/V4a 图像绘制可用 R；本次未测 $thunk 链接，不新增 UI hook |
| 同类：`virtual void increaseStencilRef(); decreaseStencilRef(); resetStencilRef(); fillRectangleStencil(::RectangleArea const& rect);` | 同头 `:206–212`；scissor/clipping `:214–224` | 通过原对象调用 UI 模板可行 H，只有矩形填充，不能回溯修改世界/手部；virtual ≠ 已导出实现 |
| InGamePlayScreen：`virtual void _postLevelRender(::ScreenContext&, ::LevelRenderer&);`、`virtual void _renderItemInHand(::ScreenContext&, ::Player&);`、`virtual void _renderTransparentFirstPerson3DObjects(::ScreenContext&, ::LevelRenderer&);` | `S/client/gui/screens/InGamePlayScreen.h:126,140,142` | 有真实虚槽候选，V5；$thunk 均 LNK2019。虚槽替换需真实原对象、编译器确认槽位/派生覆盖和独立实现设计，本文没有可直接复制的“vtable hook 已通过”结论 |
| mce::RenderStage：`virtual void render(::ScreenContext&, ::FrameRenderObject const&);`、`virtual void postRender(::ScreenContext&);` | `S/client/renderer/RenderStage.h:43–45`；GameRenderer::mDirectOutputStage `game/GameRenderer.h:98` 数据 | 可能观察具体 stage，V5；stage身份/顺序未知，不能只挂基类断言覆盖派生；$postRender 已失败 |
| ActorRenderer：`virtual void render(::BaseActorRenderContext&, ::ActorRenderData&) = 0;`、`virtual void renderEffects(...)`、`renderLeash(...)`、`renderWaterHole(...)` | `S/client/renderer/actor/ActorRenderer.h:77–85`；render 为 pure virtual | V6 可通过具体 renderer 虚派发；基类 pure virtual 不是通用 hook目标；效果不代表主体。DataDrivenRenderer::render override 在 `actor/DataDrivenRenderer.h:57`，其 $render 未导出 |
| ShaderGroup、dragon::materials::Material / MaterialResourceManager | `S/client/renderer/ShaderGroup.h:7`、`S/external/render_dragon/materials/Material.h:7`、manager.h:7 空占位 | SDK 全树文件名搜索未发现 ShaderProgram.h 或可用 mce::Material.h；不伪造 shader 编译/PSO函数，V5 |
| OreUI::RenderDragonRenderingBackend：`virtual void CopyTextureToTexture(::renoir::Texture2DObject, ::renoir::Texture2DObject, ::renoir::UpdateBox, ::renoir::float2);`、CreatePipelineState/CreateDepthStencilTexture/ReadTexture/ExecuteRendering | `S/client/gui/oreui/rendering/RenderDragonRenderingBackend.h:212–215,262–287`；对应 $thunk 5 项均 LNK2019 | **确有 copy/PSO/depth 虚接口**，不能笼统称“SDK 完全没有 copy”。它属于 OreUI/renoir 对象域；PipelineState 是空占位（`S/external/gameface/renoir/PipelineState.h:7`），Texture2DObject/UpdateBox 仍是未类型化字段（各头 `:11,11–14`），场景 attachment 到 renoir对象的映射及 backend原对象取得未闭合；本次没有调用这些按值不完整类型 |

**虚函数与 hook 的必要区分**：`include/ll/api/memory/Hook.h:183–190` 明确让 `LL_TYPE_INSTANCE_HOOK` 拒绝直接虚函数成员指针，要求 `$` workaround。因此 `&ActorRenderer::render`、`&InGamePlayScreen::_postLevelRender` 不能原样交给这个宏。虚派发无需链接到 thunk，但 detour 安装需要真实实现地址；本调查只把已导出 thunk/非虚方法标为“可提出 typed hook 方案”，把未验证虚槽方案列为待研究。

## 3. 可复用原版材质

指定 `G/renderer/materials` 目录包含编译后的 `.material.bin` 和 `materials.index.json`，没有可直接读取状态的 `.material`。扩大只读搜索到同版本 `G/resource_packs/vanilla/materials` 后，找到了明文材质；**不能沿用“没有现成 depth-only/stencil 材质”的推断**。`P/common.json:1` 明确列出 shadows、ui、ui3D 等列表；`entity.material` 的加载仍需 switchable 组/资源包列表核对。

| MaterialPtr lookup 名称（不带 `:父材质`） | 原版定义、状态与顶点输入 | 用途与限制 | 证据等级 |
| --- | --- | --- | --- |
| `water_hole` | `P/shadows.material:116–128`；DisableColorWrite；未声明 DisableDepthWrite/DisableDepthTest；position/flat_white shader，仅 Position | 最直接的“无颜色、预期写深度”候选，非纹理 alpha 轮廓。默认深度写/比较状态仍要运行时 descriptor 和 GPU 验证；不能把未写出 DisableDepthWrite 当成已实测写深度 | H；lookup 链为 L，名字实际加载/有效句柄未实机验证 |
| `entity_dissolve_layer0` | `P/entity.material:863–865`；继承 entity→entity_static（`:77–81,5–58`），DisableColorWrite + TINTED_ALPHA_TEST；Position/Normal/UV0，及 skinning variants | 纹理型 depth-only 候选，但 tinted alpha-test 与普通 ocular ALPHA_TEST 不等价。不能当作任意贴图轮廓的完成方案 | H |
| `shadow_front` | `P/shadows.material:5–37`；StencilWrite/DisableColorWrite/DisableDepthWrite/EnableStencilTest；双面 ALWAYS/KEEP/KEEP/REPLACE，ref=0、read=255、write=1；Position | 可写 bit0=0；深度测试未禁用。固定低一位，既非 Java k 编号，也无 alpha-test | H |
| `shadow_back` | `P/shadows.material:41–75`；同上，InvertCulling，ref=1、write=1 | 可写 bit0=1；该位由原版阴影占用，不能直接征用。InvertCulling 是面剔除反转，**不是 stencil INVERT** | H |
| `shadow_overlay` | `P/shadows.material:79–112`；禁深度测试、混合；stencil Equal/ref1/read255/write0，Position+Color | 原版阴影乘色，不是通用镜内采样/枪体排除材质；原字段拼作 stencilPass，本文不修正其数据 | H |
| `ui_fill_stencil` | `P/ui.material:133–163` 继承 ui_base（`:5–50`）；禁颜色/深度写，禁深度测试；ALWAYS，三种结果都 REPLACE，stencilRefOverride=0；继承 mask=240；Position | UI 高四位模板填充候选，不保留 Java ocular 深度测试/纹理 alpha；不能控制早先 3D pass | H |
| `ui_item_glint_stencil` | `P/ui.material:258–282`；Equal/Replace，ref1、read240、write15 | 原版 UI 物品 glint 低四位用途；不是空闲模板编号 | H |
| `ui_item_unglint_stencil` | `P/ui.material:285–294`；继承上一项，禁颜色/深度写，ref0 | 清 UI item 对应编号候选，不能清当前 3D target 或证明恢复原状态 | H |
| `block_overlay` | `P/ui3D.material:5–57`；禁深度写，NotEqual/Keep/Keep/Replace，ref/read/write=2；Position/UV1/UV0、cutout shader、深度偏移 | 含模板的 3D selection 材质，但会输出颜色、占 bit1、深度偏移极大；不可直接当镜片模板 | H |
| `im_gui`、`ui_texture_and_color_blur_additive` | `P/ui.material:61–87`；显式移除 EnableStencilTest、DisableCulling，继承 ui_base 的 DisableDepthTest | V3 无深度分划的探索候选，但 UI 顶点/色域/混合及后端排序不保证适配武器；additive 改变颜色语义 | H |
| `entity_emissive_alpha` / `entity_emissive_layer_alpha_test` | `P/entity.material:348–353,370–374`；实体发光/alpha-test 变体 | V3 illuminated 候选，只能证明有原版定义；emissive 不自动等于 Java Unshaded，也不自动禁深度 | H |

全目录文本检索命中使用的是 `+states`、`frontFace/backFace`、`stencilRef/readMask/writeMask`、`depthFunc`，不是统一的 `StencilState/DepthState/ColorWrite` JSON 对象。没有找到可直接满足 Java **GREATER k→INVERT→EQUAL B→127>S** 全套状态的既有材质组合；不能从命名推断未展示的状态。`S/deps/core_graphics/enums/StencilOp.h:7` 与两种 `StencilFaceDescription.h:7` 仍为空类型，禁止猜布局补 INVERT。

**无新增 hook 的能力结论分两层**：已有 common/switchable + MaterialPtr 可以请求上述现成名字；现有 first-person + Mesh 已足以提出选用实验，不必先新增 hook。创建独立任意状态材质的链未闭合；这些原版材质在当前手部 RenderDragon target 的有效句柄、默认 depth-write、GPU PSO 消费和 deferred/RTX 行为均未验证。本调查不运行游戏或修改原版文件，故不将候选写成“可直接复用且已通过”。

## 4. 向 LeviLamina 申请的符号清单

以下内容可复制到 LL mcapi request issue；本文只准备清单，**没有发布 issue**。目标：LL 26.60.7 / client MC 1.26.60.05、server BDS 1.26.60.6。业务需要是自有枪械第一人称镜片模板/场景颜色后处理/热源 mask；不要求 LL 承诺这些低层符号单独就能完成效果。优先级 P0=阻塞严格模板/V5；P1=热源/时点或 UI可靠性；P2=可选研究/诊断。下列声明照抄头文件，保留当前 MCNAPI；申请后应由 LL 核实真实实现并改为可用 API。`L−` 表示本次真实 LNK2019，非只凭头文件标记。

### 4.1 独立材质与生命周期（全部 client L−）

| 类 | SDK 完整声明（类作用域） | 证据 | 用途 / 优先级 / 退路 |
| --- | --- | --- | --- |
| mce::RenderMaterial | `MCNAPI void* $ctor(::mce::RenderMaterial const& parent);` | `S/deps/minecraft_renderer/renderer/RenderMaterial.h:92`；业务 ctor 声明 `:76` | P0，D0/native/V3/V5，复制为自有材质再改状态；退路现成材质/CPU裁剪；复制是否连带独立 PSO 需 LL说明 |
| 同类 | `MCNAPI void* $ctor(::std::vector<::mce::TextureFormat> const& defaultRenderTargetFormats);` | 同头 `:90`；业务 ctor `:74` | P0，空白独立材质工厂研究，D0/V5；与 copy 路线二选一即可，不能只导出 ctor 不支持注册 |
| 同类 | `MCNAPI void $dtor();` | 同头 `:98` | P0，自有材质生命周期；退路不分配，不改共享对象 |
| 同类 | `MCNAPI void $parseRuntimeStates(::Json::Value const& root);` | 同头 `:106` | P0，depth/color/stencil 描述解析与 typed hook候选；现有原对象虚调用可作替代，但独立对象/PSO 链仍缺；不可对共享枪材质试改 |
| 同类 | `MCNAPI void $parseShader(::Json::Value const& root);` | 同头 `:108` | P0，V5 shader描述解析；单独导出不等于自有 shader二进制加载成功；退路保留 V3 |
| mce::RenderMaterialGroup | `MCNAPI bool loadList(::Bedrock::NonOwnerPointer<::mce::ShaderGroup> shaderGroup, ::ResourceLocation const& listPath, ::ResourcePackManager& resourcePacks, ::Bedrock::NotNullNonOwnerPtr<::ResourceLoadManager> resourceLoadManager, bool cleanReload);` | `S/client/renderer/RenderMaterialGroup.h:58–64` | P0，独立资源列表加载/注册候选，D0/V5；须 LL 明确 cleanReload作用域、线程、RenderDragon同步；退路只 lookup原版 |
| 同类 | `MCNAPI ::std::shared_ptr<::mce::RenderMaterialInfo> $getMaterialInfo(::HashedString const& name);` | 同头 `:88` | P2，可 detour 的材质查找实现；已有对象 `getMaterialInfo` 虚派发/MaterialPtr为可用退路，不是必需导出 |
| 同类 | `MCNAPI void reset();` | 同头 `:66` | P2，独立组重载研究；不能对 common/switchable 做全局 reset；退路原版资源重载驱动失效 |

上表验证的是 `$ctor/$dtor` thunk 地址。为正常 C++ RAII 使用，请 LL 同时核实业务声明 `MCNAPI explicit RenderMaterial(::std::vector<::mce::TextureFormat> const& defaultRenderTargetFormats);`、`MCNAPI RenderMaterial(::mce::RenderMaterial const& parent);` 与 `virtual ~RenderMaterial()`（同头 `:74,76,68`）的 ctor/dtor 链；本文未宣称其业务名已单独链接。`RenderMaterialGroup::_loadList/ctor` 也是 MCNAPI（同头 `:53–56,80`），本轮未测，现阶段不要求为了导出数量把它们全部放行。

### 4.2 帧阶段与实体 draw 捕获（全部 client L−）

| 类 | SDK 完整声明 | 证据 | 用途 / 优先级 / 退路 |
| --- | --- | --- | --- |
| InGamePlayScreen | `MCNAPI void $_postLevelRender(::ScreenContext& screenContext, ::LevelRenderer& levelRenderer);` | `S/client/gui/screens/InGamePlayScreen.h:225` | P1，V5 的世界/overlay边界研究；虚方法在 `:126`。不能仅凭名字承诺发生在手部之后；退路已导出 $_renderLevel / $render 作用域观察 |
| 同类 | `MCNAPI void $_renderItemInHand(::ScreenContext& screenContext, ::Player& player);` | 同头 `:241` | P1，V5 更外层手部作用域；退路现 first-person hook（已替换自有枪） |
| 同类 | `MCNAPI void $_renderTransparentFirstPerson3DObjects(::ScreenContext& screenContext, ::LevelRenderer& levelRenderer);` | 同头 `:239` | P1，透明第一人称收尾候选；退路已有 scope 捕获+保留无后处理，需 LL提供排序证据 |
| GameRenderer | `MCNAPI void createRenderGraph(::mce::RenderContext& renderContext, bool onResume);` | `S/client/renderer/game/GameRenderer.h:139` | P2，D0/V5图构建/重建观察；退路已有 renderCurrentFrame。只开放函数不能补全 RenderGraph 数据 |
| mce::RenderGraph | `MCNAPI void preRenderUpdate(::ScreenContext& screenContext);` | `S/client/renderer/RenderGraph.h:29` | P2，图更新观察；**不是**后合成 pass；退路已有渲染作用域 |
| mce::RenderStage | `MCNAPI void $postRender(::ScreenContext& screenContext);` | `S/client/renderer/RenderStage.h:69` | P2，V5具体 stage 候选；需验证派生覆盖，退路具体已导出阶段。基类实现 detour 不覆盖所有 override |
| ActorRenderDispatcher | `MCNAPI void render(::BaseActorRenderContext& entityRenderContext, ::Actor& entity, bool ignoreLighting);` | `S/client/renderer/actor/ActorRenderDispatcher.h:95` | P2，V6三参数分支；已有六参数 MCAPI可挂，先确认实际覆盖率再申请 |
| DataDrivenRenderer | `MCNAPI void $render(::BaseActorRenderContext& renderContext, ::ActorRenderData& actorRenderData);` | `S/client/renderer/actor/DataDrivenRenderer.h:119` | P1，V6数据驱动主体 draw作用域，不重复执行动画；退路六参数 dispatcher 只能标识实体，无法保证取得最终 skinning 顶点 |
| ActorRenderer | `MCNAPI void $renderEffects(::BaseActorRenderContext& renderContext, ::ActorRenderData& actorRenderData);` | `S/client/renderer/actor/ActorRenderer.h:227` | P2，V6效果分支覆盖；退路 LevelRendererPlayer::$renderEntityEffects（已链接），主体与效果分开验收 |
| Tessellator | `MCNAPI void setTessellateIntercept(::std::function<void(::Tessellator const&, ::mce::MaterialPtr const&, ::mce::TexturePtr const&)> callback);` | `S/client/renderer/Tessellator.h:117–119` | P1，V6实际走 tessellator 的 draw捕获；需说明 intercept的替换/共享所有权，不覆盖持久 mesh/GPU skinning；退路限定现有可用提交重载观察 |
| mce::Mesh | `MCNAPI ::gsl::span<uchar const> getRawData() const;` | `S/deps/minecraft_renderer/renderer/Mesh.h:115` | P1，V6 CPU几何可见性；退路 `mRawData`字段只读可观察（`:70`），但可能为空/原始而非变形后数据；不能以此保证最终顶点 |
| mce::RenderContext | `MCNAPI void setViewportWithFullScissor(::mce::ViewportInfo const& viewportInfo);` | `S/deps/renderer/hal/interface/RenderContext.h:27` | P2，RT/pass viewport切换；退路现活动 viewport；单纯矩形 scissor 不解决开窗 |

### 4.3 OreUI/renoir 后端候选（全部 client L−，仅研究分支）

真实类为 `OreUI::RenderDragonRenderingBackend`，文件 `S/client/gui/oreui/rendering/RenderDragonRenderingBackend.h`。以下接口确实存在，申请其可用性前必须同时申请相关类型完整布局、对象取得和场景映射；不把它们作为已经闭合的通用世界渲染 API。优先级统一 P2（可作为 LL 寻找更稳定桥接 API 的线索）；V5/V6 的稳定场景颜色/深度接口优先于强行借用 UI backend。

| 完整声明 | 行号 | 用途与退路 |
| --- | --- | --- |
| `MCNAPI void $CopyTextureToTexture(::renoir::Texture2DObject, ::renoir::Texture2DObject, ::renoir::UpdateBox, ::renoir::float2);` | `:391–396` | V5纹理复制线索；退路申请 FrameBuilder场景 snapshot服务，当前没有等价实现 |
| `MCNAPI bool $CreatePipelineState(::renoir::PipelineState const& state, ::renoir::PipelineStateObject object);` | `:341` | D0/V5 PSO创建线索；PipelineState仍空，导出函数不够；退路合法原版材质 |
| `MCNAPI bool $CreateDepthStencilTexture(::renoir::DepthStencilTextureObject object, ::renoir::DepthStencilTexture const& description);` | `:384–387` | D0/V5自有模板纹理线索；仍需创建/销毁/attach/排序全链；退路CPU窗口 |
| `MCNAPI bool $ReadTexture(::renoir::TextureObject, ::renoir::UpdateBox const&, void*);` | `:402` | 纹理读回调查；不能保证同帧GPU采样，禁止用CPU readback上传冒充高效snapshot；退路无V5 |
| `MCNAPI void $ExecuteRendering(::renoir::RendererBackend::BackendCommandsBuffer const* buffers, uint buffersCount, ::renoir::RendererBackend::ConstantBufferUpdateData const* cboUpdates, uint numCboUpdates);` | `:404–409` | UI命令执行/排序线索；与世界手部target关系未知；退路申请专门镜片 pass插入点 |

### 4.4 必须附带的 UI / server 已知缺符号

| 类 | SDK 完整声明 | 本次事实 | 用途 / 优先级 / 退路 |
| --- | --- | --- | --- |
| HoverTextRenderer | `MCNAPI bool $update(::IClientInstance& client, ::UIControl& owner, ::UIScene const& scene);` | `S/client/gui/controls/renderers/HoverTextRenderer.h:57`；client LNK2019，复现既有 unavailable 问题。virtual update 在 `:34`，不可直接交 typed hook宏 | P1，Shift提示框 dirtiness/静止时刷新；非镜片阶段。退路现 GunHud.cpp:543–577 的 $render/Font::$drawCached；缓存不重新 render 时不能保证刷新 |
| TargetBlock | `MCAPI static void** $vftable();` | `S/world/level/block/TargetBlock.h:72`；**已是MCAPI**；client正向DLL可解析，server 26.60.7真实 LNK2019（`T/d0-link-probe-server/link.log:2`）。不是把 MCNAPI改名的问题 | P1，server靶方块类型识别；用户已在向 LL申请，本文只补26.60.7证据。现 `src/native/BulletHole.h:14–21` ID退路保留；不恢复被搁置的 projectile回调 |

### 4.5 尚无精确函数声明的能力请求（不能伪造符号名）

| 请求 | SDK 已知证据 / 阻塞 | 阶段 / 优先级 | LL 需明确的契约 / 退路 |
| --- | --- | --- | --- |
| 补全 mce/dragon StencilFaceDescription、StencilOp/StencilMask 和安全状态工厂 | 两个 StencilFaceDescription.h:7 空类型；mce StencilOp.h:7、StencilMask.h:7 空枚举；depth descriptor含 masks/ref (`S/deps/renderer/hal/interface/DepthStencilStateDescription.h:16–26`) | D0/native/P0 | 类型化 ALWAYS/EQUAL/GREATER/REPLACE/INVERT、独立材质所有权与PSO重建；退路CPU裁剪 |
| 自有材质/shader注册到实际 RenderDragon PSO，并以明确顺序提交 | ShaderGroup/MaterialResourceManager空占位；RenderMaterialGroup loadList仅候选；Mesh三重载只证明提交入口 | D0/V3/V5/P0 | shader二进制格式/资源加载、排序键、flush/依赖屏障、三后端支持。不能要求 LL导出一个不存在于头里的“registerShader” |
| 当前3D target模板 attachment独占/保留、按位清理/恢复 | FrameBufferObject 空类型，RenderTargetState未完整类型化；原版UI高四位、shadow bit0、overlay bit1已占用 | native/P0 | 目标ID/格式/样本数、借用范围、保留已有模板、resize及后端切换。禁止全局清0 |
| 世界合成/手部后、screen overlays/UI前的 GPU 镜片 pass | 现有 CPU入口可挂，但没有执行图依赖证据；RenderStage只有抽象阶段头 | V5/P0 | 提供稳定回调或事件及对应 scene color/depth资源、帧和视图身份、曝光/分辨率映射；退路停在V3 |
| GPU scene-color snapshot与自有RT生命周期/可采样句柄 | FrameBuilder::readBackTexture/custom/wrapExternalTexture已存在但不闭合；CopyTextureTransaction.h:7为空；OreUI copy属于另一个对象域 | V5/P0 | 合成颜色的名字/handle、resource transition、复制/resolve、避免读写反馈、销毁线程与resize；退路无畸变/色差/夜视 |
| 实体实际draw几何/变形后mesh捕获和热源mask提交，借用scene depth | dispatcher六参数可挂，但主体draw/thunk缺失，Mesh原始数据不等于蒙皮后；世界depth接口未公开 | V6/P1 | 捕获动画/皮肤/附加层而不重跑render；热源筛选、遮挡、透明物、AFTER_PARTICLES等价顺序；退路停用热模式，不做穿墙假热成像 |

**申请顺序**：先让 LL 确认是否愿提供稳定的场景 pass/资源服务；其次确认独立材质工厂与shader链；再按最小闭环挑选上述具体符号。单独补齐26个 thunk 并不能自动提供GPU排序、scene资源和模板所有权。

## 5. 可挂入口、hook 方案与升级核对表

这里“可挂”只表示**准确声明+已解析的非虚实现/thunk+已有宏模式**，并不声称本次安装过 detour。全部代码只是文档提案；未新增任何源码/hook。用户已明确允许以后按需要新增 hook，主要关注升级成本；原设计“须另批”不是本调查静态查证的阻碍。实际实施应由主代理选最小集合，不需把所有候选一并挂上。

### 5.1 入口选择、拟放置文件与失效退路

| 类/入口（签名见2.2） | 方案与位置（新文件名仅为提案） | 失效退路 | 升级风险 / 核对重点 |
| --- | --- | --- | --- |
| 既有 renderFirstPerson | 在 `src-client/client/render/GunRenderer.cpp` **已有** FirstPersonGunHook/drawGun 成功路径捕获 CPU镜片几何、矩阵、材质身份；不新增第二个同入口 hook | 自有模型失败沿用既有 origin；禁用未完成光学，保留可用 V1–V3 | 高，渲染内部：BaseActorRenderContext/ItemContextFlags/提前return、手部目标、透视修正、后端提交路径 |
| 既有 getFov | `src-client/client/gameplay/ClientAim.cpp` 原 AimFovHook 保持与origin组合 | 倍率失效时退原版FOV并标明功能不可用；不能放大两次 | 中，签名较简单但 enableVariableFOV/相机语义可能变 |
| 既有 bobView/setupCamera/$_renderLevelPrep/$render | 原 GunRenderer.cpp/CameraBones.cpp 回调中分享当帧**值快照**，避免重复注册 | 换帧/视图/世界后丢弃 snapshot，原生矩阵恢复遵循现有RAII | 中高，虚 thunk导出与类布局可能变；已导出虚方法不等于稳定 ABI；相机作用域重入必须测 |
| GameRenderer::renderCurrentFrame | 拟 `src-client/client/render/ScopeLensPass.cpp`，只建立帧generation/重入 guard，origin 前后检查帧有效性 | 无帧身份则丢弃后处理；**不把origin后当镜片合成点** | 高，帧组织和异步 RenderDragon内部改动频繁 |
| InGamePlayScreen::$_renderLevel | 同拟文件，origin包围的CPU世界提交作用域，记录视图/ScreenContext标志/序号 | 回退已有 $render作用域；无GPU节点就不提交 V5 | 高，世界与手部调用顺序/overlay关系需新版本重新取证 |
| LevelRenderer::renderLevel | 同拟文件；与上一项二选一开始，记录世界提交完成的CPU边界 | 保留V3，不使用不明 target | 高；不能依赖“函数返回=GPU完成”；需要后端pass graph证据 |
| LevelRendererPlayer::$queueRenderEntities | 拟 `src-client/client/render/ScopeThermalCapture.cpp`，仅包围实体排队作用域，原调用恰好一次 | 不确定的队列/异步分支不捕获 | 高，可能跨worker/视图，排队不是render，不作 AFTER_PARTICLES替身 |
| LevelRendererPlayer::$renderEntityEffects | 同拟文件，观测实体效果提交范围并排除手部/UI | 停用该分支热源，不重复调用效果/动画 | 高，effects与particles排序可变；虚thunk覆盖范围需核对 |
| ActorRenderDispatcher::render六参数 | 同拟文件；`static_cast` 精确取址，用作用域关联 Actor与实际draw，origin一次；排除inventory/UI/第一人称自有枪/非热源 | 覆盖不全则明确限定实体或关闭热成像；不额外再render实体 | 中高；参数含位置/旋转，内部数据驱动renderer路径可切换；重载/多视图和线程local关联需核对 |
| ActorRenderDispatcher::_getRenderer | 通常直接调用即可；仅在确有必要研究派生renderer身份时再挂同拟文件 | 获取失败就不捕获该实体 | 中高；返回shared_ptr寿命/资源reload变化，禁止持有过帧裸指针 |
| Mesh::renderMesh 三个可链接重载 | 拟 `ScopeThermalCapture.cpp`，仅在已验证实体作用域内拦截**有类型参数**，保留原metadata/texture/offset/count。先核对三重载互相转发，防重复计数/捕获 | 未覆盖的draw不宣称热源完整；原draw始终继续。mRawData为空/GPU skinning时放弃CPU重放 | 很高，通用提交点/路径覆盖与GPU顶点变形；不转到不透明 `_renderMesh`（GunRenderer.cpp:1291–1293已说明ABI风险） |
| Tessellator::begin/end/vertex | 原自有几何无需hook。V6研究只在真实作用域内观测begin/end，可用类型声明；**不建议**全局逐vertex hook | 缓存mesh/未走tessellator路径明确跳过；不可说已捕获最终实体draw | 很高，逐顶点调用量与上传路径可变；即使能链接也不意味着应挂 |
| MaterialPtr/$ctor/$dtor、common/switchable、TextureGroup::uploadTexture | 作为可调用依赖使用；本任务没有需求挂工厂/资源全局钩子 | 查找失败不画新增pass；不得修改全局共享材质 | 中高：资源域/材质名/PSO映射、reload和所有权；不要为了观察扩大hook集合 |
| TargetBlock::$vftable（client） | 只是可调用工厂，非镜片hook目标；server仍缺 | 维持既有按ID判别 | gameplay类签名通常比渲染内部简单；但本例证实双端导出仍会不一致 |
| 纯虚ActorRenderer::render、未导出$_postLevelRender等 | **没有已验证 typed hook方案**；向LL申请thunk/稳定事件。另一个独立方案是基于真实对象的vtable实例替换，需要另查生命周期、虚槽、派生和并发契约 | 使用dispatcher/已有手部CPU作用域，V5/V6保持阻塞 | 很高；禁止硬编码槽号/把编译器虚调用stub当原生实现，禁止假设全局patch基类能覆盖所有override |

相比玩法函数，renderCurrentFrame/RenderGraph/PSO/资源事务更接近引擎内部，升级时签名、布局、任务线程和目标格式都可能变；虚函数只在语义上提供分派接口，其槽次序/override集合仍会变，不能称“虚函数 hook天然稳定”。可通过LL维护的稳定事件/服务把适配面收敛到LL；本项目保留精确头文件类型检查与按后端的可关闭feature gate。

### 5.2 类型化写法（文档示例，不编译、不安装）

以下只展示**已链接实现/thunk**的类型化形式；省略具体捕获逻辑和手动注册。宏定义 `include/ll/api/memory/Hook.h:326–345` 要求 `HookName::hook()/unhook()`，不是写宏就自动安装。现有同名 hook继续复用，新增提案不叠挂旧入口。

```cpp
// 拟 ScopeThermalCapture.cpp：重载选择由SDK原声明和编译器核对。
using ActorDraw = void (ActorRenderDispatcher::*)(
    BaseActorRenderContext&, Actor&, Vec3 const&, Vec3 const&, Vec2 const&, bool);
constexpr ActorDraw actorDraw =
    static_cast<ActorDraw>(&ActorRenderDispatcher::render);
LL_TYPE_INSTANCE_HOOK(ScopeActorDraw, ll::memory::HookPriority::Normal,
    ActorRenderDispatcher, actorDraw, void,
    BaseActorRenderContext& context, Actor& actor, Vec3 const& cameraTarget,
    Vec3 const& position, Vec2 const& rotation, bool ignoreLighting) {
    // 未来：RAII记录当帧/视图/实体作用域；不保留context/actor裸指针到UI帧。
    origin(context, actor, cameraTarget, position, rotation, ignoreLighting);
}

// 拟 ScopeLensPass.cpp：CPU作用域候选，尚非已验证GPU合成点。
LL_TYPE_INSTANCE_HOOK(ScopeLevelScope, ll::memory::HookPriority::Normal,
    InGamePlayScreen, &InGamePlayScreen::$_renderLevel, void,
    ScreenContext& screen, FrameRenderObject const& frame) {
    origin(screen, frame);
}
LL_TYPE_INSTANCE_HOOK(ScopeWorldScope, ll::memory::HookPriority::Normal,
    LevelRenderer, &LevelRenderer::renderLevel, void,
    ScreenContext& screen, FrameRenderObject const& frame) {
    origin(screen, frame);
}
LL_TYPE_INSTANCE_HOOK(ScopeFrameScope, ll::memory::HookPriority::Normal,
    GameRenderer, &GameRenderer::renderCurrentFrame, void, float alpha) {
    origin(alpha);
}

// 拟 ScopeThermalCapture.cpp：通过已导出的$thunk，不能去掉$。
LL_TYPE_INSTANCE_HOOK(ScopeEntityQueue, ll::memory::HookPriority::Normal,
    LevelRendererPlayer, &LevelRendererPlayer::$queueRenderEntities, void,
    LevelRenderPreRenderUpdateParameters const& parameters) {
    origin(parameters);
}
LL_TYPE_INSTANCE_HOOK(ScopeEntityEffects, ll::memory::HookPriority::Normal,
    LevelRendererPlayer, &LevelRendererPlayer::$renderEntityEffects, void,
    BaseActorRenderContext& context) {
    origin(context);
}

// 原始mesh提交的一个安全有类型重载；其他两重载必须各用2.2的精确签名。
using TextureVariant = std::variant<std::monostate, mce::TexturePtr,
    mce::ClientTexture, mce::ServerTexture>;
using MeshDraw = void (mce::Mesh::*)(mce::MeshContext&,
    mce::MaterialPtr const&, TextureVariant const&, uint, uint,
    OffscreenCaptureDescription const&, mce::IndexBufferContainer const*) const;
constexpr MeshDraw meshDraw = static_cast<MeshDraw>(&mce::Mesh::renderMesh);
LL_TYPE_INSTANCE_HOOK(ScopeMeshObserve, ll::memory::HookPriority::Normal,
    mce::Mesh, meshDraw, void, mce::MeshContext& context,
    mce::MaterialPtr const& material, TextureVariant const& texture,
    uint offset, uint count, OffscreenCaptureDescription const& capture,
    mce::IndexBufferContainer const* indices) {
    origin(context, material, texture, offset, count, capture, indices);
}
```

其余2.2的非虚函数，可用同一宏形式和原声明构造提案；static common/switchable 如真有需求应使用 `LL_TYPE_STATIC_HOOK` 而非 instance宏。实例 const限定由宏从identifier推导（Hook.h:160–178）；不能把getFov/getRenderer的const丢进一个手写不匹配签名。上述示例未做hook宏编译/运行验证，地址选择已在临时TU链接验证。

### 5.3 Hook清单与升级核对表模板

复制每个**实际选用**入口填一行；未选中的调查候选不计入产品hook数量。

| Hook ID | 源码文件/行 | 类+完整签名+重载选择 | SDK/MC版本及头SHA256 | 原声明MCAPI/虚/$thunk | 链接/安装结果 | CPU阶段/线程/重入 | GPU pass/target/格式/依赖 | 所有权及恢复 | 后端验收 | 升级动作/负责人 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 待填 | 待填 | 不写RVA/手写修饰名 | 待填 | 待填 | LNK/扫描/安装分别填 | 帧/视图/实体身份 | 禁写“函数名推断” | resize/reload/切世界 | 普通/deferred/RTX分别填 | 待填 | origin/关闭对应效果 |

| 升级检查 | 完成标准 |
| --- | --- |
| 类型/布局 | 新SDK原头比对签名、const、按值类型、重载、TypedStorage尺寸、虚方法覆盖；编译器static_assert核对成员指针类型，禁止延用旧槽号 |
| 双端导出 | 独立链接TU + prelink + symbol_missing；server/client分别确认；保存LNK日志。不要以“MCAPI”或旧版本构建成功替代 |
| 安装与覆盖 | hook返回码/卸载结果、计数与每帧实际调用验证；确认是否被inline/绕开/多重载转发；world/hand/UI/多视图互不串 |
| 帧图/资源 | 明确CPU callback与GPU排队不同；scene snapshot在HUD前、避免采样写同一RT；target格式/MSAA/depth方向、动态分辨率、HDR/曝光、barrier排序 |
| 状态寿命 | 独立材质/PSO、不修改共享原版；模板位所有权/保留/恢复；shader重载、resize、切后端、切世界、失败/异常路径全部释放 |
| 视觉/性能 | 普通/deferred/RTX × path0/path1 × ADS/hip/偏轴/开火/换弹；scene/world/分划同帧；热源不穿墙；记录CPU上传与GPU帧时，不能只看截图 |
| 回归/失效 | missing/安装失败/资源丢失时只关对应高级效果并继续origin或既有V1–V3；日志去重，升级阻塞有明确原因 |

## 6. 关键能力问题

### 6.1 不新增hook，能创建/选用只写深度或带模板材质吗？

| 子问题 | 结论 | 证据与边界 |
| --- | --- | --- |
| 查找一个原版“禁止颜色写入”的材质 | **能（地址链L；实际有效句柄H）** | common/switchable + MaterialPtr::$ctor/$dtor进入正向DLL，`T/d0-link-probe/positive-imports.txt:21,39–41`；`water_hole`定义明确DisableColorWrite（`P/shadows.material:116–128`），且在common列表中（`P/common.json:1`）。不需要新增hook就可在已有first-person实现中选择 |
| 它是否确实只写深度且适合ocular | **不确定，未实机** | water_hole未显式禁深度写，合理的depth-only候选；默认depthWriteMask、比较函数、目标深度存在性与后端PSO仍需验证。Position-only无alpha-test，不能复现纹理透明轮廓；entity_dissolve_layer0的TINTED_ALPHA_TEST也有差异 |
| 查找一个带stencil状态的材质 | **能（定义H，lookup链L）** | ui_fill_stencil、shadow_front/back、block_overlay精确状态见第3节；已存在bit占用，不能将它们直接拼成Java编号体系；shadow_back的InvertCulling不是stencil INVERT |
| 仅用本次已验证MCAPI创建自有任意depth/stencil材质并注册PSO | **不能给出可实施完整链（限定本次证据）** | 两个RenderMaterial::$ctor、$dtor、$parseRuntimeStates、loadList真实LNK2019；StencilFace/ShaderGroup/MaterialResourceManager为空；不存在已验证的clear/attach/排序/所有权全链。不是证明引擎不支持，也不是“新增hook被禁止” |
| 改已有共享descriptor或虚调用parseRuntimeStates能补齐吗 | **不能据此宣称能** | `S/deps/minecraft_renderer/renderer/RenderMaterial.h:38–49,62`只是字段和virtual方法；GPU可能已缓存PSO，多draw/异步消费会越过临时恢复。原版共享对象不等于自有实例 |

建议的下一次最小验证是：在已有first-person hook内只查询/记录`water_hole`等句柄与descriptor，不改共享状态；若实施depth-only实验，由主代理单独选范围并在普通后端验证有效的深度/颜色写入及失败恢复。它只验证a2退路，不把它标为Java stencil路线通过。用户已授权按需新增hook，但本D0仍只读。

### 6.2 能读取世界完成后的颜色缓冲吗？

**结论：不确定；已发现readback/copy候选，未找到已验证的同帧场景snapshot到镜片shader的完整链。**

| 入口 | 真正提供什么 | 缺的证据 |
| --- | --- | --- |
| ScreenContext.frameBufferObject / frameBuilder、MeshContext.renderContext | 数据成员/活动作用域（`S/client/gui/screens/ScreenContext.h:30–41`，MeshContext.h:30–49） | framebuffer类型空，不能读取attachment/调用不存在的copy；数据指针不等于颜色纹理 |
| FrameBuilder::readBackTexture(ImageDescription const&,string const&) | 原对象纯虚readback（FrameBuilder.h:440–441），无需外部$thunk即可虚派发 | 场景name、返回ResolvedImageResource读取方法、同步与延迟、是否最终合成颜色、是否可直接GPU采样；没有实机或链接式实现证据 |
| FrameBuilder::createExternalTexture/wrapExternalTexture | 包装已存在的nativeTexture（同头:257–271） | 它们不主动发现当前世界颜色；Windows场景资源所有权、barrier和销毁路径仍缺 |
| OreUI::RenderDragonRenderingBackend::CopyTextureToTexture/ReadTexture | 真实虚接口（头:269–280）；5个相关$thunk均LNK2019 | renoir对象与场景target映射、不完整按值类型、获取正确backend实例、执行时点、PSO/shader链。不能安全猜Texture2DObject/UpdateBox的字段 |
| TextureGroup::getCachedImageOrLoadSync / uploadTexture | 路径资源读/CPU图像上传，前者头文件MCAPI（TextureGroup.h:124–126），后者本次L成功（:167） | 不是帧缓冲snapshot；每帧readback再upload也不能在无证据下声称等价且高效 |
| ClientTexture + Mesh多纹理重载 | 已有纹理资源句柄可作为提交参数，多纹理重载已L成功（Mesh.h:137–145） | 只解决“得到scene+mask后如何传采样资源”这一环；没有scene来源和自有shader，不会自动得到畸变/色差 |

Java要求复制当前已合成颜色并避免读写同一纹理（原设计:58–63,295）；CPU渲染函数返回只意味着部分任务已提交，不能直接做GPU copy。scene-depth也没有从ScreenContext/FrameBufferObject可验证借用链；不得用mBackBufferDepthStencil之类数据指针直接跨后端拼接。

### 6.3 手部与UI之间有可挂时点吗？

**有可挂的CPU入口；精确“世界/手部完成、screen overlays前”的GPU时点仍不确定。**

| 候选 | 能/不能/不确定 | 证据 |
| --- | --- | --- |
| 既有ItemInHandRenderer::renderFirstPerson | **能**复用手部提交/镜片CPU捕获；**不确定**GPU合成是否已完成 | SDK:275–276、GunRenderer.cpp:1294–1317；本次L成功。自有枪drawGun成功会return，方案需进入其成功路径 |
| InGamePlayScreen::$_renderLevel / LevelRenderer::renderLevel / GameRenderer::renderCurrentFrame | **能**提出typed hook；**不确定**是否适合最终镜片pass | 2.2的精确声明+正向DLL导入:19–20,32；没有静态实现/帧图，不能根据名字猜手部与UI顺序 |
| InGamePlayScreen::_renderItemInHand/_renderTransparentFirstPerson3DObjects/_postLevelRender | **有虚函数候选**；**不能**直接用本次未导出$thunk安装typed hook | SDK同头:126,140,142对应thunk:225,239,241；LNK2019；hook宏拒绝直接virtual成员指针。可向LL申请thunk或稳定事件 |
| RenderStage::postRender、GameRenderer::mDirectOutputStage | **不确定** | RenderStage.h:45、GameRenderer.h:98数据；stage身份/override/排序未知，$postRender未导出 |
| AfterUIRenderEvent | **能**复用现事件画图；**不能据此**满足V5的HUD前scene采样要求 | GunHud.cpp:647–668,784–790为已有事件路径；事件名称/调用位置不提供世界颜色RT；放在UI之后可能采到HUD |

因此第一步应通过未来获准的有限观测记录上述CPU作用域与实际帧图/pass资源对应关系，或直接让LL提供稳定插入点。本文没有新增观测hook或运行游戏，不能给出“挂_postLevelRender后即可完成”的承诺。

### 6.4 热成像实体渲染哪些虚函数可挂？

SDK里的类名是 **ActorRenderDispatcher**，全树文件名未找到EntityRenderDispatcher。其render方法是**非虚**重载，六参数MCAPI本次L成功，三参数MCNAPI本次LNK2019；不要按Java类名杜撰Bedrock接口。

| 对象 | 结论 | 证据/限制 |
| --- | --- | --- |
| ActorRenderDispatcher::render六参数 | **能**提出类型化detour，关联Actor与CPU render作用域 | SDK actor/ActorRenderDispatcher.h:97–104；正向DLL导入:31。无本项目同名先例，宏模式有现成先例；不保证所有实体/所有后端走此入口 |
| ActorRenderer::render | **不能作为现成基类实现typed hook**；通过原对象虚派发**能** | ActorRenderer.h:77 pure virtual。具体派生的vtable槽理论可定位但未验证安装方案；再次调用render会重复动画/效果，不是Java的draw重放 |
| DataDrivenRenderer::render override | **有主体虚入口；当前typed thunk不能链接** | DataDrivenRenderer.h:57,119，本次$render LNK2019；LL申请P1。可用_getRenderer确认真实对象，但这不自动补导出 |
| ActorRenderer::renderEffects/renderLeash/renderWaterHole | **有虚入口；未验证虚槽hook**；$renderEffects确实LNK2019 | ActorRenderer.h:81–85,227；只代表附属效果，不捕获主体mesh；其余$thunk仅头文件，不在L清单冒称已测 |
| LevelRendererPlayer::$queueRenderEntities / $renderEntityEffects | **能**提出typed hook | SDK:536,538，正向DLL导入:17–18；是队列/效果范围，不是最终热源mask/AFTER_PARTICLES |
| Mesh::renderMesh三重载 / Tessellator::begin/end/vertex | **能**取址链接；完整最终draw捕获仍**不确定** | Mesh.h:127–155/Tessellator.h:92–108,136；缓存mesh/GPU skinning/数据驱动路径可能绕过CPU顶点。getRawData与setTessellateIntercept均LNK2019，mRawData字段即使可读也不证明存着最终蒙皮后几何 |

热源mask尚缺：明确热源分类（不把所有entity都当生物热源）、最终变形几何/原贴图alpha、场景depth可见性、mask RT/shader、world pass排序与遮挡。`ActorRenderData.h:26–37`包含Actor、UI标志、动画/Molang引用，说明身份/作用域有线索，不证明能够无副作用重放实际draw。缺mask时将场景灰度/上色只能算夜视风格，不能称Java热成像。

## 7. 对 V3–V6 的影响与建议顺序

| 阶段 | D0后的判断 | 下一步最小范围 | 不能提前宣称 |
| --- | --- | --- | --- |
| V3 原分划/sight | **已有几何提交/FOV/手部链可继续**；Mesh三重载、Tessellator与现有hooks已L确认；原版无深度/发光材质只有H候选 | 等feat-scope-window完成V1/V2后，由主代理接入完整division子树和原UV/illuminated；先ACOG，再sight与组合镜；no-depth与发光分别选材质验收 | 夜间Unshaded亮度、alpha轮廓、ring遮挡、全部48样例/全部后端已等价 |
| native模板路线 | 原版stencil材质确实存在，但Java编号/INVERT/清理保留/PSO顺序仍缺；D0 **尚未通过严格模板实施关卡** | 先向LL确认稳定接口；已有hook内可做非侵入句柄/descriptor观察，再计划独立小型GPU验证。depth-only只作为退路验证 | “没有任何现成材质”或“改几字节descriptor就完成Java模板” |
| V4 柔暗角 | CPU/UI贴图可以是限定近似；精确轮廓暗角需V5可采样mask/scene/shader链 | 对严格Java目标建议跳过V4a，避免固定椭圆长期留存；真实ocular轮廓mask可先做自有CPU数据准备，不能假报GPU通过 | UI矩形模板/一张灰环已实现真实任意轮廓、畸变/色差 |
| V5 实验NORMAL镜片 | **阻塞于GPU资源/时点/shader全链**；发现FrameBuilder readback、OreUI copy/PSO线索与已链接多纹理Mesh，是调查进展，不是可直接开工全效果的闭环 | 让LL提供后手部/overlay前pass与scene color/snapshot、独立RT/shader/PSO服务；普通后端先验证顺序与安全读写，再deferred/RTX；分划在光学后重放 | CPU render返回点就是合成结束；copy API存在便可同帧复制场景；无自有shader也可完成色差 |
| V6 夜视 | 复用V5的scene sampling/shader，不另需热源draw捕获 | V5正常后先验收GREEN/WHITE两模式、gain/noise与镜内限制 | 只用UI绿色矩形就等于Java夜视 |
| V6 热成像 | dispatcher六参数/实体queue/effects可做**后续捕获作用域**；主体数据驱动thunk、最终draw数据、maskRT与scene depth仍缺 | 夜视之后独立验证热源分类→实际draw捕获→有墙遮挡的mask→镜片映射；最后覆盖WHITE_HOT/BLACK_HOT/IRONBOW与三个默认热镜 | 能取Actor/renderer即已能重放最终draw；场景灰度/全实体上色就是热成像 |

建议顺序为 **V1/V2（并行代理）→V3原分划**；同时提交LL能力请求，优先稳定的pass/scene资源/材质接口，再挑必要thunk。LL能力闭合后先普通后端 native stencil小闭环，随后V5，再V6夜视，最后热成像。deferred/RTX每一阶段独立标记通过/阻塞，不把普通后端的PSO成功外推到其他后端。无需为了“按Java”额外引入第二相机/第二次世界渲染。

用户允许需要时新增hook，与当前D0“只读不新增hook”并不冲突：当前产出是可审阅入口清单，主代理后续可在用户既有授权范围内挑选和实现；LL未导出的符号向LL申请，不通过RVA/手写修饰名或调用MCNAPI绕过。升级成本的主要控制点是少量经过验证的入口、完整签名/资源契约、可关闭的高级效果、每版双端导出与三后端验收，不是完全不准新增hook。

## 8. 未决问题与验证边界

| 未决项 | 已查到什么 | 尚需证据 / 对结论的影响 |
| --- | --- | --- |
| 原版材质在手部是否真的可用 | 明文名称/继承/状态/common列表、lookup地址链 | 运行时MaterialPtr有效性、完整descriptor、实际PSO与target；depth-only/stencil候选仍H，不改共享原版 |
| 默认深度写/色写语义 | water_hole显式DisableColorWrite，无DisableDepthWrite | 默认depthWriteMask/比较/多RT color mask须实际观察；不能称已测试depth-only |
| 独立材质/shader所有权 | ctor/parse/loadList缺失已L−；manager空 | clone是否共享底层PSO、shader格式/加载、资源重载、销毁与线程；只导出ctor不够 |
| 模板位和target | 原版shadow bit0、block_overlay bit1、UI高四位/低位glint明文可见 | 每个后端/帧阶段是否同target、位的真实独占区间；不能认为剩余bit自动可用；保留/清理/恢复协议缺 |
| CPU/GPU阶段映射 | 多个CPU函数可链接；手部/UI现有作用域可复用 | 调用顺序、延后命令、异步worker、合成/overlay节点资源依赖；未读引擎实现、未用IDA、未运行观测hook |
| snapshot与场景depth | readBackTexture和OreUI CopyTextureToTexture候选；ScreenContext有frameBuffer指针 | 源资源handle/name、MSAA resolve、HDR曝光/色域、render scale/upscale、资源barrier、同帧与resize；不把CPU readback冒充GPU快照 |
| 热源draw覆盖率 | dispatcher六参数、queue/effects、Mesh三重载可链接；DataDrivenRenderer/renderEffects/intercept/rawData缺失已L− | 哪些renderer/层/缓存mesh/GPU蒙皮绕过入口，最终顶点与贴图alpha如何保存；热源类别与深度遮挡/透明物规则 |
| 虚槽hook | 真实virtual声明存在，宏明确要求$thunk | 未验证实例替换、生命周期、派生覆盖、并发、卸载；本文不提供硬编码槽号或“virtual当然能挂”的结论 |
| server TargetBlock | 本次26.60.7真实链接失败；client可链接 | 等LL修复server数据/导出；不修改现有ID退路、不启用已搁置的原生弹射物回调 |
| LL导出与实际运行 | 当前包prelink+真实链接已有正反证据 | 动态加载/地址绑定/安装成功和运行时语义没有验证；未部署/未载入实验DLL；不能用静态L标记替代实机 |

实验与交付留存（均在 `T/`，不进入仓库）：

- `d0_collect.py` / `d0-sdk-excerpts.txt`：只读SDK摘录；日志行号前保留原SDK行号。
- `d0_probe.py`：按SDK manifest依赖生成地址引用TU、prelink、mixed/positive DLL链接、symbol_missing和dumpbin；依赖遍历为 `scan`。复跑前仍应先检查其他构建进程。
- `d0-link-probe/{probe.cpp,positive.cpp,entries.json,results.json,compile.log,prelink.log,link.log,positive-link.log,positive-imports.txt,symbol_missing.json,positive-symbol_missing.json}`：最终client 51候选/25成功/26失败，正向DLL link=0、扫描missing=0/weak=0；反向扫描missing=26。
- `d0-link-probe-server/{probe.cpp,link.log,symbol_missing.json}`：server TargetBlock唯一引用LNK2019、扫描missing=1。server的空positive TU链接只作工具链自检，不是符号成功证据。
- 实验DLL只是地址引用测试工件，禁止部署为tacz产品DLL；其中不包含TaCZ实现。原始link输出使用本机代码页，英文LNK代码、C++声明和编译器产生的修饰名保存在日志；文档不把这些名字拿来做解析/调用。

只新增 `docs/SCOPE-LENS-D0-SURVEY-0.4.84.md`。未修改ROADMAP/CHANGELOG/版本或任何实现文件；未修改Java、SDK、枪包或存档；未碰feat-scope-window文件、hi3或任何IDA；未部署、启停游戏/BDS、push、合并dev。本次没有新增产品测试：文档内容以SDK/原版资源/既有源码、独立真实链接和字节/提交范围检查验证。编码要求为UTF-8无BOM、CRLF，最终字节检查与git diff检查由交付时记录。

最终交付核对：`T/d0_validate.py` 严格UTF-8解码/BOM/每个换行CRLF检查通过；`git diff --check HEAD~1 HEAD`通过；`git diff-tree`确认只新增本文；工作区clean；client正向DLL link=0且扫描missing=0/weak=0、反向26项、server TargetBlock反向1项。机器可读结果存 `T/d0-validation.json`，最终提交号写在该文件与交付报告中，避免在amend的文档正文里自引用提交号。
