# 袖层逐面半像素内收试验

这是试验，是否消除右手袖层末端细线待用户实机。离线证据只证明 level-zero bilinear 的面外采样权重归零，不能证明截图根因、实际 GPU sampler 或普通 / deferred / RTX 的显示结果。调查背景见 `ARM-SLEEVE-SEAM-0.4.21.md`。

基于 `dev` 的 `5e1e2e76c2cf1c18ade9ca67f0e9e1e8a921606b`，独立分支 / worktree 为 `sleeve-inset` / `C:/Users/MRUIAW/AppData/Local/Temp/opencode/sleeve-inset`。版本仍为 0.4.23，由主代理合并时统一处理版本与部署。

## 改动和尺寸路径

- `src/model/PlayerArms.h` 集中常量 `sleeveUVInsetTexels = 0.5f`，单位为当前实际皮肤图的 texel。
- `playerArmVertices` 仍用 64 单位的 Java atlas 公式生成原几何 / UV，再只对 sleeve 的六个矩形面分别向四边内部收缩；不改变基础臂、几何、法线、绕序或 0.25 外扩。
- 64×64 的归一化收缩是 `0.5/64 = 0.0078125`；128×128 是 `0.5/128 = 0.00390625`。函数接受宽高分别处理，生产准入仍仅接受 64/128 正方形经典布局。
- `src-client/client/render/PlayerArms.cpp` 的 `ensureArmMeshes` 接收实际图尺寸，并把尺寸加入已有 slim 网格缓存键。native 使用 `RenderSkinTexture.width/height`；fallback 新上传使用 PNG 解码宽高；复用 fallback 使用已有 `a.width`（`readDefault` 已验证高等于宽）。64↔128、native↔fallback 切换会按正确尺寸重建，不把 native 尺寸写入 fallback 纹理缓存。
- 不改 `SkinTextureSource` 或皮肤选择逻辑；只在既有纹理选好后传尺寸。未改 sampler、材质、cull、depth，也无新 hook、贴图涂改、袖层删除或枪包特判。

原生 `packUV16` 是 `ceil(float32(uv*65535))`，直接将最大边向内 0.5 texel 后再打包仍会向外偏移。这里最小边向内加 inset，最大边在减 inset 后对 UNORM16 网格向下对齐，并检查浮点 UV 与打包解码结果均不超过安全上界；必要时用 `nextafter` 再向内一个 float。额外内收小于一个 UNORM16 步长加 float 舍入：64 图小于约 0.000981 texel，128 图小于约 0.001961 texel。不会更改全局打包器。

Java 的对应 UV inset 为零。因此本试验是为规避引擎边缘采样行为而有意偏离 Java；不能称为恢复 Java 完全一致。

## 为何选四边都收

只收“紧邻非袖层不透明像素”的边可保留更多内部连续映射，但需要当前皮肤像素、完整袖区所属关系以及透明邻居的判断。既有 native 路径只保证 GPU 纹理句柄 / 尺寸，不保证 CPU RGBA；不能按 Steve/Alex 的邻接关系套用自定义皮肤，也不能为此修改皮肤绑定流程。

以安装版 64 图的实际 alpha 做只读 oracle，24 条面边中需要选择的条数如下；最近邻放大到 128 的控制图相同：

| 皮肤 | 右袖 | 左袖 |
| --- | ---: | ---: |
| Steve / wide | 3 | 1 |
| Alex / slim | 3 | 0 |

该策略仅隔离这些已知不透明邻居，并不保证所有面都不采到面外。四边收缩则给每面统一、与内容无关的 level-zero 安全边界，符合此次试验目标。

代价是原本共享 atlas 边界的两个面，现在分别靠近各自的边缘 texel 中心；相邻采样地址之间新增约一个实际 texel 的间隔，且每面映射缩放。在盒棱上，自定义皮肤若两侧边缘像素不同，可能显露颜色跳变（极端通道差可达 255），不能保证不可见。安装版控制的 12 条几何共享棱、每棱 193 点、双端打包采样结果：四边收后 alpha 跳变最大约 `5.7e-14/255`（数值舍入）；双方 alpha > 1 的可见棱 RGB 最大差 Steve 为 10.788/255（64）及 11/255（128），Alex 为 0.017791/255（64）及约 0（128）。Steve 的不同边缘列颜色被保留，不能据此声称棱上完全无缝。这些是像素控制，不是屏幕可见性验收。

## 离线数值

生产探针覆盖 64/128 × left/right × wide/slim × base/sleeve × inset 0/0.5，共 32 组网格。基础臂与禁用内收后的所有顶点字段、原生 packed words 均与旧 `production-arm-vertices.json` 逐值相同，所有位置 / 法线保持不变。

每个袖面做 33×33 网格采样，包含精确边和四角；每个浮点 / packed 版本各 52,272 点。synthetic atlas 在本面透明、面外全不透明，用未取整权重统计，避免小泄漏被 RGBA 四舍五入掩盖：

| 实际尺寸 | 原始 UV 面外权重非零点 | 原始 packed 非零点 | 内收后浮点 / packed 非零点 | 内收后全部端点距边范围（texel） |
| --- | ---: | ---: | ---: | --- |
| 64 | 10,400 / 26,136 | 11,028 / 26,136 | 0 / 0 | 0.5–0.500923171 |
| 128 | 5,504 / 26,136 | 6,212 / 26,136 | 0 / 0 | 0.5–0.501838713 |

合计 104,544 个内收后样本，面外 bilinear 权重为 0。测试覆盖所有 48 个尺寸 / 左右 / 宽窄袖面；矩形内点是端点的凸组合，端点满足半 texel 边界也给出整个面 level-zero footprint 的边界保证。零权重的外侧 tap 不算串色。

64 单位的 3/4/12 像素跨度，在每侧收 0.5 实际 texel 后的理想保留比例与实际 packed 比例如下。几何不变，缩短的 UV 区间铺满原面，衣服图案因此拉伸：

| 图尺寸 | 原 64 单位跨度 | 理想保留比例 | 实际 packed 保留比例 | 理想几何拉伸倍数 |
| --- | ---: | ---: | ---: | ---: |
| 64 | 3 | 66.6667% | 66.6351% | 1.5 |
| 64 | 4 | 75% | 74.9767% | 1.3333 |
| 64 | 12 | 91.6667% | 91.6599% | 1.0909 |
| 128 | 3（实际 6） | 83.3333% | 83.3021% | 1.2 |
| 128 | 4（实际 8） | 87.5% | 87.4769% | 1.1429 |
| 128 | 12（实际 24） | 95.8333% | 95.8267% | 1.0435 |

真实袖口色行并未删除：Steve 右袖 y=39 青色、Alex 右袖 y=39 绿色，左袖对应 y=55。固定在原色行中心对应的同一个几何位置，对四个侧面、左右袖逐原列中心做 packed bilinear；128 控制是原安装图的最近邻 2×复制，绝不是已取得的 native 128 图：

| 图 / 皮肤 | 右袖 north 原中心 RGBA | 内收后同一几何点 RGBA | 左右四侧面全部列的最大绝对 RGBA 变化 |
| --- | --- | --- | --- |
| 64 Steve | (9.994,187.887,187.887,254.846) | (7.913,148.773,148.773,201.793) | (2.969,39.168,39.168,53.126) |
| 64 Alex | (127.923,129.922,89.946,254.846) | (101.292,102.875,71.221,201.793) | (36.108,36.525,26.775,53.126) |
| 128 Steve | (10,188,188,255) | (10,188,188,255) | (3.127,4.065,4.065,0.434) |
| 128 Alex | (128,130,90,255) | (128,130,90,255) | (4.997,4.997,4.248,0.481) |

64 图内收后，右袖 north 的新色行中心仍约为 Steve (9.996,187.924,187.924,254.897) / Alex (127.948,129.947,89.964,254.897)。理想色行中心的面高位置从 3.5/12 = 29.1667% 移到 3/11 = 27.2727%，约移动 0.2273 模型像素；128 图约为 3.25/11.5 = 28.2609%，移动 0.1087 模型像素。point 采样会同样重排覆盖位置，可能出现像素阶梯。这说明保留真实袖口不等于其显示形状完全不变。

## 验证与复现

`tests/PlayerArmsTests.cpp` 新增有效 synthetic 验证：64/128、左右、宽窄、base/sleeve；逐端点严格位于原面内部且距边 ≥ 0.5 实际 texel，覆盖生产 `packUV16` 后结果；浮点和 packed 每面 17×17 点的面外权重均为零；位置 / 法线 / 基础臂 UV 不变；参数 0 与原 box 构造逐值 / packed 相同；默认调用与集中常量参数相同。半 texel 测试显式传 0.5，因此调常量到 0 也不会让此测试失去意义。

旧证据目录的 `verify-vertices.py` 对原始导出重跑通过 8 网格 / 48 面 / 864 检查，`analyze-arm-sleeve.py` 重跑通过，复现原先 6,144 样本中 960 个 packed nearest 越界。它们只是基线控制；本次新 UV 的验证由新增生产探针和 `verify-sleeve-inset.py` 完成，不将旧 oracle 的零 inset 断言冒充新 UV 检查。

新增工具：`scripts/probe-sleeve-inset.cpp` 直接调用生产生成 / 打包代码；`scripts/verify-sleeve-inset.py` 复用旧 face oracle、基线生产导出及仓库 PNG reader，读安装原图生成定量报告，不修改贴图。外部独立 xmake 工程位于产物目录 `probe/xmake.lua`，没有修改模组构建 / 版本文件。

产物根目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/sleeve-inset-artifacts`。报告为 `inset-report.json`，生产导出为 `production-arm-vertices.json`，旧控制重跑在 `baseline/`。安装图和放大图仅留本机外部证据目录，不纳入发行物。

复跑：在产物 `probe/` 执行 `xmake f -a x64 -m release -p windows -y`、`xmake build -y`、`xmake run probe-sleeve-inset ../production-arm-vertices.json`，然后在 worktree：

```powershell
python scripts/verify-sleeve-inset.py C:/Users/MRUIAW/AppData/Local/Temp/opencode/sleeve-inset-artifacts/production-arm-vertices.json C:/Users/MRUIAW/AppData/Local/Temp/opencode/arm-sleeve-seam-evidence F:/Games/Minecraft/LeviLauncher/versions/1.26.51.01-LeviLamina/data/skin_packs/vanilla C:/Users/MRUIAW/AppData/Local/Temp/opencode/sleeve-inset-artifacts/inset-report.json
```

server x64 Release 先构建并暂存到 `server/tacz`，随后构建最终 client x64 Release 并暂存到 `client/tacz`；两侧均含 DLL、PDB、原 manifest 和 `packs/`。完整测试两次均为 483 项通过：server 时 1,329,629 断言，client 时 1,330,013 断言。差额是随后给每个顶点补了默认常量调用与显式常量参数的一致性检查（384 断言），生产实现未变；最终游戏无关测试也再次通过。没有跳过项目现有测试。

另在外部 `zero-probe/` 用仅将常量改成 0 的头文件副本、同一生产 CPP 做独立 Release 编译（`static_assert` 确认实际常量为 0），默认调用覆盖全部 64/128、左右、宽窄、两层共 384 顶点，原始位置 / 法线 / UV / packed words 全相同。未把工作树常量改成 0 或污染最终 client 产物。

首次 server 测试编译发现 doctest `CAPTURE` 单参数约束，拆成四次调用后重跑通过；该失败未计为通过。构建只见仓库既有 hook unused-variable、u8path deprecation 等警告。版本文件均未改。

| DLL | SHA256 |
| --- | --- |
| server/tacz/tacz.dll | `24bbcf85ec28f265d593f22c788d9cb9c1ab3fa5ffa923a68eeaff6336520b7d` |
| client/tacz/tacz.dll | `24041f694444c4dabf055ee356fbf5dd19e8e5076b2bba5561924ee42aeb4d7c` |

两侧 56 个文件的路径 / 字节数 / SHA256 在外部 `SHA256.json`、`SHA256SUMS.txt`；构建 / 测试日志在同一根目录。七个改动 / 新增仓库文件使用 CRLF，`git diff --check` 通过。主树未编辑，未合并另一个 skin-bind worktree；合并时需审阅两分支若共同涉及客户端 `PlayerArms.cpp` 的纹理选择相邻上下文，保留本分支 native/fallback 尺寸传递与尺寸缓存键。

## 调整、关闭与未验项

调整 `src/model/PlayerArms.h` 中 `sleeveUVInsetTexels` 后重新编译。设为 `0.0f` 时直接返回原始 box 顶点，不做对齐、浮点 UV 运算或改变打包结果；基础臂始终跳过。大于 0 且小于 0.5 的值不能保证隔离完整 bilinear footprint。不要令收缩使最窄面坍缩；对当前 64 图应小于 1.5 texel，函数对坍缩 / 无效参数抛出 `ModelError`。

尚未验证：三个 GPU 后端、实际 sampler/mip/TexelAA、native 128 真实图、皮肤切换的运行时网格更新、自定义高对比图案、远近缩放和截图细线是否消失。半像素只约束 level-zero bilinear，不保证更大过滤核、mipmap 或透视 / 覆盖率问题。无游戏启停、部署、push、合 dev、hi3 / IDA 或用户存档操作。

用户精简复测：由主代理合并部署后，保持同一皮肤、持枪姿态和镜头，对蓝天拍右手近图，普通 / deferred / RTX 各一张；每张注明细线是否还在、是否变淡、袖口边缘是否变形。三个后端需要分别记录，不能用离线权重为零替代实机结论。
