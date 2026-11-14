# 0.4.78 曳光弹长度分析与只读诊断

**源码确定：同速、同距离、size=1 时，我们的光束全长与 Java 外壳全长一致；不存在模型单位导致的一半/两倍长度差。本版不修改 `beam()`、几何、颜色或混合。** 用户“看起来更短”的反馈仍有效，但其根因尚未由运行时数据确证。0.4.69–0.4.71 的既有实机验收保留，本版诊断待实机。

工作树从 dev `f154b68`（0.4.76）建立，版本直接到 0.4.78；并行的 0.4.77 由主代理合并。本分析没有部署或操作游戏。

## 1. 来源与坐标约定

以下 `J/` 表示只读 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`，`R/` 表示只读 `_reference/TACZ-1.2.0/src/main/resources/assets/tacz/`。文件路径后的数字为本版行号，最终构建记录见第 7 节。

| 项目 | 源码依据 | 确定内容 |
| --- | --- | --- |
| Java 默认资产入口 | `J/client/resource/InternalAssetLoader.java:29`、`:64`、`:78` | basic_bullet.json 通过 NEW BedrockModel 加载，没有额外自定义缩放 |
| Java 尾长和宽度 | `J/client/renderer/entity/EntityBulletRenderer.java:88`、`:117` | `L=min(0.85×|deltaMovement|,0.8×disToEye)`，`W=0.005×size×max(1,disToEye/3.5)` |
| 外壳/内核原始数据 | `R/models/bedrock/basic_bullet.json:19`、`:31` | 外壳 origin=(8,16,8)、size=(-16,-16,-16)；内核 origin=(-7,1,-7)、size=(14,14,14)；根 pivot=0 |
| 模型坐标转换 | `J/client/model/bedrock/BedrockModel.java:130`、`:170`、`:292`、`:326` | 根骨骼 Y=24；cube X/Z=origin-pivot，Y=pivot-origin-size；负尺寸不被替换为正尺寸 |
| 像素转方块 | `J/client/model/bedrock/BedrockCubePerFace.java:24`、`:86`；`J/client/model/bedrock/BedrockPart.java:90` | 顶点取 origin 与 origin+size，再除以 16；骨骼平移也除以 16 |
| Java 变换 | `J/client/renderer/entity/EntityBulletRenderer.java:94`、`:119` | 锁定枪口平移 Q → Ry(yaw-180)Rx(pitch) → translate(0,t,L/2) → scale(W,W,L)；t=第一人称 0，否则 -0.2 |
| 本项目参数及变换 | `src/gun/TracerCounter.h:19`、`:53`；`src-client/client/render/AmmoEffects.cpp:727`、`:738` | 相同 L/W、相同 translate/scale 顺序，size 固定传 1 |
| 本项目网格 | `src/pack/AmmoVisualAssets.cpp:7`；`tests/TracerTests.cpp:136` | 六面、24 顶点，三个轴均 [-0.5,0.5]；全长 1，不是半长 1 |
| 速度来源 | `src-client/client/render/AmmoEffects.cpp:496`、`:629`；`src-client/client/BulletExperiment.cpp:244` | driver 的 b.motion.vel，或 fallback 的 message.velocity，单位方块/tick |
| 发射速度单位 | `src/gun/BulletPhysics.h:28`；`J/item/ModernKineticGunScriptAPI.java:151`；`J/entity/EntityKineticBullet.java:362` | 枪包 speed 方块/秒均先除以 20，再 normalize×speed；不能拿枪包原 speed 直接乘 0.85 |

设 B 为插值子弹位置，R=Ry(yaw-180)Rx(pitch)，+s 沿弹道前进，局部 +Z 沿弹道后方。直线/已对齐速度情况下 R(0,0,1)=-d（d 为单位弹道方向）。锁定枪口的世界平移记为 Q，非第一人称 Q=0；其衰减系数 max(0,50-disToEye)/50。以下世界位置均相对 B。旋转平滑或弯曲弹道时，s 应按渲染姿态定义，真实当前速度投影仍需采样区分。

## 2. 几何逐项推导

| 项目 | Java 外壳 | Java 内核 | 本项目单位盒 |
| --- | --- | --- | --- |
| 原始 Z 两端（像素） | 8 与 -8（负 depth=-16） | -7 与 7 | -8 与 8（生成器） |
| 排序后模型 Z /16 | [-0.5,0.5] | [-7/16,7/16] | [-0.5,0.5] |
| translate+scale 后局部 Z | [0,L] | [L/16,15L/16] | [0,L] |
| 沿弹道 s 的后端→前端 | Q·d-L → Q·d | Q·d-15L/16 → Q·d-L/16 | Q·d-L → Q·d |
| 世界后端/前端轴心（相对 B） | Q+R(0,t+W,L) / Q+R(0,t+W,0) | Q+R(0,t+W,15L/16) / Q+R(0,t+W,L/16) | Q+R(0,t,L) / Q+R(0,t,0) |
| 全长 | L | 14L/16=0.875L | L |
| X 全宽 | W | 14W/16=0.875W | W |
| Y 范围（含根骨骼转换） | t+[0.5W,1.5W] | t+[9W/16,23W/16] | t+[-0.5W,0.5W] |
| Y 中心 | t+W | t+W | t |

**负尺寸影响顶点方向/绕序，不把 16 像素变成 32 像素。** 外壳 minZ 字段名虽叫 min，实际构造值为 8，maxZ 为 -8；应对真实顶点取 min/max，不能由字段名猜测范围。内核两端各缩进 L/16，没有在尾部额外接长；两层包围盒并集全长仍为 L。

根骨骼 Y=24/16 与 cube Y 翻转共同产生 Java 中心 +W 偏移；这不是长度/宽度倍数差，本版不挪动现有光束。`visible_bounds_offset/width/height` 仅存为模型属性（`BedrockModel.java:97`），渲染循环 `:379` 不将其作为额外模型平移或缩放。

边界说明：Java `EntityBulletRenderer.java:58` 在普通弹药实体模型存在时先旋转原 pose，随后 tracer 又旋转。上表描述 tracer 自身局部变换；若实际枪包进入该分支，还需把共同前置矩阵 P 左乘到 Java 所有端点。这会影响朝向/投影，不会把刚体长度变成两倍。本项目普通弹药模型与 tracer 各自建矩阵。用户所用 ammo entity 配置尚未采集，不能默认为该分支导致当前反馈。

## 3. 表驱动离线结果与根因边界

`tests/TracerLengthTests.cpp:1` 的纯函数按 Java NEW 模型转换计算包围盒；测试直接只读 basic_bullet.json，验证内嵌的必要常量、pivot、无旋转/inflate。基岩侧读取生产 `tracerVertices()` 并调用生产 `beam()`、`beamTranslation()`。覆盖两种视角、2/10/50/100 格、25/45 方块/tick，并断言端点、宽度和横向中心；额外用 yaw/pitch 矩阵验证局部 +Z 指向弹道后方。测试输出 `[tracer-geometry]` 数值。

下表 size=1，沿 +s 为弹道前方；Q=0 时所有外壳/本项目前端均为 0，后端为 -L。

| speed（格/tick） | disToEye（格） | L=Java外壳=本项目 | Java内核 s 范围（格） | W=外壳=本项目 | 内核宽=0.875W |
| --- | --- | --- | --- | --- | --- |
| 25 | 2 | 1.6 | [-1.5,-0.1] | 0.005 | 0.004375 |
| 45 | 2 | 1.6 | [-1.5,-0.1] | 0.005 | 0.004375 |
| 25 | 10 | 8 | [-7.5,-0.5] | 0.014285714 | 0.0125 |
| 45 | 10 | 8 | [-7.5,-0.5] | 0.014285714 | 0.0125 |
| 25 | 50 | 21.25 | [-19.921875,-1.328125] | 0.071428571 | 0.0625 |
| 45 | 50 | 38.25 | [-35.859375,-2.390625] | 0.071428571 | 0.0625 |
| 25 | 100 | 21.25 | [-19.921875,-1.328125] | 0.142857143 | 0.125 |
| 45 | 100 | 38.25 | [-35.859375,-2.390625] | 0.142857143 | 0.125 |

| 类别 | 结论 |
| --- | --- |
| 源码确定 | 相同输入时 L/W 系数正确；无 0.5/2 倍差；外壳全长相同，Java 内核更短。不修改 `src/gun/TracerCounter.h`，没有可验证的“加倍”修正公式 |
| 源码确定 | L 在 disToEye < 1.0625×speed 时受距离限幅；例如 45 格/tick 在约 47.8125 格前始终 L=0.8×距离。近处看见短束本身符合 Java |
| 源码确定 | 两端速度都以格/tick 表达；Java shootFromRotation 还叠加射手运动（`EntityKineticBullet.java:378`），本项目 pendingShooterInheritance 为零（`BulletPhysics.h:16`）。运动射手可有输入差，但静止射手不能用此解释 |
| 待实机 | v.velocity 与插值位置移动是否一致、fallback 是否常见、同枪实际速度/枪包修饰器是否一致、首帧是否靠近导致限幅；本版日志用于核对 |
| 待实机 | Java 双层/材质带来的亮度、颜色饱和及视觉持续印象，观察角度/FOV、帧率、曝光、后端、相机距弹道夹角可能改变“感觉长度”；尚不能归因于任何一项 |

Java 本地资料没有 `RenderType.energySwirl` 的定义，分析不将其它类的自定义 additive state 当作 energySwirl 证据。本任务使用本地参考源码，未查询网络或修改参考树。

## 4. 只读运行时诊断

客户端命令：`/taczammo tracerdiag N`（N=1..16；0 停止）。默认关闭，重新执行替换旧预算；只挑命令之后新建的 tracer visual（自然曳光，或原有 tracerforce 开启时的强制曳光），非曳光不消费。预算不自动重装，20 秒到期停止；换世界/维度/枪包由原 clear 门清零。

每发首次成功 `mesh.renderMesh` 提交后记录第一行，之后每隔 5 次该弹满足原驻留/owner/渲染队列门的渲染观察记录一行；最多 6 行/弹，总计至多 96 条 `[tracer-diag]`。这里“可见帧”是 CPU 已提交，不保证 GPU 未被深度遮挡；命中太快、未进队列、无 owner、未锁定第一人称枪口的子弹可能没有任何日志。之后 `visible/submitted` 可以为 false，仍按观察间隔记录。

| 字段 | 含义/单位 |
| --- | --- |
| serial / age | 本颗弹标识；max(rotationAge,message.age)，与 beam() 实参相同 |
| tick / alpha / line | 本地状态 tick、引擎 frameAlpha、当前行号 1..6 |
| speedPerTick | `|v.velocity|`，格/tick |
| eyeDistance / headDistance | 插值 position 到插值 owner eye / 当前 owner head 的距离，格；分别用于尺寸和早期可见性门 |
| length / width / visible | 生产 beam() 计算值，全长/全宽（格），及其可见性结果 |
| first / locked | 本次近眼第一人称判定；firstTracer.locked |
| fallback | 最后一次 step 速度来自 message.velocity；false 为 b.motion.vel，metadata 初始速度也标 true |
| submitted | 本次成功调用生产网格提交；与 visible 不同，另受锁定/资产门影响 |
| delta / deltaDistance | 上一观察帧同弹插值位置到当前的位置差（三轴）及其模长，格；不是两条日志之间的差 |
| deltaTicks | `Δ(state.tick-1+frameAlpha)`，真实经过的本地模拟 tick 加帧内比例，跨 tick 也适用 |
| deltaValid / displacementPerTick | deltaTicks>1e-6 才有效；`deltaDistance/deltaTicks`，格/tick；首样本/暂停重复时刻/时间倒退标 false、速率占位 0 |
| backend | 0 普通 / 1 RTX / 2 deferred（灵动视效） |

实现：`src/model/TracerDiagnostic.h:8`（预算/采样纯函数），`src-client/client/render/AmmoEffects.cpp:590`（新弹认领）、`:752`（观察/日志）、`:799`（命令）。诊断复用已有 world token、ownsClient、唯一 ID、runtime、维度、枪包代次与 level 检查，不绕过现有 tracer 门；不注册 hook、符号或网络包。

位移速度不使用帧数或“每帧当一 tick”，也不直接把毫秒/50 当实际模拟 tick。位置本身为原生插值值，校正跳变、未由 driver 写入的实体、暂停/多渲染调用可能使速率与当前 velocity 不一致；这是诊断线索，不自动修正弹道或光束。记录的是渲染观察调用，没有新引擎帧 ID 接口；常规每帧一次路径下即每 5 帧，特殊重复 pass 可能影响计数。

## 5. 用户实机步骤

1. 由主代理安排正常构建安装后进世界，持出现该问题的同一把枪，选择空旷且射程足够远的方向。记下枪名、第一/第三人称、后端、站定/移动、腰射/ADS；本任务没有执行部署。
2. 客户端输入 `/taczammo tracerdiag 3`，在 20 秒内开几枪。有自然曳光则不必开启强制模式；若该枪没有自然曳光，另用既有 `/taczammo tracerforce 1`，然后重新执行 tracerdiag；结束后 `tracerforce 0`。
3. 发回客户端日志里的 `[tracer-diag]` 行。短命弹不足 6 行正常；若完全无行，说明没有可提交的新 tracer，重新选择更远方向或核对自然曳光设置。
4. 同一把枪在 Java 版目测比较即可，无需 Java 侧数据。建议站定、相近 FOV/距离、相同视角分别看近处与远处，先验证长度感受是否随距离/后端变化。
5. 可选 `/taczammo tracerdiag 0` 立即停止。重进世界、换维度后再次诊断需重新执行命令。

## 6. 两层外观评估（不实现）

只读 Python 标准库 struct/zlib 解码 `R/textures/entity/basic_bullet.png`：16×16、RGB8、无 alpha；左半外壳所有像素 (179,179,179)，右半内核 (255,255,255)。与 JSON 两组 UV 一致（`:21`、`:33`），不是渐变柔边贴图。负尺寸外壳绕序与正尺寸内核相反，实际可见面数还依赖剔除/深度状态。

设最终 tracer 顶点颜色为 C=(r,g,b)，alpha=1。Java `EntityBulletRenderer.java:126` 指定 energySwirl，`:127` 传 C 和 alpha=1；纹理相乘的原始层色为外壳 `179/255×C≈0.7019608C`、内核 `1×C`。本项目白纹理乘 C，仅一层，满亮 lightUV=15（`AmmoEffects.cpp:545`）不等于 Java 材质合成方式。

| 假设 | 计算示例（仅说明，非本地源码已证实） | 视觉含义 |
| --- | --- | --- |
| 若 ONE/ONE 或 SRC_ALPHA/ONE、两层均实际通过深度 | 重叠像素 `clamp(B+0.7019608C+C)=clamp(B+1.7019608C)`；alpha=1 时二者这一步等价 | 饱和提高、弱色分量也可能被推向白，亮核可更明显；不是几何变长 |
| 若普通 alpha-over | 外层 alpha=a、内核 b，`out=bC+(1-b)[a×0.7019608C+(1-a)B]`；a=b=1 时最终可见层覆盖 | 不会自动得到 1.7019608C，绘制顺序、面剔除和深度写入决定哪层保留 |
| 若使用 sRGB 转线性和 HDR/曝光 | 中间计算不能直接把 8-bit 179 当线性 0.7019608 相加 | 上述算术仅是纹理值示例，真实白亮度和 bloom 需要后端验证 |

因此 Java 偏白偏亮的候选解释是双层贡献叠加/曝光饱和，而不是“白内核天然不受 tracerColor 着色”：两层都乘同一个 C。未找到 energySwirl 的状态/着色器定义，不能宣称其确为 ONE/ONE、无法确定双层有效贡献次数，也不能宣称本项目现在一定更暗。`energySwirl(texture,15,15)` 两个 15 不能未经定义核对就当作 lightmap 满亮参数；renderer 的 getBlockLightLevel=15 是独立来源（`:135`）。

后续可在现有 moving-block/SingleBlock 提交路径内单独做外观版本：保持外壳 W/L，内核 0.875W/0.875L、端点各缩进 L/16；白纹理加逐层顶点色，外壳 0.7019608C、内核 C。若采用普通 blend，需显式设计外壳 alpha<1（例如候选 a=0.25，先验证而非默认定案）、内核 alpha=1；这只是基岩视觉近似，不是复刻未经证实的 Java additive。当前 meshFor 只有整网格 batch.color，独立层可用两个缓存 mesh 或逐面切颜色；不要在每帧重建网格。

| 风险 | 后续验证/版本拆分建议 |
| --- | --- |
| 深度写入/剔除/顺序使内核被壳挡住，负尺寸绕序 | 首个独立外观版本只验证双层几何、绕序、颜色和遮挡；不同时调长度 |
| blend 不等于加法，RTX/deferred 可能解释 alpha 与亮度不同 | 普通、RTX、灵动视效分别验收；白光/彩光、明暗处、近远、第一/第三人称、墙前后均观察 |
| 双提交成本、缓存生命周期、切后端与资源重载 | 检查满亮、SingleBlock 状态还原与网格回收；当前路径的既有安全经验不等于双层已验 |
| 亮度调参掩盖长度输入问题 | 本版只收日志；几何/两层外观一个独立版本，若仍需新混合则再独立一版，先补 energySwirl 定义/后端证据；本次均未实现 |

## 7. 构建与未决项

| 项目 | 本版记录 |
| --- | --- |
| 工作树 | `C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-tracer-diag`，分支 feat-tracer-diag |
| 构建环境 | 只读复制 merge-build/.xmake 与 symbol_missing.exe；_reference junction 指向主树参考目录；没有在 merge-build 构建 |
| 构建/测试 | client/server Release 编译链接成功；853 用例（848+新增5）/16,607,691 断言，0 失败；已回 client 配置。完整日志和最终时间戳/hash 见 stage 的 verification.json、build-and-tests.log |
| 符号报告 | client/server 最终均 missing=0、weak=0。client 后续无操作构建曾在临时 prelink lib 已删除后重跑检查报 262，单独强制重建后清零；未改 SDK 或符号规则。证据为 stage 的 client/server/symbol_missing.json 与 client-symbol-rebuild.log |
| 时间戳（UTC，2026-11-14） | 最后源码 tests/TracerLengthTests.cpp 03:25:09.102126；测试 EXE 03:25:44.321196；client DLL 03:31:41.192850；server DLL 03:29:45.070230，均晚于最后源码；本地为 UTC+8 |
| client DLL SHA256 | `C808FE73AB975F7AABDCD61B1E341BACF754DCBB12962C73ADC65EAF85ADF64C` |
| server DLL SHA256 | `5DE922033F7A6A02F2116E961614203D286F833B6F3C13F79CCC4404609E8058` |
| 文件编码 | 3 个新增文档/头文件/测试均按字节验证 CRLF、UTF-8 无 BOM；git diff --check 通过 |
| packet 检查 | `python scripts/check-packet-handlers.py`：25 packets、0 missing、0 errors；无新增包 |
| 产物 | `C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-tracer-diag-artifacts`；仅 stage，未部署 |
| 实机 | 本版尚未采样；不宣称已找到“更短”的运行时根因，不改变既有阶段状态符号 |

尚不确定：实际所用枪包与 Java 的 speed 修饰器/size override 是否相同（当前固定 size=1）、移动射手继承、原生插值/校正、head 与 Java eye 的逐姿态偏差、相机近眼判定、普通弹药模型分支的前置旋转、energySwirl 混合/深度及三个基岩后端的视觉贡献。先按日志区分速度输入、距离限幅和提交时机；若这些一致，再做独立外观验证。
