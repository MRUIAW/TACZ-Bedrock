# 原生物品提示框 0.4.88

## 实现计划

| 阶段 | 工作 | 验收 |
| --- | --- | --- |
| 1 | 核对 0.4.82 / 0.4.84 文档、历史回退和 SDK 的 update 声明 | 明确布局时机和唯一新增 hook |
| 2 | 抽取可测试的原生路径与回退状态，补充表驱动测试 | 保留枪、配件、弹药与 Shift 文本逻辑 |
| 3 | 在 update 的 origin 前提供富文本，并保留自绘退路 | 安装、布局、异常和采用超时可诊断 |
| 4 | 更新版本、变更记录、路线图和 hook 升级核对表 | 版本 0.4.88，LL 26.60.7 不变 |
| 5 | 在本 worktree 构建客户端、测试、服务端并 stage | 两端符号检查、包检查、哈希和时间戳 |

## 约束与证据状态

- 分支从 dev 的 3b6a781 创建，只新增 HoverTextRenderer::$update 的类型化 hook。
- 不使用 RVA、手写修饰名、MCNAPI 或 idalib；SDK、参考资料与枪包只读。
- 不部署，不启停游戏或 BDS，不 push 或合并 dev。
- 源码可确认的行为与待实机验证的布局效果分别记录；构建通过不代表实机验证通过。
- 每完成一块提交一次，最终补充实际文件行号、测试与构建证据及实机步骤。

## 原理与证据等级

| 问题 | 结论 | 证据与等级 |
| --- | --- | --- |
| 0.4.82 为什么失败 | 旧 PackTooltipPaint 在 render 中改 mContent、清 mFormattedContent 与 mBoxDimensions，再调用 render origin；render 没有完成新的缓存排版时只能退回自绘。历史 CHANGELOG 的“原生排版”是当时意图，不能作验收证据 | `CHANGELOG.md:47`；`git show bdf0abd -- src-client/client/ui/GunHud.cpp`，源码与已有用户背景 |
| 0.4.84 为什么回退 | 05ed221 的 update 实现被 bdf0abd 撤回；D0 调查记录当时链接失败。不能把当时失败永久解释为函数不可用 | `docs/SCOPE-LENS-D0-SURVEY-0.4.84.md:180`；bdf0abd，历史证据 |
| 当前 SDK 声明 | `bool HoverTextRenderer::$update(IClientInstance&, UIControl&, UIScene const&)`，与任务声明一致；SDK 仍标 MCNAPI，实际是否可链接由本次两端构建检查决定 | SDK `HoverTextRenderer.h:57`；已有临时 `d0-link-probe2/results.json:130` 为 positive-DLL-link-0 |
| 为什么移到 update | 在既有 UI update 的 origin 前选择富文本，发生 Shift 变化时清旧布局与尺寸；成功后保持新文本及对应缓存，不把旧内容覆盖回去；返回 origin 结果或 changed，传播 UI dirtiness | `src-client/client/ui/GunHud.cpp:584`，源码确定 |
| 能否保证原生重新测量 | 不能只凭头文件保证。origin 可能读取控件绑定重新覆盖 mContent，或依据内部条件跳过重测；本版通过实际 layout/drawn 证据决定保留原生路径 | `src-client/client/ui/GunHud.cpp:648`；待实机 |
| 原生背景和边框 | 通过检查时调用原有 render origin，不自行替换 nine-patch；自绘背景只在手动模式、检查未通过或退路状态中使用 | 源码确定；最终外观、边缘裁剪和 hover delay 待实机 |
| Shift 与支持枪 | 复用现有前台/世界守卫的 tooltipShiftHeld、buildItemTooltip 和双态缓存；保持 16 把本地化枪名 + “……另有 N 把支持枪械” | `src/pack/ItemTooltip.cpp:108`、`:117`、`:120`；`tests/AttachmentTooltipTests.cpp:73`、`:88`，离线覆盖 |

## 改动与身份边界

| 文件:行号 | 改动 | 确定性 |
| --- | --- | --- |
| `src/nbt/PackItem.cpp:137`、`:175` | 沿用 readItemIdentity；配件登记双态，枪与弹药登记同文本双态；名字、lore、语言、NBT 都沿用 builder | 源码确定 |
| `src-client/client/ui/GunHud.h:12` | 静态提示登记入口，无新 hook | 源码确定 |
| `src-client/client/ui/GunHud.cpp:576` | 当前 world 的完整文本匹配；不凭可见名称猜物品，不保存 ItemStack 或控件对象所有权 | 源码确定；引擎是否保持原文待实机 |
| `src/pack/NativeTooltip.h:7`、`NativeTooltip.cpp:3` | 64 KiB 上限、容量/完整文本/有限正尺寸检查、8 帧状态机 | 源码确定；表驱动测试 |
| `tests/NativeTooltipTests.cpp:6` | 新增 6 个测试用例，测试资格、容量、采用、异常原因、帧去重、重试 | 离线结果见下节 |
| `xmake.lua:6`、`tooth.json:5`、BP/RP manifest、`tests/ItemTooltipTests.cpp:53`、`README.md:21` | 版本统一 0.4.88，LL 26.60.7 断言保持 | 源码确定 |
| `CHANGELOG.md:11`、`docs/ROADMAP.md:96` | 记录实现与待实机；状态符号不变 | 源码确定 |

完整文本必须先由既有 TACZ 身份读取路径生成并登记，才会在 update 中写入字段。其它物品不写 mContent，不清缓存，仍调用其 origin。缓存仍有 world 守卫及 64 键边界，枪械/弹药也共用该边界；多物品悬停导致键被淘汰时安全退回普通原生显示，不猜身份。

## 自检与退路矩阵

| 触发条件 | 检查/处理 | 日志与恢复 | 证据边界 |
| --- | --- | --- | --- |
| update 安装失败/抛异常 | hook 返回码与 catch；关闭本次原生路径，匹配 TACZ 内容走既有自绘 | hook-unavailable；一次警告，mode 1 只有 hook 已安装才能重试 | 源码确定；安装调用覆盖待实机 |
| 字段类型或 TypedStorage 尺寸变化 | static_assert 核对 string&、32 字节存储、精确成员函数指针 | 构建失败，阻止错误版本发布 | 编译验证，不假装运行时能修复 ABI |
| 字符串长度/容量不合理或字节不可读 | 长度不超过 64 KiB、size <= capacity、capacity <= 256 KiB；ReadProcessMemory 复制边界内字节 | layout-invalid，锁定退路；formatted 单独失败时仍能凭有效 content 画自绘 | 源码确定；无法证明任意 ABI 错位安全 |
| content 本身无法读取 | 无可信物品身份，不能凭无效内存生成自绘；不写字段，调用既有 origin | layout-invalid；后续能读且匹配的 TACZ 框走自绘 | 明确限制：不是任意损坏内存的恢复保证 |
| update origin 抛异常 | 只调用一次 origin；交换回验证过的旧文本/旧排版，恢复旧 box，返回 dirty | origin-exception，一次警告；随后自绘 | 源码确定，未注入引擎异常 |
| render origin 抛异常 | 捕获，关闭原生路径，当前进入既有自绘分支，不重试 origin | origin-exception | 引擎已部分提交绘制时可能叠加，待实机 |
| 原生未采用新文本 | 完整 content 相等、去格式/折行空白后完整 formatted 相等、尺寸有限且正；Font::$drawCached 期间目标可见文本出现 | native-box 的 layout/drawn/pending；8 个不同可见帧后 not-adopted，限制一次警告 | 观察实际字体入口，不等于 GPU 像素证明 |
| 同帧多 pass | 使用 AfterUIRenderEvent 帧序号去重，alpha <= 0 不消耗预算 | pending 每帧最多加一 | 此事件与实际 UI 缓存节奏待实机 |
| 人工关闭 | mode 0：匹配 TACZ 全部用现有自绘框 | self-box requested=0 | 源码确定 |
| 人工重试 | mode 1：清除回退状态与警告限额，保留已安装 hook | requested=1；需重新观察采用证据 | 不重新安装失败 hook，不掩盖缺失符号 |

状态锁不跨 origin，字段不手写偏移、不调用额外 MCNAPI。异常拦截只用于已匹配 TACZ 的新路径；其它物品 origin 的原有行为保持。缺失导出会阻断链接/符号验收，运行时安装失败才是自绘退路可处理的情况。

## 实机步骤与诊断读法

| 步骤 | 操作 | 应记录的结果 |
| --- | --- | --- |
| 1 | 由主代理/用户部署验收后，使用客户端 0.4.88，执行 `/tacztooltip mode 1`，再 `/tacztooltip diag 5` | armed；安装日志 tooltipUpdate=true；5 秒内最多 64 行，结束 END；本任务没有部署 |
| 2 | 悬停枪械一次，再悬停弹药一次 | 文本、弹数、弹药小图正确；native-box layout=1/drawn=1/pending=0/fallback=none；原生边框覆盖全文 |
| 3 | 悬停配件一次，鼠标静止，按住/松开左右 Shift | 立即切换提示/支持列表；16 名上限与省略数正确；update 增加；changed=1 后 source=1，native-box 尺寸随文本变化 |
| 4 | 执行 `/tacztooltip mode 0` 再悬停三类物品；然后 mode 1 | mode 0 为现有紫边自绘；mode 1 重新等待采用；形状、位置、内容无双框/残留 |
| 5 | 对普通原版物品、另一配件、容器、窗口边缘和小 GUI 重复 | 普通物品无 TACZ 改写；配件支持名单不串；原生边缘布局/缩放待确认 |
| 6 | Alt+Tab、退出/重进、切语言、长 lore | 前台 Shift 与世界缓存正确；小图与自定义 lore 不丢；无上世界幽灵框 |

| 字段/阶段 | 读法 |
| --- | --- |
| generate / update / render / font | 当前诊断窗口累计调用；render 增而 generate 不增支持“生成缓存后重复绘制”；不能推为每帧保证 |
| update changed/source/formattedBytes | changed 是进入 origin 前是否切换，source 表示 origin 后是否仍保留目标内容；source=0 支持 origin 覆写绑定的解释 |
| native-box layout/drawn | layout=1 表示完整文本和 box 检查通过；drawn=1 表示原生 Font 调用观察到目标全文，二者同时满足才算采用 |
| pending/fallback | 连续未采用可见帧数；到 8 自动 not-adopted；self-box 表示当前使用自绘，mode 1 可清状态重试 |
| native / matched | native 是未匹配当前登记文本，matched 是已匹配；只有 matched 才允许写文本/自绘，不据名称盲猜 |
| shift/queueShift/asyncShift/thread | 最终守卫后键态、线程队列读键、异步物理键态与线程；与前台/世界状态一起解释 |

原生 update 的排版实现、静止时 callback 频率、原生边框/背景/Shift 的最终像素效果和普通/deferred/RTX 三后端都尚待实机。没有用 IDA 或声称反汇编确认引擎内部行为。

## 构建证据（2026-11-14，UTC）

| 项目 | 结果 |
| --- | --- |
| worktree | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-tooltip-native`，分支 feat-tooltip-native，基线 dev 3b6a781 |
| 环境 | 只读复制 merge-build/.xmake、symbol_missing.exe；_reference junction 指向主树；独立后台脚本等待其它 xmake/tacz-tests |
| 客户端 | configure/build 退出 0；产品 DLL 实际链接通过，新增 update hook 的导入已解析；安装/调用仍待实机 |
| 全量测试 | **920/920 用例，16,964,593/16,964,593 断言，0 failed / 0 skipped**；新增 6 个独立用例，本次发现的基线为 914（旧性能文档的 906 是历史数字，不用来截断本次测试） |
| 最新源码 | `tests/NativeTooltipTests.cpp`，`2026-11-14T14:14:20.480481+00:00`；之后只改文档 |
| 测试 EXE | `2026-11-14T14:15:51.477560+00:00`，晚于最后源码修改，已脚本断言 |
| 客户端 DLL | `2026-11-14T14:15:21.604033+00:00`；SHA256 `F442DCC5AD15D41FDF8375B947431E11B98B5F4A4BEDF4DE58ADAEE3EE9C88F3` |
| 服务端 | configure 退出 0，build 退出 -1，LNK2019/LNK2001/LNK1120；唯一缺失是已有 `ItemStack::ItemStack()` 默认构造函数，引用来自 AmmoItem/AttachmentItem/PackItem/StackLimitProbe；不是新 hook（server 不编译 GunHud）；未生成本轮有效 server DLL，SHA256 不提供 |
| 缺失符号证据 | worktree 的 `symbol_missing.json`、artifacts 的 `symbol_missing-server.json` 与完整链接日志；只读查看的 merge-build 报告也包含同一已有构造函数缺失；没有手写修饰名或新增实现来绕过它 |
| symbol_missing | **client missing=0 / weak=0；server missing=1 / weak=0**。未达到双端 missing=0 的验收要求，需主代理处理 bedrockdata/SDK 默认构造函数导出后重跑 server |
| 包检查 | `python scripts/check-packet-handlers.py`：25 packets，0 missing required receiving handlers，0 errors |
| 收尾 | server 失败后单独执行 client reconfigure，退出 0；stage 客户端与 packs，保存失败证据；server 目录为空，不能误认为双端产物齐全 |
| 字节/范围 | 15 个改动文件 UTF-8 无 BOM、CRLF；git diff dev --check 通过；新增 hook 恰好 PackTooltipUpdate；ROADMAP 状态符号数量不变 |
| 产物 | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-tooltip-native-artifacts`；不部署、不 push、不合并 dev |
| 独立证据 | artifacts 的 `verification.json`、`build-and-tests.log`、`symbol_missing-client.json`、`symbol_missing-server.json`、`packet-handlers.txt`、`SHA256SUMS`；脚本为临时目录的 feat-tooltip-native-full.ps1 / tooltip-native-finish.ps1 / tooltip-native-verify.py |

| 阶段提交 | 内容 |
| --- | --- |
| 3c1a1d1 | 先提交实现计划 |
| 3210982 | 纯逻辑、表驱动测试 |
| 036ff0f | update hook 与诊断/自绘接线 |
| a4f55f6 | 0.4.88 版本与记录 |
| 00d62c0 | 自绘小图及排版字段失效隔离 |
| d73ea72 | 中文说明和升级核对清单 |
| 最终 feat 提交 | 补实际构建结果与服务端既有导出阻塞，提交标题遵循任务指定 |

## Hook 清单与升级核对表

按 `docs/SCOPE-LENS-D0-SURVEY-0.4.84.md:286` 第 5.3 节模板，实际新增入口只有下面一项；已有 render/Font/PackTooltip 入口只是修改函数体。

| Hook ID | 源码文件/行 | 类+完整签名+重载选择 | SDK/MC版本及头SHA256 | 原声明MCAPI/虚/$thunk | 链接/安装结果 | CPU阶段/线程/重入 | GPU pass/target/格式/依赖 | 所有权及恢复 | 后端验收 | 升级动作/负责人 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| PackTooltipUpdate | `src-client/client/ui/GunHud.cpp:584` | `bool HoverTextRenderer::$update(IClientInstance&, UIControl&, UIScene const&)`；`LL_TYPE_INSTANCE_HOOK(PackTooltipUpdate, ll::memory::HookPriority::Normal, HoverTextRenderer, &HoverTextRenderer::$update, bool, IClientInstance& client, UIControl& owner, UIScene const& scene)` | LL 26.60.7 / MC 1.26.60；HoverTextRenderer.h SHA256 `20F3DCCDD55717E3395F0E57127E4C0F6E2F1B45964315365110B23745E4767A`；基类 HoverRenderer.h SHA256 `FE7683B85B00EBA2A583B3145FE8BB1A40D56A0CBB23B0298F2E641D283808DE` | 原 virtual update 的 $thunk，头仍 MCNAPI；仅获批取址 hook，无额外直接调用 | 新 bedrockdata 探针与 client 产品链接通过，client missing/weak=0；server 无此 hook，既有默认构造导出阻塞；安装/调用待实机 | UI update，线程由 diag 记录；锁不跨 origin；不保存原生对象，Font 观察用 thread_local scope 恢复 | 不添加 GPU pass/RT；原生排版与 render 继续使用原 UI 依赖 | 内容变化时设置文本/清缓存；成功保留对应缓存，异常恢复旧字符串和尺寸；切世界清值缓存，disable unhook | 普通/deferred/RTX 待实机 | 升级维护者核对头哈希、精确签名、TypedStorage、双端符号与安装调用；不沿用 RVA/槽号 | 运行时安装失败/布局/异常/采用超时转现有自绘，日志一次；链接失败阻止发布 |

| 升级检查 | 完成标准 |
| --- | --- |
| 类型/布局 | 比对 SDK HoverTextRenderer.h:34/57 与 HoverRenderer.h:20–25；成员指针 static_assert 和 string/TypedStorage 尺寸必须通过；不修改 SDK |
| 双端导出 | 重新跑 client/server 产品链接和各自 symbol_missing missing=0/weak=0；保留独立报告，不能把 MCNAPI 注释当结论 |
| 安装与覆盖 | tooltipUpdate=true，悬停三类物品，diag update 确有增加；静止 Shift 两向变化，并检查 source/layout/drawn；hook 返回 0 不是覆盖保证 |
| 帧图/资源 | 无新资源；验证原生与自绘小图/flush、边缘布局和缓存 alpha，避免将 CPU Font 调用当 GPU 像素验收 |
| 状态寿命 | 换世界、重进、手动 mode、异常退路均不保留 ItemStack/控件所有权；disable 成对 unhook |
| 视觉/性能 | 普通/deferred/RTX 各测三类物品、Shift、GUI 缩放和长文本；观察缓存读取/文本检查的 CPU 成本 |
| 回归/失效 | 安装失败/invalid/origin-exception/not-adopted 保留现有自绘；warning 限一次直到显式重试；若需第二个新 hook，先报告精确声明，不在此实现 |
