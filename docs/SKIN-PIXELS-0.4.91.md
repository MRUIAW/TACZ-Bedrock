# 0.4.91 经典皮肤：受保护像素复制与自建上传

状态：已实现，待冻结后的双端构建与实机。2026-11-15，基线dev/f2eae41；分支feat-skin-pixels。计划先提交7e08d9d，纯逻辑/测试f2ece06，渲染实现e4d2fa9，后续提交见git log。**真实外观、换肤/资源生命周期与≤0.30ms性能目标尚未验证。**

## 证据与结论

| 内容 | 等级 | 结论 |
| --- | --- | --- |
| 0.4.90 handle.step=variant-empty、LoadedBit=true、loadRaw=10、outerTrackerRaw=1、resourceKind=monostate；0.4.89曾为invalid | 用户实机证据 | 现有SDK variant读取两次都不能交付Direct/Resolved句柄；本版移除这一路径的主依赖。不能据此断言引擎真实variant确实为空，也可能为ABI/时序问题 |
| allowed=true、classic JSON relaxed、persona=false、images/pieces/animation空、64×64、customslim/slim=true、candidate=true | 用户实机证据 | 元数据和几何名粗细规则正常，保留 |
| probe firstInvalidField=none，SkinImage头自0.4.86稳定可读 | 用户提供实机证据 | 支持继续检查/复制图像；不等同像素内容或并发写入已得到证明 |
| 0.4.89无瞄具CPUmean约0.22ms、450–600FPS | 用户实机证据 | 性能已恢复；CPUmean与本轮gunAndArmDrawMean并非完全同一指标，不混写成离线基准 |
| 复制mSkinImage并经既有自建上传可显示玩家经典皮肤 | 实现依据+待实机 | 离线可验证头规则、保护复制、缓存/释放决策；GPU外观/UV/透明度/性能必须实机确认 |

## 像素读取依据与保护

SDK根K=C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc。

| 依据/实现 | 文件:行 | 确定行为 |
| --- | --- | --- |
| 原始图像布局 | K/world/actor/player/SkinImage.h:8；K/deps/core/image/Image.h:17；Blob.h:25 | SkinImage继承mce::Image，含format/W/H/depth/usage/alpha/Blob；Blob为带deleter的unique_ptr+size。沿用已probe的48字节POD头，新增data/bytes偏移静态断言 |
| 快照头 | src-client/client/render/SkinBindingSnapshot.h:19 | 只在读取函数栈上保存deleter/data；结果仅缓存无指针的SkinPixelHeader、自有vector与标量owner身份（绝不解引用该身份） |
| RGBA8与枚举 | K/deps/core/image/ImageFormat.h:12；ImageUsage.h:7；K/deps/core/math/AlphaUsage.h:7 | RGBA8Unorm=4；usage=Unknown0/SRGB1/Data2；alpha=Unknown0/Data1/Transparent2。只收format4；usage/alpha0–2、depth0/1与现有probe策略一致，不将Unknown擅自判成RGBA布局错误 |
| 头纯规则 | src/model/SkinPixelRules.h:21 | 先上限≤256KiB、RGBA8、枚举范围，再64×64/128×128、bytes==uint64(W)*H*4；64×32保持legacy默认。超大/异常头在分配和data读取前拒绝；最大实际准入为128²×4=65536字节 |
| 元数据分离 | src-client/client/render/SkinBindingSnapshot.h:93 | 只快照头，像素异常交纯规则拒绝，不把非RGBA/字节异常误写成永久metadata selfcheck损坏；JSON限定放宽/Persona/经典名/几何名优先不变 |
| 复制 | src-client/client/render/SkinTextureSource.cpp:333 | 验证指针非空及地址加法不溢出，vector resize后用skinmemory::copy（VirtualQuery+SEH）复制，再次读取并比较整个头，失败清空vector且copyOk=false；FNV1a64基于原始自有RGBA计算 |
| 所有权门 | src-client/client/render/SkinTextureSource.cpp:360 | 只在授权render thread、sourceMutex内执行；匹配本地/观察/stored的owner+fullId、几何/尺寸/subclient、双observer与revision、valid/!dirty、无动画；保留owner只到评估返回 |

sourceMutex协调我们已有update/dtor观察器，**不是引擎所有writer的锁**。复制前后头一致能拦住重分配/头变更，不能证明未观察到的原地并发像素写入不存在；此为实机不确定点。没有保存引擎data指针或对字节构造native对象。

## 缓存与渲染

| 项目 | 文件:行 | 行为 |
| --- | --- | --- |
| 成功缓存 | src/model/SkinEvaluationCache.h:23；src-client/client/render/SkinTextureSource.cpp:457 | ownedPixels成功无500ms TTL；每draw仅身份/revision与valid/dirty受保护标量检查（try_lock不阻塞），不读JSON/图像/variant、不复制、不hash、不上传。dirty/invalid变失败，500ms后或revision变更才完整评估 |
| 失败缓存 | src-client/client/render/SkinTextureSource.cpp:504 | 原有500ms限频与update/dtor/world/clear/strict失效继续有效；key为world/revision/client/player/skinRef/owner-object/control。global revision含其它皮肤事件，可能多触发刷新，不为了省开销绕过生命周期 |
| 上传 | src-client/client/render/PlayerArms.cpp:164 | 使用已有group→uploadTexture(ResourceLocation,cg::ImageBuffer(mce::Image))→TexturePtr(Color)。先比上传key，才构造vector/Image；上传缓冲保留makeArmSkinBaseOpaque，袖层alpha保留；使用SRGB/Transparent，与默认路径一致 |
| hash与去重 | src/model/SkinPixelRules.h:37 | key含world/revision/resource/hash/owner/control/W/H/slim/fallback；相同key无需上传，hash改变需要上传。revision/身份改变即使hash一样也撤销重建，保证析构/世界/strict失效；hash仅去重提示，不替代身份与epoch。128UV复用现有网格 |
| 上传失败 | src-client/client/render/PlayerArms.cpp:173 | 玩家与默认各独立500ms重试窗口，避免二者互相重置限频；无group时不每帧读PNG/构造Image。pending RAII在upload/TexturePtr异常或revision失效时卸载预留location并平衡计数 |
| 释放 | src-client/client/render/PlayerArms.cpp:125；src-client/client/render/PlayerArms.cpp:249 | 替换/失败不保留上一玩家贴图；清TexturePtr后若group仍存活调用unloadTexture一次，清location/weak owner。pending异常也有卸载保护。releaseCount为撤销所有权，unloadCount为成功执行卸载；group已销毁无需再访问它 |
| 观察器与GPU线程 | src-client/client/render/SkinTextureSource.cpp:194；src-client/client/render/PlayerArms.cpp:289 | dtor/update/strict仅改revision，不在任意回调线程操作GPU；下一合法draw检查先drop旧上传再替换/默认。未再次持枪时旧自建贴图最多保留到既有resource/world退出release入口，不是引擎悬垂指针。世界/维度/资源/disable走releasePlayerArms，当前TLS CPU存储显式丢弃，其他render TLS在下次revision检查或线程退出销毁 |
| 动画 | src-client/client/render/PlayerArms.cpp:339 | 自建手臂网格/袖层、枪骨骼矩阵与光照路径不变 |

主路径已删除textureHandle/resourceLeaf/BedrockTextureData/mClientTexture读取，默认不会因variant-empty/invalid回退。旧model诊断规则保留用于历史测试，无新hook/MCNAPI/RVA/修饰名/包。

## pixels诊断与性能

| 字段 | 含义 |
| --- | --- |
| pixels=[format usage alpha width height depth bytes hash headerRead copyOk] | 原始头和原始RGBA hash；copyOk只表示CPU快照，非GPU外观证明 |
| copies / copiedBytes | render TLS累积的保护像素复制尝试次数/成功复制字节数；稳态不增加 |
| uploadCount / releaseCount / unloadCount | 进程累积上传尝试/撤销上传所有权/实际unload调用数；含默认图和失败预留。稳定单图live≈uploadCount-releaseCount=1；世界退出应0（无其他活跃图时）；异常时不以上传尝试冒充GPU成功 |
| sourceReason / uploadReason / engineHandle=unused | pixels-ready与pixels-uploaded区分CPU成功/GPU提交；失败有pixels-format-not-rgba8、pixels-byte-count-mismatch、pixels-data-unreadable、skin-publication-pending、nonclassic等明确原因 |
| /taczskin diag | 立即打印最近render快照及当前计数，并使下一owning draw重做诊断文本；不绕过500ms评估。状态/request门在fmt之前，自动日志最多每2秒一条；稳定不格式化 |
| [gun-render] skinPixelCopies / skinPixelBytes | 每日志窗口复制次数/字节数；成功稳态应0。保留skinEvalMean/skinLookupMean/skinNativeChecks等，nativeChecks本版仅指valid/dirty标量复验，非引擎纹理访问；嵌套计时不能相加 |

## Playback对比

| 路径 | 参考位置 | 结论 |
| --- | --- | --- |
| Playback替换/同步当前手部玩家状态后调用原版ItemInHandRenderer | _reference/Playback-26.50/src/playback/visuals/ReplayFirstPersonHandHooks.cpp:393–439、:455、:468 | 大方向为subject/observer状态替换+origin画手；当前checkout手函数handPlayer(:81)返回原player，:408–418临时替换物品/姿态，不能误称每个hand调用都换了Player指针 |
| 贴图/Persona | 同文件；src搜索未见直接提取颜色TexturePtr | 不取贴图，没有独立Persona像素处理，交原版决定其支持；不能据此承诺Persona效果 |
| TACZ要求 | PlayerArms的playerArmTransformFromFrame | 原版手不跟TACZ枪骨骼动画，用户已否决；本版保留自建网格，不引入Playback hooks |

## 测试范围与实机步骤

| 离线测试 | 覆盖 |
| --- | --- |
| SkinPixelRulesTests（6例） | 64/128 RGBA8、usage/alpha/depth；bytes/format/尺寸/超上限/溢出拒绝；hash、10000draw同key仅一次上传、变化/teardown释放、身份/epoch/hash/粗细与成功缓存无TTL |
| SkinPixelMemoryTests（Windows 2例） | 真实skinmemory::copy独立自有vector；VirtualAlloc/VirtualProtect的跨PAGE_NOACCESS、空/溢出指针拒绝，目的内容不变 |
| skin-cache-allocation独立EXE | operator new拦截先校准，10000次成功缓存跨500ms边界：0分配/0像素复制/0上传/0格式化，10000次标量dirty门；hash变更重新上传，teardown uploads=2/releases=2/live=0。只覆盖共享策略与模拟上传，不能冒充游戏GPU/全渲染堆证明 |

| 实机步骤 | 预期与记录 |
| --- | --- |
| strict0，进入同世界持AK47无瞄具 | 手臂应为自己的经典皮肤、customslim细臂/经典宽臂，动画跟枪；执行diag记录完整pixels段，copyOk=true/sourceReason=pixels-ready/uploadReason=pixels-uploaded，不再要求handle成功 |
| 稳定至少10秒，不执行diag | skinFullEvals/skinPixelCopies/skinPixelBytes稳态0（无observer变更时）；uploadCount不增，skinFormats回0；比较0.4.89的CPUmean约0.22ms、450–600FPS。目标gunAndArmDrawMean≤0.30ms、skinEvalMean接近0，**待实机** |
| strict1对照后恢复0 | 非空几何JSON严格拒绝，释放旧上传，默认回退；恢复放宽后重新复制上传；几何名仍决定粗细 |
| 换肤A→B→A、宽/细、128×128 | 换图/网格尺寸正确、计数按替换增长；不显示上一玩家图；原始hash变化触发上传；同key不增 |
| 换维度/退出重进/资源reload/disable | 释放日志uploads/releases/live=0；检查全局release/unload，正常group存活时应平衡。再次进入允许新上传，无崩溃 |
| Persona/动画/非经典名/64×32 | 继续默认，reason明确；不宣称支持Persona或legacy重新排UV |
| 上传或像素失败 | 默认可用则显示默认；最多500ms重试，不每帧复制/上传；若copyOk=true仍外观错，回传format/usage/alpha/hash、后端/皮肤类型，检查RGBA/UV/SRGB/alpha推断 |

## 验收记录

| 项目 | 当前结果 |
| --- | --- |
| worktree | C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-pixels，git worktree list核对dev=f2eae41 |
| 版本 | xmake/tooth/BP/RP（modules/dependencies）/ItemTooltipTests/README=0.4.91；LL断言26.60.7不变 |
| 构建/测试/分配检查 | 待冻结后后台流水线；构建期间不改源码 |
| 双端符号/packet/EXE时间/DLL SHA256 | 待完成填写 |
| 文本 | 定稿后逐字节检查CRLF、UTF-8无BOM、无裸LF |
| 产物 | C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-pixels-artifacts |
| 限制 | 无新hook/RVA/MCNAPI/包/IDA；不部署/启停游戏/BDS/修改merge-build/push/dev合并 |
