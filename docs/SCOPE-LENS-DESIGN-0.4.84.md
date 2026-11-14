# 瞄具镜片渲染设计调研（0.4.84 设计目标）

调研日期：2026-11-14。基线：dev / 9c812a4（0.4.83）。本文仅为设计，不代表已批准实现、增加 hook 或改变版本。

## 证据与范围

源码确定与待实机结论分开记录；Java TACZ 1.2.0、LeviLamina 26.60.7 / MC 1.26.60、默认枪包均只读。

## 1. Java 行为精确描述

### 1.1 结论及证据定位

**源码确定：普通光学倍率是整屏世界 FOV 缩小 + 镜内禁止镜身/枪体覆盖；没有第二相机重渲世界。** 本地参考树还包含默认开启、可关闭的实验镜片后处理：复制已经渲染好的屏幕颜色再采样，增加染色、畸变、色差、暗角和数字视效；这也不是重新渲染世界。这里的“Java 1.2.0”严格指用户提供的本地参考树，不把该树的扩展功能推定为上游发行版行为。

下文 `J/` = `F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；`JS/` = 同参考树 `src/main/resources/assets/tacz/shaders/core/`。行号针对调研时文件。

| 项目 | 源码确定的行为 | 证据（文件:行号） |
| --- | --- | --- |
| 世界 FOV | `usedConfiguredFov=true` 才缩放，倍率 `1+(zoom-1)*fovProgress`，再平滑；默认 progress 曲线为 easeInExpo | `J/client/event/CameraSetupEvent.java:100,112,116,171` |
| 模型 FOV | 手部单独使用 gun model_fov → attachment fov/views_fov（否则 zoom_model_fov），不把世界倍率再乘到模型 | `J/client/event/CameraSetupEvent.java:123,147,165` |
| 光学画面 | 模板保留先前绘制的世界；实验 pass 用 `glCopyTexSubImage2D` 复制屏幕，同屏幕 UV 采样避免第二次放大 | `J/client/model/BedrockGunModel.java:320,336`；`J/client/renderer/scope/ScopeLensRenderer.java:224,229`；`JS/scope_lens.fsh:88` |
| 默认开关 | 实验镜片默认 true；shader/viewport/stencil 不符合条件则回到原始分划路径 | `J/config/client/RenderConfig.java:122`；`J/client/renderer/scope/ScopeLensRenderer.java:73`；`J/client/model/BedrockAttachmentModel.java:322,327` |
| 配件分类 | `scope`、`sight` 来自 display，独立布尔值，可同时 true；不能只根据文件名前缀或倍率分类 | `J/client/resource/index/ClientAttachmentIndex.java:147,208` |

### 1.2 普通 scope 每帧绘制顺序（未瞄准与 ADS 共用）

令 `k=i+1` 是按目镜编号排序后的索引（常见 ACOG 为 1），`B=(~k)&255`（ACOG 为 254）。OpenGL 模板比较是 **reference 与 stencil 比较**，`GREATER,127` 表示 `127 > S`，不能误读成 `S > 127`。

| 顺序 | 操作及状态 | 未瞄准（p=0） | ADS/过渡（p>0） | 证据 |
| --- | --- | --- | --- | --- |
| 1 | 世界先按世界 FOV 绘制；枪进入第一人称绘制，优先画瞄具 | 原世界视野 | 整屏世界已按倍率放大 | `CameraSetupEvent.java:100`；`BedrockGunModel.java:320`（均 J 下） |
| 2 | 启用模板、清 S=0；ocular_ring 以 ALWAYS、KEEP 正常颜色和深度画 | 可见物理外环 | 可见物理外环，并先占据深度，约束后面的模板几何 | `J/client/model/BedrockAttachmentModel.java:432-440` |
| 3 | ocular 关 RGBA 写、关深度写，深度测试保留；模板写 mask=255，pass=REPLACE，按倒序用 `GREATER,k` 写 S=k | 生成镜片投影的纹理 alpha 轮廓 | 同左；不是给内腔骨骼逐一隐藏 | `J/client/model/BedrockAttachmentModel.java:240-257,443` |
| 4 | scope_body 只在 S=0 正常画 | 镜内内腔不覆盖该区域 | 镜内不被镜身覆盖 | `J/client/model/BedrockAttachmentModel.java:445-448` |
| 5 | 在视空间 z=-90 绘制 eye-box 三角扇，90 段；圆心取 ocular **骨骼原点** x/y×16×90；半径 `80*scopeViewRadiusModifier*p`；关颜色/深度写，EQUAL k 的地方 INVERT | 半径为 0，无有效窗口 | ocular 与 eye-box 圆交集由 S=k 翻成 B；圆不是镜片几何本身 | `J/client/model/BedrockAttachmentModel.java:208,271-304` |
| 6 | EQUAL k 时画 ocular 的黑色遮罩；EQUAL B 时画 division，或捕获到实验 pass 延后画 | 整块镜片为平整黑面（外观取决于原纹理） | 交集保留世界 + 分划；交集外镜片为黑色，即 eye-box 黑边 | `J/client/model/BedrockAttachmentModel.java:305-329` |
| 7 | 关闭模板，super 画其余非专用物理部分；临时 part 画完恢复 visible=false | 其他模型照常 | 同左；因此专用 scope_body 的范围很重要 | `J/client/model/BedrockAttachmentModel.java:223-237,451-455` |
| 8 | 主枪体启用 `GREATER,127`、KEEP：只让 S<127 的像素通过；随后关模板并清 0 | 黑镜片可正常遮挡枪体 | S=B 的镜内窗口禁止枪体覆盖，S=0 和低编号区域仍允许 | `J/client/model/BedrockGunModel.java:330-345` |

这里的深度测试及原始材质 alpha-test 也影响模板轮廓；“关闭颜色写入”不代表所有提交的矩形像素都写模板。镜外世界同样已经变窄 FOV，这正是当前倍率方向正确而仍需挖空的原因。未瞄准平面镜片与 ADS 透视窗口必须使用两种绘制状态，不能常驻一张不透明黑面。

### 1.3 sight、组合镜、骨骼语义及加速路径

| 类型/部件 | 源码确定 | 证据 |
| --- | --- | --- |
| sight（红点/全息） | ocular 只写 S=k，division 关闭深度测试、EQUAL k 绘制；没有 eye-box INVERT、没有黑色 ocular 面；scope_body 正常绘制；主枪仅在 index.isScope 时启用窗口排除 | `J/client/model/BedrockAttachmentModel.java:260-267,402-423`；`J/client/model/BedrockGunModel.java:334` |
| scope+sight | 先仅 ocular_scope 写模板→scope_body 在 0 区画→其余 ocular/ocular_sight 写模板；selective 路径只给 scope 目镜做圆窗与黑遮罩，sight 目镜只画分划 | `J/client/model/BedrockAttachmentModel.java:367-399` |
| ocular/ocular_sight/ocular_scope | 正则完全匹配，可带 `_数字`；ocular_scope 标为 true，旧 ocular 与 ocular_sight 为 false；编号映射后按升序排列。普通 scope 路径刻意调用 false，因此旧 ocular 正常工作；组合镜才区分两种类别 | `J/client/model/BedrockAttachmentModel.java:81-104,443` |
| division/scope_view | division 是实际模型分划子树（可含功能读数），不是通用 UI 十字贴图；scope_view 是瞄准定位节点，路径支持连续 `_2` 等、越界回第 1 档 | `J/client/model/BedrockAttachmentModel.java:74-79,105-128,352-364` |
| ocular_ring | 独立物理外环，scope/组合镜先画；并非模板窗口、分划或暗角纹理。不能把所有 ocular 前缀一起隐藏 | `J/client/model/BedrockAttachmentModel.java:378-385,436-443` |
| scopeViewRadiusModifier | 默认 1，仅控制 eye-box 半径，不是 zoom 或镜片大小；在本地 Java 树搜索到 setter 定义，未找到调用，不能当作 display 已生效字段 | `J/client/model/BedrockAttachmentModel.java:65,151,279` |
| Accelerated | 仍使用相同模板算法；AR 分层 -943/-942/-941，枪体 -940，before/after 回调恢复状态，中间临时禁加速并保存 VAO；不是替代模板的几何方案 | `J/client/model/BedrockAttachmentModel.java:468-596,599-774`；`J/client/model/BedrockGunModel.java:348-421` |

### 1.4 实验镜片、暗角与 vision_mode 的边界

| 阶段 | 行为与最小范围判断 | 证据 |
| --- | --- | --- |
| capture | 投影 ocular 整个几何子树取得屏幕 bounds（不重复执行功能 renderer）；复制当前 stencil 到自有全分辨率 target，记录当前 projection/modelView、分划顶点与材质；不复制深度、不绘制世界 | `J/client/model/BedrockAttachmentModel.java:333-364`；`J/client/renderer/scope/ScopeLensRenderer.java:91-119,374-407` |
| 镜片 pass | 原版手部/AR flush 后，或 Oculus 世界合成后、屏幕 overlays 前执行。将保存的 stencil 与主颜色 attachment 配对，EQUAL B 限制画面；snapshot 复制避免同时读写同一纹理 | `J/mixin/client/GameRendererMixin.java:30-45`；`J/client/renderer/scope/ScopeLensRenderer.java:161-214,224-270` |
| 暗角 | eye-box 的硬黑边来自上述模板；柔暗角来自 shader 到真实 ocular 轮廓的距离，不是简单以 eye-box 圆为边界。Contour 用 mask/seed/JFA ping-pong，最长边≤512；失败降级椭圆 | `J/client/renderer/scope/ScopeLensContour.java:49-113`；`JS/scope_lens.fsh:52-85,113` |
| NORMAL | distortion .05、aberration .007、edge_width .35、vignette_strength 1、vignette_width .35、tint 默认 #70AEE8/.2；可按配件覆盖。ACOG 染色 #d78780 | `J/client/resource/pojo/display/attachment/ScopeLensConfig.java:9-51`；默认包 ACOG display:19-27 |
| 夜视 | NIGHT_VISION_GREEN / NIGHT_VISION_WHITE 对已有场景亮度做增益、单色和噪声；需可采样场景颜色，不靠 drawImage 即可等价完成 | `JS/scope_lens.fsh:99-103`；`J/client/renderer/scope/ScopeVisionMode.java:1` |
| 热成像 | 三种热模式需收集既有实体 draw 顶点，AFTER_PARTICLES 借场景深度重放热源 mask，再参与镜片 shader；并非第二次实体动画/完整世界绘制。需额外实体捕获与世界 pass，超出普通 ACOG 最小范围 | `J/client/renderer/scope/ScopeThermalRenderer.java:77-115,118-200,227-242`；`JS/scope_lens.fsh:104-111` |

**待实机**：用户 Java 的实验开关实际值、当前 shader/模组组合，以及黑边具体来自 eye-box 还是柔暗角，必须用相同 FOV、分辨率和持枪姿态对照。不能把普通 scope 的完成宣称为该参考树全部光学/热成像效果完成。

## 2. 默认包骨骼与主样例

`P/` = `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/mods/tacz/gunpacks/tacz_default_gun/assets/tacz/`。统计口径：扫描 `display/attachments/*.json`，去掉 JSON 注释后，以 scope/sight 布尔值筛选并解析其指向的主 geo；不计 LOD，不把子树普通名称 `ocular0`、`division2`、`division_illuminated` 算作独立目镜编号。分析脚本只存放在指定 Temp/opencode 下，枪包未改动。

### 2.1 数量与分类（源码/数据确定）

| 指标 | display/主模型数量 | 说明 |
| --- | --- | --- |
| scope 或 sight | 48 | 20 scope-only、23 sight-only、5 both；48 个不同主模型 |
| ocular | 38 | 旧语法；不含 ocular_ring |
| ocular_scope / ocular_sight | 6 / 5 | 6 个 scope 类多目镜模型里，xm157 没有 ocular_sight |
| division | 44 | 其中 5 个有 division_2，共 49 个功能节点；4 个 OEM 机械瞄具没有分划 |
| scope_view | 48 | 5 个有 scope_view_2，共 53 个功能节点 |
| ocular_ring | 25 | 所有 scope=true 的 25 个 display 都带外环 |
| vision_mode | NORMAL 45、WHITE_HOT 2、IRONBOW 1 | 夜视 0、BLACK_HOT 0；注释里的模式名称不算启用 |
| 明确 scope_lens 对象 | 11 | 11 个均使用 distortion/aberration/edge_width/vignette_strength/vignette_width/tint/tint_strength/vision_mode；3 个热镜额外使用 vision_gain/vision_noise；其他由 Java 默认值补齐 |

对附件目录顶层全部 108 个 geo 再独立扫描，得到功能节点总数 ocular=38、ocular_scope=6、ocular_sight=5、ocular_ring=25、division=49、scope_view=53，与上述 48 个 display 解析合计一致；LOD 子目录不混入计数。

表内 `O/D/V/R` 分别为 ocular/division/scope_view/ocular_ring；`C/S` 为 ocular_scope/ocular_sight；数字 2 表示含 `_2`，省略数字为 1。各行证据缩写 `d:g` 为 `P/display/attachments/<ID>_display.json:d` 与 `P/geo_models/attachment/<ID>_geo.json:g`；g 为模型中首个相关前缀骨骼所在行（ACOG 的精确功能 ocular 另见下一节）。

| ID（tacz: 前缀省略） | display 类别 | 功能骨骼 | vision_mode | 证据 d:g |
| --- | --- | --- | --- | --- |
| oem_sight_1 | sight | V | NORMAL | 5:755 |
| oem_sight_2 | sight | V | NORMAL | 5:725 |
| oem_sight_aug | sight | V | NORMAL | 5:629 |
| oem_sight_hk | sight | V | NORMAL | 5:488 |
| scope_1866_4x | scope | O D V R | NORMAL | 9:1382 |
| scope_1873_6x | scope | O D V R | NORMAL | 13:1530 |
| scope_98k | scope | O D V R | NORMAL | 13:1513 |
| scope_acog_ta31 | scope | O D V R | NORMAL | 13:2088 |
| scope_amg_10 | both | C S D2 V2 R | NORMAL | 30:15 |
| scope_aug_default | scope | O D V R | NORMAL | 14:678 |
| scope_c79 | scope | O D V R | NORMAL | 13:1930 |
| scope_contender | scope | O D V R | NORMAL | 19:1392 |
| scope_elcan_4x | scope | O D V R | NORMAL | 22:1487 |
| scope_hamr | both | C S D2 V2 R | NORMAL | 22:2787 |
| scope_lpvo_1_6 | scope | O D V R | NORMAL | 30:2650 |
| scope_mk4ert | scope | O D V R | NORMAL | 19:2501 |
| scope_mk5hd | both | C S D2 V2 R | NORMAL | 72:4166 |
| scope_pso_1 | scope | O D V R | NORMAL | 16:2867 |
| scope_qmk152 | scope | O D V R | NORMAL | 19:3089 |
| scope_reap_ir | scope | O D V R | THERMAL_WHITE_HOT | 14:4720 |
| scope_retro_2x | scope | O D V R | NORMAL | 14:636 |
| scope_scout | scope | O D V R | NORMAL | 27:2645 |
| scope_standard_8x | scope | C S D2 V2 R | NORMAL | 42:2741 |
| scope_vudu | both | C S D2 V2 R | NORMAL | 22:2500 |
| scope_xl50 | scope | O D V R | THERMAL_WHITE_HOT | 14:5449 |
| scope_xm157 | both | C D V R | NORMAL | 39:8145 |
| sight_1p87 | sight | O D V | NORMAL | 13:1168 |
| sight_552 | sight | O D V | NORMAL | 19:1399 |
| sight_acro_pistol | sight | O D V | NORMAL | 13:796 |
| sight_acro_rifle | sight | O D V | NORMAL | 13:1014 |
| sight_apm4s | scope | O D V R | NORMAL | 13:1466 |
| sight_coyote | sight | O D V | NORMAL | 19:1105 |
| sight_deltapoint_pistol | sight | O D V | NORMAL | 13:386 |
| sight_deltapoint_rifle | sight | O D V | NORMAL | 13:644 |
| sight_exp3 | sight | O D V | NORMAL | 17:3270 |
| sight_fastfire_pistol | sight | O D V | NORMAL | 13:353 |
| sight_fastfire_rifle | sight | O D V | NORMAL | 13:617 |
| sight_infitac_fmp13 | scope | O D V R | THERMAL_IRONBOW | 12:701 |
| sight_okp7 | sight | O D V | NORMAL | 13:756 |
| sight_p90 | sight | O D V | NORMAL | 17:261 |
| sight_pk06_pistol | sight | O D V | NORMAL | 13:486 |
| sight_pk06_rifle | sight | O D V | NORMAL | 13:750 |
| sight_rmr_dot | sight | O D V | NORMAL | 19:15 |
| sight_sro_dot | sight | O D V | NORMAL | 19:576 |
| sight_srs_02 | sight | O D V | NORMAL | 13:1602 |
| sight_t1 | sight | O D V | NORMAL | 19:938 |
| sight_t2 | sight | O D V | NORMAL | 19:1240 |
| sight_uh1 | scope | O D V R | NORMAL | 17:2275 |

异常必须保留原语义再验收：standard_8x 有两种 ocular 却仅 scope=true；xm157 both=true 却只有 ocular_scope；纯 scope 路径只写 false 目镜，纯 both 路径则分两批处理。不得在移植时“修正”枪包布尔值来隐藏这种差异。热镜配置证据为 `scope_reap_ir_display.json:24`、`scope_xl50_display.json:41`、`sight_infitac_fmp13_display.json:23`；它们注释列出夜视不代表实际使用。

### 2.2 ACOG 树与空间关系

主模型纹理 256×256；display zoom=[2.5]、模型 fov=30、scope=true、idle_scope_height_adjust=.5（`P/display/attachments/scope_acog_ta31_display.json:9-14`）。以下是真实命名骨骼树，括号为 geo 行号；cube 旋转产生的匿名 helper 未展开。

```text
<模型根集合>
├─ bb_main (15)
├─ scope_body (19)
│  ├─ frustum_1 (33)
│  ├─ frustum_2 (328)
│  ├─ scope (479)
│  │  ├─ octagon9 (484)
│  │  ├─ octagon11 (489)
│  │  ├─ octagon12 (494)
│  │  │  ├─ bone7 (778)
│  │  │  └─ red_illuminated (875)
│  │  └─ hexadecagon (903)
│  ├─ screw (908)
│  ├─ back (1027)
│  │  ├─ part (1132)
│  │  │  ├─ group4 (1403)
│  │  │  ├─ octagon6 (1499)
│  │  │  ├─ octagon7 (1504)
│  │  │  └─ octagon8 (1509)
│  │  ├─ knob (1514)
│  │  │  ├─ bone5 (1519)
│  │  │  ├─ group2 (1576) → octagon2 (1581), octagon3 (1628)
│  │  │  └─ group3 (1679) → octagon5 (1684)
│  │  └─ bone4 (1731) → bone3 (1736)
│  ├─ base (1828)
│  ├─ lens (2051)
│  └─ ocular0 (2088) [普通物理几何，不匹配 Java ocular 正则]
├─ ocular (2215)
├─ ocular_ring (2291)
├─ division (2481)
│  ├─ division2 (2521) [普通子骨骼，不是 division_2]
│  └─ division_illuminated (2562)
└─ scope_view (2597)
```

**空间示意为模型全局坐标，不是玩家所在世界的绝对坐标**。实际世界位置还要乘枪的动画祖先、scope_pos、attachmentPlacement、手部位置和相机变换；未运行游戏不能给出固定的世界 XYZ。

| 部件 | 原 JSON 全局位置（像素） | 相对 scope_view 的静态轴向位置（块） | 几何事实 |
| --- | --- | --- | --- |
| scope_view | pivot (0,1.825,10) | z=0（瞄准定位参考） | 没有 cubes |
| ocular 原点 | pivot (0,1.825,2.8175) | z=-.44890625 | 用来构造 eye-box 圆心，**不是镜面顶点中心** |
| ocular 实际面 | 南面 z=.62469+2.14987=2.77456，中心 y≈1.825595 | z≈-.45159 | 8 个旋转长方形的 south 面拼成近圆轮廓，所有面共面；不是完整盒子 |
| ocular_ring | pivot (0,1.825,2.766) | pivot z=-.452125 | 16 个 cubes 外环；实际各面 z≈2.725..2.975，不能用 pivot 判断遮挡前后 |
| division 主面 | pivot (0,1.825,-120)，南面 z=-120 | z=-8.125 | 4 个 100×100 的旋转面和子树；远置分划减少近镜片贴图式视差 |
| division2 | pivot (0,1.825,6)，面 z=6.125 | z=-.2421875（面） | 4 个近置面，与远置 division 同属一个裁剪 pass |
| division_illuminated | pivot (0,-1.825,-120)，实际图元 z=-120 | z=-8.125 | 十字/刻度来自贴图指定 UV，不可用 bone pivot 当分划中心 |

```text
模型 z 轴（像素，忽略动画）
-120 [远 division + division_illuminated]
 ... 2.77456 [ocular 共面遮罩]
 ... 6.125 [division2 面]
 ... 10 [scope_view / ADS 定位参考]
```

坐标转换证据：`src/model/GeoModel.cpp:202-247,258-273` 把 root pivot 转成 (x,24-y,z)/16，child 使用相对 pivot；Java 定位把 gun scope_pos 与 attachment scope_view 全路径组合取逆（`J/client/event/FirstPersonRenderGunEvent.java:178-202,264-282`）。本项目实际绘制矩阵见第 3 节，因此这里的 z 差仅在静态、同轴参考下成立。**待实机**：镜面黑色受照明/后端影响后的观感、近远两组分划的裁剪重合与 ADS 对中。

## 3. Bedrock 现状与可行方案

### 3.1 本项目现状（基线源码确定）

下列无前缀路径均相对设计 worktree。基线来自创建时 dev=9c812a4；调研期间主树 dev 已前进，本文未追随其他会话的未提交工作。

| 位置 | 现状 | 对设计的约束 |
| --- | --- | --- |
| `src-client/client/render/GunRenderer.cpp:832-842` | 配件只建立物理 mesh，专用骨骼由 attachmentVisibility 隐藏 | 需独立提取 scope_body、ocular、division、ring 等 pass，不能直接取消隐藏然后混画 |
| `src/model/AttachmentPlacement.h:11-14` | starts_with 隐藏 scope_view、division、ocular（除 ring）、laser_beam | 比 Java 正则更宽，误把 ACOG `ocular0` 当功能骨骼隐藏；division2 应随 division 子树绘制，不能作为第二编号 |
| `GunRenderer.cpp:1002-1021,1222-1244` | path 0 按动画/转向变化 CPU bake 后上传合并 mesh；path 1 缓存刚性骨骼组 mesh，每帧改矩阵 | path 0 不是永远静态，path 1 也不是每帧动态上传。CPU 逐帧开窗会打破 path 1 的零动画顶点上传，必须独立记录成本 |
| `GunRenderer.cpp:855-915,1246-1256` | 先枪体，后所有配件，再弹壳/枪焰、手臂；配件 path 0 整 mesh、path 1 每组画 | 与 Java 瞄具先画、枪体后裁剪的顺序相反；GPU 深度/模板预写都必须重排。其他配件、手臂和功能效果是否排除窗口需跟 Java 委托顺序核对 |
| `GunRenderer.cpp:509-512,1113` | ADS 终点固定用枪 `iron_view`，未拼 attachment scope_view | **已确认的额外缺口**：必须组合 scope_pos、scope_view 并处理 mount/idle height；否则镜片不对准屏幕，UI 居中补十字会掩盖错误 |
| `ClientAim.cpp:110-149,345-346`；`src/gun/AttachmentEffects.h:51-57` | 已有 MCAPI getFov hook，世界倍率与模型 FOV 选第一档 | 倍率来源无需新 hook/网络包；多档 views/zoom 尚非当前功能，不能把首档 ACOG 验收当全默认包完成 |
| `GunRenderer.cpp:1118-1147,1213-1215` | 原投影可能已被 RenderDragon 捕获；模型 FOV 通过 per-draw projectionCorrection 放进矩阵 | 窗口和分划投影必须使用实际 nativeProjection × view × selectedBase × correction × modelView × gunBone × attachmentPlacement × attachmentBone；不能只用 camera.mFov 和屏幕中心 |
| `CameraBones.cpp:103-179` | 已有 prep/render/setupCamera hook，在原生构造相机前临时注入 camera 动画，离开作用域恢复 | 按当前帧最终矩阵获取镜片位置；不能重建另一套忽略 camera 动画的二维投影或在 UI 时保留 SDK 裸指针 |
| `GunRenderer.cpp:935-960,564-605`；`src/model/HeldLighting.h:12-19` | lighting=0 普通、1 RTX、2 deferred；普通用原生 held entity 材质；PBR 用 moving-block alpha/blend | 可访问 legacy descriptor 不等于三个后端实际 PSO 接受修改；新 pass 必须逐后端验收 |
| `GunRenderer.cpp:1035-1043,1217` | gun transparency 决定 blend；配件始终 cutout，兼容时使用 alpha=.1 mask 纹理 | ocular alpha轮廓和 division UV 要保留 cutout；用透明 blend 替代并不自动禁止深度写，也不会把已画内腔“擦掉” |
| `GunHud.cpp:230-242,647-668,784-790` | 原有 AfterUIRenderEvent 能 drawImage/flushImages；当前逻辑受 HideHud、UI screen 与 client/world gate 限制 | UI 方案可复用事件而不增 hook，但要决定隐藏 HUD 时镜片是否仍属武器可见性；不能直接挂在数字弹药 HUD 的早退之后 |

检索本项目 src、src-client 的 stencil/scissor/renderTarget/Framebuffer，未发现现成的镜片模板写入、场景颜色复制或离屏世界 pass；有 depthStencil descriptor **只读日志**（`GunRenderer.cpp:1087-1095`）。不能将类型 include 或 `OffscreenCaptureDescription{}` 参数当成已有 render-to-texture 能力。

### 3.2 SDK 可用性盘点（只读头文件，不代表已做链接/GPU验证）

`S/` = `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc/`。本 SDK 渲染材质叫 `mce::RenderMaterial`，未发现相应的 `mce::Material` 头；`dragon::materials::Material` 也只是空占位。表内“虚函数”只允许通过已有原生对象虚派发；不能显式调用其 `$...` MCNAPI thunk。

| API/类型与证据 | 标记/可用性 | 能证明什么 / 不能证明什么 |
| --- | --- | --- |
| `S/deps/minecraft_renderer/renderer/MaterialPtr.h:34-36` | MCAPI ctor(group,name)、析构；已被项目使用 | 可以查找已有材质并持有句柄；没有模板 ref/op setter 或导出默认 ctor |
| `S/client/renderer/RenderMaterialGroup.h:45-47,72-74` | getMaterialInfo/clearMaterial 是虚函数；common/switchable 是 MCAPI | 可取已有材质；`loadList/_loadList/reset` 是 MCNAPI（53-66），不能据此注册新材质资源 |
| `S/deps/core/renderer/RenderMaterialInfo.h:19-20` | 已知字段 mPtr | 可读 RenderMaterial，非独立 GPU pipeline 工厂 |
| `S/deps/minecraft_renderer/renderer/RenderMaterial.h:38-49,60-68,74-92` | descriptor 字段可读；parseRuntimeStates/parseShader 等虚函数；构造/复制 ctor 均 MCNAPI | 在已有对象上虚派发语法可行，但会修改共享对象，且没有证明重建 dragon PSO。不能把 virtual parseRuntimeStates 当安全的独立 stencil material 创建链 |
| `S/deps/renderer/hal/interface/DepthStencilStateDescription.h:16-26` | depth/stencil enable、read/write mask、ref 字段；比较运算符 MCNAPI | 有描述能力，缺可链接的独立提交入口；不能直接调用 operator== |
| `S/deps/renderer/hal/interface/StencilFaceDescription.h:7` | 空占位，尽管外层 TypedStorage 给了 4 字节 | fail/depthFail/pass/func 无类型布局；禁止猜偏移、枚举或 raw byte 写 REPLACE/INVERT |
| `S/deps/core_graphics/interface/BlendStateDescription.h:18`；`S/deps/core_graphics/enums/RenderState.h:10-18` | colorWriteMask、DisableColorWrite/DisableDepthWrite/StencilWrite/EnableStencilTest 存在 | 证明材质描述有此状态；不等于修改字段就能改已缓存 GPU 命令 |
| MaterialUtils | 全 include 内容及文件名搜索均未发现 | 没有可引用的非 MCNAPI MaterialUtils 入口，不杜撰调用 |
| `S/client/renderer/ShaderGroup.h:7`；`S/external/render_dragon/materials/Material.h:7`、`MaterialResourceManager.h:7` | 均为空占位 | 没有可用 shader 编译/注册/PSO 构造方法 |
| `S/client/gui/screens/ScreenContext.h:30-41`；`S/deps/minecraft_renderer/renderer/MeshContext.h:30-49` | 活动 framebuffer、viewport、camera、frameBuilder 与 context flags 已知 | 可观察当前上下文；不是后处理 API。normalizedClipRegion 只有矩形，不能挖圆洞 |
| `S/deps/renderer/hal/interface/FrameBufferObject.h:7`；`S/deps/renderer/RenderTargetState.h:15-40` | FBO 空占位；StencilOverride/target 多处未类型化 | 无完整 framebuffer attachment 分配、清理、复制、绑定或 stencil 清零接口；禁止猜布局 |
| `S/deps/renderer/hal/interface/RenderContext.h:27` | setViewportWithFullScissor 为 MCNAPI | 不能使用；scissor 也只是矩形交集，无法保留镜外同时挖镜内 |
| `S/deps/minecraft_renderer/framebuilder/FrameBuilder.h:257-271,339,355,403-407` | external texture、resource service、custom、queuePreFrameTask 是虚函数 | 可做后续研究入口；custom 是 entity insertion callback，不承诺“合成后执行 GPU pass”；MaterialResourceManager 仍空，外部纹理不是已完成的场景颜色获取 |
| `S/client/renderer/screen/MinecraftUIRenderContext.h:163-175,206-224` | drawImage/flushImages、stencil ref增减、fillRectangleStencil/scissor 均虚函数 | HUD 已实际使用图像虚函数；UI 自己的矩形模板不能控制之前的 3D hand/RTX pass，也不能回溯清掉枪体 |
| `S/deps/minecraft_renderer/renderer/Mesh.h:127-155` | 三个 renderMesh 重载为 MCAPI；项目用 const TextureVariant& 版本 | 可继续提交几何。`_renderMesh` 和 dragon mesh 转换为 MCNAPI（98、121），不允许走它们 |
| `S/deps/minecraft_renderer/resources/OffscreenCaptureDescription.h:10-14` | monostate/atlas tile/UI thumbnail/structure volume 的 variant | 当前空实例不是通用 RT、不是镜片第二相机 |
| `S/client/renderer/game/ItemInHandRenderer.h:275`；`S/client/renderer/game/LevelRendererPlayer.h:383,405` | renderFirstPerson、getFov、setupCamera 是 MCAPI | 现有 hook 可复用；这三项无需再增加同名新 hook |

**能力结论：源码确定存在 stencil 描述和 UI 模板虚函数；在本次可见 SDK 内，没有核实到“独立 stencil 材质 + 活动 3D target 的 stencil 生命周期 + 跨 RenderDragon 排序提交”的完整非 MCNAPI 路径。** 这不是证明引擎不支持 stencil，也不是允许直接修改原生共享材质。任何未来发现的导出/虚接口都需先列精确类型、所有权和时序，再申请实现；本次不增加 LL 符号、RVA 或 hook。

### 3.3 方案比较

工作量为设计估计人日，包含后续编码与一次普通后端验证，不含等待用户实机及 SDK 新能力研究；其余后端每项约另加 1–3 日，未闭合的接口不能承诺完成日期。

| 方案 | API/符号、hook 与可行性 | 普通 / deferred / RTX 风险 | 实机验收风险 | 估计 |
| --- | --- | --- | --- | --- |
| (a1) 未 ADS 直接画原 ocular 黑面 | 原 GeoModel/MCAPI Mesh::renderMesh、已有材质与 first-person hook；CPU 精确识别骨骼，先/后绘制及深度确认；无需新增 native API | 普通低中：纹理/光照；deferred 中：深度/曝光；RTX 中高：moving-block 阴影/面剔除 | 单独黑面会被相机更近的腔体覆盖，不能保证偏轴与 ring 遮挡完全等价；只适合作第一可见改进 | 1–2 日 |
| (a2) ocular 只写深度、不写颜色，先挡后续枪体 | 需要可独立的 depth-write=on、color-write=off 材质；这不是纯 CPU 能力，不能靠 alpha=0 保证；现 SDK 状态创建链未闭合，需新 API/符号方案批准 | 普通中高：深度比较/手部清深度；deferred 高：pass排序；RTX 很高：光追几何/合成不一定遵守预深度 | 近深度遮罩可让已有世界颜色留下，却会挡原分划、ring、手臂和后续 UI；不提供 Java 低编号/补码多窗语义；错误深度还污染后续绘制 | 2–4 日 + 未定接口研究 |
| (a3) CPU 几何按投影窗口裁剪 | 原 CPU 模型/纹理数据 + 现有 Tessellator、Mesh MCAPI；把 scope_body 在 O 内去除，枪体在 W 内去除，画黑 O−W；无需 stencil/新 hook。O=实际镜片轮廓，W=O∩eye-box | 普通中：新增动态顶点/裁剪；deferred 中高：TAA与模型投影；RTX 高：裁剪后 AS 更新、阴影与窗口边缘需要实测 | 可做 ACOG 最小闭环；任意纹理 alpha、多目镜重叠、ring 深度遮挡和原始 depth test 使完全像素等价困难；只裁骨骼/删整面会破坏镜外模型 | ACOG 4–7 日；通用轮廓/多窗再 5–10 日 |
| (b) 原生材质 stencil 仿 Java | 需要独立材质组：写 k、INVERT、EQUAL 0/k/B、127>S；需 RGBA/depth mask、深度测试和 stencil 清理/独占位；MCAPI MaterialPtr 仅能 lookup，关键构造/注册/StencilFace/FBO 接口欠缺 | 普通高：PSO是否消费；deferred 很高：G-buffer/合成目标；RTX 很高：光追实体与 raster stencil 所属 pass 不同 | 语义最接近 Java，但必须证明每一状态在三后端有效；不能清引擎整个 stencil 或复用 UI 的编号；C++ 调用顺序不保证 GPU 排序 | 可行性验证 2–4 日（需批准后）；实现估计 5–10 日，缺接口时无上限承诺 |
| (c1) 现有整屏 FOV + 开窗 | ClientAim 已有 getFov hook，继续前一档倍率；与 a3 或 b 配合；无需第二相机/新网络包 | 普通低；deferred/RTX 世界视野路径已存在，风险主要转到遮罩 | 镜外世界也放大，符合本地 Java；未做 scope_view 对中会仍然失败 | 倍率不需重写；对中 1–3 日 |
| (c2) 第二相机渲染世界到纹理 | 需独立 camera/culling、世界/实体/透明物 pass、RT创建/合成/资源生命周期及新 render hook；当前没有闭合 API；所有新增 hook/符号另批 | 普通很高：双世界成本；deferred 很高：第二套光照历史；RTX 极高：追踪/去噪/TAA历史 | 与这里 Java 的倍率来源不一致；有延迟、粒子、透明物、手部排除、递归和 resize 风险 | 至少 10–20+ 日，接口研究未定；不推荐 |
| (c3) 屏幕颜色 snapshot + 镜片 shader | 精确实验光学视效需要这个，但只复制场景而不重渲；需场景合成后/overlay前时点、可读颜色、独立 RT 和自有 shader/pipeline；SDK 未闭合，新 pass/hook/符号另批 | 普通高；deferred 高：曝光/色域/动态分辨率；RTX 很高：DLSS/TAA与分辨率映射 | 采样时画面是否已含枪体、先后是否正确、不能反馈读写同一纹理；HUD 上采样最终屏幕可能把 UI 也扭曲 | 5–10 日 + 未定接口研究 |
| (d1) GunHud drawImage 分划/暗角 | 现 AfterUIRenderEvent + 虚 drawImage/flushImages，可复用；需捕获当帧投影窗口、资源身份并裁贴图；UI stencil只能矩形，不能当作3D模板 | 普通低中；deferred/RTX UI通常独立但仍待实机：缩放、色域、绘制时序 | drawImage 是轴对齐矩形；原 division 有透视/旋转/远近多面/负UV/发光，通用一张十字图不等价；会覆盖屏幕效果/菜单/HUD | 指定 ACOG 近似 1–3 日；通用原模型映射不适合只用 drawImage |
| (d2) 原 division 3D 面 + 裁剪 | 提取完整 division 子树、原 UV和illuminated，MCAPI Mesh 绘制；使用 b 的窗口或 a3 的屏幕裁剪。sight/实验 lens 的 disable-depth 行为还需专用材质或近深度重投影近似 | 普通中：cutout/光照；deferred 高：材质和无深度层；RTX 高：PBR发光与投影补偿 | 最保留枪包的原始形状与视差；若放到近 overlay 层保持 clip.xy/w，必须明确这仅替代深度状态，不能把远分划移动到 ocular 平面重新透视 | 2–4 日（已有窗口前提） |

### 3.4 几何路线如何做到有意义、有哪些硬限制

| 设计项 | 要求与边界 |
| --- | --- |
| 未 ADS 的黑面 | 保留 ocular 的共面图元和 alpha轮廓；把 scope_body 在该投影 O 内裁掉后再画黑面，ring 独立不裁；否则“增加一片面”与 Java 等价性不成立。CPU 方案不能重新命名/删光 frustum、octagon12 等整棵子树 |
| ADS 世界窗口 | 先按现 FOV 画世界，gun mesh 在 W 内不提交；scope_body 在 O 内不提交；O−W 画黑面，W 露出原世界。颜色透明只影响自己，不能从已完成屏幕恢复世界。若已先画枪体，再叠透明 UI 不会产生世界窗口 |
| eye-box 几何 | 用 Java 的 ocular 原点、radius=80*p 和 z=-90 生成同一模型/视空间圆再投影，与 O 求交；不能把“镜片包围盒内画个圆”当等价。先复用 p 而非 viewProgress；后续对照 Java 过冲边界 |
| 三角形裁剪 | 将 quad 转三角形，做实际多边形差/交，裁新交点并保留 UV/法线与透视关系；先处理近裁面和 w≤0。逐顶点/面中心判断、仅隐藏完整 bone、scissor 都无法保留跨越镜口的镜外枪体 |
| alpha轮廓 | ACOG ocular 使用近纯色小 UV 区，可从原图与共面图元 union 得轮廓；通用 texture cutout 要处理 alpha=.1、采样过滤和实际多边形。复杂 alpha 提取的 CPU 网格只是近似 GPU coverage，必须标“非完全等价” |
| 遮挡语义 | Java ocular stencil 有深度测试（ring先画），CPU 只有投影 O 并不自动知道更近部件；需用原 ring/前景遮挡几何修剪 O，或在 native能力关卡失败时明确限制最小验收角度。任意可遮挡/重叠目标不能靠一个圆解决 |
| 缓存与性能 | 窗口随 ADS、枪动画/转向、相机和 FOV 变化；path 1 可缓存远离窗口的组，只有交叉窗口的三角形动态裁剪/上传；不能继续声称所有 rigid mesh 都只上传一次。RTX AS 更新/阴影是未知成本 |
| 分划 | 画完整 division 子树（含 division2 和 illuminated），原有相对深度只参与投影；本地 Java 普通 scope 分划继承深度测试，sight和实验重放关闭深度测试。用强制近深度方式统一后必须标注与原路径的差异 |
| UI 只负责有限装饰 | 只有将原材质/几何渲成镜片专用贴图或在限定模型上接受近似时才适合 drawImage。柔暗角可以缓存透明灰环贴图，但它不能获得真正场景畸变/色差，且屏幕轴对齐椭圆不符合任意 ocular轮廓 |
| 状态与身份 | 捕获值只存 CPU 顶点/矩阵与 world/client/gun/attachment/packGeneration/frame标识；换世界、换枪、资源重载、切后端立即失效；UI不持有 ScreenContext/原生材质裸指针。不新增任何网络状态 |

若目标是严格“本地 Java 默认实验镜片全部效果”，a3+d2 能提供光学基础与普通分划，但仍不足以完成畸变/色差/按真实轮廓的柔暗角；c3 的资源与合成入口是单独的必要条件。原生 stencil 若仍被 SDK 阻塞，应保留明确差距，而非把近似路线标为完全复现。

## 4. 最小分步路线

以下是**拟议验收版本**，不是修改项目版本号；0.4.84 仅为本文设计编号，实际发版编号由主代理统一决定。每步独立提交、通过后才进入下一步；所有实施都不属于本次只读任务授权。

| 阶段 | 独立可验收目标 | 复用的 hook/API | 需要用户批准的新增项 | 验收方法与失败边界 |
| --- | --- | --- | --- | --- |
| D0 能力关卡 | 先决定严格 native stencil 是否有合法入口；形成三后端 pass/target/材质所有权证据 | 现 renderFirstPerson 内观察已知 descriptor、现有后端识别；不改 native 状态 | 本阶段仅做静态/已有入口观察无需新 hook；**任何新增导出、RenderDragon 回调、PSO创建/提交或清模板接口均先列精确声明另批**。不允许为试验调用 MCNAPI | 确认独立材质、完整 StencilFace、clear/restore、GPU顺序、active target具有 stencil；缺一项就不给 b 实施绿灯。普通成功不代表 deferred/RTX成功 |
| V1 镜片与定位 | ACOG hip 为原始共面黑镜片、物理 ring 完整；ADS 终点由 scope_pos+scope_view 决定；本阶段 ADS 可暂保留黑镜并明确未完成世界窗口 | 现 first-person hook；GeoModel路径、CPU裁镜身；Mesh/Tessellator/原材质 MCAPI；当前 getFov | 不需要新 hook/新 SDK 符号；需要批准后续实际改渲染顺序/CPU几何和对中逻辑。若改用深度专用材质，返回 D0 单独审批 | 普通先验收 hip/偏轴/慢进出ADS，frustum、octagon12、bone7、red_illuminated 在镜片投影中不透出、镜外仍可见；不同枪装同 ACOG 对中；拿下瞄具恢复机瞄。path0/1 同截图。黑面不以全屏UI假镜替代 |
| V2 ADS 世界开窗 | 镜身按 O 排除，枪体按 W 排除；现世界 FOV 连贯，镜内显示同帧世界，eye-box从0随 p 打开 | 现 FOV hook；a3 的 CPU 裁剪/上传和现 Mesh，或 D0通过后的 b | CPU版无新 hook/符号；native版涉及独立 stencil材质/target管理的全部新入口须已批准。**第二相机/世界 render hook不在本步范围** | 对照固定远处标靶和镜外地标，内外同时按Java倍率；慢速ADS p=0/.25/.5/1、开火后坐/移动/相机骨骼下不漏腔/不露枪；ring轮廓不被吃掉；三后端分别记通过/阻塞。CPU近似需限定并标注失败姿态 |
| V3 分划与 sight | 画原 division及division2/illuminated全部子树；限定W；独立验证 sight=仅分划、不黑镜；组合镜单独列覆盖 | 同 first-person hook、已有 Mesh；CPU窗口裁剪；不沿用普通HUD中心十字 | 新无深度/发光专用材质若需要新增native入口，须批准；使用已有合法材质只需实施范围批准。UI退路复用AfterUIRenderEvent不增hook，但需用户接受近似 | ACOG红色箭头/刻度与远目标相对运动匹配Java，黑面与分划不串区域；昼夜同亮度 `_illuminated`；sight_552、sight_t1、oem_sight_1不被黑镜封住；HAMR/AMG两窗口检查。不能用UI通用十字通过原模型验收 |
| V4 光学边缘 | 分清eye-box硬黑边（V2已做）与柔暗角；可先交付限定模型的透明灰环近似，随后追踪真实ocular轮廓 | 现HUD图像虚函数可做近似；精确版需 c3 | **近似是否可作为阶段成果需用户明确决策**；精确版需单独批准场景合成时点、RT/shader/颜色拷贝等接口与可能新hook | ACOG各分辨率/窗口比/GUI scale边缘暗角不跑位、不把分划整体变暗；非圆镜片按实际边界；曝光、TAA、RTX upscale时无黑缝/双影；近似只标V4a，不标Java全等 |
| V5 实验 NORMAL 完整镜片 | 保留世界倍率，完成按屏幕UV的scene snapshot、distortion、aberration、tint、精确vignette，分划在光学之后重放 | 复用已有 first-person捕获；D0之外需要建立 c3合法合成链 | **新增后处理hook/RenderDragon pass、场景color/depth/RT/Shader资源符号全部另批**；不能假定InGamePlayScreen::render返回时等于GPU composite完成 | 与本地Java默认开关开启截图/视频逐项关开对照；resize/切后端/重载资源/菜单和水下overlays正常，HUD不进入镜片采样。任一后端入口缺失就明确该后端未完成 |
| V6 可选数字视效 | NIGHT_VISION两模式；热镜WHITE_HOT/BLACK_HOT/IRONBOW及原有测距读数需分别验收 | 夜视复用V5颜色shader；热镜需实体mask来源与场景深度 | **实体draw捕获、热源筛选/深度可见性pass/世界阶段hook与新符号全部另批**；不增网络包，数据可从已有本地实体渲染/资源读取 | 热源受墙/透明物遮挡与Java一致，不穿墙；夜视只改变W；3个默认热镜覆盖；关闭功能回NORMAL；缺实体mask不能仅把场景转灰就称热成像 |

共同验收矩阵（未来实施才运行）：普通/deferred/RTX × path0/path1；ACOG先完整通过，再覆盖红点、组合镜、矩形热镜。场景包括 hip、ADS进入/退出、连射后坐、换弹/收枪、视角快速转动、切枪拆装、死亡/第三人称、暂停/HideHud、资源重载、切维度/世界、分辨率/GUI缩放和切后端。记录CPU bake/上传次数/顶点数量与FPS趋势；RTX另观察几何更新造成的帧时和阴影变化。本文没有进行构建、测试或上述实机操作。

最低一轮闭环应为 V1+V2+V3 的 ACOG；只有V1的黑片是中间修复，不解决用户第二个问题。V4a可选择跳过，避免做完近似又推翻；V5若缺SDK能力则保留明确阻塞报告。多倍率按 `views`/`views_fov`/`zoom` 和 view切换插值补齐属于扩展验收，当前首档支持不能伪装成全档复现，是否纳入此次系列由用户决定。

## 5. 推荐与不确定点

### 5.1 推荐决策

**推荐保留现有整屏世界 FOV，先做独立能力关卡，再按原枪包骨骼与原分划实现；不选择第二相机世界渲染。** 这与 Java 世界倍率/窗口来源一致，并能复用已经存在的 first-person、getFov 与 UI事件。精确目标需要把“基础模板窗口”与“默认实验镜片效果”分别验收。

| 条件 | 推荐路线 | 不能承诺的部分 |
| --- | --- | --- |
| 允许后续最小实现、继续不增加 native入口 | V1→V2→V3，a3几何裁剪 + 原 division，先ACOG；不擅自改GPU共享状态 | 只能声明限定模型/姿态/后端已验收；不能说所有alpha轮廓、ring深度和多目镜重叠均与Java像素等价；V5未完成 |
| 严格要求Java模板顺序/所有遮挡一致 | D0优先找独立、可链接、可排序的材质/target链，若闭合则b→V1/V2/V3 | 当前头文件尚不足以给出无MCNAPI的完整实现方案；不能无证据承诺“改几个stencil字段即可” |
| 要复现用户本地Java默认开启的光学效果 | V3后建立c3，完成V5；V4a只有用户接受近似才做 | 没有场景颜色资源与shader提交链之前，畸变/色差不能由drawImage准确替代 |
| 热镜也要齐全 | V5后另立V6，热源mask与深度遮挡独立设计 | 不建议挤进ACOG最小改动；它涉及实体/世界pass，且与普通黑镜片缺失是两类能力 |

推荐顺序并不代表本次申请用户开工。本文只提交设计证据和边界，后续实施应由主代理结合用户决策选取具体阶段。若用户拒绝新增入口且拒绝几何近似，应明确报告完整Java效果当前阻塞于SDK能力，不能偷换成整屏黑UI或删除内腔骨骼。

### 5.2 hook/符号批准清单

| 状态 | 精确对象或功能 | 后续审批边界 |
| --- | --- | --- |
| 已存在，可复用 | `ItemInHandRenderer::renderFirstPerson`（MCAPI，GunRenderer.cpp:1294）；`LevelRendererPlayer::getFov`（MCAPI，ClientAim.cpp:110） | 不是新增hook；只在用户批准V1–V3实施后修改已有回调内逻辑 |
| 已存在，可复用 | `InGamePlayScreen::$_renderLevelPrep`、`InGamePlayScreen::$render`、`LevelRendererPlayer::setupCamera`（当前CameraBones.cpp:103-114使用） | 只复用现有捕获作用域，不另加相同hook；不把CPU返回点解释为GPU合成完成 |
| 已存在，可复用 | AfterUIRenderEvent；虚函数 `MinecraftUIRenderContext::drawImage/flushImages`；MCAPI `Mesh::renderMesh`、MaterialPtr(group,name)、RenderMaterialGroup::common/switchable | 不需要增加native hook；UI近似路线仍需用户同意效果范围 |
| **须单独批准，当前无已验证精确签名** | 独立depth-only/stencil材质创建、注册、RenderDragon PSO提交/排序、活动3D stencil清理/恢复与位分配 | 目前是能力需求清单，不伪造符号名；发现合法MCAPI/虚入口后提交实际头路径、声明、所有权/时序、三后端计划，再申请实施；没有批准就不新增LL符号/hook |
| **须单独批准，当前无已验证精确签名** | 世界/手部合成后且screen overlay前的镜片pass；场景颜色snapshot、RT生命周期、自有shader加载和提交 | V5前置条件；既有UI事件不足以自动满足。若需新render阶段hook，必须提供具体可用符号后另批 |
| **须单独批准，当前无已验证精确签名** | 实体draw捕获、热源mask、场景depth借用/绑定、AFTER_PARTICLES等价阶段 | V6前置条件；本次既未查RVA也未使用IDA，不给未经核实的候选地址 |
| 不建议且不在推荐路线 | 第二相机、独立世界重渲、culling/LOD/透明物/RTX历史管理的新hook/符号 | 如用户改变目标为真正PIP，应另立设计和审批，不由“按Java”推导授权 |
| **禁止** | MCNAPI ctor/parseMaterial/loadList、显式`$parseRuntimeStates`、`Mesh::_renderMesh`、`RenderContext::setViewportWithFullScissor`、任何手写修饰名/RVA和SDK头改动 | 用户批准普通实施也不会自动解除这些禁止；只能走已验证的MCAPI/原对象虚派发合法路径 |

本次新增 hook/网络包/LL符号为 **0**。新增可用符号清单为空，正是因为尚未核实到完整链；表中未知功能不是可以直接照抄调用的API。

### 5.3 只能后续实机确定的内容

| 不确定点 | 已知证据 | 待验证结果/责任边界 |
| --- | --- | --- |
| 三后端是否实际消费legacy材质状态 | 当前只读descriptor，GunRenderer.cpp:1087也明确GPU可覆盖 | stencil/depth/color mask是否生效、pass是否共享target、切后端是否失效；不能只用日志字段判成功 |
| RenderDragon GPU排序 | Java必须flush并分层；Bedrock renderMesh只提交命令 | ring→模板→镜身→枪体是否可排序；临时改共享材质后马上恢复可能让所有draw看到同一状态 |
| 深度和裁剪语义 | stencil预写保留depth test、ring先画 | 面剔除、near plane、深度方向、手部清深度、moving-block/RTX合成下是否一致 |
| CPU裁剪成本 | path1目前主要靠静态mesh+骨骼矩阵 | 交窗三角形数量、动态上传、RTX几何更新/阴影/帧时；设计估计不等于性能承诺 |
| 光学shader效果 | Java屏幕采样、实际ocular轮廓暗角明确 | Bedrock色域/HDR、曝光、TAA/DLSS、render scale、screen vs GUI坐标对应，resize/动态分辨率时是否错帧 |
| 分划表现 | 原模型含远/近面，illuminated最大光+Unshaded（`J/client/model/bedrock/BedrockPart.java:67-83`） | 原cutout与PBR亮度差别、是否有现成合法unlit/no-depth材质。当前gun与attachment draw未按group.illuminated单独设光，单纯画子树不能宣称夜间等亮 |
| 包内异常组合 | standard_8x、xm157标记与ocular分型存在特例 | 原Java实际显示哪些窗、是否有动画/variant覆盖；先记录，不能改用户枪包“修好” |
| 对齐与可见性 | 本项目仍用iron_view；Java组合scope_view并用idle高度修正 | 不同枪、slot adapter/mount offset、换弹遮挡和第一人称/HideHud时镜片是否与Java一致；Aiming终点修正必须先验收 |
| 世界像素来源 | Java普通窗露已有世界、实验窗snapshot已合成屏幕 | 用户实机是否开启实验开关、光影/Oculus和AR状态；最终视觉目标应取实际用户Java环境 |

### 5.4 调研验证范围

已读取指定Java渲染/FOV/LocalPlayerAim/ScopeLens/Contour/Thermal链、现有GunRenderer/CameraBones/GeoModel/ClientAim/HUD及SDK头，运行只读JSON统计。`LocalPlayerAim.java:46-47,79-94` 提供插值且clamp至0..1的本地p，`GunItemDataAccessor.java:336-357` 从安装/内建瞄具zoom档取倍率，`MathUtil.java:19-22` 用 `2*atan(tan(baseFov/2)/zoom)`；这些都没有建立第二相机。SDK入口只依据头文件的MCAPI/虚函数标记和项目已有调用判断，**没有构建/链接/GPU验证**。

只新增本文，编码为UTF-8无BOM、CRLF；未更改ROADMAP/CHANGELOG/版本/实现文件、参考源/SDK/枪包/存档，未部署、启停游戏/BDS、push、合并dev或操作IDA。文档最终提交与字节核验结果由任务交接报告给出。

## 6. 需要用户决策的问题

| 优先级 | 需要用户决策的问题 | 推荐选项 |
| --- | --- | --- |
| 1 | “完全按Java”是否包括本地参考树默认开启的实验NORMAL效果（染色、色差、畸变、真实轮廓柔暗角），还是先按普通模板窗口/原分划验收？ | 最终目标包含V5，先按V1–V3分步验收，不把基础阶段叫全部完成 |
| 1 | SDK模板链未闭合时，是否允许先交付限定ACOG的CPU几何路线，并明确记录与GPU模板的差距？ | 允许阶段成果；若要求每个像素/遮挡完全相同则先D0，能力不够时明确阻塞 |
| 1 | 三后端必须同一阶段全部通过，还是允许普通后端先验收、deferred/RTX后续单独通过？ | 三后端各自明确标记状态，普通后端先验收但不宣称跨后端完成 |
| 2 | 是否授权后续新增独立材质/RT/shader/后处理或热源捕获所需的hook/符号能力研究？ | 先只批准D0静态能力清单；每个实际新增入口带精确声明和时序证据再批准，不预先兜底授权 |
| 2 | V4阶段是否接受UI贴图或椭圆柔暗角近似，还是直接等V5的原轮廓shader？ | 直接V5，避免“完全按Java”目标下留下永久近似 |
| 2 | 最小覆盖先ACOG首档，还是同时要求全部48个display、多档zoom/views、组合镜异常与slot adapter/variant？ | ACOG首档先闭环，再显式扩展范围；对中scope_view列为首阶段必要项 |
| 3 | 默认包3个热镜和Java支持但默认包未启用的夜视/BLACK_HOT是否纳入本系列？ | 普通光学验收后另立V6；热镜不在最小ACOG范围，不能遗忘其最终差距 |
| 3 | HideHud时镜片/分划是否按武器3D模型保持，UI overlay与水下/火焰等屏幕效果的层级以哪份Java实机为准？ | 武器光学不机械依赖弹药HUD显隐，按用户Java实机对照确定层级 |
