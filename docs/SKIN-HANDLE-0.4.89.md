# 0.4.89 皮肤颜色句柄：texture-no-handle 分步诊断

状态：诊断已实现并通过双端构建和全量测试，待实机；**尚未证明修复真实皮肤绑定**。2026-11-15，基线 dev/a51b5d8，独立分支 feat-skin-handle。计划先提交为 77a5527；每块独立提交。源码定稿后才构建，构建期间源码未改，410 个源文件哈希与冻结记录一致。

## 证据与结论

## 性能回归：追加实施计划（2026-11-15）

| 阶段 | 工作 | 验收 |
| --- | --- | --- |
| 1 | 核实完整评估、fmt 和 sourceMutex 的调用频率；分段计时 | 区分源码确定与用户 FPS/CPU 实测；不把推断写成定量归因 |
| 2 | 以本地 owner 身份、world/player/client、revision 建 render 线程缓存 | 失败最多每 500ms 重试；既有 update/dtor/clear/strict 修改 revision 后立即失效；成功缓存只保存元数据，GPU 句柄每 draw 重验 |
| 3 | 日志生成移到状态变化/显式诊断分支，热路径无格式化和堆分配 | 计数与纯逻辑测试覆盖命中、失效、限频；render 使用非阻塞锁 |
| 4 | 新增 gun-render 的 skinEvalMean/Calls 与 metadata/read/diag/lock 分段计时 | 实机无瞄具目标 gunAndArmDrawMean≤0.15ms、约500FPS，待实机 |
| 5 | 源码重新冻结后后台双端构建/测试/符号/时间戳/packet/hash | 构建期间不改源码；更新最终验证结果 |

| 项目 | 证据等级 | 结论 |
| --- | --- | --- |
| customslim、64×64，persona=false、images/pieces/animation 全空；geometry/mutable 为 type=7 size=2；relaxed allowed=true、strict allowed=false | 用户提供 2026-11-15 客户端日志摘要 | 0.4.87 的限定 JSON 放宽已实机生效；本轮不改放宽、尺寸或几何名粗细规则 |
| candidate/selected=true、slim=true，source=default reason=texture-no-handle；VQ/SEH=0，无崩溃 | 用户提供实机日志摘要 | 选择已到纹理阶段；旧日志没有具体 handle 分支，无法判定哪一项为 false |
| ArmSkinRules.h:49–53 的拒绝顺序 | 源码确定 | texture-no-handle 之前 valid、!dirty、!missing、loaded 均通过。不能把它解释为 LoadedBit 尚未设置 |
| SkinTextureSource.cpp:176、:446、:475 | 源码确定 | 直接读 info 的颜色 BedrockTextureData；失败候选不缓存。每次 owning draw 都重新读当前资源和 handle |
| GPU 资源可能晚于 LoadedBit 发布，或 tracker/layout 与 SDK 不符 | 推断，待实机 | 这些都能造成 LoadedBit=true 但 handle 检查失败；现有材料不能选择其中一个作为根因 |
| 偶尔 skin-update-not-observed、observations=4、candidateGeneration=0 | 用户提供实机日志摘要 | 本地 owner/fullId 未找到唯一已观察项；没有到 handle 路径。全局 observations 也可能属于其它皮肤，不能认为必然含本地项 |

因此本轮交付精确拒绝步骤和验证记录，**保留安全门禁，不擅自换读取入口或宣称修复**。若新日志证明是暂时未发布，现有逐 draw 重评估会自动继续；若稳定失败则根据对应层向 LL 核对布局/语义。

## 实际读取路径

下表 S=src-client/client/render/SkinTextureSource.cpp，SDK 根 K=C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc。

| 步骤 | 文件:行 | 源码确定 |
| --- | --- | --- |
| 本地匹配 | S:363 | 同 owner/control、fullId、几何名、尺寸、subclient；update/render 线程、revision、生命周期和双 hook 门禁仍保留 |
| 颜色 data | S:446；K/client/persona/ClientSkinInfoData.h:21；K/deps/minecraft_renderer/renderer/BedrockTexture.h:25 | mSkinTexture 是内嵌 BedrockTexture；mBedrockTextureData 是颜色 data，未读 MERS/Normal |
| 描述与加载 | S:457；K/deps/minecraft_renderer/renderer/BedrockTextureData.h:16；TextureLoadState.h:9 | retain data，保护读取 WxH、missing、load 位，CPU/GPU 尺寸一致；LoadedBit=2。不调用 isLoaded/hasLoaded |
| 外层 block | S:176；K/external/render_dragon/resources/ResourceBlockTemplate.h:43 | ClientTexture 的 shared ResourceBlock，验证 shared ABI、页和复制前后身份；读取 tracker mIsValid==1、mResource 指针 |
| variant | S:157；K/deps/minecraft_renderer/resources/ClientTexture.h:16 | 只接受 mce::Texture 或 dragon resolved pointer；monostate/valueless 不通过；SEH 叶函数只检查类型，不复制内部纹理 |
| resolved | S:201；K/external/render_dragon/resources/ResourceBlockTemplate.h:56 | resolved 分支另保留 inner block，检查其 tracker 与资源指针非空。直接纹理分支无此层 |
| typed copy | S:217 | 保护复制 ClientTexture，核对复制身份与已保留 block 一致；仅当所有规则通过才用于当次 draw |
| 同步绘制 | src-client/client/render/PlayerArms.cpp:260、:309 | 每次 draw 调 findRenderSkinTexture，再将拥有型 ClientTexture 交给已有 renderMesh；无上一帧 native 纹理缓存 |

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
| retry=next-owning-draw | 暂时失败仍每个合法 TACZ 手臂 draw 重新读取，不缓存失败；布局/AV 等保护错误仍按既有 fail-close 关闭绑定 |
| bgfxHandleValid=unavailable | 未读取未公开的底层 GPU handle，不把资源指针非空冒充 GPU 验证 |

全部新字段进入已有状态去重 key，自动日志最多每两秒一条；显式 `/taczskin diag` 立即输出最近 draw 快照，并允许 30 秒内最多 16 次变化（`diag N` 为 0–64）。不缓存 native 句柄用于诊断，仅存格式化文本；clear/strict/disable 清最近快照。粗细、strict 元数据策略不变。

## 稳定失败时向 LL 核对的清单

| step | 请求/精确现有声明 | 可选方案及前提 |
| --- | --- | --- |
| client-block-absent/retain-failed、client-tracker-invalid | 核实 `BedrockTextureData::mClientTexture`、`ResourceBlockTemplate<T>` 和 `PerFrameHandleTracker` 当前 client ABI；解释 LoadedBit 与 mIsValid 的发布/失效时序 | 若只是加载阶段，现有逐 draw 重试；若 SDK 布局错，等待 LL 修正，不能去掉检查 |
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

## 改动与离线验证

| 文件 | 用途 |
| --- | --- |
| src/model/SkinHandleRules.h:11、:23 | POD 分步证据与确定顺序的拒绝原因 |
| tests/SkinHandleRulesTests.cpp:22、:48、:59、:74、:84 | 5 个表驱动用例：每门拒绝、raw tracker、resolved 分支、variant、失败→成功→撤回→成功与 dirty 保护 |
| src-client/client/render/SkinTextureSource.h:40；SkinTextureSource.cpp:157、:176、:489 | 每 draw 收集、纯规则结论、自动/命令诊断共享且参与去重 |
| xmake/tooth/BP/RP/tests/ItemTooltipTests/README | 仅 0.4.88→0.4.89 版本字符串；LL 26.60.7 断言不变 |
| CHANGELOG、ROADMAP、本文 | 明确这是诊断进展，未宣称已修好实机绑定；并行瞄具分支版本冲突交主代理 |

| 验收项 | 当前结果 |
| --- | --- |
| worktree | C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-handle；git worktree list 已核对；dev 基线 a51b5d8 |
| 阶段提交 | 77a5527 计划；73f3aed 纯规则与测试；b0f3f5a 逐步诊断；f194bcf 版本与报告（构建时冻结提交）；最终提交仅定稿本文 |
| client/server | Windows x64 Release 均通过；client configure/build、tests build/run、server configure/build、client reconfigure 共 7 阶段全部退出 0；最终恢复 client 配置 |
| 全量测试 | 基线 915 + 新增 5 = 920 用例；16,700,584 断言；全部通过，0 failed / 0 skipped |
| symbols | client missing=0 / weak=0；server missing=0 / weak=0；两端分别保存报告 |
| packet | python scripts/check-packet-handlers.py：25 包、0 缺失、0 错误 |
| 最后源码时间 | tests/ItemTooltipTests.cpp：2026-11-15 00:32:20.270701（本机时间） |
| 测试 EXE 时间 | build/windows/x64/release/tacz-tests.exe：2026-11-15 00:36:30.828867，晚于最后源码修改 |
| client DLL SHA256 | FCE821406D0E4C355427585AAE13A06D7605CB2BA47201608C7A8A50CE4AAEF3；DLL 时间 2026-11-15 00:36:05.733485 |
| server DLL SHA256 | 3EAAB69523D392C8C795B499C21EE0A81CCB4B9B49AFB74F6E27661C6322FF5F；DLL 时间 2026-11-15 00:40:25.895738 |
| 产物/证据 | C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-handle-artifacts；双端 DLL/PDB/manifest、符号报告、packs、SHA256SUMS、verification.json、source-hashes.json、build-tests.log、packet-handlers.txt；两端产物 manifest 版本为 0.4.89 |
| CRLF UTF-8 无 BOM | 13 个改动文件按字节校验全部通过；git diff --check 通过；LL 26.60.7 断言保留 |
| 编译警告 | 未以 warning-free 作为结论；日志含既有 hook 宏 unused、shared_ptr 故障隔离 memset、原有 UI 函数指针类型和测试弃用 API 警告；相关源码本轮未调整 |
| 部署/游戏/BDS/merge-build/IDA/push/dev 合并 | 未执行 |
