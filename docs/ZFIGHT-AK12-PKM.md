# AK-12 / PKM 第一人称深度闪烁：只读诊断

## 结论（先看这里）

**尚不能宣称实机根因已经确定；最强候选是上传位置精度使原本分离的表面重合，而不是 inflate / pivot / rotation 转换错误或 LOD 双画。需要 hi2 实机取证。**

- AK-12 枪身侧面 `group23` 的远 X pivot，以及 PKM 弹鼓 `box` 前后表面的微小间距，都可在当前刚体分组 + `LocalMeshFrame` 规则下复现 **half 打包后间距归零**。局部坐标重基可保留间距，且不必挪动模型。详见下文与 `zfight-ak12-pkm/synthetic.json`。这是有具体坐标的条件性证明，不是当前客户端实际用了 half 的证明。
- 主模型几何公式与 Java 相同：两套独立旋转实现的全部有效四边形对应顶点最大差异在 AK-12 为 `1.8652e-14`、PKM 为 `8.8818e-15` 模型单位，候选面对集合完全一致。脚本采用 binary64；不能拿这些数字证明 GLM/JOML/GPU 的 float32 bit-identical。【来源：`summary.json` 的 `java_*`；源码对照见 §4】
- “新枪重面明显更多，所以是数据量”**不成立**：AK-12 全模型候选面对少于旧 AK47 / M4A1；按默认可见性筛后与 M4A1 接近。PKM 全模型中有大量互斥弹匣变体，不能直接解释成同时渲染。共面统计是风险清单，不是像素根因证据。
- Bedrock 当前第一人称只加载 display 主模型，没有 LOD 距离选择/第二次 LOD draw；Java 新 VBO / LOD 主要是外部物品路径。这里没有 LOD 双画证据。【`GunRenderer.cpp:464–502,1104–1126`；Java wrapper:173–180,324–371】
- AK-12 零厚度 size 的方块实际有 `inflate=.002`，不是最终零厚度；不能删除它“修复”。也没有证据支持改深度默认值、全局 bias、强制双面、加 hook 或更改枪包。

本轮从 `dev@b3a7ec9` 建立 `diag-zfight`；实际 HEAD 正是该提交，不是其后提交。只新增文档、标准库脚本和派生统计，未运行游戏/BDS、未部署、未访问 hi3/用户存档、未修改渲染代码或参考资源。

## 1. 方法、坐标与重跑

```powershell
python scripts/diagnose-zfight.py --reference-root 'F:\MyProject\Minecraft\TaCZ-Bedrock\_reference'
```

默认输出 `docs/zfight-ak12-pkm/`，可用 `--output` 指定另一目录。仅使用 Python 标准库；输入模型不复制入提交。`summary.json` 记录每个输入的相对路径与 SHA-256；无绝对路径、时间戳或随机种子。脚本启动时运行合成自检：反向法线/缺面/镜像/父子骨旋转与 cube pivot、面积裁剪、阈值边界和边接触排除。

提交前验证：连续重跑后14个结果文件的SHA-256逐一相同；所有枪的CSV数据行数与`stats.pairs`相同；所有`java_pair_symmetric_difference`均为0；两份Markdown已检查UTF-8无BOM、仅CRLF。验证范围为离线脚本和文档，不代表客户端构建/实机验收。

静止姿态的“世界空间”是 **模型根空间**，尚未乘第一人称 placement、视图或投影。单位是模型单位（每方块 16 单位），Y 向下，根 Y 为 `24-rawY`。CSV 面名是 JSON 的面名，索引从零开始；不是屏幕像素，也不是游戏世界坐标。骨名保留源 JSON，旋转 cube 的匿名 helper 不另算源骨骼。

处理流程：

1. 按 `GeoModel.cpp:177–252` 建命名骨骼、父子 pivot 和匿名旋转 helper；cube 本地 origin 为 `(ox-px,py-oy-sy,oz-pz)`。
2. 按 `corners/boxCube/perFaceCube` 对称 inflate、box mirror 的 X 交换及绕序反转、per-face 缺面跳过；保留 EAST/WEST/DOWN/UP/NORTH/SOUTH 顺序。box UV 尺寸截断；per-face mirror 不生效。
3. 按 `partTransform:258–273` 的 `T*Rz*Ry*Rx` 逐层变换。几何计算用 binary64，避免相交算法自身低精度混入结论。法线由位置叉积计算，退化面排除。
4. 以正/反法线邻域索引查找平行面（叉积长度 ≤ `1e-7`），所有顶点到另一平面最大距离 ≤ `1e-3`；用正交平面基 + 凸多边形裁剪算真实交面积，要求 > `1e-9` 平方模型单位；仅边接触不计数。阈值比较带 `1e-10` 数值余量，同时输出 ≤`1e-4` 和 ≤`1e-7` 子集。后者仍是数值意义近零，不等于 GPU 精确同深度。
5. 全模型清单包括隐藏变体；另按 `GunModelRules.h:44–66` 筛默认满弹、标准弹匣、无配件、无 additional_magazine，递归隐藏子树。不含动画、附加弹匣实例或手臂替代绘制；并非某一实机帧的可见面遮挡测试。
6. 另复刻 Java `BedrockModel` / Cube 构建及 quaternion 旋转计算，与三角函数 C++ 公式版本逐点对应。不是执行 Java 类，也不是 GLM/JOML 浮点 ABI 仿真。
7. 条件性精度实验复刻 `RigidGunModel.cpp:16–34` 的 helper 折叠、命名骨边界与连续 DFS draw run，及 `LocalMeshFrame.cpp:6–21` 的轴重基后，以标准库 half 格式量化本地位置再还原。重点区域所有有效面的 UV 均在纹理范围内，不触发 UV 分片；其它区域不模拟分片后的新顶点，因此 half 全枪数字仅供对照，不是完整 GPU 网格审计。【`summary.json/focus_uv_outside=0`；`PackedUV.cpp:57–67`】

全量 CSV 每行都列双方骨名、cube 序号、面名、距离、交面积、inflate/rotation、可见性、两个面的位置 AABB。`*-focus-near.csv` 为重点骨骼内 ≤`.02` 的扩展搜索，包含 half 后距离与候选重基距离，**不可与全枪 `.001` 清单混为同一计数**。

## 2. 全量数据和旧枪对照

下表全部来自 `zfight-ak12-pkm/summary.json` 对应枪键（`bones/cubes/inflate/rotation/zero_size/quads`）。inflate 指数值非零；rotation 指存在字段，包括显式零旋转。

| 版本/枪 | 源骨骼 | cube | 非零 inflate | cube rotation | size 含零 | 有效/含退化候选 quad 总数 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1.2.0 AK-12 | 91 | 761 | 103 | 511 | 1 | 3090 |
| 1.2.0 PKM | 170 | 828 | 18 | 559 | 0 | 3929 |
| 1.1.8 AK47 | 94 | 761 | 47 | 511 | 0 | 2934 |
| 1.1.8 M4A1 | 140 | 1006 | 148 | 691 | 0 | 4588 |
| 1.1.8 AWP (`ai_awp`) | 111 | 521 | 22 | 305 | 0 | 2080 |

以下为正交投影交面积为正、阈值 `.001` 的**面对数**，不是 cube 对数；同一 cube 多个面可分别计入。所有数字来自同文件 `stats` / `visible_stats`，明细来自 `*-pairs.csv`。

| 枪 | 全模型 | ≤`.0001` | ≤`1e-7` | 同源骨 | 跨源骨 | 默认可见 | 可见同骨/跨骨 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| AK-12 | 1559 | 1169 | 891 | 1143 | 416 | 1188 | 1015 / 173 |
| PKM | 3510 | 3246 | 3126 | 1111 | 2399 | 1428 | 913 / 515 |
| AK47 | 2359 | 1991 | 1850 | 1133 | 1226 | 976 | 749 / 227 |
| M4A1 | 2973 | 2672 | 2191 | 1788 | 1185 | 1169 | 914 / 255 |
| AWP | 1430 | 1382 | 1363 | 745 | 685 | 929 | 709 / 220 |

相关性（可重叠分类，不要相加）：【同文件 `stats`】

| 枪 | 涉及 inflate | 涉及 cube rotation | 涉及 size 零轴 | 同向 / 反向 | 关闭全部 inflate 后消失且涉及 inflate |
| --- | ---: | ---: | ---: | --- | ---: |
| AK-12 | 434 | 1320 | 3 | 1432 / 127 | 84 |
| PKM | 280 | 3037 | 0 | 3157 / 353 | 6 |
| AK47 | 506 | 2064 | 0 | 2108 / 251 | 42 |
| M4A1 | 377 | 2586 | 0 | 2565 / 408 | 5 |
| AWP | 40 | 1084 | 0 | 1266 / 164 | 0 |

最后一列只证明 inflate 改变候选关系（含进入距离阈值或产生交面积），不等于 inflate 错误地制造精确重面。源内含退化边/面，且负 inflate 可以使非零 size 轴退化；`same_cube` 统计没有直接丢弃同 cube 面对。

**不能据此定性为“新数据更多”。** AK-12 全模型小于 AK47/M4A1，可见数只略高于 M4A1；PKM 更高，但仅 `box/box2/box3/box4` 两两组合就有各 314 个面对，共 1884 个，全为互斥标准/扩容弹匣变体重合，不会按默认规则同时画。【`pkm-pairs.csv`、`summary.json/by_bone`；源 parent 分别是 `mag_standard/mag_extended_1/2/3`；可见性规则第55–57行】没有旧枪逐后端同帧验收证据，用户“未反馈”不等于旧枪所有重面绝不闪。

## 3. 用户部位定位与精度实验

### 3.1 AK-12：机匣侧面候选

重点骨骼根空间 AABB，来源 `summary.json/by_bone_bounds`：

| 骨骼 | X | Y | Z | 骨内 `.001` 面对 |
| --- | --- | --- | --- | ---: |
| `group23`（`lower2` 下） | -1.109835…0.875 | 13…16.814060 | 3.75…20.500004 | 89 |
| `upper2` | -0.814191…0.814191 | 13.437233…14.898740 | 5.125…19.033639 | 38 |
| `bolt3` | -0.741568…1.810188 | 13.478110…14.751709 | 4.4375…11.1875 | 32 |
| `deco2` | -0.9375…0.90625 | 14.948223…18.375003 | 7.948223…18.989277 | 21 |

四个骨骼间合计 194 对，其中同骨180、跨骨14；与其它骨骼的候选仍在全量清单，未被此局部计数覆盖。【`summary.json/focus_stats`；表最后一列按 `ak12-pairs.csv` 的双方同骨过滤】这些坐标包围枪身部位，但无标注截图还不能确定哪对就是用户看见的面。

最有解释力的是远 pivot 带来的侧面间距损失：`group23` raw pivot `(-8,35.35876,24.31966)`；侧面世界 X 在 ±`.75` 附近，本地 X 却在 `.5` 方块附近。现有 X 轴中心 `.4926614`、跨度 `.1240522`，恰好不满足 `abs(center)>4*span`，故 **X origin 仍为0**；仅 Y origin 为 `1.625`。按实际全部 group 顶点模拟，若去掉这个几何比例门而以误差收益选 `.5`，X 最坏 half 误差从 `.00020625` 降为 `.0000287473` 方块。【`summary.json/focus_groups/group23/precision_axes`；`LocalMeshFrame.cpp:13–20`】

具体面对示例（扩展搜索，距离有的超过全量阈值；面积及 AABB 都在 `ak12-focus-near.csv`）：

| 双方 cube.face（均 `group23`） | 原平面间距 | 重叠面积 | 当前 half 模拟间距 | X重基`.5`后 |
| --- | ---: | ---: | ---: | ---: |
| `0.west / 2.west` | .002 | .490502867014 | 0 | .001953125 |
| `15.west / 34.west` | .0013 | .444012104548 | 0 | .00146484375 |
| `17.west / 34.west` | .0033 | .222138346972 | 0 | .00341796875 |

第一对 X 为 `.751/.749`；双方 Y/Z AABB 为 `[14.749,16.61037]×[12.874,15.251]` 和 `[15.52970853,16.60807158]×[14.55839690,15.57756391]`。float32 本地标量转 half 后均还原为 `.75`，简单 X 重基后分别为 `.7509765625/.7490234375`。【`synthetic.json` 前两项；`ak12-focus-near.csv`】

在选定四骨的 `.02` 扩展搜索内，有63对原本分离、当前 half 模拟变共面的候选；仅改 `group23` X origin 可使其中55对重获非零距离（不是全部根治，部分涉及其它轴/骨）。两数字来自 `summary.json/focus_half_collapsed` 和 `candidate_restored_gaps`，不应与 `ak12-half-new.csv` 的40对相加：后者是默认可见全枪中从 **`.001` 阈值外进入阈值内** 的新面对。

零 size 方块为 `group23[16]`，origin `(-.5615,9.249,7.5615)`、size `(1.125,0,3.6875)`、inflate `.002`，最终 Y 厚度 `.004`；与 `[19].up` 有 `.001` 平面距离、交面积 `1.553504`。它涉及的3个面对计入上表，但不是“零厚度正反面自相斗”的证明。【`summary.json/zero_size_cubes`、`ak12-pairs.csv`】

### 3.2 PKM：弹鼓候选

弹鼓为 `box`，其它弹匣等级分别用 `box2/3/4`；四者相同 AABB：X `[-5.40328310,5.40328310]`，Y `[18.82648701,26.62500052]`，Z `[-.7503,4.5005]`。默认只有 `box` 可见，内部66对（同向50/反向16，涉及 inflate8、rotation66）；其中56对距离≤`1e-7`。【`summary.json/by_bone_bounds`、`focus_stats`；`pkm-pairs.csv`】

| 双方（均 `box`） | 原间距 | 交面积 | 当前half间距 | 按前/后面分别重基后间距 |
| --- | ---: | ---: | ---: | ---: |
| `18.north / 23.north` | .0002 | .182023279385 | 0 | .000183105469 |
| `18.north / 34.north` | .0002 | .182023279385 | 0 | .000183105469 |
| `18.south / 24.south` | .0005 | .230129854068 | 0 | .00048828125 |
| `18.south / 35.south` | .0005 | .230129854068 | 0 | .00048828125 |
| `23.south / 24.south` | .0005 | .337948623270 | 0 | .00048828125 |
| `34.south / 35.south` | .0005 | .337948623270 | 0 | .00048828125 |

来源：`pkm-focus-near.csv`、`summary.json/focus_half_collapsed`（6对全部恢复）。前表面 Z=`4.5/4.5005`，后表面 Z=`-.75/-.7498`；前者 `[24]/[35]` inflate `.0005`，后者并不依赖 inflate。`[18]` 前后面 X `[-4.25,4.25]`、Y `[20.1875,21.625]`；完整双方范围见 CSV。

当前 `box` origin 全为0。Z center `.1211` 不超过当前 `.125` 门槛，且跨度 `.328175` 并非薄/远轴。统一向 center 重基也不是充分修复：它改善全组最坏误差较少，未证明能保留所有小间距。脚本候选把 south 子组 Z origin 设 `.28125` 方块、north 子组设 `-.046875`，两者精确可表示；这要求 **同一骨内进一步按平面/精度分组**，不是直接调一个全局阈值就能保证 PKM 修好。【`focus_groups/box/precision_axes`、`synthetic.json`】

这些面源本来就有部分严格共面的其它候选；保留微间距不消除源内所有等深度关系。实际哪个面有不透明像素、是否被外壳遮挡，尚无贴图 alpha/屏幕对应证明。

## 4. 与 Java 的差异与相同点

本节 Java 路径简写为 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/` 下的文件。

| 项目 | 源码对照与结论 |
| --- | --- |
| inflate | C++ `GeoModel.cpp:68–82`；Java `client/model/bedrock/BedrockCubeBox.java:29–43`、`BedrockCubePerFace.java:33–41`：都是 min减delta、max加delta，非单侧外扩。 |
| pivot/origin | Java `BedrockModel.java:292–340` 与 C++ `202–247` 同规则。旋转cube使用自己的pivot/helper，不是绕骨pivot误转。 |
| rotation顺序 | Java `BedrockPart.java:90–103` 与 C++ `258–273` 均 T、Z/Y/X 后乘，即作用于点时先X再Y再Z。 |
| mirror | Java `GeometryModelNew.java:25–35` 继承 bone mirror，CubeBox交换X，Polygon反转绕序；PerFace无mirror参数。C++等价。 |
| 面剔除 | Java没有“inflate cube自动删内部/共面面”。Box构建六面；PerFace按FaceUVs取面。双方都没有消除本文共面候选。 |
| 缺UV面 | Java `BedrockCubePerFace.java:60–69` 发出local0的退化quad，C++ `121–130` 直接跳过。会改变无面积顶点数量，不制造有效重面。Java缺面数可由 `summary.json/missing_faces` 复算；未将这些退化面错误计为共面。 |
| 绘制顺序 | Java model加载时添加helper child，Part先compile自身cubes再children（`BedrockModel.java:137–195`；`BedrockPart.java:75–83,106–109`）。C++先建命名骨槽，再同样在遍历时append children；Rigid编译保留连续DFS draw run（`RigidGunModel.cpp:16–34`）。匿名helper被fold进anchor会改变draw提交边界，不改变实数顶点顺序。不是发现了新的“Java cube顺序不同”bug。 |
| 数值/提交 | Java Cube compile每次把本地float位置/16经PoseStack送VertexConsumer（PerFace:74–92；Box:76–95）；本移植默认把helper预折叠后持久化到原生Mesh，再按骨矩阵draw，另有half兼容重基。相同实数公式不保证float运算/原生打包/GPU路径相同。 |
| 角度取整 | C++ float `pi/180` 再乘degrees（`GeoModel.cpp:14,215,240`）；Java `(float)(degree*Math.PI/180)`（`BedrockModel.java:346–347`）有不同中间精度；JOML quaternion与GLM矩阵也非逐运算等价。脚本没有伪造bit级相同结论。 |

几何公式逐点比较汇总（`summary.json/java_*`）：

| 枪 | 最大顶点差（模型单位） | Java `.001` 面对 | 两集合对称差 |
| --- | ---: | ---: | ---: |
| AK-12 | 1.865174681370263e-14 | 1559 | 0 |
| PKM | 8.881784197001252e-15 | 3510 | 0 |
| AK47 | 3.972054645195637e-15 | 2359 | 0 |
| M4A1 | 1.432144669219779e-14 | 2973 | 0 |
| AWP | 3.5596458096434965e-15 | 1430 | 0 |

**Blockbench不闪说明同一数据可被其它管线稳定呈现，但不能证明没有重面或定位是哪种GPU状态。** 不能据此直接排除上传精度、深度量化或透明texel贡献。Java的可见稳定性也尚未在此实机对照。

## 5. 第一人称渲染、深度与 LOD

### 模型与投影

- 默认 `path=1`、`depthMode=0`、`twoSided=false`，见 `src/debug/RenderDebug.h:16–25`。网格在资源作用域内每group/单双面变体建一次，帧更新骨矩阵。`path=0` 是每姿态CPU bake；两者是互斥分支，不一起画。【`GunRenderer.cpp:884–916,1104–1126`】
- 顶点/pivot 从模型单位 `/16`，不是为深度优化统一缩小再推远。第一人称 placement 为 `T(0,1.5,0)*Rz(pi)*T(0,1.5,0)*blend(idleInverse,ironInverse)*T(0,-1.5,0)`，再应用constraint、相机动画、惯性残差；渲染矩阵为 `selectedBase * inverse(Pnative)*Pmodel * cameraRotation * residual * placement * boneWorld * T(origin)`。【`Aiming.cpp:72–86`；`GunRenderer.cpp:883,1001–1026,1095–1116`】
- `withModelFov`只改P00/P11；默认深度保留native P22/P32。`modelProjectionTransform`把 `inverse(Pnative)*Pmodel` 放进本模组draw矩阵，非共享projection栈修改，也没有清共享depth。【`Aiming.cpp:88–99`、`FunctionalBones.cpp:59–72`】正常模式不凭空增强Z精度；x/y倍率改变屏幕覆盖与掠射角，不能修复已经重合的位置。
- depth1为模型专用 `[0,1]`、near`.05`/far`16`，depth2为near`.1`/far`16`，仅替换desired P22/P32。近裁面变大在传统深度下可改善量化，但可能裁近处瞄具或改变世界遮挡；RTX如何消费这个projective draw矩阵仍须后端取证。**这不是默认值，也不是推荐修复。**【`FunctionalBones.cpp:62–68`】
- 默认native近远裁面、D24/D32/浮点/reversed-Z不能从本轮静态代码确定。代码注释的native near≈`.05`是历史推断，不是本轮实测；cameraNear/Far为0也不能理解成真近远裁面为0。理想传统 `[0,1]` 深度对正视距d的导数大小约 `n*f/((f-n)*d*d)`，所以微间距在远处/掠射角更易落入相同深度桶；但half打包把位置变同一平面后，换near/far也无法重建间距。

### 排序、材质和 bias

- 上传按face顺序发 `QuadList`，双面开关才额外发反向quad（`GunRenderer.cpp:378–396`）；没有默认全枪双面。普通模式默认用原生held alpha block，RTX/deferred用moving-block alphatest；transparent display可选blend并先opaque组后alpha组，同相内维持DFS，未按相机逐面排序。【`HeldLighting.h:12–20`；`GunRenderer.cpp:547–584,928–935,1121–1126`】
- UV越界时 `packedRepeatUVQuads` 可能分片，但不增加epsilon或沿法线位移（`PackedUV.cpp:24–55`）；本文重点区域UV不越界，排除该处UV分片引入位置差的必要性，不排除采样/alpha管线本身。
- `[gun-depth]`（`GunRenderer.cpp:978–988`）的test=描述中的深度测试开关，func=SDK比较函数原值，writeMask=原始写掩码，bias/slopeBias=既有材质常量/斜率bias字段，cameraNear/Far=Camera字段。它们是**只读legacy descriptor**，不是本模组新设的polygon offset，也不保证RenderDragon实际PSO沿用。
- 历史HK日志有test=true、func=3、writeMask=1、bias=100、slopeBias=.1，但本轮没读取hi2新日志；SDK缺映射不能把3擅自写为LEQUAL、把100解释成模型位移，或认为两个枪有这组实测值。【`docs/HK-DEPTH-0.3.23.md:18–29`】当前渲染代码未主动设置depth bias/全局depth func。Java entityCutout为通常深度写入/剔背面路线，历史审计指出LEQUAL/无默认polygon offset；具体两端最终GPU状态仍需capture。

### LOD / VBO

Bedrock `visualFor`仅读取display->model（`GunRenderer.cpp:464–502`），draw分支一次选path0或逐刚体group，不读取`lod/ak12.json`、`lod/pkm.json`；无需把LOD与主模型的表面算成重面。Java第一人称 `getGunModel()`（wrapper:173–180）同样不是LOD；`renderByItem`先排除第一人称再按距离选择LOD或主模型（324–371）。`ExternalGunItemVboRenderer.java:17,44–49`限制为第三人称右手、地面、固定展示等，不能把审计报告§8“VBO/LOD/PBR/第三人称优化”当成第一人称双画证据。

## 6. 修复方案（仅设计，不实施）

按当前证据排序，**推荐先取证，再做保持几何等价的精度修复**，不先动投影/材质。两个模型可能不是完全相同的最终原因。

| 优先级/方案 | 最小范围与证据 | 风险、旧枪影响和验证 |
| --- | --- | --- |
| 1：AK-12上传局部重基门槛改为误差收益驱动 | 若hi2证实half，先让现有 `localMeshOrigin` 对原被`center>4*span`挡住、但误差显著降低的轴也评估候选shift。`group23` X `.5`可救回侧面标量间距，保持 `bone*T(o)*(p-o)==bone*p`。不按枪ID加偏移。 | 对旧枪可能改变量化与深度tie、原边界处float补偿，不承诺所有枪外观不变；保留不改善不选的门禁，检查非有限值/尺寸上界/负轴。用本脚本两侧标量、远pivot薄片、旋转cube与任意父骨矩阵synthetic；所有旧枪source→rebase→inverse误差、量化误差不得恶化；旧HK、AK47、M4A1、AWP及动画/双面/UV回归。单改此项不足以修复PKM。 |
| 2：PKM按面平面/精度域拆小上传组，再等价重基 | 若half且截图定位吻合，给同骨薄层平面单独选origin，可保留`.0005/.0002`间距。候选north/south局部Z shift已在6对上证明保距。必须按通用数值规则分组，保留源DFS先后和骨动画，不把源面向外推。 | draw数、缓存/透明排序/UV分片、负scale/动画及GPU开销风险高于1；全组单一center shift不保证有效。synthetic包含宽厚外壳+薄贴花、共骨不同面、非轴对齐面、严格共面tie，验证四角/UV/法线不变、group顺序、骨补偿、量化间距和示例深度桶。实机三后端计draw/CPU，不假装计了GPU。 |
| 3：若支持的原生接口可保证float3，避免half位置 | 只在明确有受支持的layout/上传契约后研究，能直接保留上述微间距。 | SDK placeholder/不同版本ABI风险；不得强写布局、加hook来“试一下”。float3也不修严格共面与最终depth量化。比较capture中的实际格式/解码位置，回归资源切换与RTX。 |
| 4：真实共面可见贴花的确定性tie策略 | 仅在像素对应、双方alpha/法线/排序及GPU状态已证实后，评估受控子pass/保持稳定先后。 | 改LEQUAL、bias或一刀删重面会改变旧枪遮挡、内外壳、透贴、负scale、动画后分离面；不能只按静止共面自动删除。synthetic需覆盖同向不同UV、反向外壳、跨骨动画分离、透明孔、穿墙遮挡。当前无足够证据定义最小修复。 |
| 5：独立枪深度/投影路线 | 只有位置已正确但GPU深度桶碰撞获证后才考虑。既有depth1/2只作诊断。 | 共用世界depth、近裁切、穿墙/瞄具、RTX/deferred语义风险最高；不能恢复half丢失间距，不推荐全局bias或默认切depth2。 |

本文候选shift是**离线对照参数，不是生产硬编码补丁**。需要按全部相关面间距及误差目标设计，不把“恢复距离”误说成保证每个屏幕像素不闪。精确共面本身在实数下就无先后几何关系，必须根据可见用途定义tie，不靠更多depth位数解决。

## 7. 最小实机取证清单与未核实项

请用户/主代理在既有 hi2 会话自行采集，不需本代理启停游戏：

1. 先说明普通/deferred/RTX中的哪个，GPU型号/驱动、分辨率、FOV；提供枪身侧面与弹鼓**画圈截图+短视频**，注明腰射/ADS、标准/扩容弹匣、弹量、动作时刻及是否静止也闪。确认实际gunpack/model路径或哈希与 `summary.json/sha256` 一致（本轮只读reference，没验证安装包覆盖/实际资源）。最好同后端旧AK47/M4A1对照。
2. 在集成单人命令可用时，`/tacz rdebug 6 0`、`/tacz rdebug path 1`、`/tacz rdebug depth 0`、`/tacz rdebug mesh 1`；保存 `[gun-packed-cache]`、`[gun-packed-position]`、`[gun-packed-group]`、`[gun-depth]`、`[gun-alpha-state]`、`[ads-projection]`、`[gun-render]`、`[mesh-jitter]`、完整Proj/View/World。重点骨 `group23` / `box`（扩容对应`box2/3/4`）。【命令实现 `src-server/server/ServerProbe.cpp:152–225`】
3. slot8/half4或slot12/float3、stride/split/rawBytes/origin是关键；rawBytes=0表示未读到缓存坐标，不是float证据。现有position只打首几个点，不能直接看到本文全部对应面；完整确认仍需获授权GPU捕获或后续单独范围受限诊断。当前布局读数来自旧版本固定布局假设，1.26.60有效性需核实，不把它等同GPU读回。
4. 静止且FOV稳定后 `/tacz rdebug freeze 1` 比较；每个depth N都必须 `freeze 0 -> depth N -> 等待帧 -> freeze 1`，核对日志 `capturedDepthMode`，不能冻结时直接切depth假称测试已生效。depth1/2若改善只能说明敏感性，不能单独锁定深度根因。
5. 对同姿态比较path0/1，记录是否变化；path0与path1的重建/坐标幅度都不同，不仅仅是提交次数A/B。普通/deferred/RTX可切换时分别记录，用户自行决定；不得为了此项启停或部署其它实例。
6. 结束恢复 `/tacz rdebug freeze 0`、`/tacz rdebug depth 0`、`/tacz rdebug path 1`、`/tacz rdebug mesh 0`、`/tacz rdebug 6 0`。不要把诊断开关当修复配置。

尚未核实：用户后端、实际包覆盖/版本、对应屏幕面与纹理alpha、当前原生位置最终格式、GPU depth格式/PSO/抗锯齿时序、原生QuadList三角化、Java/Blockbench同机同姿态对照、动画帧间跨骨相对位置、额外弹匣实例、候选方案性能和旧枪视觉回归。本轮无GPU capture、无真实日志新证据，不将half、depth处理或材质任一个升级为已确认根因。

## 8. 产物索引

- `scripts/diagnose-zfight.py`：只读输入、稳定输出、内置synthetic自检。
- `zfight-ak12-pkm/summary.json`：输入哈希、全部计数、可见性/几何Java对照、重点骨范围与精度轴统计。
- `zfight-ak12-pkm/*-pairs.csv`：所有`.001`面对、索引/坐标/交面积/相关性。
- `zfight-ak12-pkm/*-half-new.csv`：条件half模拟中新进入`.001`阈值的可见面对（不是所有间距归零面对）。
- `zfight-ak12-pkm/ak12-focus-near.csv`、`pkm-focus-near.csv`：重点区域`.02`扩展搜索与候选重基实验。
- `zfight-ak12-pkm/synthetic.json`：包含float32本地标量转换的最小保距/丢距示例。

背景阅读：`TACZ-1.2.0-AUDIT.md:189,241` 的LOD/PBR限制；`SBM-2.6.2-SNOWSTORM-AUDIT.md:163–171,259` 第一人称粒子/FOV边界不等于枪体精度修复；`ADS-CAMERA-0.3.15.md:190–250`、`CAMERA-RENDER-0.3.16.md:327–362` 历史重面/深度证据边界；`HK-DEPTH-0.3.23.md` 已验证旧HK的等价重基经验。本报告不把历史日志和旧版本GPU二进制证据冒充本次AK-12/PKM实测。
