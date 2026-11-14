# 原生提示框第二轮调查（0.4.88）

## 计划与停止条件

| 阶段 | 工作 | 验收/停止条件 |
| --- | --- | --- |
| 1 | 从当前 dev 7c4ef1e 建独立 worktree，先提交本计划 | 核对实际 worktree 路径 |
| 2 | 对照 SDK、参考项目、旧实现与实机计数 | 区分源码确定、实机事实与推断；不使用 IDA |
| 3 | 定位枪/弹药退自绘回归，限定新逻辑只针对配件 | 新入口无效时枪/弹药保持基线原生路径 |
| 4 | 核对获批 update hook 的实际安装/入口计数诊断 | 若需改挂同类其它入口，先记录精确声明并停下，不实施 |
| 5 | 根据调查结果决定是否交付最小诊断版本 | 只有证据支持才重做原生框；不得宣称原生排版已修复 |
| 6 | 若交付：统一 0.4.86 → 0.4.88 元数据、文档与独立双端构建验证 | 保存两端符号、测试、时间戳、哈希及包检查证据 |

## 约束

- 旧七个提交已被 dev revert，不合并旧分支；仅按证据选择性复用。
- 不写 RVA/手写修饰名、不直接调用 MCNAPI、不新增网络包、不操作 idalib。
- 不修改 SDK、参考源、枪包或存档；不部署、不启停游戏/BDS、不 push、不合并 dev。
- merge-build 只读；构建在本 worktree，后台等待已有 xmake/tacz-tests 结束。
- 用户实机事实：枪/配件/弹药全部退自绘，diag update=0；这尚不能单独证明 hook 函数体从未进入。

## 调查结论与本轮决策

| 结论 | 证据 | 等级 |
| --- | --- | --- |
| 三类物品全自绘的直接原因是上一轮扩大了配件缓存范围 | 旧 `00d4006:src/nbt/PackItem.cpp:183` 新增 else rememberStaticTooltip；旧 `GunHud.cpp` 的 rememberStaticTooltip 把枪/弹药登记成相同双态；matchedTooltip 后进入相同采用检查及自绘分支 | 源码确定，解释用户实机回归 |
| 旧 update=0 不能证明 hook 从未进入 | 旧 `00d4006:src-client/client/ui/GunHud.cpp:586–610`：enabled/world/ownsClient/nativeAllowed、snapshot、matchedTooltip、origin 全部通过之后才 tooltipTrace("update")；回退锁定后在最前方直接 origin，不再计数 | 源码确定；上轮将此计数当覆盖证明有误 |
| 能产生 update=0 的另一条路径 | 即使 update 地址正确，若开启 diag 之前原生采用检查已经锁定自绘，后续每次进入 hook 都因 nativeAllowed=false 直接 origin；diag 再次把旧成功计数置零，随后仍保持 0 | 源码可复现的逻辑反例；不声称用户现场顺序已经证实 |
| 必须重新测量真正入口次数 | 本轮 `PackTooltipUpdate` 第一条语句原子计数，早于任何物品判断、origin 或 mode；累计 calls 不因开启 diag 重置，windowCalls 使用窗口基线 | 源码确定，实际数值待实机 |
| hook 成功不等于控件走该地址 | LL `Hook.h:83–86,208–218` 对成员指针使用 toFuncPtr/resolveIdentifier 再 hookEx；返回码只说明安装结果，没有提供调用覆盖保证 | 源码确定 |
| LL 包装层没有按类自动遍历/替换虚表 | 参考库 `LeviLamina-26.60.0/src/ll/api/memory/Hook.cpp:23–44` 的 hookEx 只做空地址/线程守卫并转交 pl_hook_ex；与安装 SDK Hook.h 的行为相符；更底层具体跳转处理与运行时符号映射未由本次确认 | 参考版本源码确定，不冒充已加载 26.60.7 的运行时取证 |
| 头文件没有支持“$thunk 一定被虚表绕过”的证据 | `HoverTextRenderer.h:34,57` 分别声明 virtual update 和非虚 $update；LL `Hook.h:183–190` 明确要求虚函数 hook 使用 $ 前缀。InventoryItemRenderer 同样声明 virtual update / $update，项目既有 PackSlotUpdate 用法完全相同 | 源码确定；不能反推 Hover 的运行时 vtable 地址等于或不等于该符号 |
| UI 存在多种回调，render 出现不能推出 update 每帧执行 | `UICustomRenderer.h:37,39,41,47` 分别为 update/frameUpdate/render/getNumRenderPasses；`MinecraftUICustomRenderer.h:24–32` 有 UI/MC frameUpdate/render 重载；`CustomRenderComponent.h:21,44` 持有 renderer 并声明 updateCustom；`UIControl.h:103–106` 持有 components/renderable/customFrameUpdate 列表 | 头文件确定；具体调用边与条件没有实现源码，仍未知 |
| Playback 先例搜索结果 | 本地 `_reference/Playback-26.50` 全文无 InventoryItemRenderer；仅 ClientTickHooks.cpp:162 使用 ClientInstance::$update，不是同一 UI 入口；其它参考中命中的是 SDK 声明 | 本地检索事实，不虚构先例 |

本轮决定只交付 **0.4.86 基线行为 + 可信入口诊断**，不恢复上一轮 NativeTooltip 状态机和三类缓存登记，不宣称原生配件框已修复。当前 dev 已整体撤回旧实现，因此 `src/nbt/PackItem.cpp:175` 仍只登记配件，枪/弹药继续走原有 render origin 与弹药小图路径。现有配件 native 尝试、自绘框、mode 和 Shift 文本保持基线。新增 update hook 只计数并转发 origin，不写 mContent、不清格式缓存、不改变返回值。

### 三个问题的直接回答

| 问题 | 当前答案 | 证据/推断边界 |
| --- | --- | --- |
| `$update` 为什么从不触发？ | **尚未证实它从不触发，因此无法确认这个前提下的根因。** 已查清旧计数位置不正确：只计成功匹配后的调用，且原生路径锁定回退后完全停止计数。已有日志与这个逻辑盲区相容 | 计数缺陷是源码事实；用户现场究竟未进入、早退还是绑定覆写，不能从旧日志中区分。本轮尚无新 calls 日志，不把候选解释写成根因 |
| 相对当前 dev / 0.4.86 的实际行为变化？ | **提示内容、原生/自绘路线与 0.4.86 一致；新增观察 hook 和诊断，另有 0.4.88 版本与文档更新。** 枪/弹药仍走原生，配件仍保留基线 native 尝试、自绘退路和 mode/Shift；没有引入新的排版实现 | 源码比对确认 render 函数、生成路径、文本 builder 与配件 Shift 测试相同。整个程序并非字节或时序完全相同：有 hook 转发、原子计数和启用诊断时的日志开销；实际外观/覆盖待实机 |
| 是否存在可用有效入口？ | **已有 `$render` / Font 绘制入口有实机活动，适合绘制与观察；尚无经证实能让原生配件框重新测量的有效入口。** `$update` 本轮可以链接，但安装与实际入口覆盖仍待实机 | render/font 增长来自用户已有日志；它们不能证明 update 覆盖，也不能证明在 render 换文本会重新排版。没有证据支持现在改挂其它入口 |

若本轮获得 update=true、calls 始终为 0 的完整日志，再向 LL 提交 **核对实际实现与导出映射** 的请求：`bool HoverTextRenderer::$update(IClientInstance& client, UIControl& owner, UIScene const& scene)`，并附对应虚函数 `virtual bool HoverTextRenderer::update(IClientInstance& client, UIControl& owner, UIScene const& scene)`。请 LL 明确导出是否指向该版本虚表使用的真实函数体、是否存在折叠/内联/绕行，并提供文本绑定与尺寸测量的实际入口。当前缺的不是“再声明一遍可链接符号”，而是其运行时关联与调用阶段证据；若需更上层观察，精确申请线索列在下表，均未实施。不存在可依据现有头文件凭空保证有效的新 Hover 专属排版符号。

## 下一步判据与候选（本轮不改挂）

| 实机结果 | 能下的结论 | 下一步 |
| --- | --- | --- |
| update=false / code 非 0 | 安装失败；旧日志无警告不足以覆盖所有异常原因 | 检查 LL 安装返回码/版本/导出；原提示行为保持 |
| update=true，calls/windowCalls 增长 | $update 实际进入，排除“完全没挂到” | 对照 owner、slotUpdate 和 phase；下一轮再分析绑定覆写/排版时机，不马上改 hook |
| 启动 calls>0，悬停窗口 windowCalls=0 | 此窗口未进入，可能是缓存/可见性/场景差异 | 首次打开背包、移入新物品与静止 Shift 分别取样；不能断言引擎不用 update |
| 启动以来 calls 始终 0，slotUpdate 增长，render=hover_text 增长 | 观察到 Hover 的已安装入口无覆盖，而同签名槽位入口有覆盖 | 向 LL 核对符号地址、真实实现与虚表关联；才决定是否申请不同入口 |

| 候选精确声明 | 用途/当前证据 | 约束 |
| --- | --- | --- |
| `virtual bool HoverTextRenderer::update(IClientInstance&, UIControl&, UIScene const&)` | SDK HoverTextRenderer.h:34，运行时虚表真实目标尚未验证 | 直接取虚成员指针交 typed 宏会触发 LL virtualDetector；不猜槽号、不写表、不实施改挂 |
| `bool HoverTextRenderer::$update(IClientInstance&, UIControl&, UIScene const&)` | 当前已批准入口，SDK :57 仍 MCNAPI；上轮 client 链接通过，本轮仅观察 | 向 LL 申请确认导出与实际虚表实现是否一致，不能只把 MCNAPI 注释改名 |
| `void MinecraftUICustomRenderer::$frameUpdate(UIFrameUpdateContext&, UIControl&)` / `void MinecraftUICustomRenderer::$frameUpdate(MinecraftUIFrameUpdateContext&, UIControl&)` | SDK MinecraftUICustomRenderer.h:42,44；不同类、不同重载，只是候选线索 | 未获准新增，不实现；请求 LL 提供 HoverTextRenderer 排版/文本绑定的真实调用阶段 |
| `bool CustomRenderComponent::updateCustom(IClientInstance&, UIScene const&)` | SDK CustomRenderComponent.h:44，MCNAPI；可观察更上层 update 路由的申请线索 | 不同类、未获准，不取址/调用/新增 hook |
| `int UICustomRenderer::$getNumRenderPasses() const` | SDK UICustomRenderer.h:73，HoverTextRenderer 未声明自己的覆盖；不是排版证据 | 不同类且无法证明可触发排版，不新增 |

如果修正入口计数后仍为零，本轮到上述报告与诊断为止。任何改挂（含运行时虚表目标）都先给精确声明和证据，再由用户决定；不凭“virtual/$”命名自行假设地址关系。

## 改动与退路

| 文件:行号 | 改动/保持范围 | 验证 |
| --- | --- | --- |
| `src-client/client/ui/GunHud.cpp:145` | 原子入口累计计数、slot update 比较计数、hook 安装状态与返回码 | 不读取或保留物品对象 |
| `src-client/client/ui/GunHud.cpp:164`、`:178` | diag 窗口计数与最终 `[tooltip] hooks update=<bool> calls=<n>`；最多 64 行总预算 | 诊断默认关闭，窗口内有限输出 |
| `src-client/client/ui/GunHud.cpp:444` | 已有 PackSlotUpdate 函数体首行计数，不新增第二个 hook | 可区分 UI 普遍不更新与 Hover 入口不覆盖 |
| `src-client/client/ui/GunHud.cpp:559` | 唯一新增 PackTooltipUpdate，仅计数、诊断、原样 origin | 不写字段，不吞异常，不改返回值 |
| `src-client/client/ui/GunHud.cpp:808`、`:866` | hook 返回码、启动日志、成对卸载与结果日志 | 安装失败不改变绘制路线 |
| `src/nbt/PackItem.cpp:175`；`GunHud.cpp:583` | 和基线逐字相同：只缓存配件双态；原 render 文本和自绘路径未改 | 与 7c4ef1e 的函数体/文件比对 |
| `xmake.lua:6`、`tooth.json:5`、BP/RP manifest、`tests/ItemTooltipTests.cpp:53`、`README.md:21` | 0.4.86 → 0.4.88，LL 依赖及断言 26.60.7 不改；0.4.87 保留给并行皮肤工作 | manifest/version 断言与全量测试 |
| `CHANGELOG.md:11`、`docs/ROADMAP.md:3`、`:180`、`:297` | 明确第二轮只观察入口，原生配件排版待证据；状态符号不改 | 不把回退记录变成实机通过 |

| 情况 | 本轮行为 | 证据界限 |
| --- | --- | --- |
| hook 安装失败/抛异常 | 显示 update=false/code，继续原有 render；不扩展自绘范围 | 启动返回码必须实机取得 |
| hook 安装成功但 calls=0 | 继续基线绘制，不触发统一自绘，不再计采用帧 | 尚不能断定符号映射或 UI 路由哪一方有误 |
| 进入 update | 先计数，再透传 origin；mode 0 和配件自绘也不停止计数 | hook/诊断开销有少量原子操作，实际频率待实机 |
| origin 异常 | 保持原异常传播语义，没有字段修改需要还原 | 本轮不承诺解决引擎异常 |
| 枪/弹药 | 原生 origin 与小图路径；不登记配件双态缓存 | 源码不变；最终外观仍待一次回归 |
| 配件 | 0.4.86 的 native 尝试/既有自绘和 Shift；mode 1/0 含义不变 | 本轮未修复原生配件边框 |

本轮没有新增纯算法，没有为计数器实现新增镜像单测；运行基线全量测试与版本断言，并以源码范围比对核对枪/弹药绘制路径保持。真正的 hook 覆盖需要游戏日志，纯单测不能证明。

## 实机最小复现

| 步骤 | 操作 | 需回传证据 |
| --- | --- | --- |
| 1 | 主代理/用户部署本轮产物后启动客户端；本代理不部署/启停 | 启动 `[tooltip] hooks update=... calls=... code=... observeOnly=true`，包含版本/LL/MC |
| 2 | `/tacztooltip diag 5`，首次打开背包并悬停枪、弹药 | armed 和 end 两条 `[tooltip]`、完整 `[tooltip-diag]`；确认枪/弹药仍是原版风格且枪弹药小图正常 |
| 3 | 新开一次 diag 5，悬停配件，鼠标静止按/放左右 Shift | update-entry 的 owner、windowCalls、slotUpdate、render=hover_text；配件 Shift 名单、16 名上限和省略行保持 |
| 4 | `/tacztooltip mode 0`，diag 5，再 mode 1、diag 5 | update 计数与 mode/自绘无关；枪和弹药两种 mode 都保持原生；配件保持原有切换行为 |
| 5 | 容器界面、移出移入、关闭重开背包分别取样 | 区分“首次进入/物品变更才 update”和“整个会话完全不进入” |

| 字段 | 含义 |
| --- | --- |
| `[tooltip] hooks update` | bool 安装结果；code 为 hook 原返回码，catch 记 -1；不是调用次数 |
| calls | 会话存活期间进入 hook 的总次数，在任何业务守卫和 origin 之前递增，diag 不重置 |
| windowCalls / `[tooltip-diag] update` | 相对当前 diag 启动快照的入口次数，mode 不拦截 |
| slotUpdateCalls / `[tooltip-diag] slotUpdate` | 已有 InventoryItemRenderer::$update 在当前窗口的入口次数；只作对照，不证明 Hover 必须同频 |
| update-entry | 实际进入 Hover update，owner 为当次 UI 控件；其它 phase 不能替代该证据 |
| generate/render/font | 基线诊断计数；render=hover_text 是绘制控件名，不足以单独证明引擎对象虚表目标 |
| END / phase=end | 到期由下一次现有 UI/诊断回调输出；无回调时可能延迟；diag 0 停止时另有 phase=stop |

## 构建证据

| 项目 | 结果 |
| --- | --- |
| worktree/基线 | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-tooltip-native2`，feat-tooltip-native2，自 dev 7c4ef1e 创建，git worktree list 已核对 |
| 计划提交 | 7cfcccb，创建后立即提交；没有合并旧分支 |
| 观察提交 | c9c83cb，仅观察获批入口；a90c9c6，版本与记录 |
| 调查文档提交 | 6c42965，计数盲区、候选声明与停止条件；后续本次收尾仅改本文，补充实际验证结果与直接回答，不重新构建 |
| 构建环境 | 复制 merge-build/.xmake、symbol_missing.exe；_reference 为指向主树的 junction；未在 merge-build 构建/写入 |
| 流程 | feat-tooltip-native2-full.ps1：等待已有 xmake/tacz-tests；client → tests → server → client 配置 → stage，后台运行 |
| 双端流程 | client configure/build、tests build/run、server configure/build、client reconfigure、packet 检查全部退出 0；配置已回 client |
| 全量测试 | **910 用例 / 16,700,052 断言，0 failed / 0 skipped**；无新增算法，本轮未加镜像单测 |
| 最新源码 | `tests\ItemTooltipTests.cpp`，`2026-11-14T15:33:38.471949+00:00`；之后只改文档 |
| 测试 EXE | `2026-11-14T15:35:05.102321+00:00`，晚于全部源码修改（脚本断言） |
| client DLL | `2026-11-14T15:34:40.093308+00:00`；SHA256 `25CF5398D4AD69F0DE761407CD8501E8B3E5F53504948107A062F1B26B619445`；symbol_missing missing=0 / weak=0 |
| server DLL | `2026-11-14T15:40:05.462559+00:00`；SHA256 `0D8DEA03AB8F28E5A13E107CD1E04DFF69A4CFE8E1E3771DF897B36A368C65B8`；symbol_missing missing=0 / weak=0 |
| 包检查 | 25 packets；0 missing required receiving handlers；0 errors；没有新增网络包 |
| 源码/编码核对 | 10 个改动文件均 UTF-8 无 BOM、CRLF；git diff --check 通过；render 整体和生成/Shift 文本路径与基线相同；唯一新增 hook 是观察入口 |
| 证据文件 | artifacts/verification.json、build-and-tests.log、symbol_missing-client.json、symbol_missing-server.json、packet-handlers.txt、SHA256SUMS；验证脚本 tooltip-native2-verify.py 在 opencode 临时目录 |
| 实机 | 未部署/运行。新入口 calls 与安装返回码没有现场数据，配件原生排版尚未修复，也未改挂其它入口 |
| 产物位置 | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-tooltip-native2-artifacts`；不部署、不 push、不合并 |

## Hook 清单与升级核对表

按 `docs/SCOPE-LENS-D0-SURVEY-0.4.84.md:286` 第 5.3 节模板。本轮仅新增下面一个已获准入口；已有 PackSlotUpdate 只加计数，没有改挂。

| Hook ID | 源码文件/行 | 类+完整签名+重载选择 | SDK/MC版本及头SHA256 | 原声明MCAPI/虚/$thunk | 链接/安装结果 | CPU阶段/线程/重入 | GPU pass/target/格式/依赖 | 所有权及恢复 | 后端验收 | 升级动作/负责人 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| PackTooltipUpdate | `src-client/client/ui/GunHud.cpp:559` | `bool HoverTextRenderer::$update(IClientInstance&, UIControl&, UIScene const&)`，`LL_TYPE_INSTANCE_HOOK(PackTooltipUpdate, ll::memory::HookPriority::Normal, HoverTextRenderer, &HoverTextRenderer::$update, bool, IClientInstance& client, UIControl& owner, UIScene const& scene)` | LL 26.60.7 / MC 1.26.60；HoverTextRenderer.h SHA256 `20F3DCCDD55717E3395F0E57127E4C0F6E2F1B45964315365110B23745E4767A` | virtual update 的 $ 声明，头仍 MCNAPI；仅 hook 取址，不直接调用 | 本轮 client/server 产品链接通过，missing=0/weak=0；旧覆盖计数无效；安装与真正入口次数仍需实机 | 仅观察 UI update；thread/owner 由 diag 记录；原子入口计数，未持有锁跨 origin | 无新增 GPU pass/RT/材质，无绘制变化 | 不保留控件/物品对象，无文本写入，无恢复操作；disable 成对 unhook | 普通/deferred/RTX 外观回归待实机；只诊断不重做布局 | 升级维护者核对精确签名/头哈希、双端链接、返回码、无条件入口计数与 Inventory 对照；不猜虚槽 | 安装失败只报告，不改变基线 native/配件自绘；入口零时停在调查，不扩大自绘 |

| 升级检查 | 完成标准 |
| --- | --- |
| 类型/布局 | SDK HoverTextRenderer.h:34/57 的参数、const 与返回值同成员指针 static_assert；无字段依赖新增 |
| 双端导出 | client/server 产品链接及 symbol_missing 各自 missing=0/weak=0；server 不包含客户端 hook，仍独立核验 |
| 安装与覆盖 | `[tooltip] hooks update=true code=0` 以及 calls/windowCalls；不得再将匹配后计数当入口；按首次打开/静止/切物品分类实测 |
| 帧图/资源 | 无新增资源/pass；原有 render 路径逐字保持，确认枪/弹药 native 与图标 |
| 状态寿命 | 只有原子统计，无原生对象缓存新增；disable 确认卸载日志 |
| 视觉/性能 | 三类物品、Shift、mode 0/1、背包/容器；逐后端外观待实机，纯原子计数不代表零成本 |
| 回归/失效 | 不复用旧三类登记或全局采用状态机；若需同类其它入口，先精确报告并停下，未经批准不改挂 |
