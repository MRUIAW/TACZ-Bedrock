# LeviLamina 26.60.3：经典皮肤绑定 API 复核

**结论：仍不能开工接入真实皮肤。** 四个旧空类型已补全，不能继续把它们列作缺失布局；但 SDK 和可得 LL 源码尚未提供 `ThreadOwner` 的合法读取接口/契约、准确 local player 当前请求与独立皮肤资源的世代关联、以及纹理发布/资源撤回至 owning draw 的同步证明。保留默认 Steve/Alex、完整经典资格判断和更新中拒绝旧纹理；不新增 hook。

按下文 **12 个审计工作包**计数：**A=3、B=7、C=2**。A 是可编译、可链接的基础能力，不代表已能安全读取当前玩家皮肤；B 已有真实声明，但线程/发布/身份契约不足；C 是缺少读取接口或替代路线仍未开放。B 对 C 存在依赖，不能把数量相加理解为 12 个独立阻塞。

日期：**2026-11-07（执行环境日期）**；任务提供的 America/Los_Angeles 日期为 2026-11-06，原历史文档的日期不回写。基线 dev `3460455e9838049e8b970a145f02dd6db522a1f4`，分支 `skin-api-2660`，只改文档，不升版本。

## 1. 实际用的是哪份 SDK

本轮只读：

```text
C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include/mc
```

判定依据不是目录名：`port-2660/.xmake/windows/x64/cache/package` 的 client 配置、0.4.28 真实构建中 `SkinTextureSource.cpp` 的 include 路径、prelink 的 `LeviLamina.lib` 输入和真实 linker 命令全部指向 `e3a0a9d7…`。包 manifest 为 client / MD / x64 / 26.60.3，依赖 `bedrockdata v26.60.5-client.9`。可复查 [package-proof.txt](skin-26.60/package-proof.txt) 和 [provenance.json](skin-26.60/provenance.json)。未读取 `82fcbbb5…` 中的头文件，也未使用它作结论。

**主树缓存已过时**：主树 `.xmake` 为 26.51.9，`compile_commands.json` 为 26.51.7；本轮未重新配置或修改它们。项目 `xmake.lua:20` 已要求 26.60.3，移植构建证据来自上述独立 port worktree。本轮探针重新直接使用同一 e3a 包和当前 bedrockdata，不借旧 SDK 的探针结果。

LL 固定 tag `v26.60.3` 的完整 GitHub tree SHA 为 `61aecec283d0b3cc18e6ddf89ccd8f87ab4b56d3`，树未截断；实际读取 38 个源码文件，保存路径/哈希见 [ll-source.md](skin-26.60/ll-source.md) 和 [ll-source-tree.json](skin-26.60/ll-source-tree.json)。本机 41 个相关 SDK 头的原文行号/哈希见 [sdk-excerpts.md](skin-26.60/sdk-excerpts.md) 和 [sdk-inventory.json](skin-26.60/sdk-inventory.json)。以下行号均指实际安装头。

## 2. 目标与旧拒绝原因

[SKIN-0.4.24](SKIN-0.4.24.md) 的 Option A 是在 TACZ 现有经典手臂 cubes 上采样引擎当前 atlas，不等于原生 Persona/自定义 3D 手臂。要求准确 owning client 的 local player、full ID、同一个 serialized owner、subclient，以及当前资源世代一致；宽/细臂枚举与默认几何名一致；只接受 64/128 方形经典纹理，拒绝 Persona pieces、动画和自定义 geometry JSON。袖层取相同 atlas 的独立 UV 岛，不能据“方形图片”推定经典资格。

旧 9 条日志在 local `ThreadOwner` 未初始化/不同线程时已拒绝，尚未走到 registry，不能说成“游戏没有纹理”。旧静态证据说明引擎按 serialized full ID 为皮肤另建资源 entity，不能把 `ClientSkin` 当本地 Player 上必有的组件；`mValid` 可先于 GPU 上传变真，因此保留 `mIsDirty` 拒绝。它们是 **26.51 历史证据**，本轮没有读取游戏/用户日志或二进制，也没有把旧地址、排序或 ABI 当作 26.60 已验证事实。

`src-client/client/render/SkinTextureSource.cpp:79` 的 owner 门禁、`:152` 起的身份/registry/dirty/loading/texture gate 保持原样。原始源码中 `updateSkin` observer 只是全局失效观察，不是准确玩家的发布回调，TACZ 自有 mutex/revision 也不能锁住引擎 writer。

## 3. 逐项 A/B/C 表

“A 可用”仅限本行限定的动作和已有合法对象；不承诺对象来源或运行时访问窗口。字段读取没有需要申请的独立 MC 符号。链接证据详见第 5 节。

| # | 所需数据/动作 | 26.60.3 对应声明与状态 | 类别、边界 |
| --- | --- | --- | --- |
| 1 | CPU/GPU 纹理载体与通用纹理操作 | `Image.h:17–23` 有 format/尺寸/alpha/bytes；`SkinImage` 真实继承 Image；`ClientSkinInfoData.h:21` 的 `BedrockTexture`、`BedrockTextureData.h:16–20` 的 handle/尺寸/missing/load state 均真实；`TextureGroup.h:167` upload、`TexturePtr.h:35–41` ctor/dtor、Image::isEmpty 实际链接成功 | **A**。可描述图像、复制 typed handle、构造 texture ptr 和上传自有图像；这些通用函数不会替你找到当前玩家的 atlas。不要重新上传本地皮肤来绕开 owner/发布约束 |
| 2 | 经典袖层 UV/外扩几何 | `src/model/PlayerArms.cpp:11–20` 已有左右手/袖层 UV、宽细臂与 sleeve cube；袖层和基础层共 atlas，不存在需要额外取得的“袖层图片” | **A**。既有代码只读复核；不新增袖层 API 申请。带袖层皮肤的视觉验收仍待真正绑定 |
| 3 | 几何指针/名称的类型化描述 | `GeometryPtr.h:16` shared_ptr<GeometryInfo>；`GeometryInfo.h:17–18` mName/mPtr；`GeometryGroup.h:32–34` map/mutex/timestamp；`Geometry.h` 含 Node/Box/UV/mNodes，均真实 | **A**。字段引用探针链接成功；不是只有前置声明。现有对象的借用不需调用 GeometryPtr ctor/dtor，不建立新的 geometry cache |
| 4 | local player 的 full ID、宽细臂、完整经典资格 | `Player.h:403` unique_ptr<SerializedSkinRef>；`SerializedSkinRef.h:34` shared ThreadOwner；`SerializedSkinImpl.h:28–50` fullId/defaultGeometry/image/JSON/animation/pieces/arm/persona 全有；`ArmSizeType.h:8–9` Slim=0、Wide=1；`SkinInfoData.h:17–20` mesh/ref/alpha/dirty | **B**。字段存在且能编译；当前 owning draw 是否合法访问 owner、writer 是否排他仍不明，依赖 #11。LocalPlayer 继承 Player，没有新增能绕开 wrapper 的 current texture/arm getter |
| 5 | 当前玩家 → 正确独立 GPU 皮肤资源 | `ClientSkin.h:19–24` init/loading/refcount/resource entity/info/geometry owner；`ClientSkinInfoData` 有 subclient/skin/animated/cape/LOD/valid，继承 dirty；`ClientSkinSystem` 有 createOrUpdate/apply/name readiness/skin ID map | **B**。create/apply/readiness 可链接，但都是创建/修改/名字就绪入口，不是当前 actor 只读快照。full ID map 不自带请求世代证明，不能从全局表任取首个资源或当作 Player ECS lookup |
| 6 | 换肤请求、取消、A→B→A/账户/subclient 世代 | `SkinProcessingRequest.h:13–16` player UUID/ref/PlayFab/request ID；delegate `:49–61` subclient、三队列、remote appearances、last request map、计数/level/existence tracker；`:105–111` apply、`:137` remove-old | **B**。布局已补；apply/cancel 为 MCNAPI 且真实缺链；公开 virtual 查询可按 vtable 编译调用，显式 thunk 缺链。没有队列锁、owner 转交/发布语义；不得从基类指针猜 derived this，也不能把 remote appearance 认作当前本地显示状态 |
| 7 | 当前生效几何与 atlas/arm 一致 | group/info/ptr 真实；`GeometryGroup::mGeometryLock` 已声明；`Geometry::getNode` 是 MCNAPI、实际缺链；可描述 Node map | **B**。存在 mutex 不证明所有 native reader/writer 使用它，更不覆盖玩家身份、纹理或 ThreadOwner。只读已借对象也要有窗口/owner。Option A 不必复制任意原生几何，也不必申请 getNode 来开放自定义 3D |
| 8 | 上传完成到 owning first-person draw 的发布顺序 | `ClientSkinSystem.h:81` frameUpdate，`ClientSkinInfoData.h:71` updateSkin thunk，均可链接；`FrameUpdateContext.h:20–23` render/graphics/textureGroup/tessellator 真实，默认/copy 构造为禁用声明，基类仍空 | **B**。没有 acquire/read snapshot 接口或 writer join 契约。frameUpdate 是修改入口，不能自行调用它来“保证就绪”；after-frame hook 只是待审调查候选，单独不解决资格/身份 |
| 9 | reload/remove/shutdown/晚到完成的撤回与 draw 借用寿命 | `ClientSkinSystem.h:85–91` 生命周期入口可链接；delegate 有 entity removed/level destruction；资源 block 有 tracking validity 和资源成员 | **B**。handle shared owner 延寿不保证仍是当前世代，不等于线程安全。SDK 未证明这些修改和 draw 串行；已有 TACZ 世界/资源失效与每 draw 重新取资源不能代替 native 契约 |
| 10 | 从 ActorRenderData/动画上下文取得当前渲染皮肤 | `ActorRenderData.h:26–37` 有 actor/item/位置/animation/variables/CSS；`AnimationComponent` 有 RenderParams；ClientAnimationComponent 有 render controllers、骨骼和 prep 入口 | **B**。都不是空类；ActorRenderData 没有 current SerializedSkinRef/skin texture 字段。`RenderParams`/渲染控制器是表达式与模型渲染上下文，尚无已经证明可在现有 TACZ 窗口安全返回完整资格+GPU 资源的路径。不得把“原生也画手”推导为可随时读取它的私有数据 |
| 11 | ThreadOwner 合法只读访问、检查/线程转移语义 | `ThreadOwner.h:7–19` 只有 mObject/initialized/thread ID/check index，copy/default 禁用；`SerializedSkinRef` 公开 isValid/setters，没有 fullId/arm/image 等只读 getter | **C**。缺接口/契约，非缺 mObject 布局。共享指针复制、isValid、读 thread ID、同一个全局 update 线程都不授予跨线程许可；模板类需求走 LL 主仓 feature request |
| 12 | repository/marketplace 路径作为替代取图 | `SkinRepository`/`Skin`/`PersonaAppearance` 均有真实成员；`Skin.h:78–79` getSkinImage 为 MCNAPI、实际缺链；appearance 有 classic encoded image/custom arm/useClassic，delegate 有 remote lookup | **C**。现成替代路线未开放，也未证明仓库/远端 appearance 对应当前本地已发布皮肤。不能解锁市场内容或放宽资格。所需 API 永远不会下放是用户判断，本轮源码不能证明未来政策；不能反过来断言经典绑定技术上必需调用 marketplace API |

## 4. 依赖类型是否完整

| 类型 | 本次查到的实际内容 | 空占位/剩余限制 |
| --- | --- | --- |
| SerializedSkinRef / SerializedSkinImpl / ThreadOwner | shared owner、完整经典资格数据/CPU 图像、线程标记字段 | 均非空；wrapper 的合法 read/transfer 契约缺失，不能把字段开放当权限 |
| SkinInfoData / ClientSkinInfoData / ClientSkin | dirty/ref、subclient/纹理/LOD/valid、独立资源 owner/loading/refcount | client 真实；LL 源码 server 对应 SkinInfoData、ClientSkinSystem 等为空壳，不能申请成双端功能 |
| ArmSize / ArmSizeType | 前者是静态工具/表声明，后者有 Slim/Wide/Unknown | ArmSize 无实例数据不等于丢失 arm flag；getStringFromType/mInfoList 为 MCNAPI，本方案不需要，不申请 |
| PersonaAppearance | piece vector、unsupported、emote wheel、arm/custom arm、encoded/locked classic image、useClassic 等真实字段 | 方法多为 MCNAPI；encoded 图片不是当前 GPU 发布凭据，不需请求 Persona 商店操作 |
| GeometryPtr / GeometryInfo / GeometryGroup / Geometry | shared info、名字/unique Geometry、带 mutex 的 map、Node/Box/UV/texture size 等真实 | 某头内 forward declaration 可由真实定义补齐，非空占位；不据 TypedStorage 的容量猜完整 native ABI |
| SkinProcessingRequest / PersonaNetworkHandlerDelegate | 4 请求字段、真实 interface 继承、RemoteAppearance 和队列完整 | 缺方法导出和同步契约；序号不自动证明生效次序 |
| FrameUpdateContext / FrameUpdateContextBase | 派生类 4 字段真实；基类头原文 `class FrameUpdateContextBase {};` | **基类仍为空声明**；可能是合法空基类，也可能尚未还原，SDK 无说明。本轮不虚构缺失字段、不自行构造 context、不申请未知 ctor |
| mce::Image / mce::TextureGroup / BedrockTexture / TexturePtr / ClientTexture | 图像 bytes、group texture map/cache、bedrock 数据 owner、ptr owner/location、typed resource variant 均真实 | Image 的 LL 实现只说明容器行为；TexturePtr 默认 ctor 仍非可用入口，不能默认构造凑空值 |
| ResourcePointer / ResourceBlockTemplate | shared block、tracking block、unique resource；ResourcePointer::get 转调 block::get | block::get 仅声明，未在头内提供实现，本轮不调用、未验证其链接；只用既有 typed 字段描述，不作为 MCNAPI 申请（模板类） |
| ActorRenderData / Player / LocalPlayer / ClientAnimationComponent / RenderParams | actor/animation/render params、Player::mSkin、LocalPlayer 继承、控制器/骨骼数组均真实 | 不存在已核实的“从 ActorRenderData 直接获得当前玩家 skin snapshot”字段；持枪时 TACZ 已接管 draw，不能擅自恢复原生绘制 |

本次 clang-cl 静态断言实际通过：`sizeof(ClientSkin)=384`、`sizeof(ClientSkinInfoData)=328`、`sizeof(mce::Image)=48`、**`sizeof(mce::ClientTexture)=16`**，`GeometryPtr/GeometryInfo` 非空、FrameUpdateContextBase 为空。与 [PORT-26.60](PORT-26.60.md) 里注明来自 26.60.1 的 24 字节 ClientTexture 历史记录不同；不要复制旧 ABI 断言。本轮只证 SDK 编译布局，未验 native runtime 布局/offset，不改其他历史文档。

## 5. 真实编译与链接证据

独立探针只存在该 worktree 的 ignored `build/skin-audit/`；提交仅保留 [probes.md](skin-26.60/probes.md) 的代码块及文本证据。typed 直接调用/正常 virtual 调用，无 hook、RVA、函数指针强转、改 MCNAPI 宏或加载 DLL。使用 clang-cl 22、MSVC 14.51、x64/MD/C++20、LL_PLAT_C 和项目既有依赖，按现有 linkrule 运行 prelink v0.8.8，再真实 MSVC link。命令和退出码见 [probe-results.json](skin-26.60/probe-results.json)，复现脚本记录见 [reproduce.md](skin-26.60/reproduce.md)。

| 探针 TU | 实际覆盖 | compile / prelink / link | symbol_missing |
| --- | --- | --- | --- |
| api | frameUpdate、createOrUpdate、applySkinToPlayer、isAnySkinOfNameInitialized、tick/reload/remove/shutdown、ClientSkinInfoData::$updateSkin/$hasValidTexture、SerializedSkinRef::isValid/copy assignment/dtor、Image::isEmpty、ClientTexture typed copy、TexturePtr(BedrockTexture,location,layer)/dtor、TextureGroup::uploadTexture(location,ImageBuffer) | **0 / 0 / 0** | missing=0 |
| virtual | IClientInstance::getLocalPlayer/getClientSubId/getTextureGroup/getGeometryGroup；IPersonaNetworkHandlerDelegate::tryGetRemoteAppearance | **0 / 0 / 0** | missing=0；这是按真实 vtable 的调用，不代表命名 thunk 有导出 |
| fields | Player→serialized owner、arm/persona/pieces/animated/fullID/geometryName、CPU bytes、skin texture data、geometry info/geometry、actor/request/appearance arm/thread marker，以及上述 sizeof/empty 断言 | **0 / 0 / 0** | missing=0；仅类型化可编译，函数从未执行，不是合法 runtime read 的证明 |
| missing | delegate::_applyPlayerSkin / _removeOldSkinProcessRequests / $tryGetRemoteAppearance；Geometry::getNode；Skin::getSkinImage | **0 / 0 / 1120** | **5**，与 LNK2019 逐项相同 |

原始链接诊断经本机 GB18030 转 UTF-8 保存 [link-errors.txt](skin-26.60/link-errors.txt)，装饰名 ASCII 保持链接器原样；未从 symbol_missing 的无 import 前缀格式反推名称。现有 `symbol_missing.lua` 的语义（objects+实际依赖 libs+prelink lib、系统 libdir、`--no-fail --demangle`）用于四组检查，程序取自 port worktree，摘要见 `symbol_missing-*.json`。它的退出 0 不能替代真实 link 成功，missing TU 的 1120 是刻意保留的调查失败。

最初探针因未创建 prelink 输出目录、错误使用 scalar/shared_ptr 的 TypedStorage `.get()`、沿用旧 ClientTexture size 和 `/noentry` 下 CRT 链接设置失败；均只修改 ignored 探针后重新验证。最终四组全部 compile/prelink 成功，三组真实 link=0，missing 组只剩上述 5 个游戏符号；未把初轮结果算通过。未全量构建 tacz 或执行游戏/测试，因为没有功能变更。

**未引用/未调用的声明不宣称已验证链接**：例如 GeometryPtr 构造/析构、GeometryGroup 加载、ArmSize 工具、_processPersonaSkin、FrameUpdateContext 析构、ClientAnimationComponent 的新入口。只读字段借用不必为它们申请一整套 ctor/dtor 或写入方法。

## 6. 线程归属、发布时机与 26.51 差异

固定 tag 源码中 `ThreadOwner` 与本机一样只有字段；没有只读检查器、线程迁移实现或调用端注释。`ClientSkinSystem`、delegate 和 geometry 相关是生成头；本次完整 tree 按 Skin/Persona/FrameUpdate/ThreadOwner 搜索没有找到对应 native .cpp 实现。`src/mc/deps/core/image/Image.cpp` 是 LL 的图像工具实现，只证明 Image 数据操作，不能证明引擎皮肤生命周期。

| 已知证据 | 可以得出的结论 | 不能得出的结论 |
| --- | --- | --- |
| delegate 有 request ID / pending 队列 | 可表达 request 身份/取消候选 | request ID 的比较规则、哪个线程写、是否包含本地玩家换装、完成时旧请求是否必定被丢弃 |
| GeometryGroup 有 mutex，load API 参数名为 mainThreadCallback | 原生接口包含锁对象/回调 | 所有 writer 共用该锁；callback 在本项目 draw 前 join；与纹理发布原子一致 |
| frameUpdate 接受 render context，updateSkin 接受 CPU image | 两个不同操作阶段的入口已声明 | frameUpdate 返回即当前 local skin 可安全读取、CPU metadata 与 GPU atlas 同世代、晚到回调/卸载与 draw 排他 |
| mValid / initialized / LoadedBit / tracking validity | 有状态与有效性字段 | memory ordering、current request、current local player 或安全 borrowed lifetime |

与 26.51 的明确差异：GeometryPtr、request、delegate、FrameUpdateContext **从空变真实**；ClientSkin/Info 的 SDK size 从旧 352/296 变为 384/328，LOD profile hash 已有声明；本轮发现 ClientTexture 为 16。ThreadOwner 仍无读取契约；旧 owner 门禁失效原因没有被新增布局消除。袖层 UV 本来已实现，此轮没有新的“袖层 API 缺失”证据。

需 **待用户批准 IDA 调查** 才继续核实的点（本轮没有打开或查询 IDA，也没有重新反汇编）：

1. 26.60 原生 render 路径如何检查/使用 ThreadOwner、mThreadCheckIndex/未初始化标记的真实语义，以及 skin writer 排他/转交机制。
2. 本地换肤、delegate request/apply、Player::mSkin 和独立 skin resource 的关联/取消链，包含 A→B→A、账户、subclient、世界替换；核对候选 MCNAPI 在目标版本的真实存在性。
3. frameUpdate 的 owning 调用者与 ItemInHandRenderer draw 的排序/job join，metadata 与 color texture 的原子世代，geometry completion、reload/remove/shutdown/晚到回调的撤回顺序。
4. 空 FrameUpdateContextBase 是否确为空基类；最新 render params/geometry lookup 是否能在既有窗口提供已关联只读资源，而无需新增 hook。

## 7. LL 申请草稿与规则核对

已读 `docs/ITEMS-0.3.23` 至 `ITEMS-0.3.33` 的符号/ABI记录，申请准则以 [VALIDATION.md:28](VALIDATION.md) 的用户要求为准：只列需要的 MCNAPI、来自真实 LNK2019、逐个比对、client/双端准确、模板类走 LL 主仓、非模板缺布局才填 Classes、Justification 一句话。

以下是 **本地待审草稿，未提交**，不是功能实现或 hook 授权。保留最小 2 个 apply/cancel 候选用于后续 request provenance 调查；它们只会在用户改变调查范围后有用，**即使开放也不能单独实现无新增 hook 的绑定**。两条本地原始符号均已验证 MCNAPI 和缺链；目标游戏中实际函数存在性/调用语义仍为 **未验证**，必须先取得用户批准的只读 IDA 证据，才能按 VALIDATION 的第 3 条作为正式符号申请提交。正式申请内容单独保存在 [LL-REQUEST-DRAFT.md](skin-26.60/LL-REQUEST-DRAFT.md)。

| 候选 | Platform / 分类依据 | 当前本地证据等级 |
| --- | --- | --- |
| PersonaNetworkHandlerDelegate::_applyPlayerSkin | **Client**；v26.60.3 在 src-client 是完整类，src-server 同名为空类；MCNAPI | 声明与 LNK2019：确凿；native 存在性/线程：未验证 |
| PersonaNetworkHandlerDelegate::_removeOldSkinProcessRequests | **Client**；同上，MCNAPI | 声明与 LNK2019：确凿；取消与 GPU 世代排序：未验证 |

草稿 Symbols 的 **请求数=2、重复数=0、不在 link-errors.txt 数=0**，逐条核对见 [request-check.json](skin-26.60/request-check.json)。另外 3 个已实测缺链符号只作为排除证据：remote 命名 thunk 可用已声明 virtual 调用表达查询，但无 local/current 语义；getNode 非 Option A 必需且可借用已完整 Node map；Skin::getSkinImage 是 repository 替代，不解决资格/发布，故不申请。MCAPI 的 frameUpdate 等不重复申请。没有申请 market/Persona 解锁、图像下载、任何 setter 或构造链。

主仓 feature request 草稿见 [LL-FEATURE-DRAFT.md](skin-26.60/LL-FEATURE-DRAFT.md)：只请求还原真实 `Bedrock::Application::ThreadOwner<SerializedSkinImpl, 0>` 的只读访问/检查语义及已存在安全读取窗口说明，不虚构新 accessor，不提供手写装饰名，不将模板类放入 mcapi-requests。非模板的四个旧缺失类型已补全，Classes 不再列它们；FrameUpdateContextBase 没有已知缺字段证据，当前也不申请布局。

## 8. 风险与下一步

当前无已证实的无新增 hook 最小实现方案。最小后续条件是：拿到合法且完整的 local serialized 只读窗口，以及同世代已发布纹理/几何的明确关联和借用期限，再在现有 owning draw 内做一次 typed 借用，沿用资格/dirty/loading/handle/world/subclient 检查，绘制后释放，失败继续默认。不能用 CPU 图像、repository 缓存、global ID map、copy shared_ptr 或人工调用 frameUpdate 代替这些条件。

风险集中在 metadata/GPU 世代错配、跨线程容器竞争、A→B→A 旧完成复活、subclient/账户/世界混用和 resource unload。袖层可见性/UV 与 normal/deferred/RTX 验收属于绑定打通后的实机工作，本轮不会把旧默认手臂验收算作真实皮肤验收。

如用户未来允许 hook，**仅有下列调查候选清单，无一获得本次授权**：

| 候选 | 用途 / 前置条件 |
| --- | --- |
| ClientSkinSystem::frameUpdate(FrameUpdateContext&, IClientInstance&) 返回后 | 调查 GPU 发布窗口；已可链接，但必须先证明 owning draw 顺序及 native writer 排他，单 hook 不够 |
| PersonaNetworkHandlerDelegate::_applyPlayerSkin | 调查 UUID/request/subclient 到 applied ref 的绑定；缺链，先核实 native 存在性和接口可开放性 |
| PersonaNetworkHandlerDelegate::_removeOldSkinProcessRequests | 仅在静态证据证明需要观察取消才能识别旧完成时考虑；缺链；不能直接调用它干预用户换肤 |

reload/remove/shutdown 不自动追加 hook；先利用既有失效链并调查它们是否充分。_processPersonaSkin、市场/仓库入口和原生手臂 D2 不在经典 Option A 的最小 hook 清单里。

用户可决定继续等 API，或另行批准上列 **只读 IDA 范围**；本轮不需要为已授权的文档工作追加确认。没有功能代码、hook、RVA、部署、游戏/BDS 启停、push、merge、hi3/存档访问；主树内容与其未提交状态未改。文档 UTF-8 无 BOM、CRLF；仅一次文档提交，提交信息 `docs: audit classic skin API on LL 26.60.3`。
