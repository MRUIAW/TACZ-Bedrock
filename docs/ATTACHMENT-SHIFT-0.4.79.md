# 0.4.79 配件 Shift 提示修复

| 项目 | 当前证据 | 状态 |
| --- | --- | --- |
| 生成入口 | `src/nbt/PackItem.cpp:137` 的既有 `getFormattedHovertext` hook 调用 `buildItemTooltip`，生成时读取 Shift | 源码确定 |
| 绘制入口 | `src-client/client/ui/GunHud.cpp:559` 的既有 `HoverTextRenderer::$render` hook；字体绘制走既有 `Font::$drawCached` hook（`:542`） | 源码确定 |
| 原生缓存 | LL SDK `HoverRenderer.h:20` 包含 `mContent`、`mFormattedContent`、`mBoxDimensions`；不等同于证明每帧生成/只生成一次 | 源码确定，调用频率待实机 |
| Java 上限 | `ClientAttachmentItemTooltip.java:66,81,101,114,136`：每行 16 个图标，遍历全部允许枪械，无总数截断 | 源码确定 |
| 用户问题 | 0.4.78 悬停配件后按住 Shift，仍显示按键提示 | 用户实机反馈 |

本次未运行游戏，不存在可声称已经取得的实机调用频率日志。用户反馈证明表象未刷新，尚不能区分“生成只发生一次”和“生成时读键为 false”。先核对上述生成/缓存/绘制路径，再增加可复现实机证据的日志，采用能同时覆盖两条嫌疑路径的方案 b。所有实机项目均未验收。

| 项目 | 修复与理由 | 证据等级 |
| --- | --- | --- |
| 持续更新 | 生成时缓存同一配件的 Shift 开/关文本，含自定义名字、lore、包名；既有 HoverText render 每次进入时按当前键态选择 | 源码确定；该入口悬停静止时是否持续进入待日志确认 |
| 缓存匹配 | 按当前 renderer 的 `mContent` 完整文本匹配；标题末尾附加仅含格式码的配件 ID 编码，区分同名同摘要但支持列表不同的物品；只保留字符串，不保留 ItemStack/控件/renderer 指针；最多 64 个键，换世界清空 | 源码确定；无可见 glyph 的编码有离线测试；原生 mContent 是否保持原文/格式码待实机 |
| 背景测量 | 匹配的配件在既有 render hook 内同时测量、绘制文本与背景，沿用控件 alpha；不用只替换 Font 文本而遗留旧背景尺寸 | 源码确定；背景位置/样式/裁剪待实机 |
| Shift 来源 | 前台进程 + worldToken 守卫，Win32 `GetAsyncKeyState` 高位读取左右 Shift，避免依赖生成/渲染线程的 GetKeyState 输入队列快照；不使用低位 pressed 标志 | 源码确定；前台切换/双 Shift 待实机；本项目旧组合键仍使用 GetKeyState，并无已验证的异步轮询先例 |
| 支持枪列表 | 仍用共享 allowAttachment 与递归 tag 规则；最多 16 个本地化枪名 + 1 行省略数量，空集合只显示标题；未改允许规则 | 离线覆盖；这里的 16 是 Bedrock 文本适配上限，**不是 Java 总数限制** |
| 视口 | 文字和背景一起缩放至视口范围；使用既有 bitmapFont、getLineLength、drawText、fillRectangle 和 flush；没有新增原生符号 | 源码确定；极小视口/长 lore 可能缩小到难读，未实现滚动 |
| 原生回退 | 未匹配、字体未就绪、视口无效时调用既有 origin，保留静态提示 | 源码确定 |
| hook 边界 | 只改原有 PackTooltip、PackTooltipPaint、PackTooltipFont 的函数体；未挂接 HoverTextRenderer::$update（SDK 标为 MCNAPI） | 源码确定；不需要新 hook 完成本版实现，但效果待实机 |

| 诊断命令 | 行为 |
| --- | --- |
| `/tacztooltip diag 30` | 客户端只读；允许 0..60 秒，默认关闭；正数重新计数；含 armed/END 在内最多 64 行 |
| `/tacztooltip diag 0` | 停止；重开时清空预算/计数；非法秒数拒绝 |
| 输出位置 | 客户端 LeviLamina 的 TACZ 日志中搜索 `[tooltip-diag]`；不新增网络包，不发往 BDS |
| 字段 | elapsedMs、phase、id/control、owner（地址仅作 id）、shift（最终守卫后）、queueShift（旧 GetKeyState）、asyncShift（物理高位）、generate/render/font 累计次数、thread |
| 输出频率 | 每秒一次摘要 + 最多 16 个不同 phase/控件/键态边沿；到期一次 END；不是每帧写日志；绘制匹配时为 matched，否则 native |
| 解释生成频率 | 同一控件静止数秒，render 递增而 generate 不增：支持“缓存后重复绘制”；generate 和 render 同增：说明该时段重建；不能拿累计次数代替绝对的引擎每帧保证 |
| 解释读键 | 按住 Shift 时 asyncShift=true、queueShift=false：支持“线程输入队列读键不一致”；shift=false 时还应核对是否前台/世界失效 |
| 匹配失败 | native + contentBytes/formattedBytes 帮助定位文本已变形/缓存入口；此时保持原生提示，勿声称已修复 |
| Font 计数 | 自绘配件绕过原生 HoverText origin，font 可以不增；其它原生提示仍经 Font hook；不能把 font=0 单独当成没有绘制 |

| 实机步骤 | 操作 | 预期与需要回传的证据 |
| --- | --- | --- |
| 1 | 使用 0.4.79 客户端进入单人/BDS；先确认既有 `/tacz give`/`attach`/`detach` 仍可用，再执行 `/tacztooltip diag 30`，打开背包，悬停 TA31 | 客户端诊断与原有服务端 `/tacz` 共名命令路由须回归；名称、倍率、红绿摘要、灰色 Shift、包名正常；提供生成与 matched/native 日志 |
| 2 | 鼠标不动，按住左 Shift 2 秒、松开 2 秒，重复右 Shift；再试左右同时按、只松一边 | 当前提示即时切换为支持枪械列表/还原提示；记录是否仍需移出再进入；提供 generate/render 与 queueShift/asyncShift 变化 |
| 3 | 保持 Shift 切到另一配件，再松开 | 枪名对应当前配件；不串前一配件的名字、lore、支持列表或包名 |
| 4 | 在背包、容器分别悬停；鼠标拿起配件后移到空位/其它物品 | 提示归属正确，无幽灵框/串物品；若引擎本就不显示拿起物品提示，保留其行为，不新增悬停源 |
| 5 | 重复测试中文/英文、窗口边缘、小 GUI、大量支持枪、自定义名字/lore | 背景覆盖完整文本，最多 16 个枪名与正确省略数量；长文本缩放可读性待确认 |
| 6 | 悬停时 Alt+Tab、放开 Shift、切回；退出重进 | 不把后台键态显示为 held，不保留上世界文本；检查新悬停仍能切换 |
| 7 | 等待 END 或 `/tacztooltip diag 0` | 诊断停止；把本次 armed 到 END 的完整客户端日志（不要只摘一行）、版本号、操作顺序及异常截图交回主代理/用户；诊断本身不上传任何内容 |

| 未确认/后续 | 处理 |
| --- | --- |
| 引擎 update/render 调用频率 | SDK 声明与缓存成员不能证明实现；本版无游戏日志、无 IDA 操作，须用上面的计数实测 |
| 若静止时 render 也不再调用 | 现有方案无法跨越整个 UI 缓存；需评估 `HoverTextRenderer::$update` 的可靠可用入口/符号与 dirtiness 传播，**不得直接新增 hook**；SDK 该 thunk 为 MCNAPI，本版未调用/挂接 |
| 若 mContent 不等于原文 | 根据 native/matched 和长度字段定位，先评估既有 render/Font hook 内的安全匹配；不能仅凭显示相同就猜配件 id |
| 原生布局差异 | 配件匹配时使用相同文本测量与自绘深色框，未保持原生 nine-patch 样式/原生 hover delay 的全部内部细节；出现问题应回传日志，不能视为实机通过 |

| 改动分类 | 文件 |
| --- | --- |
| 生成与离线逻辑 | `src/nbt/PackItem.cpp`、`src/pack/ItemTooltip.cpp`、`src/pack/ItemTooltip.h` |
| 客户端绘制与诊断 | `src-client/client/ui/GunHud.cpp`、`GunHud.h`、`src-client/client/gameplay/ClientShooter.cpp`、`ClientShooter.h` |
| 翻译与测试 | `resources/tacz/lang/en_us.json`、`zh_cn.json`、`tests/AttachmentTooltipTests.cpp`、`tests/ItemTooltipTests.cpp` |
| 版本与文档 | `xmake.lua`、`tooth.json`、BP/RP manifest、README 版本句、CHANGELOG、docs/ROADMAP、本文件；LL 26.60.7 断言不动；阶段 7 状态符号不改 |

暂存目录为 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\fix-attachment-shift-artifacts`，不部署、不 push、不合并 dev。

| 实现定位（文件:行号） | 内容 |
| --- | --- |
| `src/nbt/PackItem.cpp:137`、`:168` | 原有生成 hook，生成计数、双文本、lore 与不可见身份编码接线 |
| `src-client/client/gameplay/ClientShooter.cpp:987` | 前台/世界守卫与 Shift 物理高位 |
| `src-client/client/ui/GunHud.cpp:146`、`:727` | 有界诊断计数/命令注册 |
| `src-client/client/ui/GunHud.cpp:559`、`:781` | 现有绘制 hook 内匹配/选择/测量/绘制；缓存登记 |
| `src/pack/ItemTooltip.cpp:108`、`:129`、`:139` | 支持枪名上限/省略计数、逐行文本、身份格式码 |
| `src/pack/ItemTooltip.h:35`、`tests/AttachmentTooltipTests.cpp:73` | 文本上限/双态选择，Shift 往返、0/1/16/17/256 数量与空行/身份编码离线用例 |

| Win32 官方语义核对 | 结论 |
| --- | --- |
| Microsoft Learn《GetKeyState function (winuser.h)》Remarks | 键态随调用线程从消息队列取出键盘消息而更新；不代表读取当下的物理状态 |
| Microsoft Learn《GetAsyncKeyState function (winuser.h)》Return value / Remarks | 返回值高位表示调用时是否按下；低位 since-last-call 不可靠，不可用于持续 held；本版只用高位；桌面/UIPI 等限制可能返回 0 |

上述 API 语义只说明为何不应在任意渲染线程依赖 GetKeyState，不能证明 0.4.78 实机的根因一定是读键；实际仍需诊断两列对比。

| 最终离线验证（2026-11-14，本地时间） | 结果 |
| --- | --- |
| worktree / 分支 | `C:\Users\MRUIAW\AppData\Local\Temp\opencode\fix-attachment-shift` / `fix-attachment-shift`；从 dev `6c628d9` 建立，git worktree list 路径已核对；一个提交，逐块 amend |
| 构建环境 | 仅只读复制 merge-build 的 .xmake / symbol_missing.exe；_reference junction 指向主树参考源；构建脚本等待其它 xmake/tacz-tests 结束后后台运行；未在 merge-build 构建 |
| 构建顺序 | client configure/build → tests build/run → server configure/build → client reconfigure → stage；全部退出 0；最终回 client 配置 |
| 全量测试 | 865 用例（基线 861 + 新增 4）、16,608,320 断言，全部通过，0 失败、0 跳过 |
| 最新源码 | `tests/AttachmentTooltipTests.cpp`，`2026-11-14T13:35:24.319747` |
| 测试 EXE | `2026-11-14T13:36:02.489391`，晚于最后源码修改：True |
| client DLL | `2026-11-14T13:35:53.563072`，SHA256 `F2E48AF42C4EC35CA540BCE1DD223CAD9999A7F798A0EF75EBCED716EF06E645` |
| server DLL | `2026-11-14T13:39:59.828636`，SHA256 `9C8959C83F7F868A0E780108E14D3046754D338729A3FB319B6EC3FAB3BE959A` |
| symbol_missing | client missing=0 / weak=0；server missing=0 / weak=0；各自独立 JSON 报告已暂存 |
| packet 检查 | `python scripts/check-packet-handlers.py`：25 packets；0 missing required receiving handlers；0 errors |
| 源码边界核对 | 原有 hook 名称与数量完全一致；新增显式原生成员取址引用 0；LL 依赖断言未变；src/net 与 src-server/server 无差异 |
| 字节检查 | 19 个改动文件均 UTF-8 无 BOM、CRLF；git diff --check 通过；README 只有 1 行版本句替换 |
| 证据文件 | artifacts 的 `build.log`、`validation.json`、`symbol_missing-client.json`、`symbol_missing-server.json`、`packet-handlers.txt`、`SHA256SUMS`；构建与验证脚本在 opencode 临时目录 |
| 实机 | 未运行、未部署。生成缓存频率、mContent 匹配、静止刷新、视觉布局、客户端/服务端 `/tacz` 同名路由仍待实机 |
