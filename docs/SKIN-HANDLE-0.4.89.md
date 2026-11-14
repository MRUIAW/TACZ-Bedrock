# 0.4.89 皮肤颜色句柄：texture-no-handle 分步诊断

状态：颜色句柄诊断与持枪性能修复已实现，本轮双端构建、926 用例及独立分配检查全部通过；**FPS 目标与真实皮肤绑定均待实机**。2026-11-15，基线 dev/a51b5d8，独立分支 feat-skin-handle。初始计划 77a5527，性能追加计划 09d407f；用户授权解冻 f194bcf，本轮冻结于 0860108。417 个源码文件哈希与冻结记录一致；构建后仅更新文档。旧诊断产物的 920 用例和哈希已由本轮记录替代。

## 证据与结论

| 项目 | 证据等级 | 结论 |
| --- | --- | --- |
| customslim、64×64，persona=false、images/pieces/animation 全空；geometry/mutable 为 type=7 size=2；relaxed allowed=true、strict allowed=false | 用户提供 2026-11-15 客户端日志摘要 | 0.4.87 的限定 JSON 放宽已实机生效；本轮不改放宽、尺寸或几何名粗细规则 |
| candidate/selected=true、slim=true，source=default reason=texture-no-handle；VQ/SEH=0，无崩溃 | 用户提供实机日志摘要 | 选择已到纹理阶段；旧日志没有具体 handle 分支，无法判定哪一项为 false |
| ArmSkinRules.h:49–53 的拒绝顺序 | 源码确定 | texture-no-handle 之前 valid、!dirty、!missing、loaded 均通过。不能把它解释为 LoadedBit 尚未设置 |
| SkinTextureSource.cpp:221、:415 | 源码确定 | 直接读 info 的颜色 BedrockTextureData；本轮改为失败缓存 500ms，成功条目每 draw 复验 native 状态 |
| GPU 资源可能晚于 LoadedBit 发布，或 tracker/layout 与 SDK 不符 | 推断，待实机 | 这些都能造成 LoadedBit=true 但 handle 检查失败；现有材料不能选择其中一个作为根因 |
| 偶尔 skin-update-not-observed、observations=4、candidateGeneration=0 | 用户提供实机日志摘要 | 本地 owner/fullId 未找到唯一已观察项；没有到 handle 路径。全局 observations 也可能属于其它皮肤，不能认为必然含本地项 |

因此本轮交付精确拒绝步骤和验证记录，**保留安全门禁，不擅自换读取入口或宣称修复**。若新日志证明是暂时未发布，500ms 限频重试会自动继续；若稳定失败则根据对应层向 LL 核对布局/语义。

## 实际读取路径

下表 S=src-client/client/render/SkinTextureSource.cpp，SDK 根 K=C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc。

| 步骤 | 文件:行 | 源码确定 |
| --- | --- | --- |
| 本地匹配 | S:475 | 同 owner/control、fullId、几何名、尺寸、subclient；update/render 线程、revision、生命周期和双 hook 门禁仍保留 |
| 颜色 data | S:435；K/client/persona/ClientSkinInfoData.h:21；K/deps/minecraft_renderer/renderer/BedrockTexture.h:25 | mSkinTexture 是内嵌 BedrockTexture；mBedrockTextureData 是颜色 data，未读 MERS/Normal |
| 描述与加载 | S:443；K/deps/minecraft_renderer/renderer/BedrockTextureData.h:16；TextureLoadState.h:9 | retain data，保护读取 WxH、missing、load 位，CPU/GPU 尺寸一致；LoadedBit=2。不调用 isLoaded/hasLoaded |
| 外层 block | S:221；K/external/render_dragon/resources/ResourceBlockTemplate.h:43 | ClientTexture 的 shared ResourceBlock，验证 shared ABI、页和复制前后身份；读取 tracker mIsValid==1、mResource 指针 |
| variant | S:202；K/deps/minecraft_renderer/resources/ClientTexture.h:16 | 只接受 mce::Texture 或 dragon resolved pointer；monostate/valueless 不通过；SEH 叶函数只检查类型，不复制内部纹理 |
| resolved | S:249；K/external/render_dragon/resources/ResourceBlockTemplate.h:56 | resolved 分支另保留 inner block，检查其 tracker 与资源指针非空。直接纹理分支无此层 |
| typed copy | S:267 | 保护复制 ClientTexture，核对复制身份与已保留 block 一致；仅当所有规则通过才用于当次 draw |
| 同步绘制 | src-client/client/render/PlayerArms.cpp:262、:319 | 每次 draw 调 findRenderSkinTexture，再将拥有型 ClientTexture 交给已有 renderMesh；无上一帧 native 纹理缓存 |

## SDK 与参考实现核对

| 对照 | 精确声明/位置 | 结果与限制 |
| --- | --- | --- |
| ClientSkin | K/client/components/ClientSkin.h:19–24 | 只有 initialized/loadingGeometry/refCount/entity/info/geometryGroup；没有用户举例中的 mTextures，不能照搬其它版本 |
| TexturePtr | K/deps/minecraft_renderer/renderer/TexturePtr.h:22、:35 | shared const BedrockTextureData + ResourceLocation；构造 `MCAPI TexturePtr(BedrockTexture const&, ResourceLocation const&, cg::TextureSetLayerType)`，需要 location；当前颜色路径已有直接 data，不能凭 fullId 猜资源路径 |
| TextureGroup | K/client/renderer/TextureGroup.h:84、:128 | 虚 `mce::TexturePtr getTexture(ResourceLocation const&, bool const, std::optional<uint>, cg::TextureSetLayerType const)`；`MCAPI bool isLoaded(ResourceLocation const&, bool, cg::TextureSetLayerType) const`。均依赖可靠 ResourceLocation，不能用来证明当前皮肤颜色发布 |
| ClientSkinInfoData | K/client/persona/ClientSkinInfoData.h:41、:73 | 虚 `bool hasValidTexture()` / `MCAPI bool $hasValidTexture()`；本轮不新增调用，声明本身不能解释完整的 GPU 发布契约 |
| tracker | K/deps/core/checked_resource_service/PerFrameHandleTracker.h:15–22；K/external/render_dragon/resources/ResourcePointer.h:19–23 | Validate 返回 checkResult 与 mIsValid；SDK isValid 取 tuple 第 0 项，且 Validate 可能修改 mCheckCount。本版继续读取 mIsValid，不调用该推断实现、也不把计数当作实际 GPU 有效性 |
| resolved 内部 | K/external/render_dragon/resources/ResolvedTextureResource.h:7 | 类仅公开空 MemoryTracker，没有 GPU handle/getter；不能检查 bgfxHandleValid，日志标为 unavailable |
| Playback-26.50 | _reference/Playback-26.50/src/playback/visuals/ReplayFirstPersonHandHooks.cpp:450、:468；全 src 搜索 ClientTexture/BedrockTexture/TexturePtr/hasLoaded/isLoaded | 复用原版绘制并替换手部玩家；未找到直接提取颜色句柄示例，不能证明 TACZ block 读取正确 |
| LeviLamina-26.60.0 | _reference/LeviLamina-26.60.0/src/mc/external/render_dragon/resources/ResourceBlockTemplate.h:43、:78；deps/core/checked_resource_service/PerFrameHandleTracker.h:15 | 资源布局和 tracker 模板与安装 SDK 一致；未找到 native get()/reset() 的实现，故不能用参考声明证明当前游戏 ABI 或发布顺序 |

没有新增原生 API、MCNAPI、hook、RVA、手写修饰名或网络包；未使用 IDA。

## 新诊断与重试

| 日志字段 | 含义 |
| --- | --- |
| handle=[step=...] | 纯规则按读取顺序报告首个未完成步骤；ready 只表示本版检查通过 |
| attempted / textureObjectPresent / dataRetained | 是否到达颜色读取、颜色 data object 是否存在、shared data 获取是否成功 |
| descriptorValid / loadRaw / loaded / missing | WxH 合规并匹配、原始 load 位、LoadedBit、missing；descriptorValid 不代表完整 GPU descriptor 已验证 |
| outerHeaderRead / outerBlockPresent / outerBlockRetained | 外层 shared header 是否读取成功、双指针非空、受保护 retain 成功 |
| outerTrackerRead / outerTrackerRaw | 是否成功读 tracker；原始值 1 才通过，255 表示未成功读；0 不绕过 |
| resourcePointerRead / resourcePresent / resourceReadable | 外层 resource 指针是否读到、非空、整个 variant 页是否可读 |
| variantRead / resourceKind | 受保护类型检查成功；unchecked/monostate/mce-texture/dragon-resolved/invalid |
| resolvedHeaderRead / resolvedBlockPresent / resolvedBlockRetained / resolvedTrackerRead / resolvedTrackerRaw / resolvedResourceRead / resolvedResourcePresent | resolved 分支的对应检查；direct 分支未到达，布尔 false 不等于该纹理失败，以 step 和 kind 为准 |
| copySucceeded / copyIdentityMatches / handleConstructed | native typed copy、shared 身份一致和当次 handle 结果 |
| retry=failure-500ms-or-invalidation | 同一身份/revision 的暂时失败最多每 500ms 重评估；观察器或生命周期变更可立即触发；布局/AV 等保护错误仍按既有 fail-close 关闭绑定 |
| bgfxHandleValid=unavailable | 未读取未公开的底层 GPU handle，不把资源指针非空冒充 GPU 验证 |

全部新字段进入已有状态去重 key，自动日志最多每两秒一条；显式 `/taczskin diag` 立即输出最近 draw 快照，并允许 30 秒内最多 16 次变化（`diag N` 为 0–64）。不缓存 native 句柄用于诊断，仅存格式化文本；clear/strict/disable 清最近快照。粗细、strict 元数据策略不变。

## 稳定失败时向 LL 核对的清单

| step | 请求/精确现有声明 | 可选方案及前提 |
| --- | --- | --- |
| client-block-absent/retain-failed、client-tracker-invalid | 核实 `BedrockTextureData::mClientTexture`、`ResourceBlockTemplate<T>` 和 `PerFrameHandleTracker` 当前 client ABI；解释 LoadedBit 与 mIsValid 的发布/失效时序 | 若只是加载阶段，现有 500ms 限频重试；若 SDK 布局错，等待 LL 修正，不能去掉检查 |
| variant-empty/invalid | 核对 ClientTexture 的真实 variant 类型和 discriminator ABI；确认 LoadedBit 是否允许 monostate | 获得官方受支持的 current color ClientTexture 获取/验证方式；无现成公开声明可照抄，不自造已存在符号 |
| resolved-* | `template<class T> T* mce::ResourceBlockTemplate<T>::get() const;`（ResourceBlockTemplate.h:51），请求对 ClientTexture variant 和 ResolvedTextureResource 的受支持定义/有效性契约 | get 目前仅声明；不可新增未链接入口或自行推算 resolved GPU 布局 |
| 需要整体有效性语义 | `MCAPI bool ClientSkinInfoData::$hasValidTexture();`（ClientSkinInfoData.h:73）；`virtual bool ClientSkinInfoData::hasValidTexture();`（:41） | 可申请/核实其是否涵盖 dirty、LoadedBit、后端资源和寿命；未确认前不作为绕过安全门的依据 |
| copy-identity-changed / handle-unreadable | 核对同 draw 期间 native writer 的同步与资源卸载契约 | 保持默认；不能用强引用存活代替引擎同步 |
| skin-update-not-observed | 核对 update/dtor 是否覆盖当前本地 request 的创建与换肤；先采日志关联 world/生命周期 | 属关联层，本轮不另增 frameUpdate/unload hook；需要新 hook 则另行报告 |

此清单未发布外部 issue，也未调用列出的新入口。

## 实机步骤（待主代理执行）

| 步骤 | 操作 | 判读 |
| --- | --- | --- |
| 1 | 进入世界、拿枪显示手臂，`/taczskin strict 0`，`/taczskin diag` | 应保留 relaxed allowed=true、widthSource=geometry-customslim、slim=true；检查 handle step，而非只看 reason |
| 2 | 保持同皮肤，分别刚进入和稳定数秒后执行 diag | pending/空 block/variant 是否转 ready；若 ready 且 source=native，才能确认晚发布路径。step 不变则不是“缓存首次失败” |
| 3 | 换经典皮肤 A→B→A，每次记录 diag | 贴图是否对应当前皮肤，粗细仍跟随几何名；记录 dtorCalls、candidateGeneration、observations、所有 handle 字段；不得复用旧图 |
| 4 | `strict 1` 对比、再 `strict 0` | 非空几何 JSON strict 拒绝；恢复放宽后重新进入同样的 handle 检查 |
| 5 | 换维度/重进、普通/deferred/RTX | 无崩溃；记录资源 kind、step 是否因后端不同而变化，不将 direct/resolved 当作固定后端标识 |
| 6 | Persona/动画/64×32 | 继续默认臂，不进入真实颜色发布；原有回退不变 |
| 7 | 若持续 texture-no-handle | 回传含 local/stored 和 handle 全段的日志、稳定/初始状态、后端和皮肤类型；按上述 LL 核对清单处理，不部署未证实的绕过 |

## 性能回归（本轮优先项）

| 证据 | 等级 | 结论 |
| --- | --- | --- |
| 同世界/AK47/无瞄具，31 次枪体绘制、54 组、4 次手臂绘制；0.4.85 0.08ms、500–680FPS；0.4.86 约1.7ms、约260FPS；0.4.88 4–8ms、100–130FPS；prepareMean 约0.02ms | 用户提供实机数据 | 持枪枪体+手臂阶段回归，draw 数量未变；不是本轮离线测量 |
| f194bcf 的 findRenderSkinTexture 每 draw 完整读取本地与 stored 元数据、JSON type/size、native 资源，且拿 sourceMutex | 源码确定；旧版 S:363 | 每 draw 重复昂贵工作，texture-no-handle 不会减少之后的评估 |
| f194bcf 的 diagnoseArmSkin 在去重/限频判断之前完成 fmt 和 key 拼接并赋 lastMetadataDiagnostic | 源码确定；旧版 S:489–514 | 旧限流仅限制输出，每 draw 已付字符串成本；不能把“没有日志输出”等同“没有格式化” |
| 元数据/VQ/格式化/锁是 4–8ms 的各自占比，以及是否全部回归来自皮肤路径 | 推断，待实机分段计时 | 不把源码调用频率当作已测量耗时；新增计时用于定量归因 |

| 最终实现 | 文件:行 | 行为与安全 |
| --- | --- | --- |
| 标量缓存策略 | src/model/SkinEvaluationCache.h:17 | key=world/revision/client/player/skinRef/owner-object/control；500ms TTL，时钟回退也刷新；失败也缓存；成功仅重用元数据 |
| 缓存分派 | src-client/client/render/SkinTextureSource.cpp:603 | 稳态失败跳过完整评估/JSON/native handle/sourceMutex/格式化；保留两次有 VQ/SEH 保护的身份读取，未去掉安全层；key 变更立即重评估 |
| 完整评估与复验 | src-client/client/render/SkinTextureSource.cpp:557 | sourceMutex.try_lock，不等待；锁内再次核对 revision/update；info 仅在锁内且 revision 匹配才解引用；成功每 draw 验 valid/dirty/LoadedBit/descriptor/tracker/resource，失败切换到 500ms 缓存 |
| 失效 | src-client/client/render/SkinTextureSource.cpp:146、:189、:379、:305 | update/dtor/clear/strict 递增 revision；世界 token 进 key；维度/资源由既有 releasePlayerArms→clear 撤销。旧 info 数值可留在 TLS，但 revision 失效后不可解引用；fallback 不持有原生 owner/texture/handle |
| 借用与释放 | src-client/client/render/PlayerArms.cpp:262 | const& 访问结果，避免每帧复制 fullId/geometry；RAII 覆盖正常/早退/异常，绘制结束释放 native shared/weak owner 和 handle；ArmCache 只持有默认贴图 |
| 诊断门 | src-client/client/render/SkinTextureSource.cpp:642 | 比较 POD 状态/request 后才 try_lock/格式化；相同失败跨 TTL 不格式化；变化但日志被限流时保留文本待输出，最多2秒一条自动日志；diag 使下一 owning draw 重新生成快照，但不强制绕过500ms评估 |
| 保护读取计时 | src-client/client/render/SkinBindingMemory.h:24 | 计 copy/页检查/shared retain/variant SEH/typed copy；嵌套只计最外层读段，另计实际 VQ 次数；计时本身有小额开销，未测 GPU |

| `[gun-render]` 字段 | 单位/含义 |
| --- | --- |
| skinEvalMean / skinEvalCalls | PlayerArms 中 find+diagnose 调用耗时/渲染帧，ms；calls 为本日志窗口调用次数，不是 GPU draw 数 |
| skinLookupMean / skinMetadataMean / skinProtectedReadMean | find 总耗时、元数据子段、保护读取子段，均为 ms/帧 |
| skinDiagnosticMean / skinFormatMean / skinLockMean | 诊断含日志、诊断字符串生成、try_lock 获取尝试耗时，ms/帧；没有阻塞等待，竞争由 skinLockBusy 计数 |
| skinFullEvals / skinCacheHits / skinNativeChecks | 完整评估、失败缓存命中、成功条目的每 draw 原生复验次数 |
| skinFormats / skinReadCalls / skinVQCalls / skinLockAttempts / skinLockBusy | 所有皮肤诊断 fmt/logger 调用次数、最外层保护读取段、实际 VQ 次数、两处 render try_lock 尝试与失败次数；不计显式命令线程日志或全局 gun-render 格式化 |
| skinTiming=nested-ms-per-frame | 上述时间有嵌套，不能相加；计数每个 gun-render 窗口清零，计时总数从 render TLS 取调用前后差值 |

成功路径仍需安全的 native 复验；“无重锁/分配/格式化”的稳态指相同失败缓存命中、无状态变化/diag 的路径。每500ms刷新的完整评估允许分配，不能将总 skinFormats 永远为0当作所有场景要求。当前回归实机一直 texture-no-handle，正是失败缓存适用路径。

| 离线证明范围 | 方法 |
| --- | --- |
| 缓存/限频/失效 | tests/SkinEvaluationCacheTests.cpp 六用例：500ms边界、全部key字段、native复验/dirty失败转缓存、10000次绕过、diag请求、20000draw/2秒仅4次评估以及update/dtor/world/dimension/resource/strict revision事件 |
| 真实 allocator 拦截 | scripts/skin-cache-allocation.cpp 独立 EXE 替换 operator new/new[]，先校准分配计数，再跑与生产相同的 evaluateSkinWhenNeeded/skinDiagnosticNeedsWork；10000次 steady 的 allocation/callback/模拟format计数实测全0，500ms到期各1，退出0。format字段计模拟昂贵回调，不是游戏fmt拦截；实际诊断fmt次数由skinFormats记录 |
| 局限 | allocator harness 覆盖共享分派/诊断谓词，不链接游戏对象；不宣称已在游戏中拦截整个渲染堆。VQ/SEH与原生对象时序由源码审阅+实机计数验证；无GPU/FPS离线证明 |

| 性能实机步骤（待主代理） | 判读 |
| --- | --- |
| 用相同世界、AK47、无瞄具、相同后端/设置，对照0.4.85/0.4.86/0.4.88与本0.4.89；暖机后记录至少10秒 | 核对31枪体/54组/4手臂一致；比较FPS、CPUmean、prepareMean、gunAndArmDrawMean、skinEvalMean |
| strict 0，保持同皮肤且不执行diag，读10行连续gun-render | 无观察器失效时约每500ms一次full evaluation，窗口约2次（边界可3次），其余cacheHits；状态稳定skinFormats=0，锁尝试主要发生在full evaluation；VQ仍有两次身份读取/调用 |
| 单独执行diag，再继续10秒 | request引起一次字符串快照；之后稳定行skinFormats回0；查看handle.step，仍不绕过tracker；不要把diag输出帧混入纯稳态比较 |
| 换肤A→B→A、strict 1→0、换维度/重进/资源重载 | revision立即失效，允许额外full evaluation；粗细按几何名、JSON放宽行为不变；无旧贴图复用/崩溃 |
| 实机目标 | 无瞄具gunAndArmDrawMean≤0.15ms、FPS约500；**尚未验证**。若skinEvalMean很小而总绘制仍高，需继续定位其它draw/驱动成本；若skinFullEvals随revision不断增多，需采观察器事件频率再细化，不能先绕过生命周期 |

## 改动与离线验证

| 文件 | 用途 |
| --- | --- |
| src/model/SkinHandleRules.h:11、:23 | POD 分步证据与确定顺序的拒绝原因 |
| tests/SkinHandleRulesTests.cpp:22、:48、:59、:74、:84 | 5 个表驱动用例：每门拒绝、raw tracker、resolved 分支、variant、失败→成功→撤回→成功与 dirty 保护 |
| src-client/client/render/SkinTextureSource.h:40；SkinTextureSource.cpp:202、:221、:642 | 重评估/原生复验时收集、纯规则结论、自动/命令诊断共享且参与去重 |
| xmake/tooth/BP/RP/tests/ItemTooltipTests/README | 仅 0.4.88→0.4.89 版本字符串；LL 26.60.7 断言不变 |
| CHANGELOG、ROADMAP、本文 | 明确这是诊断进展，未宣称已修好实机绑定；并行瞄具分支版本冲突交主代理 |

| 验收项 | 当前结果 |
| --- | --- |
| worktree | C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-handle；git worktree list 已核对；dev 基线 a51b5d8 |
| 阶段提交 | 初始诊断 77a5527/73f3aed/b0f3f5a/f194bcf/a1aa4b8；性能计划09d407f，策略/测试36600c2，实现ae4d8c3，报告0860108（构建冻结提交）；最终提交仅定稿本文 |
| client/server | Windows x64 Release 均通过；client configure/build、tests build/run、allocation check、server configure/build、client reconfigure 共8阶段全部退出0；最终恢复client配置 |
| 全量测试 | 926用例、16,700,622断言全部通过；0 failed / 0 skipped；比上轮新增6个缓存测试 |
| 独立分配检查 | 10000次稳态分派 allocations=0 / callbacks=0 / formats=0；500ms到期各1；allocator校准通过；范围见上表 |
| symbols | client missing=0 / weak=0；server missing=0 / weak=0；两端分别保存报告 |
| packet | python scripts/check-packet-handlers.py：25包、0缺失、0错误 |
| 最后源码时间 | src-client/client/render/SkinBindingMemory.h：2026-11-15 01:31:11.900158（本机时间） |
| 测试EXE时间 | build/windows/x64/release/tacz-tests.exe：2026-11-15 01:34:59.374449，晚于最后源码修改 |
| client DLL SHA256 | C72E5607A3E5E31787E024C1695B05DFC8AE745C30E5AE00BA3CE6E8F0AEF164；DLL时间2026-11-15 01:34:34.559962 |
| server DLL SHA256 | 182C44BBE1D0C6810A4803CA1644FEFA051E8FA748CA5C80411E26CEB64A54F3；DLL时间2026-11-15 01:39:15.116805 |
| 构建期间源码 | 0860108冻结后417个源码文件哈希逐项一致；git diff冻结提交的src/src-client/src-server/tests/scripts为空 |
| 产物/证据 | C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-handle-artifacts；双端 DLL/PDB/manifest、符号报告、packs、SHA256SUMS、verification.json、source-hashes.json、build-tests.log、packet-handlers.txt；两端产物 manifest 版本为 0.4.89 |
| CRLF UTF-8 无 BOM | 20个改动文件按字节校验通过；git diff --check通过；LL 26.60.7断言保留 |
| 编译警告 | 未以warning-free作为结论；日志仍含hook宏unused、保留的shared_ptr故障隔离memset等警告。测试中sol2预期异常日志未造成用例失败 |
| 部署/游戏/BDS/merge-build/IDA/push/dev 合并 | 未执行 |
