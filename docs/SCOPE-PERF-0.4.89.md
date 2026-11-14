# 0.4.89 瞄具窗口性能重做

交付结论：默认 A 保留 0.4.85 的逐组缓冲、矩阵和 `renderMesh(...,0,count)` 提交约定，仅优化 CPU 裁剪并增加计时。B 默认关闭，仍是已知曾造成错误几何的实验。`a14f404` 修正的元数据读取只在 B 内执行，默认 A 不执行该检查。本轮源码构建及离线验证通过，0.4.89 的视觉、FPS 和三后端实机回归尚未验收。

## 初始计划

| 阶段 | 实施 | 验收 |
| --- | --- | --- |
| 1 | 从 dev 7c4ef1e 建立 feat-scope-perf2，立即提交计划 | 核对 worktree 路径在 C:/Users/MRUIAW 下，不合并旧分支 |
| 2 | 调查共享 QuadList Mesh 范围参数，区分源码证据、实机证据与推断 | 不把 SDK 参数名或离线顶点测试当作 GPU 语义证明 |
| 3 | A：复用纯 CPU 裁剪优化与冻结 0.4.85 参考，默认开启 | 保持逐组双缓冲、原局部原点、原矩阵和 renderMesh(...,0,count) 提交方式 |
| 4 | B：共享缓冲范围提交设为运行时实验功能，默认关闭 | 客户端 /taczscope perf 0 或 1；开启打印警告；分段计时保留 |
| 5 | 更新 0.4.86→0.4.89 字符串、CHANGELOG、ROADMAP 与本文 | LL 26.60.7 断言不变，不改阶段状态符号 |
| 6 | 隔离后台 client→tests→packet→server→恢复 client→stage | 两端符号为 0、全量测试、EXE 时间戳、SHA256、CRLF/UTF-8 无 BOM |

## 已知问题与边界

| 证据 | 结论 |
| --- | --- |
| 用户 0.4.87 实机 | ACOG 出现大量黑色碎片和尖刺，视觉未通过；dev 已整体 revert，不能直接合并旧分支 |
| 用户性能观测 | AK47+ACOG CPUmean≈1.0 ms、uploadsMax=2、clipMean≈1.4–1.7 ms、FPS≈193；性能改善不抵消视觉失败 |
| 本轮默认策略 | 优先恢复已验收的引擎提交路径，仅改变 CPU 算法；范围合并默认关闭，未证明前不建议启用 |
| 操作约束 | 不新增 hook/网络包、不调用 MCNAPI、不使用 IDA、不部署、不启停游戏/BDS、不改主树或 merge-build |

## 原因调查：能证明的范围

| 类别 | 证据 | 结论 |
| --- | --- | --- |
| 实机确定 | 用户安装 ACOG 后见黑碎片/尖刺，0.4.87 共享范围方案验收失败；此前 0.4.85 逐组方案已验收 | 离线几何相等不足以证明共享 Mesh 提交正确，不应将该实验设为默认 |
| 源码确定 | 旧 `Batch::append` 用 `vertices.size()` 记录 first，count=片段顶点数；旧 renderer 传 first×sides、count×sides。本轮保留诊断版本见 `src/model/ScopeWindow.cpp:320`、`src-client/client/render/GunRenderer.cpp:1065` | 0.4.87 传的是**顶点单位**，没有将四顶点 quad 换成六个三角形索引，也没有单独的 baseVertex 参数 |
| 源码确定 | SDK `Mesh.h:127–145` 的两个 uint 仅命名 startOffset/count；Mesh 继承 IndexBufferContainer；MeshData 有 mPositions 和 mIndices | 证明接口涉及索引缓冲的可能性；**头文件没有给出单位或 QuadList 转换实现，不能断言两个 uint 都是索引单位** |
| 源码确定 | `src-client/client/render/PlayerArms.cpp:141` 对 24 个顶点以 QuadList begin，`:149` end，再于 `:309` 调用 renderMesh(...,0,24)；原枪体也以 0、上传顶点数调用 | 零起点整网格路径是已使用、已验收的约定。若 count 原样是三角形索引数，6 个 quad 应需 36；现有 24 调用说明至少存在 primitive 解释/转换等细节，不能简单改成全部乘 6/4 |
| 源码确定 | Tessellator.h 只有 begin/end 声明，没有可读实现；本地参考未找到 Mesh/Tessellator 实现 | **不能确定** QuadList 在 end、HAL 生成还是 renderMesh 中转成三角形索引；也不能确认 start 与 count 是否同单位。没有为调查调用 MCNAPI/IDA/hook |
| 推断 | 每组局部坐标/原点不同，但共享缓冲里各段仍各自局部化；每次 draw 用该组矩阵×原点恢复 | 只有范围准确选中对应段才成立。若范围忽略、按索引/字节解释、未保持 quad 边界或整网格被重复提交，其他段会被错误骨骼矩阵变换，能够解释尖刺/碎片。**具体内部原因未证实** |
| 决策 | 缺少非零范围语义证据，用户实机已证明失败 | 不猜 start×6/4 或字节偏移，不建议 B 默认开启；A 恢复每组独立 Mesh，始终 start=0，消除跨组范围依赖 |

示例仅用于说明风险：第二段从第 8 个顶点开始、含 4 顶点，旧调用 `(8,4)`。若内部 start 是六索引 quad 流的索引，则候选起点会是 12；但 count 的现有整网格用法仍为 4，不能据此推出应传 `(12,6)`。若引擎未按预期裁范围，段内保留的不同局部原点进一步放大错误。矩阵 push/pop 正确不能纠正取错顶点/索引的问题。

本版 B 在首次非零范围提交时输出 `[scope-range]`：原 firstVertex/vertexCount、sides、passedStart/Count、nativeMode/nativeVertexCount、CPUpositions/CPUindices。该信息只读 SDK 已公开字段；CPU 数据可能被 end 移走，0 长度不证明 GPU 无索引。它用于后续取证，**不构成范围修复**。没有证据前不应拿 B 正常游玩。

## A / B 实现与行为

| 部分 | 默认状态与实现 | 预期及限制 |
| --- | --- | --- |
| A 纯 CPU | 默认启用：mask bounds/边线预计算、凸半平面快速判定、near 全内快速通过、片段投影缓存、原地 clean、12 点内联 Face（自动溢出 vector） | 保持原求交 t、属性插值、near/w/depth 处理与输出顺序；不修改 O/W、eye-box、ocular0、ring 或 scope_pos+scope_view |
| A 引擎提交 | 每组 outside/changing 独立 Mesh，各自 localMeshOrigin；使用原 uploadMesh 与原 `renderMesh(...,0,count)` | 原逐组缓存相等才复用，不新增非零范围；上传次数/调用数仍可能接近 0.4.85，不承诺约 1 ms 总 CPUmean |
| B 范围合并 | **默认关闭**。客户端 `/taczscope perf 1` 显式启用；保留旧共享静态/动态 Mesh 与范围方法用于比较 | 曾实机有错误几何，不是修好的快速路径；理论稳定帧 2 上传，但需复核引擎语义，未获证据不推荐开启 |
| 切换 | `/taczscope perf 0` 恢复 A；仅接受整数 0/1。切换清两类窗口缓存并重置统计，状态受 cacheMutex 保护 | 避免旧模式 Mesh/统计残留；再次输入 1 不重复警告；0→1 每次转换警告一次 |
| 生命周期 | 新进程/新 PerformanceMode 初始 false；离开世界、disable 复位 0；不持久化、不联网 | 世界切换后的下一次正常绘制走 A，用户需要主动重新 opt in B |
| 无 ACOG | 原无瞄具、红点与其它瞄具路径不变，A/B 仅在有效 ACOG 窗口分支内选择 | 未新增 hook、网络包、MCAPI 入口；非 ACOG 不做窗口裁剪/范围构建 |

审计 `scope-perf2-audit.py` 对比当前默认 drawWindowGroup 与基线 7c4ef1e：移除计时代码后函数文本完全一致；同时核对冻结测试参考与 0.4.85 a524c72 完全一致（直到 subtract 结束）。这比只比较 CPU 输出进一步覆盖提交方式的静态不变性，但仍不能代替本轮实机回归。

### A 与 0.4.85 的引擎提交逐项对照

`git diff a524c72 7c4ef1e -- src-client/client/render/GunRenderer.cpp` 为空，因此上述基线函数审计也直接对应 0.4.85。以下行号均为本轮源码 `a14f404`；表中的“一致”指输入几何相同时的引擎调用与数据组织约定，不表示 CPU 指令、耗时、缓存地址或 GPU 资源对象身份相同。

| 项目 | 0.4.89 默认 A，与 0.4.85 对照 | 源码依据 |
| --- | --- | --- |
| 缓冲归属与拆分 | 一致：每个 rigid group 保留独立 WindowMesh，outside/changing 各一个 Mesh；不跨组共享静态/动态 Mesh | `src-client/client/render/GunRenderer.cpp:149`、`:932`、`:945` |
| 缓存与顺序 | 一致：twoSided 及逐 position/UV/normal 精确相等才复用；空片段不上传；组内 outside→changing；瞄具 Ring→Body→Ocular→Physical，枪体保留原 opaque/alpha 顺序 | `GunRenderer.cpp:900`、`:935`、`:949`、`:1112`、`:1523`（同上目录） |
| 上传局部坐标 | 一致：每个片段各自计算 `localMeshOrigin(vertices)`，上传前逐顶点减去该 origin，不把骨骼矩阵烘焙进顶点 | `GunRenderer.cpp:939`、`:940`；`src/model/LocalMeshFrame.cpp:6` |
| Tessellator 与顶点属性 | 一致：同一 buffer resource service，QuadList，count=顶点数×sides，白色；相同 pos/UV/normal 写入和双面逆绕序/反法线；`end(Buffered,"tacz gun",SupplementaryFieldAutoGenerationMode{})` | `GunRenderer.cpp:420`、`:425`、`:427`、`:429`、`:453` |
| renderMesh 全参数 | 一致：`screen, material, texture, 0, mesh->count, OffscreenCaptureDescription{}, nullptr`；start 永远为 0，count 为该独立 Mesh 的上传计数，无非零跨组范围 | `GunRenderer.cpp:956`；count 生成于 `:425` |
| 世界/骨骼/局部原点矩阵 | 一致：push(false)，dirty=true，当前 world matrix 右乘 `localMeshMatrix(asset.frame.world[group.bone],mesh->origin)`；该函数为 bone×translation(origin)；正常和异常均 pop | `GunRenderer.cpp:952`、`:953`、`:959`；`src/model/LocalMeshFrame.h:9` |
| 瞄具父矩阵与材质/贴图 | 一致：沿原材质/贴图解析；瞄具外层 world matrix 右乘 attachmentPlacement(scope_pos)，组矩阵嵌套其内；O/W、ocular0、ring 与对中公式不变 | `GunRenderer.cpp:1076`、`:1098`、`:1103`、`:1114` |
| 默认分支 | false 走 drawWindowGroup，枪体/瞄具均不调用 appendWindowGroup/drawWindowBatch | `src/model/ScopePerformance.h:6`；`GunRenderer.cpp:1075`、`:1116`、`:1520` |

A 的 CPU 裁剪算法、计时采样、统计和模式判断确实发生变化，因此不能声称“默认无任何运行时开销变化”。逐顶点/UV/法线等价覆盖表驱动输入和真实 AK47+ACOG 的 p=0/.25/.5/1；对应 `tests/ScopeWindowTests.cpp:232`、`:258`、`:296`、`:317`。静态等价及这些用例通过，不等于已验证所有模型、所有动画姿态或本轮 GPU 画面。

### a14f404 元数据检查的默认状态与副作用

| 条件/变更 | 实际行为 | 源码依据 |
| --- | --- | --- |
| `a14f404` 的改动范围 | 仅一行：将不适用于该枚举的 `mPrimitiveMode.get()` 改为 `static_cast<int>(mPrimitiveMode)`；检查块在此前 B 隔离提交中已存在，未新增默认扫描 | `GunRenderer.cpp:1054`；`git show a14f404` |
| 默认 A（perf=0） | **检查不执行**：不进入 drawWindowBatch，因而不读取该块的 Mesh 元数据、不输出 `[scope-range]`、不设置 loggedRange；无这项实验检查的直接读取/日志副作用 | `GunRenderer.cpp:1116`、`:1119`、`:1520`、`:1527` |
| B 开启，首次非零范围 | `range.first!=0 && !entry.loggedRange` 时读取 mMeshData、mVertexCount、mPrimitiveMode、CPU positions/indices 长度，格式化并输出一次 warning，然后将该缓存的 loggedRange=true | `GunRenderer.cpp:1049` 至 `:1055` |
| B 检查的副作用与边界 | 对引擎 Mesh 字段只读，不修改顶点/索引/矩阵或 renderMesh 参数；但日志格式化/输出有 CPU 与日志 I/O 成本，并修改本地一次性标志，不能称为“完全无副作用” | `GunRenderer.cpp:1050`、`:1052`、`:1055`、`:1065` |
| 次数与缓存生命周期 | 标志属于每个 asset 的 WindowBatch，静态/动态 Mesh 共用该标志；全为零起点时不输出，缓存重建后可再次输出 | `GunRenderer.cpp:155`、`:1049`、`:1686` |
| B 开关及复位 | PerformanceMode 初始 false；命令仅接受0/1，模式变化清枪体/配件两类窗口缓存并清统计，0→1输出警告；disable/world exit复位0 | `src/model/ScopePerformance.h:6`；`GunRenderer.cpp:1678`、`:1682`、`:1685`、`:1762`、`:1771` |

该检查没有独立的默认开启开关；它从属于**默认关闭的 B**。启用 B 本身还会改变缓冲/范围提交并可能复现碎片，不能把“元数据只读”解释为 B 安全。原有其它 meshDiagnostics 与本次 `[scope-range]` 检查是不同路径。

## 性能、容差与测试口径

| 来源 | 数据/解释 |
| --- | --- |
| 0.4.85 用户日志 | 无瞄具 CPUmean≈.07–.08 ms、31 calls；AK47+ACOG≈6.7–7.5 ms、约63 calls、11–12 uploads；HK416 可达13–18 ms、约119 calls、18–47 uploads |
| 0.4.87 旧离线 | 真实 AK47+ACOG p=0/.25/.5/1，原 clip≈10.06/11.64/11.95/14.16 ms，优化后≈1.62/2.01/2.09/2.70 ms（不同轮机器负载会波动） |
| 0.4.87 用户新实机 | CPUmean≈1.0 ms、clipMean≈1.4–1.7 ms、uploadsMax=2、builds=0、FPS≈193，同时几何失败；日志可能不同区间，不能相加/拟合为同一帧 |
| A 本轮离线 | 同轮 optimized=1.94405–2.58352 ms，reference=10.5814–14.2101 ms；下表列出各姿态。pack读取、UV预分割、几何断言在计时区外 |
| A 预期（源码推断） | 裁剪收益保留；Tessellator 上传及 renderMesh 成本保留旧方式，所以可能明显快于0.4.85，仍慢于旧B；必须看 uploadMean/submitMean 和整枪 CPUmean |
| B 预期 | 只有显式开启才可能恢复旧版减少上传的性能，同时可能复现尖刺；不能用性能成功掩盖视觉失败 |

本轮同源真实模型微基准，FOV=30°、16:9、near=.05，p=0/.25/.5/1，24 次/姿态；每个候选组依次计时新 subtract 与冻结 reference::subtract，保留 bounds 路径，输出两份 checksum 并断言一致。`pairedFrameMax` 包含两种算法，**不是 A 单帧时间**；仅 clipMean 与 referenceClipMean 可直接对比纯裁剪。无 GPU/Tessellator，不声称测到 upload 或总 FPS。

| ADS p | optimized clipMean（ms） | referenceClipMean（ms） | boundsMean（ms） | pairedFrameMax（ms，旧+新） | checksum=referenceChecksum |
| --- | --- | --- | --- | --- | --- |
| 0 | 1.94405 | 10.5814 | 0.0354292 | 13.6437 | 328320 |
| .25 | 2.25439 | 11.8577 | 0.0369083 | 15.6682 | 331008 |
| .5 | 2.21525 | 11.9531 | 0.0297042 | 17.4842 | 342144 |
| 1 | 2.58352 | 14.2101 | 0.0285292 | 19.593 | 321120 |

来源：`feat-scope-perf2-full.log:312`、`:314`、`:316`、`:319`；计时代码 `tests/ScopeWindowTests.cpp:337`。两种算法共享同一 bounds 筛选，referenceClipMean 只计未被剔除组的冻结 subtract；checksum 是输出顶点计数总和，不是属性哈希，属性相等由计时区外的逐项断言验证。此微基准无骨骼动画采样，不能替代走动、连射、换弹实机验证。

| 几何验证 | 覆盖 |
| --- | --- |
| 表驱动参考 | 空窗、全覆盖、远离、重复窗、退化窗、顺/逆绕序，退化面、near 交叉、混合 w、负 w；逐 position/UV/normal、affected/stats 比较 |
| 真实 AK47+ACOG | p=0/.25/.5/1 镜身及枪体所有输出逐项对比冻结 0.4.85；原有黑面、窗外三角形等测试保留 |
| B 开关 | 新 PerformanceMode 默认关闭、0/1 转换、非法值不改状态、下一实例默认关闭 |
| 原范围测试 | 合并属性/顺序、局部原点、空窗/全覆盖/near、连续范围与0容差复用保留；**这些不验证引擎 GPU 范围语义** |

不启用非零迟滞容差；A 沿原逐属性精确缓存，B 同样严格比较。像素位移 `Δpixel=resolution/2×ΔNDC`，即使亚像素边移动也可能跨采样中心，故不以 0.1 像素容差换取可能漏缝。

## 日志与三后端

| 字段 | 含义 |
| --- | --- |
| perf=0 / perf=1 | 实际当前帧选择 A / B，独立于原 path=0/1；未安装有效 ACOG 没有该窗口日志 |
| boundsMean/Max、clipMean/Max | 一秒区间每帧累计组 bounds/相交判定、CPU 裁剪的均值与最大值，ms |
| uploadMean/Max、bufferedEndMean/Max | Tessellator 构建及 end 的总时间、其中 end(Buffered) 子集；**不能重复相加** |
| submitMean/Max、batchMean/Max | 实际 renderMesh 调用 CPU 时间；组准备/拼接 CPU 时间（A 为组准备，B 含合并准备） |
| uploadsMean/Max、timedFrames | 区间上传每帧均值/最大值、窗口帧数；uploads 为最后一帧值，几何计数同样最后帧 |
| GPU-not-timed | 均是 CPU 调用时间，非 GPU 帧时；CPUmean 是枪和臂整体，包含更多准备/光照/动作开销 |

| 后端 | A 默认行为 | B 实验行为/待实机 |
| --- | --- | --- |
| 普通 backend=0 | 沿0.4.85 held entity cutout/blend和逐组0偏移提交 | 旧范围问题仍可能出现，不推荐；记录CPU/FPS与画面 |
| deferred backend=2 | 原 moving-block材质及逐组提交，无新pipeline | B范围/TAA/深度待验证；A也需本轮回归 |
| RTX backend=1 | 原 moving-block及逐组提交，无新AS API | B非零范围是否被AS正确捕获未知；A保留旧提交方式，不能只靠链接保证不崩 |

## 实机对比步骤（本任务不部署）

| 步骤 | 操作与通过条件 |
| --- | --- |
| 1 默认 | 同画质/分辨率/FOV启动，用 `/taczscope perf 0` 明确选择A；安装ACOG后日志须为perf=0；枪体/黑镜面/ring与0.4.85视觉一致，无尖刺碎片 |
| 2 场景 | AK47与HK416分别静止、走动、转向、开镜、开镜连射、换弹/收枪；每场景10秒以上，忽略首次缓存构建；保存FPS和 `[scope-window]`/`[gun-render]` |
| 3 A成本 | 记录clip/upload/submit和CPUmean；上传次数多于旧B是恢复逐组方式的预期，不能据此开启B。视觉先通过后再评估帧数 |
| 4 B显式实验 | 如需复现与取证才 `/taczscope perf 1`，确认每次0→1仅一次开启警告；有非零范围时，每asset/cache首次输出 `[scope-range]`。若出现尖刺/黑片，立刻 `/taczscope perf 0`，确认画面恢复及日志perf=0。B未修复，不列为默认验收条件 |
| 5 复位/其它路径 | 退出再入世界须回perf=0；拆ACOG、无瞄具、红点/其它瞄具显示和速度不变；试非法值2须拒绝且不改变模式 |
| 6 后端与资源 | 普通/deferred/RTX分别测试A；换枪/拆装/资源重载/切维度/切后端后无旧网格、崩溃或花屏；B仅单独标为实验结果 |

## 构建与交付

worktree `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-perf2`，分支 `feat-scope-perf2`，从 dev `7c4ef1e` 创建。构建脚本 `feat-scope-perf2-full.ps1` 由前轮基于merge-full43的脚本复制，仅更改任务路径/产物名：client→tests→packet→server→恢复client→stage。此前复制merge-build的.xmake与symbol_missing.exe作为只读构建输入，_reference junction指向主树参考；未在merge-build构建或修改其内容。本次文档收尾未访问 merge-build、未修改源码、未重新构建。

| 提交（从基线顺序） | 内容 |
| --- | --- |
| `0e47b3f` | 初始计划 |
| `cf3d3c6` | A：CPU 裁剪优化、冻结参考、保留逐组提交 |
| `58065d1` | A 作为默认；B 共享范围路径受默认关闭开关保护；开关测试及同轮微基准 |
| `69f86eb` | 版本0.4.89、清单、README、CHANGELOG及ROADMAP；LL依赖仍26.60.7 |
| `a14f404` | 修正 B 元数据日志的枚举读取编译错误；最终已构建源码 |
| 本文最终文档提交 | 补齐原因、A逐项等价、元数据副作用、离线结果、验证与实机步骤；提交号以分支日志为准，仅文档变更 |

首轮 client 编译因元数据日志对枚举调用 `.get()` 失败，日志保留在 `feat-scope-perf2-first-failure.log`；由 `a14f404` 修正，随后完整流程通过。下表均使用后一次成功流程，不将首轮失败当作通过。

| 验证项 | 最终结果/来源 |
| --- | --- |
| client/server | 配置、构建均 EXIT 0，恢复client配置 EXIT 0；`feat-scope-perf2-full.log:2`、`:75`、`:466`、`:576`、`:582` |
| 全量测试 | **915/915 用例，16,964,487/16,964,487 断言，0失败、0跳过**；tests build/run EXIT 0；日志 `:272`、`:426`、`:427`、`:429` |
| packet handlers | **25 packets，0 missing required receiving handlers，0 errors**；EXIT 0；日志 `:459`、`:460` |
| client符号 | symbol_missing.json：missing=0，weak=0；plainObjects=82，pulledObjects=875 |
| server符号 | symbol_missing.json：missing=0，weak=0；plainObjects=51，pulledObjects=663 |
| 最后源码时间 | `src-client/client/render/GunRenderer.cpp`：**2026-11-14 15:40:43.425593 UTC** |
| 测试EXE时间 | `build/windows/x64/release/tacz-tests.exe`：**2026-11-14 15:42:42.310919 UTC**，晚于最后源码修改 |
| 编码 | 相对基线15个变更文件均为 CRLF、UTF-8无BOM；本次最终报告编辑后再次规范化并检查 |
| 静态审计 | 默认drawWindowGroup移除计时后与基线一致；0.4.85冻结参考一致；版本、LL依赖、ROADMAP状态及无新增hook/API审计通过 |

| 产物（相对 feat-scope-perf2-artifacts） | SHA256 |
| --- | --- |
| `client/tacz/tacz.dll` | `885F331B4641F83AA2CE42689359220E4501E1CCA7972CFE35E18471E4334369` |
| `server/tacz/tacz.dll` | `EC90DE52F82EBD2D9F8CCD714660B0982126610D9AC356D98FCB7344F8BAD433` |

交付目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-perf2-artifacts`，含两端 DLL/PDB、symbol_missing 报告、测试 EXE、build.log、SHA256SUMS 和本次核对生成的 VALIDATION.json（时间均为UTC）。哈希由现有产物重新读取计算，未重新编译。本次最终报告副本也放入该目录。

## 尚未确定与验收边界

| 未确定项 | 当前结论及后续验证 |
| --- | --- |
| 0.4.87 的引擎内部根因 | 已确定按顶点单位传范围且实机有碎片；错范围使其它局部段受错误骨骼矩阵变换是推断。start/count真实单位、QuadList转换时点及其它范围约束尚无实现证据，不能宣称已定位或修复 |
| 0.4.89 A 的视觉与性能 | 已恢复旧提交约定并通过离线等价；本轮未实机验收，未取得AK47/HK416实际CPUmean、FPS或普通/deferred/RTX画面结果 |
| CPU基准推广范围 | 当前表只覆盖真实AK47+ACOG四个静态ADS姿态；机器负载会影响计时，不能作为HK416、动画姿态或总帧时承诺 |
| B 的后续去向 | 默认保持关闭，仅供显式诊断；需独立证明非零范围语义并完成视觉回归，不能因上传数少或FPS高而推荐开启 |

本任务未部署、未启停游戏/BDS、未使用 idalib、未push、未合并dev。最终文档提交不改变上述已构建源码及DLL。
