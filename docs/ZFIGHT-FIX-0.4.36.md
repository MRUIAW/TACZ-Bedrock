# 0.4.36 — AK-12 / PKM 上传位置精度修复（已实现待验收）

## 结论与证据边界

基线 `dev@b6dd73f`。本次修复 **half 位置上传条件下已证明的表面间距丢失**，不宣称已实机确认 AK-12 / PKM 闪烁的全部根因。实际客户端最终位置格式（half4 / float3）、屏幕闪烁面与源面的对应关系、各后端深度格式仍未核实。严格共面的源面不在本修复范围。

沿用 [HK-DEPTH-0.3.23](HK-DEPTH-0.3.23.md) 的等价重基原则：上传 `p'=p-origin`，提交 `bone'=bone*T(origin)`。实数下 `bone'*p'=bone*p`；无 inflate、depth bias、depth func、源模型/枪包修改，无新 hook/RVA/LL 符号，不构造/修改 SDK 空占位类型。`GunRenderer.cpp` 的上传、矩阵补偿、手臂独立路径和诊断不改；仅 alpha 分类改为继承拆分前 run 的整体分类。

## 复现与修复规则

新增 `tests/HalfSurfaceGapTests.cpp`。目标测试名：

`Production AK12 and PKM upload groups preserve authored small surface gaps under half packing`

使用生产 loader 解析完整 1.2.0 模型；另用同一 loader 隔离指定 cube.face，按四角位置/UV 精确匹配完整生产刚体流里的面，取得实际上传组 origin。用 GLM `packHalf1x16/unpackHalf1x16` 模拟并还原。修改生产代码前，162 个断言中 9 个失败，全部是 `packed>0` 实为 0；证据保留于 artifacts 的 `evidence/repro-before.log`。最终测试同时保留 0.4.35 规则参考，断言旧间距为 0、新间距非零、误差小于本地 half 步长（附 float 舍入余量）。最初日志的 INFO 将 char 指针打印成布尔值，cube 序号、gap 和失败数有效；最终日志已修正枪名/面名输出。

### 1. 收益驱动 origin

`LocalMeshFrame.cpp` 去掉 `abs(center)>.125` / `abs(center)>4*span` 的几何门槛。每轴候选仍为最近 `1/16` 方块，只有模拟 half 后最坏还原误差 **小于原来的 1/2** 才采用。非有限顶点整组拒绝重基；非有限/绝对值大于 1024 的中心不采用该轴。该范围内所有候选 origin 均可由 half 精确表示。

AK-12 `group23` 的 X origin 因而从 0 变为 `.5`，不必拆组。更多旧枪轴启用重基是有意的等价变换，完整数值回归见下。

### 2. 仅拆残余高风险平面的连续精度域

纯函数 `splitHalfPrecisionDomains(RigidGunGroup const&)` 在原连续 DFS draw run 内决定分组，不读取枪 ID、文件名或运行态：

1. 以新 `localMeshOrigin` 计算整组 origin；只检查四角轴坐标严格相同、其它两轴有面积的轴对齐面。
2. 按法线轴对应的平面坐标量化 half 建候选桶。只有不同平面仍量化成同值，且二维投影 AABB 有正面积交集，才继续。
3. 原间距必须 `>1e-6` 且 `<=1/16384` 方块（后者等于 `1/1024` 模型单位），过滤 helper 浮点噪声、避免给较厚几何普遍增加 draw。严格共面 tie 不触发，非轴对齐面不拆。AABB 是保守候选，并非精确多边形裁剪。
4. 两面最近 `1/16` 平面相同、候选重基能恢复非零间距，且两面的标量误差均不增加，才标记它们的 `(axis, roundedPlane)` 精度域。
5. 只合并 **相邻且精度域相同** 的四边形；其余面留原域。绝不桶排序、跨 run 合并或跨命名骨合并。子组再调用同一个收益驱动 origin；无硬编码 `.28125` / `-.046875`。

PKM 原始精确可表示面可以继续 origin=0；微偏移面在 north / south 子组分别选 `-.0625` / `.3125`。这与上一轮报告的候选值不同，但全在 1/16 网格且实际间距已恢复。编译器默认启用拆分；`compileRigidGunModel(model,false)` 仅供审计取得未拆的参考流。原始顶点数组仍是骨局部坐标，既有上传和 draw 的补偿覆盖所有子组。

保持原四角顺序、UV、法线、illumination、命名骨与 additional-magazine 实例边界；手臂的 uploader/矩阵路径未改。原生 QuadList 仍按原四边形顺序提交（没有额外 C++ 索引重排），UV 回绕分片仍调用同一生产 `packedRepeatUVQuads`。每个子组保留原 `drawRun`；`rigidGroupAlpha` 按原 run 聚合最保守的 alpha 类，所有子组继承该类，避免 opaque 子集跳到旧 alpha run 之前。独立壳体/弹孔等未经过该 compiler 的组保留 drawRun=-1、原独立分类。

### 3. 目标面对实测（方块单位）

以下全部旧规则还原间距为 **0**。不把这些数值当作屏幕深度精度保证。

| 骨 / cube.face | 原间距 | 新 half 还原间距 | 两面该轴 origin |
| --- | ---: | ---: | --- |
| AK-12 group23 0.west / 2.west | .000125051 | .000122070 | .5 / .5 |
| AK-12 group23 15.west / 34.west | .0000813007 | .0000915527 | .5 / .5 |
| AK-12 group23 17.west / 34.west | .000206292 | .000213623 | .5 / .5 |
| PKM box 18.north / 23.north | .0000125021 | .0000152588 | 0 / -.0625 |
| PKM box 18.north / 34.north | .0000125021 | .0000152588 | 0 / -.0625 |
| PKM box 18.south / 24.south | .0000312626 | .0000305176 | 0 / .3125 |
| PKM box 18.south / 35.south | .0000312626 | .0000305176 | 0 / .3125 |
| PKM box 23.south / 24.south | .0000312626 | .0000305176 | 0 / .3125 |
| PKM box 34.south / 35.south | .0000312626 | .0000305176 | 0 / .3125 |

## 全包回归与 draw 成本

`All 54 and 70 production guns preserve ordered upload geometry and bone compensation` 通过 `GunPackRegistry` 解析两个默认包，按 display 主模型逐枪运行生产 compiler。完整逐枪统计见 [zfight-half-regression.json](zfight-half-regression.json)，可从测试输出 `build/half-regression.json` 重建。统计包括隐藏变体及附加弹匣实例，不只截图中的可见骨。

| 指标 | 1.1.8 / 54 把 | 1.2.0 / 70 把 |
| --- | ---: | ---: |
| 原组数 → 新组数 | 2352 → 2830 | 3142 → 4347 |
| 新增组/全可见 draw 上界 | 478 | 1205 |
| 被拆原始 draw run 数 | 45 | 87 |
| 不拆组时新旧 origin 改变的原始组数 | 790 | 1023 |
| 最终输出组相对其原组旧 origin 改变数 | 1177 | 2052 |
| 同一输出顶点集 half 最坏误差改善组数 | 1020 | 1817 |
| 同一输出顶点集 half 最坏误差恶化组数 | 0 | 0 |
| 全包最坏 half 误差，方块 | .0009763240814 → .0009567737579 | .0009763240814 → .0009567737579 |
| 默认满弹/无配件/标准弹匣静止可见 draw 合计 | 1751 → 2165 (+414) | 2308 → 3398 (+1090) |
| `(p-o)+o` 最大回程误差，方块 | 5.91390e-8 | 5.91390e-8 |
| `bone*T(o)*(p-o)` 最大误差，方块 | 4.81471e-7 | 4.81471e-7 |

误差比较包含原顶点及生产 UV 分片后顶点，验证 UV 分片数量、UV/法线/逐顶点顺序不变（浮点位置余量 1e-6）；无恶化超过一个 half 步长的组。矩阵包含逐枪骨层级与额外任意父级旋转/平移；另有负/非均匀/全零/平面缩放 synthetic。保留旧 HK416D synthetic origin `(-.375,0,0)`；实际 HK 侧字骨 X origin 仍为 `-.375`。全部既有 Timeless、glock_17（用户称 block_17）、cz75/glock_17 弹匣、AK47 全动画及手臂测试继续通过。

| 枪（包版本） | 全组旧 → 新（增加） | 默认可见旧 → 新（增加） |
| --- | --- | --- |
| AK-12 (1.2.0) | 54 → 54 (+0) | 42 → 42 (+0) |
| PKM (1.2.0) | 93 → 211 (+118) | 88 → 167 (+79) |
| AK47 (1.1.8) | 48 → 54 (+6) | 29 → 35 (+6) |
| AK47 (1.2.0) | 48 → 54 (+6) | 25 → 31 (+6) |
| M4A1 (1.1.8) | 82 → 92 (+10) | 53 → 63 (+10) |
| M4A1 (1.2.0) | 44 → 72 (+28) | 27 → 55 (+28) |
| HK416D (两包) | 47 → 97 (+50) | 33 → 79 / 34 → 80 (+46) |
| Timeless50 (两包) | 40 → 48 (+8) | 29 → 37 (+8) |
| glock_17 / block_17 (两包) | 27 → 27 (+0) | 17 → 17 (+0) |

**性能取舍：** 拆分只在资源模型编译时计算，不在每帧搜索面；顶点总数不增加，但 Mesh 缓存对象、矩阵提交、材质/透明分类与 draw 遍历增加。上表静止可见总量约增加 23.6% / 47.2%，PKM 增加明显，不能宣称性能无影响；全部枪合计不是一帧同时绘制全部枪。既有 AK47 2310 动画采样仍通过，但没有原生提交/显存/GPU 计时；普通/deferred/RTX 必须实机评估帧耗时，尤其 HK416D/PKM。该方案优先保证原顺序，未以排序合批换取更少 draw。

## 构建、测试与产物

Windows x64 Release：server → client 构建成功，symbol_missing 均为 0。显式构建 `tacz-tests` 后直接运行 EXE，**560 用例 / 13,610,262 断言，全部通过**（基线 556 / 1,375,368，不减少）。最后源码修改 `2026-11-07T11:22:41.4441816Z`，EXE `2026-11-07T11:22:51.9824650Z`；核对记录见 artifacts `evidence/test-timestamps.json`。先 stage client，再 stage server，最终配置恢复 client；只 stage，不部署、不启动游戏/BDS、不 push/merge dev。

产物目录：`/home/ue1853b0b/AppData/Local/Temp/opencode/fix-zfight-half-artifacts`（Windows 实际路径 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-zfight-half-artifacts`）。含 `client/tacz`、`server/tacz` 的 DLL/PDB/manifest、`packs`、`SHA256SUMS`、构建日志、symbol 报告、修复前失败日志、最终测试日志及全量数值审计。哈希以 `SHA256SUMS` 为准。

## 实机验收清单（未完成）

1. 使用 0.4.36 与对应 1.2.0 模型，记录后端、GPU/驱动、分辨率/FOV、资源路径/覆盖版本。普通 / deferred / RTX 各自测试腰射与 ADS、静止和转视角、开火/换弹/切枪，画圈录像确认 AK-12 枪身侧面、PKM 标准/扩容弹鼓是否仍闪。
2. 同后端回归 HK416D 侧字、Timeless 滑套贴花、glock_17/block_17 滑套、cz75/glock_17 弹匣、AK47、M4A1 以及双臂/袖口，检查间隙、遮挡、透明边缘、动画边界和额外弹匣。
3. 同场景对比 CPU/GPU 帧耗时，重点 PKM 与 HK416D；新增 draw 不应造成不可接受的卡顿。没有 GPU capture 时，不把离线 CPU 时间当 GPU 性能证明。
4. 取日志：依次执行 `/tacz rdebug 6 0`、`/tacz rdebug path 1`、`/tacz rdebug depth 0`、`/tacz rdebug mesh 1`，持 AK-12/PKM 等待缓存诊断输出，保存 `[gun-packed-cache]` 与 `[gun-packed-position]`（以及 `[gun-packed-group]`、`[gun-depth]`、`[gun-render]`）。前者有 positionSlotBytes、stride、split、rawBytes、origin；后者有解码后本地/还原位置和 `format=half4` 或 `float3`。多个同骨日志现在可对应不同子组 origin，不能只保留该骨第一条。
5. 既有诊断按已知布局解释 slot8 为 half4、slot12 为 float3；`rawBytes=0` 或缺少 position 行不证明 float。1.26.60 布局解释及 GPU 实际格式仍须日志/获授权 capture 核实，不能仅凭字段名称宣布 half 已确认。若确为 float3，收益是兼容性保护，仍需继续追查闪烁的实际原因。
6. 保持默认 depth0 验收，不用全局 bias/改深度状态掩盖问题。结束 `/tacz rdebug mesh 0`、`/tacz rdebug freeze 0`、`/tacz rdebug depth 0`、`/tacz rdebug path 1`、`/tacz rdebug 6 0`。

未核实：真实屏幕对应面及贴图 alpha、实际安装包优先级、half/float 最终位置格式、GPU 深度/PSO/时序、三后端视觉结果、原生上传/提交耗时。根因置信边界与严格共面问题继续参见 [ZFIGHT-AK12-PKM](ZFIGHT-AK12-PKM.md)。

## 合并影响范围

- `src/model/LocalMeshFrame.cpp/.h`：origin 有效性/收益门与注释。
- `src/model/RigidGunModel.cpp/.h`：原 `compile` DFS helper 不改；新增纯拆分函数、原 drawRun 标记、编译后处理及可选参考参数。
- `src/model/GunAlpha.h`：新增保留原 run 相位的分类纯函数；`src-client/client/render/GunRenderer.cpp:319` 附近仅调用此分类函数，上传/矩阵/诊断不动。
- `tests/HalfSurfaceGapTests.cpp`：新增 4 个用例与 JSON 审计输出；`tests/ItemTooltipTests.cpp` 仅版本检查。
- `xmake.lua`、`tooth.json`、BP/RP `manifest.json`、README 版本句：仅 0.4.36。
- CHANGELOG 顶部、ROADMAP 顶部横幅/版本表：增加记录，不改阶段状态。
- 本文及 `zfight-half-regression.json` 为新增；不改历史诊断、源模型、SDK 或主树。
