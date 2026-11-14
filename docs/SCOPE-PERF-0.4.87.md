# 0.4.87 瞄具窗口性能优化

## 实施计划（初始提交）

| 顺序 | 工作 | 验证与提交 |
| --- | --- | --- |
| 1 | 阅读 0.4.84 / 0.4.85 设计及渲染代码，补充分段计时与纯 CPU 裁剪微基准 | 独立提交计时，区分源码确定、离线实测、待实机 |
| 2 | 根据计时及调用结构合并同材质动态碎片，检查可链接 MCAPI 缓冲更新能力 | 保持 O/W、ocular0、对中与动画矩阵语义；每块独立提交 |
| 3 | 评估严格复用、容差复用及静态三角形缓存，只有可证明视觉等价的方案才启用 | 表驱动测试覆盖退化、空窗、全覆盖、近裁面及复用边界 |
| 4 | 更新 0.4.87 版本、CHANGELOG、ROADMAP 和本文证据 | 不改 LL 26.60.7 依赖或阶段状态 |
| 5 | 隔离构建 client / tests / server，检查符号、包处理器与产物 | 核对测试时间戳、SHA256、换行与编码，提交最终报告 |

## 已知实机证据（用户提供，待新计时复核）

| 场景 | CPUmean | 每帧调用 / 上传 | 其他 |
| --- | --- | --- | --- |
| 无瞄具 | 0.07–0.08 ms | 31 次调用；0 构建 | 500–700 帧/秒 |
| AK47 + ACOG，未瞄准 | 6.7–7.5 ms | 约 63 次调用；11–12 次上传 | 54 组、5204 三角形，约 300 受影响；静止 poseChanges 仍逐帧增加 |
| HK416 + ACOG | 个别秒 13–18 ms | 约 119 次调用；18–47 次上传 | 91 组、7954 三角形，1000–1500 受影响 |
| 偶尔静止且缓存命中较多 | 约 1.3 ms | 约 400 次构建/秒 | 提示构建/上传可能为主成本，尚未被分段计时证实 |

用户 FPS 反馈：无瞄具手持枪 500+ FPS，安装 ACOG 约 100 FPS，开镜进一步下降，开镜连射约 50 FPS；这些为 0.4.85 用户实机观测，0.4.87 未测 FPS。AK47+ACOG 日志还包含每秒 1300–1400 builds、约 300 affectedTriangles、约 5610 outputTriangles、97 reusedBuffers；HK416+ACOG 包含约 7954 triangles、1000–1500 affectedTriangles。不能把这些区间计数与本版离线固定投影一一对应。

## 约束与验收

- 源码从 dev / a524c72 开始，隔离分支 feat-scope-perf；不改主树，不部署、不启停游戏/BDS、不 push、不合并 dev。
- 不新增 hook，不调用 MCNAPI，不使用 IDA，不修改 SDK、用户枪包、存档或网络包。
- 所有视觉几何公式与既有非 ACOG 路径保持不变；无法离线证明的实机性能和画面必须明确标为待实机。
- 目标：普通后端未瞄准 CPUmean 约 1 ms 内、每帧上传不超过 3；瞄准开火约 2.5 ms 内、上传不超过 4；调用不超过无瞄具两倍。
- 构建前检查其他 xmake / tacz-tests 进程；完整构建后台执行，禁止在 merge-build 中构建。

## 计时证据与假设复核

| 证据类别 | 结果 | 解释 |
| --- | --- | --- |
| 源码确定 | 原版每个可见组分别上传 untouched / clipped 两个 Mesh，属性有任何变化就调用 Tessellator::end(Buffered) | 用户日志中的大量 uploads 有源码依据；不是每秒 builds 的全部来源 |
| 离线实测，初始基准 | AK47+ACOG p=0/.25/.5/1，bounds 均值 0.0349/0.0387/0.0337/0.0382 ms；clip 均值 10.0602/11.6448/11.9476/14.1625 ms | 24 次/姿态，clang-cl release -O2；纯裁剪并不便宜，推翻“裁剪必然很便宜”的假设 |
| 离线实测，重复基准 | 合并上传实现后、裁剪优化前，同一基准 clip 9.1247/9.6291/10.5155/12.6518 ms | 离线无 Tessellator；重复运行受负载/调度影响，不把两次基准差当上传收益 |
| 离线实测，阶段优化 | 预计算边线、bounds/凸半平面证书、原地 clean、预留容量后：2.7045/3.2361/3.6645/4.0063 ms | 校验和与初始一致，退化窗口错误由参考测试发现后修复 |
| 离线实测，内联 Face | 2.0763/2.4849/2.7955/3.0275 ms；bounds 0.0253/0.0271/0.0281/0.0266 ms | 完整 scope 子集 24 用例、151520 断言通过；最终版本后续还加入投影片段缓存 |
| 离线实测，首轮完整流程 | clip 1.79637/1.96783/1.97235/2.43109 ms；bounds 0.02705/0.02456/0.02470/0.02590 ms；frameMax 2.0812/2.5537/2.4193/3.0732 ms | 906/906、16964349 assertions 通过；后续只统一源码 CRLF，因此另跑完整流程以满足 EXE 时间戳要求 |
| 离线实测，最终完整流程 | clip **1.61657/2.00735/2.08932/2.70200 ms**；bounds **0.02721/0.02755/0.02554/0.03250 ms**；frameMax **2.1196/2.4342/2.3528/3.8716 ms** | N=24，checksum 328320/331008/342144/321120 与基线相同；相比初始 clip 约减少 81–84%，不是整枪 CPUmean/FPS 收益 |
| 待实机 | Tessellator 构建、end(Buffered)、renderMesh 提交各自占比；整枪与手臂 CPUmean/FPS | 没有在本任务启动游戏或部署，不能声称证实“上传是最大项”，也不能把离线 CPU 算法时间当游戏帧时 |

离线输入沿用 0.4.85 的真实 AK47+ACOG 模型与四个 p：模型 FOV=30°、16:9、near=.05、无相机动画；pack 读取、UV 预分割、测试断言都在计时区外。计时区仅保守组 bounds + subtract，输出 checksum 防止未使用结果被优化。与用户现场姿态/机器负载不同，不能用其绝对值拟合现场 6.7–7.5 ms。

## 方案取舍（源码确定）

| 候选 | 选择 | 原因、成本与边界 |
| --- | --- | --- |
| A 合并上传 | 采用共享 Mesh + 独立范围：每个 asset 一套静态缓冲、一套动态缓冲 | 所有动态组一次 Tessellator/end；仍各自提交矩阵。枪与 ACOG 合计稳定帧最多 2 次动态上传，首次/双面状态变化最多 4 次，空批次不上传。每个范围保留 0.4.85 原局部原点及顶点顺序；不把骨骼变换烘焙进半精度顶点 |
| B 时间复用/迟滞 | 仅严格属性及范围相等复用，容差为 0 | 不用 pose revision 当顶点变化；姿态矩阵可变化但局部裁剪输出完全相同时复用。所有非零输出变化重新上传，拒绝可能有像素漏缝的近似迟滞 |
| C 持久 GPU 缓冲就地更新 | 未采用 | SDK Mesh.h:92–125、157 的 load/raw/reset/HAL 等均为 MCNAPI；Tessellator.h:92–108 仅 begin/end 是可用构建链，没有可链接的 MCAPI update。没有为此加 hook，未调用 MCNAPI |
| D 动态体积 | 完全远离窗口的组使用不可变静态共享缓冲 | 与旧 disjoint 判定相同，near/w 交叉仍裁剪。组内 untouched 与 clipped 保留旧范围顺序；因 untouched 集合可能随边界变化，未把它冒充永久静态。p=0 的空 W 枪体通常全部走静态范围 |
| E 减少 draw | 仅合并同组、连续、局部原点完全相同的 untouched/clipped 范围 | 不跨不同骨骼/精度域或 ring/body/ocular 阶段重排。保留正确性优先，无法保证 HK416 全部姿态都小于无瞄具两倍调用；剩余提交成本由 submitMean 验证 |
| CPU 算法 | 缓存 mask bounds/边线及每片段投影；near 全内快速通过；三角形 bounds；凸半平面证书；原地 clean；内联 12 顶点 Face（超出自动溢出 vector） | 不改求交参数、属性插值与扇形输出；时序/输出由冻结 0.4.85 参考校验。小容器没有固定截断上限 |

注意：共享缓冲的范围提交使用已有 MCAPI `Mesh::renderMesh(..., uint startOffset, uint count, ...)`；非零范围的引擎实际行为和 deferred/RTX 捕获仍待实机验证。编译/链接通过不等于该项 GPU 验收。

缓存没有省略当前帧 O/W 计算或裁剪：先求当前输出再逐属性检查是否复用 GPU 缓冲。它避免浮点完全相同的上传，不承诺消除 CPU 裁剪成本。静态缓冲一次存下整个 asset 的所有组，动态缓冲只含当前不能通过组 bounds 排除的组；以额外持久显存换取逐帧上传次数减少。静态范围本身仍在原顺序提交，未给隐藏组增加 draw。

## 容差推导与视觉等价

屏幕像素变化满足 `Δpixel_x = width/2 * ΔNDC_x`，`Δpixel_y = height/2 * ΔNDC_y`。例如 1920 宽时 0.1 像素约为 0.00010417 NDC；模型 view-space 对应 `Δx ≈ 2*z*tan(FOVx/2)*0.1/width`，还依赖 z、FOV、实际投影校正和渲染分辨率。即便低于 0.1 像素，恰好落在像素采样中心的边仍可能改变覆盖；没有不依赖场景的“非零容差绝无漏缝”证明。

因此本版容差取 **0**。复用条件是上传前所有 position/UV/normal 及 group/first/count/origin 严格相同；任意非零变化都拒绝。测试含 1920 宽下 0、0.025、0.099、0.101、0.25、1 像素等价变化；不存在误差逐帧累积、重投影延迟或假设 FOV/分辨率固定的问题。

| 对比项 | 0.4.87 保证 | 验证/限制 |
| --- | --- | --- |
| O、W、eye-box、ocular0、ring、scope_pos+scope_view | 几何、公式和专用可见性保持原值，ring→body→ocular→physical→gun 绘制顺序保持 | 0.4.85 原限制仍适用；不借性能改造改变视觉目标 |
| 裁剪顶点、UV、normal | 表驱动及真实 AK47+ACOG 四个 p 与冻结 0.4.85 参考比较 | 退化、空窗、全覆盖、重复窗、近裁面、混合 w、背面/负 w；原测试继续运行 |
| 网格打包与骨骼 | 每段原点与 old piece 的 localMeshOrigin 相同，仍上传 pos-origin；原矩阵在提交时恢复 | 不把多个骨骼合成一个矩阵；半精度输入数值不变。相邻同原点范围只连接数据，不改变顶点顺序 |
| 非 ACOG/无瞄具/红点 | 继续进入原 path0/path1 与 attachmentVisibility，scope 计时/裁剪/上传不参与 | 版本测试与全量构建可离线验证；FPS/画面回归待实机 |
| 缓存生命周期 | 换枪/安装变化 reset；world/client/GPU 服务/后端/pack/sampler 变化 release 原资源树 | 不保存 ScreenContext/material 裸指针到跨帧缓存 |

## 三后端与待实机步骤

| 后端 | 源码行为 | 验收状态 |
| --- | --- | --- |
| 普通 backend=0 | 同一 CPU 优化与共享缓冲；原 held entity cutout/blend | 待实机：窗口、范围起点、深度、CPUmean/FPS |
| deferred backend=2 | 同一几何和范围；原 moving-block 材质 | 待实机：无崩溃/花屏、曝光、TAA、缓冲范围解释 |
| RTX backend=1 | 同一几何和范围；原 moving-block 材质，无新 AS API | 待实机：AS/去噪/阴影成本与非零范围捕获；不能仅靠编译承诺正确 |

| 操作 | 记录与通过条件 |
| --- | --- |
| 统一环境 | 同分辨率/FOV/画质，关闭 freezePose；分别 path 0/1，先无瞄具获取 CPUmean、gunCallsPerFrame、FPS，再安装 ACOG |
| AK47、HK416 各测静止、走动、缓慢与快速转向 | 每场景至少 10 秒，忽略资源建立首秒，记录一秒日志；未瞄准目标 CPUmean≈1 ms、uploadsMean≤3 |
| 各测开镜、开镜连射、进出 ADS | 目标 CPUmean≈2.5 ms、uploadsMean≤4；窗内世界连续、黑边完整、无旧窗/漏腔/半帧残片 |
| 换弹、收枪、拆装、换枪 | ring、黑镜面、后坐、骨骼动画与 0.4.85 已验收视觉相同；资源变化后无旧范围或旧枪残留 |
| 日志判读 | `boundsMean/Max`、`clipMean/Max`、`uploadMean/Max`、`submitMean/Max` 为一秒内每帧累计均值/最大值，单位 ms；`bufferedEndMean/Max` 是 upload 的子集，不能重复相加；`batchMean/Max` 是组准备/原点/拼接；`uploads` 是最后一帧，`uploadsMean/Max` 是区间统计 |
| 证实瓶颈 | 若 bufferedEndMean 占 CPUmean 多数才可说上传是主因；若 clipMean 或 submitMean 高则按该项继续定位。所有计时是 CPU 提交时间，不是异步 GPU 时间 |
| 后端/生命周期回归 | 普通/deferred/RTX 分别运行上述动作；切世界/维度/后端、资源重载、改分辨率；无瞄具及红点另测，确认未变慢 |

## 构建与最终结果

完整流程脚本：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-perf-full.ps1`，由 merge-full43.ps1 复制，client→tests→packet→server→恢复 client→stage；仅输出至 `feat-scope-perf-artifacts`。构建前核对其它 xmake/tacz-tests，全部长任务后台执行。未在 merge-build 中构建，未部署。

新增 hook=0、新增网络包=0；无需新 hook 声明。

| 最终验收 | 结果 |
| --- | --- |
| client / server | release x64 两端编译、链接成功，完整流程退出 0；已恢复 client 配置 |
| tests | **906/906 用例，16,964,349/16,964,349 assertions，0 failed、0 skipped** |
| packet | **25 packets; 0 missing required receiving handlers; 0 error(s).** |
| client symbol_missing / weak | **0 / 0**，artifacts/client/symbol_missing.json |
| server symbol_missing / weak | **0 / 0**，artifacts/server/symbol_missing.json |
| 最后源码修改（UTC） | tests/ScopeWindowTests.cpp：**2026-11-14T13:28:17.412641Z**（CRLF 统一） |
| 测试 EXE（UTC） | **2026-11-14T13:31:35.384900Z**，晚于最后源码；之后只改文档 |
| client DLL SHA256 | `D67ED7326C84A5563943DEECD8763EB42F4341A3FC4959699C0DDBF8FB767393` |
| server DLL SHA256 | `E2372DE676140B6C070F9929AD3B6B34F2B16BEA6F26F99D83C617E30A417066` |
| 字节检查 | 14 个改动文件 UTF-8 无 BOM、CRLF；git diff --check 通过 |
| 产物 | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-perf-artifacts`：client/server DLL/PDB/manifest、packs、tacz-tests.exe、SHA256SUMS、VALIDATION.json、build.log、两端符号报告 |
| 实机 | 未部署/启动/停止游戏或 BDS；FPS、整枪 CPUmean、draw 目标、三后端视觉与稳定性均待实机 |

离线表格及几何对照不是实机视觉验收。新增 4 个独立用例（基线 902→906）：合并范围属性/顺序，零容差复用，连续范围合并，以及冻结 0.4.85 的表驱动比较。真实模型原用例还增加了枪体与镜身所有输出 position/UV/normal 的逐项比较，并在断言之外运行计时。计时没有硬性断言阈值，避免把共享机器调度噪声变成测试失败。

审计脚本 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/scope-perf-audit.py` 已确认冻结参考来自 a524c72（通过 subtract 结束）；新增源码未出现 hook 定义、MCNAPI、reinterpret_cast；版本数组全部 0.4.87，LL 依赖断言仍 26.60.7，阶段 7 配件行状态仍为 ⬜。编码/时间戳/哈希脚本为同目录 `scope-perf-verify.py`；完整构建日志及符号报告保留在 artifacts。

| 与性能目标的差距 | 当前证据与剩余瓶颈 |
| --- | --- |
| 未瞄准 CPUmean≈1 ms | 尚不能宣称达标：最终离线纯裁剪均值仍 1.617 ms（首轮 1.796 ms），且未包含 upload/submit/手臂。实机姿态与这里的参考投影不同，需要新日志区分；可能仍需更细的静态相交拓扑缓存 |
| ADS 连射 CPUmean≈2.5 ms | 尚不能宣称达标：最终离线 p=1 纯裁剪 2.702 ms（首轮 2.431 ms），另外有正常 prepare、batch、upload、submit。HK416 与开火动画尚未离线计时，不能把 AK47 静态参考当上界 |
| 上传≤3/4 | 源码可证明稳定帧本窗口最多 2 次，初始化/双面切换最多 4 次；其他附件/特效首次资源构建不属于 scope uploads，可能仍进入 gun-render builds |
| draw≤无瞄具两倍 | 仅合并同矩阵同原点连续片段；精度域不同和骨骼不同必须独立提交，尚无对所有姿态的调用上界达标证明；检查 gunCallsPerFrame 和 submitMean |
| 三后端无崩、视觉不变 | 两端编译/链接与离线几何对照通过不涵盖 RenderDragon 实际范围解释、材质顶点格式选择、RTX AS 捕获。需要用户实机执行验证表；未按“通过”报告 |

## 源码索引

| 内容 | 文件:行号 |
| --- | --- |
| 批次与范围数据、严格复用声明 | src/model/ScopeWindow.h:25、32、38 |
| 原地 polygon clean / 内联 Face / emit 退化检查 | src/model/ScopeWindow.cpp:17、33、116 |
| mask 缓存、triangle bounds、凸半平面快速判定与投影片段缓存 | src/model/ScopeWindow.cpp:214 |
| 批次保留原坐标原点，逐属性严格比较 | src/model/ScopeWindow.cpp:320、329 |
| 持久 GPU 批次所有权与资源释放 | src-client/client/render/GunRenderer.cpp:147、289、1159 |
| 分段计时及动态/静态范围收集与上传 | src-client/client/render/GunRenderer.cpp:877、889、943 |
| O/W 原公式及 ring/body/ocular 原阶段顺序 | src-client/client/render/GunRenderer.cpp:986、1008 |
| ACOG 不再提前建立未使用 rigid GPU meshes；其他路径不变 | src-client/client/render/GunRenderer.cpp:1215、1242 |
| 每秒均值/最大值统计输出 | src-client/client/render/GunRenderer.cpp:1482、1502 |
| 合并、零容差、连续范围与参考表测试 | tests/ScopeWindowTests.cpp:177、200、213、221 |
| 真实模型、逐属性参考对比及 chrono 微基准 | tests/ScopeWindowTests.cpp:247 |
| 冻结基线 | tests/ScopeWindowReference.cpp:1（git a524c72 中 ScopeWindow.cpp 到 subtract 结束，测试专用 namespace） |

## 提交与文件范围

| 提交 | 内容 |
| --- | --- |
| c94779d | 第一阶段立即保存实施计划 |
| 3b46930 | 原逐组实现分段计时与真实模型微基准 |
| 3155197 | 合并上传、严格复用与冻结参考测试 |
| 3c682f1 | 裁剪分配优化、静态范围复用 |
| 081052a | 0.4.87 版本字符串与 CHANGELOG/ROADMAP |
| f9661de | 进一步证据、零容差边界、分段计时及完整参考校验 |

| 类别 | 文件 |
| --- | --- |
| 实现 | src/model/ScopeWindow.h、src/model/ScopeWindow.cpp、src-client/client/render/GunRenderer.cpp |
| 测试 | tests/ScopeWindowTests.cpp、tests/ScopeWindowReference.cpp、tests/ItemTooltipTests.cpp |
| 版本 | xmake.lua、tooth.json、packs/behavior_packs/tacz_bp/manifest.json、packs/resource_packs/tacz_rp/manifest.json |
| 文档 | README.md、CHANGELOG.md、docs/ROADMAP.md、docs/SCOPE-PERF-0.4.87.md |

工作树 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-perf`；分支 `feat-scope-perf`，基线 `a524c72`。未修改主树、merge-build、参考源/SDK、用户枪包或存档；未使用 IDA、手写 RVA/修饰名、MCNAPI、新网络包；未部署、启停、push 或合并 dev。
