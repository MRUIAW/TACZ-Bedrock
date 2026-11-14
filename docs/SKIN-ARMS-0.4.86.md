# 第一人称真实皮肤手臂 0.4.86

状态：**已实现 / 待实机**。MC 1.26.60 / LeviLamina 26.60.7，2026-11-14；基线 dev/a524c72，分支 feat-skin-arms。只在独立 worktree 构建，不部署或启停游戏/BDS。本文“源码确定”描述程序行为；不把离线检查当作 native 对象寿命、渲染时序或画面验收。

## 崩溃根因与证据

| 证据 | 文件:行 | 结论与等级 |
| --- | --- | --- |
| 0xC0000005，读取 0x53ef00ebbc0，RCX=0x53ef00ebbb0，mov rax,[rcx+0x10] | hi2/logs/crash/trace_2026-11-14_02-35-01.log:18、:25、:37 | 日志确定：字符串 size 的读取失败，非普通“不匹配” |
| std::operator== → findRenderSkinTexture → drawPlayerArms | 同日志:40、:41、:42 | 日志确定：纹理选择阶段比较字符串时崩溃 |
| 4127242 的 registry 循环直接读 stored fullId | git show 4127242:src-client/client/render/SkinTextureSource.cpp:260、:262、:266；崩溃调试行号 :267 | 源码确定：:266 比较 mFullId，:267 为 association；geometry 比较在 :272。不能根据优化后的行号认定崩的是 geometry 字符串 |
| 本地/列表路径 10 组 firstInvalidField=none，直到 mIsPersona 偏移 490 | docs/SKIN-PROBE-0.4.72.md:72、:74、:83 | 历史实机：本地 SerializedSkinImpl 已采字段布局有证据；不能推广到任意 ClientSkin/Info |
| customslim，小写 s；armRaw=Wide，用户看到细臂 | docs/SKIN-PROBE-0.4.72.md:79、:84 | 历史实机：严格 enum+名字必须一致会误拒绝，应以已验证的经典几何名判臂宽 |
| 最可能原因 | 0.4.73 registry 全量遍历及直接 string 比较 | 推断：某个 stored SerializedSkinImpl 无效，可能失效/并发条目或 ClientSkin/Info 布局差异；无足够堆数据区分原因，也不能证明必然是其它玩家 |

已读 SKIN-BIND-0.4.73、SKIN-PROBE-0.4.72、SKIN-THREADS-0.4.70、SKIN-26.60、SKIN-0.4.24。旧 ThreadOwner 线程尾部已删除的结论来自用户转述的 LL 开发者确认及历史异常值，见 SKIN-THREADS-0.4.70.md:17；本版不再依赖这些字段。

## 取纹理路径与候选比较

| 候选 | 证据、取舍 | 本版 |
| --- | --- | --- |
| A：复用 updateSkin，记录回调对象，render 只读本地匹配对象 | SDK ClientSkinInfoData.h:35、:71；已有 ObserveClientSkinTexture；dtor 为 :65。避免接触任意 ECS 条目；需要 dtor 失效和运行时保护 | 采用，已有 update hook + 用户批准的 typed dtor hook |
| B：registry 每条 VirtualQuery+SEH，revision 缓存 | 能拦截访问错误，但不证明可读页仍属于活对象；遍历器自身也可能并发失效，扩大追踪范围 | 不采用；源码不再调用 registry.view/storage |
| C：player.mSkin 直接取 GPU 纹理 | SerializedSkinRef/Impl 只有 serialized 元数据和 CPU 图像，没有当前 ClientTexture；重新上传违反任务 | 不采用 |
| C：update 返回立即复制 GPU 句柄，之后只用 weak texture | update 的 valid+dirty 可能早于 frameUpdate 纹理发布；旧 weak texture 存活不证明属于新请求 | 不采用；每 draw 重新校验 dirty 和实际 GPU 资源 |

源码文件简写 S=src-client/client/render/SkinTextureSource.cpp，M=src-client/client/render/SkinBindingMemory.h，P=src-client/client/render/SkinBindingSnapshot.h，R=src/model/SkinBindingRules.h。关键入口：S:91 update、S:134 dtor、S:159 textureHandle、S:199 diag、S:273 clear、S:281 enable、S:307 find、S:416 决策日志；符号名同时供升级后检索。

| 步骤 | 源码 | 源码确定的行为 |
| --- | --- | --- |
| 安装门禁 | S:enableSkinTextureSource | 先安装 dtor、再 update，二者均成功才 observersReady。失败全局默认，启动日志 skin-lifetime-observer-unavailable |
| 回调目录 | S:ObserveClientSkinTexture | 开始时删旧同地址项、分配 ticket；origin 不持锁，结束时 ticket/clear 世代仍一致才保留经过保护的 serialized owner 和有界 fullId 快照。全空更新视为正常撤回，不误判布局失败。最多 128 个回调对象，超过禁用绑定 |
| 析构 | S:ObserveClientSkinDestruction | origin 前计数、递增 lifecycle/revision，删除对应目录项，撤销当前候选；origin 不持锁。销毁与 TACZ 借句柄阶段共享 sourceMutex |
| 本地身份 | S:findRenderSkinTexture；P:owner/metadata | owning client/world/local player，保护读取 player.mSkin，再保护 shared owner/mObject；有界快照 fullId、geometry、图像/Persona/动画/JSON |
| 选择目录项 | S:findRenderSkinTexture；R:skinBindingMatches | 先只比较本地和目录的 object+control 身份；只对唯一命中的 info 读元数据，并要求完整 fullId、geometry、尺寸及 subclient 相同。不同 owner 但同 ID 不放行 |
| 发布状态 | S:findRenderSkinTexture/textureHandle | valid、!dirty、无 animated textures；真实 CPU/GPU 尺寸一致；LoadedBit、非 missing、tracking valid、非空 variant；resolved 路径也检查底层资源 |
| 提交 | S:findRenderSkinTexture；PlayerArms.cpp:drawPlayerArms | ClientTexture 和 BedrockTextureData 拥有副本保活到同步绘制结束；纹理直接用于现有 renderMesh，按真实 WxH ensureArmMeshes；不重新上传皮肤像素 |

目录不是 ECS 查找，也不是保存一个未验证的任意 this。它记录已穿过现有 update 回调的最多 128 个对象，render 遍历的是 TACZ 自己拥有的 serialized identity，**只有本地 owner 命中后才读取一个 info**。目录强引用只保活 serialized owner，不宣称拥有 info。

## 生命周期和保护层

| 层 | 实现与退路 | 限制/待实机 |
| --- | --- | --- |
| 对象读取 | M:readable/copy/field：VirtualQuery 跨区间，MEM_COMMIT 且可读，拒绝 GUARD/NOACCESS/溢出；独立 POD leaf 用 SEH 捕获 AV/in-page error | 页面可读不证明类型/寿命；SEH 不冻结内容 |
| shared_ptr 获取 | M:sharedHeader/retainChecked：MSVC x64 元数据、强弱计数、vtable 指向可执行页自检，保护复制到空 shared_ptr，再核前后身份 | ABI 假设明确；copy 故障抹零部分结果，不析构伪对象，极端故障路径可能漏一个引用；保护不等于引擎 writer 同步契约 |
| mObject | P:owner/metadata：仅检查 sizeof(SerializedSkinImpl)，offset(mObject)=0；不读或 sizeof(ThreadOwner) 的 SDK 旧线程尾部 | 不读 mThreadIdInitialized/mThreadId；本地 metadata 也只是受保护快照 |
| string/vector/image | P:string/emptyVector/metadata：SSO capacity、size/capacity 上限、缓冲页、两次 header 一致；vector 只三指针，不读元素；图片只 POD 头 | 不比较 native std::string、不读像素；并发写仍可能生成语义不一致但合理的快照 |
| geometry JSON | P:emptyJson/jsonEmptyLeaf：验证 type、值对象页面，SEH leaf 调用已有 MCAPI empty；非空即拒绝 | 不猜 JSON 内部 map 布局。部分标准导入如带非空 JSON 也会保守默认；尚无证据安全区分它和自定义 UV，不能照搬 0.4.73 的放宽 |
| info 布局自检 | 编译 sizeof ClientSkin=384/Info=328/ClientTexture=16；启动打印字段偏移；选中活回调对象再检查 owner、subclient、bool、vector、纹理字段 | 静态大小不证明游戏布局；异常时 layoutHealthy=false，撤销目录与候选，持续默认直到下次进程加载 |
| 更新排他 | update 前递增 updatesInProgress/revision；render 检查更新中、同一 observed update/render thread、结束再次核 revision/world | sourceMutex 只协调 TACZ hook，不能锁住未经过 hook 的 engine writer；不能根据线程相同承诺绝无并发 |
| 换世界/维度/资源 | clear 撤销当前候选、递增 clear/lifecycle/revision，拒绝清理前开始的晚到回调；每次选择重核 player/world | 保留 dtor 跟踪的目录，重进/后端切换无 update 时可重新关联；依赖 dtor 覆盖率，未当作 weak owner |
| 借用寿命 | retain texture data 和 typed block/ClientTexture 到本 draw 结束；不留上一帧 native 纹理在 ArmCache | GPU 跟踪状态、卸载与 draw 的 engine 同步仍需实机；data owner 存活不保证仍属于本次请求 |

**析构覆盖率不确定**：声明和安装成功不代表所有释放/搬移/内联析构都经过 $dtor。`dtorCalls`、`revocations`、`observations`、`candidate`、`lifecycle` 专供实机换肤/重进前后对比；计数不增长也可能是引擎缓存未释放，不能直接归为 hook 失效。若出现旧候选复活、悬空地址或稳定期自检异常，禁用真实绑定并回传日志；本轮未擅自增加 unload、frameUpdate 或其它 hook。

## 回退矩阵与格式规则

| 条件 | 原因 | 行为 |
| --- | --- | --- |
| 任一 hook 失败 | skin-lifetime-observer-unavailable | 全局默认；不保存目录候选 |
| 自检/读取故障 | local/info/texture-layout-selfcheck-failed、*-unreadable | info/texture 自检失败全局禁用并清目录；本地 owner 暂不可读撤销候选；默认臂 |
| update 中、dirty | skin-observer-updating / skin-publication-pending | 默认臂，不复用上一帧 native |
| 不在本地 draw、线程不一致 | inactive-or-other-player / render-thread-changed / skin-update-thread-unverified | 默认臂 |
| 目录无本地身份或不唯一 | skin-update-not-observed / skin-association-ambiguous | 默认臂；不退到 fullId-only 任取匹配 |
| owner/ID/metadata/subclient 不同 | skin-owner-id-metadata-mismatch / skin-subclient-mismatch | 撤销候选，默认臂 |
| Persona、pieces、动画、非空 geometry JSON | nonclassic-or-animated-or-custom-geometry | 默认臂；不支持 Persona/任意自定义 UV |
| CPU 64×32 | legacy-skin-default-arms | **选择用户允许的“直接默认臂”方案**，不采样旧 atlas。现代左臂/袖层岛超出旧图，不能仅放宽尺寸检查 |
| 64×64、128×128 经典 | 所有门禁通过才 native | 左右现代 UV、按实际像素尺寸做袖层 inset；借引擎当前句柄 |
| 大小不符、未加载、缺失、无有效 handle | texture-layout-unsupported / texture-size-mismatch / texture-pending / texture-missing / texture-no-handle | 默认臂 |
| 任意 native 失败 | selectArmSkin 拒绝 | 已确认 customslim 用 Alex，custom 用 Steve，未知用 Steve |

classicArmWidth 对 custom/customslim 做 ASCII 大小写不敏感比较，经典几何名优先于 arm enum，修复实测 Wide+customslim 的细臂。Count/Unknown 也不会覆盖已验证的名字；未经验证的 `.slim`/`.humanoid` 等别名仍拒绝。原始 enum 字节仍做范围检查。

默认纹理在首次 native 选择前准备；瞬时默认 PNG 读取失败会保留已准备默认纹理和相应宽度，避免清掉可用默认。完全没有游戏默认 PNG 或 TextureGroup 时仍可能无法画臂，不能宣称在缺失默认资源环境下绝无空白；正常换肤/换世界/三后端的无闪烁验收仍需实机。

## 诊断

| 入口/字段 | 语义 |
| --- | --- |
| 启动 [arm-skin] hooks / layout offsets | 两 hook 安装结果、ready、编译布局大小和关键字段偏移；threadFieldsRead=0 |
| /taczskin diag N | 保留原 client 命令；立即输出两个 hook、selfcheck、lifecycle、dtorCalls、revocations、observations、selected、VirtualQuery/SEH 累计计数；随后 30 秒内至多 N 个不同决策 |
| path=update-observer-single-info | 取纹理路径；source=native/default、reason/class、WxH、slim、ready、revision、geometry |
| lifecycle/candidateGeneration/candidate/revocations | TACZ 总世代、当前候选关联的 update ticket、是否选中候选、选中候选被撤销次数；不是引擎 request ID |
| armRaw | 本地 SDK 原始臂枚举，用于与 geometry/slim 对照；不覆盖已验证的 customslim 名字 |
| dtorCalls | 全局被观察到的析构次数，可能属于其它玩家/菜单；不能单凭该计数证明本地释放全部覆盖 |
| vqIntercepts/sehIntercepts | 页检查拒绝/读取异常次数；SEH 仅捕获 AV/in-page error，不吞 native origin 的异常 |
| snapshotRejects | 复制到本地的 shared owner 或 typed handle 与验证时身份不一致的拒绝次数；与真实 SEH 拦截分开统计。故障路径隔离该引用，避免析构未验证控制块 |
| 自动日志 | 默认开启，决策变化去重、最多每两秒一行；显式 diag 额外输出不受该两秒间隔限制，不每帧刷日志 |

## 与 0.4.73 的差异

| 项目 | 0.4.73 | 0.4.86 |
| --- | --- | --- |
| 来源 | 全 registry + stored native string 直接比较 | 自有 callback 目录 + 本地 owner 身份先筛选，仅保护读取唯一 info |
| 生命周期 | 未观察 info 析构 | 新增已批准 dtor hook、ticket/clear/lifecycle 世代、撤销与计数 |
| 保护 | shared owner 保活但字段未逐步检查 | VirtualQuery、独立 POD SEH、bounded STL 快照、自检失败全局默认 |
| ThreadOwner | 去旧门后直接 mObject | 去旧门但保护整条 owner/mObject 读取链 |
| 自定义 JSON | 经典名下可非空 | 非空继续拒绝，可能更保守；不冒充支持任意自定义 geometry |
| 64×32 | 尺寸拒绝 | 明确默认臂方案与原因；不采样越界 UV |
| 用户命令 | diag 主要决策 | 加两 hook 状态、析构计数、候选世代/撤销、自检、VQ/SEH |

## 实机步骤（主代理执行，尚未执行）

| 步骤 | 操作 | 验收/日志 |
| --- | --- | --- |
| 1 | 经典粗臂/细臂，64×64、128×128；另测 64×32（若可得）；/taczskin diag 16 | 方形经典应 native 且双手图案正确；customslim 应细臂；64×32 应默认且 reason=legacy-skin-default-arms，无错位 |
| 2 | 设置换肤 A→B→A，每次稳定后 diag | 及时更新，不复活旧候选、无空白/闪烁；记录 lifecycle/revocations/dtorCalls |
| 3 | 换维度、退出重进、资源重载、普通/deferred/RTX 切换 | 无崩溃；clear 后候选重新关联；对比 dtorCalls/observations 是否符合实际释放 |
| 4 | Persona、动画、自定义 geometry | 默认 Steve/Alex，无崩溃，不串用上一张经典纹理 |
| 5 | 连续开火、换弹、收放枪、转视角 | 手臂继续跟随 TACZ 左右骨骼，贴图及袖层稳定 |

## 离线验证

| 改动文件 | 作用 |
| --- | --- |
| src-client/client/render/SkinTextureSource.cpp、.h | 双 hook、回调目录、单 info 选择、发布门禁和诊断 |
| src-client/client/render/SkinBindingMemory.h、SkinBindingSnapshot.h | 页面/SEH、shared_ptr ABI 保护和有界元数据快照 |
| src-client/client/render/PlayerArms.cpp | 提前准备默认纹理，瞬时 PNG 失败保留已就绪默认 |
| src/model/ArmSkinRules.h、SkinBindingRules.h | 几何名优先、身份/世代/格式/回退分类纯规则 |
| tests/ArmSkinRulesTests.cpp、SkinBindingRulesTests.cpp | 既有规则调整和 8 个新增表驱动用例 |
| xmake.lua、tooth.json、两 pack manifest、tests/ItemTooltipTests.cpp、README.md | 仅版本相关字符串同步；LL 26.60.7 不变 |
| CHANGELOG.md、docs/ROADMAP.md、本文 | 发布说明、备注（状态符号不变）、证据与升级清单 |

| 项目 | 结果 |
| --- | --- |
| 已提交阶段 | 99778d3 计划；73e4321 根因/设计；b4b466e 批准 dtor 与门禁；c53d2a3 取纹理与规则；8c33142 版本同步；6ffdf01 SDK shared_ptr 修正；274361c handle 故障关闭；55a98fa ID 快照/默认纹理；4b9eaac 快照诊断；ace06f9 空更新撤回/引用隔离（最终构建源码） |
| 版本 | xmake/tooth/BP/RP header/modules/dependencies/ItemTooltipTests/README 已 0.4.86；LL 26.60.7 断言未变 |
| 规则测试 | 新增 SkinBindingRulesTests 8 用例；既有 ArmSkinRulesTests 更新几何名优先规则；全量 910 用例 / 16,700,052 断言，全部通过，0 failed / 0 skipped（基线 902 + 新增 8） |
| client/server | Windows x64 Release 均通过；client configure/build、tests build/run、server configure/build、回 client configure 共 7 阶段全部退出 0；产物独立 stage 至 C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-arms-artifacts；两端产物 manifest 版本均为 0.4.86 |
| packet | python scripts/check-packet-handlers.py：25 包、0 缺失、0 错误 |
| symbol_missing/weak | client missing=0 / weak=0；server missing=0 / weak=0；两端各保存 symbol_missing.json/txt |
| 最后源码时间 | src-client/client/render/SkinTextureSource.cpp：2026-11-14 21:30:31.643858（本机时间） |
| 测试 EXE 时间 | build/windows/x64/release/tacz-tests.exe：2026-11-14 21:36:27.831425，晚于最后源码修改 |
| client DLL SHA256 | 0724984F653C57AC575DB6BFD06339759953FADA007779F622BFAECDAD2B6161；DLL 时间 2026-11-14 21:36:01.738642 |
| server DLL SHA256 | 4453FE323F16FFC7A348FA294FF73DA31B4C30EEF030C66D4BE17BE64335FD47；DLL 时间 2026-11-14 21:40:39.794614 |
| 验证证据 | 产物目录含 verification.json、build-tests.log、packet-handlers.txt、SHA256SUMS、双端 DLL/PDB/manifest、BP/RP；验证脚本已核对 staged DLL 哈希、7 阶段退出码、测试数、符号及时间戳 |
| 源码搜索 | SkinTextureSource.cpp 无旧 ThreadOwner 字段读取、无 registry.view/storage；无新增包/MCNAPI/RVA/手写修饰名 |
| 文本 | 18 个改动文件按字节校验，全部 CRLF、UTF-8 无 BOM；git diff --check 通过 |
| 实机/部署 | 未执行 |

本轮构建曾有两处 SDK 类型用法编译错误（shared_ptr 特化的 TypedStorage 直接就是 shared_ptr，不能对其 .get() 返回值取址），已修正后重建。另一次完整流水线所有阶段均退出 0，但脚本继承 robocopy 的成功码 1，已显式 exit 0；不以这些中间失败作为最终验收。最终源码提交 ace06f9 之后只更新文档和外部验证脚本。

## Hook 清单与升级核对表

按 docs/SCOPE-LENS-D0-SURVEY-0.4.84.md:286 的 5.3 模板登记实际两个入口。SDK 头 SHA256 为 ClientSkinInfoData.h 的 `8B825433263FC20DE83E93E4688543C122A81CB5951B5F145A50DDBAC18FB9D4`；SDK 根：C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc。

| Hook ID | 源码文件/行 | 类+完整签名+重载选择 | SDK/MC版本及头SHA256 | 原声明MCAPI/虚/$thunk | 链接/安装结果 | CPU阶段/线程/重入 | GPU pass/target/格式/依赖 | 所有权及恢复 | 后端验收 | 升级动作/负责人 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ObserveClientSkinTexture（复用） | S:91 | void ClientSkinInfoData::$updateSkin(SerializedSkinRef const&, mce::Image const*, mce::Image const*)；成员指针 static_assert | LL26.60.7/MC1.26.60；上列头哈希 | MCAPI $thunk；虚业务声明 SDK :35、thunk :71 | client 真链接通过，missing=0/weak=0；安装看启动 update=；本轮未实机 | origin 前后更新计数/ticket，支持嵌套更新；origin 不持锁；选择只接受 observed/render 同线程 | 不推断 GPU pass，dirty+load+有效 block 才借当前 color；不插入 GPU pass | 保留 serialized owner；clear ticket 失效；draw 后释放 native 句柄 | 普通/deferred/RTX 均待实机 | 主代理：核签名、布局、实际调用次数、update 与 GPU 发布排序、A→B→A | 两 hook 任一失败全局默认；skin-lifetime-observer-unavailable |
| ObserveClientSkinDestruction（新增，用户批准） | S:134 | MCAPI void ClientSkinInfoData::$dtor()；目标 &ClientSkinInfoData::$dtor；成员指针 static_assert | 同上；SDK ClientSkinInfoData.h:65 | MCAPI $dtor；虚析构业务声明 SDK :33 | client 真链接通过，missing=0/weak=0；安装看启动 dtor=；实际覆盖待实机 | origin 前删除同地址 ticket/目录、撤销候选、计数；锁只覆盖 TACZ 读取阶段，origin 不持锁 | 无 GPU 提交；不卸载或销毁引擎纹理 | info 不拥有；以回调撤销；draw 自持 texture/block，不持 raw info | 普通/deferred/RTX × 换肤/重进待实机 | 主代理：核 dtor 是否内联/绕开/搬移、计数与本地候选撤销，若不覆盖关闭绑定并重新报告 hook 需求 | 安装失败不保存候选，全局默认；selfcheck 异常清目录并禁用 |

| 升级检查 | 完成标准 |
| --- | --- |
| 类型/布局 | 对比新 SDK 签名、虚/thunk、TypedStorage/sizeof/offsetof、STL/shared control ABI；不延用旧线程尾部，不改 SDK，不写槽号/RVA |
| 双端导出 | client 真链接、prelink+symbol_missing=0；server 不引入 client hook；两端分别保存报告 |
| 安装/覆盖 | 启动两 hook 均成功；换肤/重进/移除后采 diag 对比 dtorCalls、observations、revocations；确认内联/搬移路径不能绕开撤销 |
| 资源/状态 | dirty 与本次 GPU color 发布排序、reload/backend/世界/玩家变化后的候选身份；不能用 loaded 旧纹理代替新请求 |
| 视觉 | 普通/deferred/RTX × 粗细臂 × 方形经典/旧格式/Persona/动画/自定义 × 开火/换弹；无闪烁/空白/串肤 |
| 失败 | 任一 hook 安装/布局/内存异常只关闭真实绑定并继续默认，日志限流；若还需新增 hook 必须再次报告后再实现 |
