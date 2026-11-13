# 曳光弹第一步：0.4.69

本步实现服务端逐玩家/逐弹丸计数、既有伴随 JSON 的兼容标志及客户端光束提交。第一人称枪口偏移留第二步；第二步已实现、待实机，见 [TRACER-FP-0.4.71](TRACER-FP-0.4.71.md)。下文保留 0.4.69 当时的实现与验证记录。

**2026-11-14 实机（BDS，hi2，用户）**：普通、光追、灵动视效三个后端都能显示光束；光追和灵动视效下光束看起来会发光。AK47 光束为淡红色，与默认包数据一致（枪 `ak47_display.json:90` 为 `#FF8888`，枪颜色优先于弹药 `762x39_display.json:22` 的 `#FF9999`，Java 同序），不是 bug。第三人称下无法观察光束起点与枪口是否对齐，该项等第一人称完成后再验。周期、多人、霰弹、移除/重进/换维度等项尚未逐项回报。

文中 `J/` = `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`，`JR/` = `_reference/TACZ-1.2.0/src/main/resources/assets/tacz/`；均只读。引用的行号以本提交源码为准。

## Java 契约与本项目实现

| 项目 | 证据等级 | Java 契约及实现 |
| --- | --- | --- |
| 逐弹丸判定 | 源码确定 | `J/item/ModernKineticGunScriptAPI.java:196` 的 `for` 循环内，`J/item/ModernKineticGunScriptAPI.java:197` 先 `hasTracerAmmo()`，再短路调用 `nextBulletIsTracer`；霰弹每一颗分别推进一次，不是每次扣弹/击发一次。本项目 `src-server/server/BulletSystem.cpp:621` 在生成每颗弹丸前独立判定，结果存入 Bullet，初始消息、逐 tick 消息和移除消息均携带同一结果。 |
| interval | 源码确定 | `J/resource/pojo/data/gun/BulletData.java:41` 默认 -1，`J/resource/pojo/data/gun/BulletData.java:91` 判定 >=0；`J/mixin/common/LivingEntityMixin.java:206` 先加一再 `% (interval+1)`。调用方禁用时短路，不递增。本项目 `src/gun/TracerCounter.h:11` 将调用方短路与计数合并：所有负值不增；0 每颗，1 每两颗，2 每三颗，4 每五颗。 |
| 计数归属及重置 | 源码确定 | `J/entity/shooter/ShooterDataHolder.java:101` 为实体的运行时字段，`J/entity/shooter/ShooterDataHolder.java:137` 的 initialData 在 `J/entity/shooter/ShooterDataHolder.java:150` 置零；`J/entity/shooter/LivingEntityDrawGun.java:29` 切枪会调用 initialData，因此“每实体”不意味着跨切枪保持。`J/event/TravelToDimensionEvent.java:17` 持枪换维度刷新，`J/mixin/common/ServerPlayerMixin.java:12` restoreFrom 刷新。本项目 map 按 ActorUniqueID，切枪/观察换维度/生命重置调用 resetTracer（`src-server/server/Shooter.cpp:434`、`src-server/server/Shooter.cpp:453`、`src-server/server/Shooter.cpp:472`）；退出/加入均清理（`src-server/server/Shooter.cpp:1492`、`src-server/server/Shooter.cpp:1524`），停止/disable 清空（`src-server/server/BulletSystem.cpp:724`、`src-server/server/BulletSystem.cpp:741`）。不写 NBT，退出重进从零开始。换弹不重置。 |
| 溢出 | 源码确定 / 有意差异 | Java 是 int32 有符号回绕；本项目 `src/gun/TracerCounter.h:11` 用 uint64，先扩宽 interval+1，2^64 次后定义良好的无符号回绕，不触发 C++ 有符号溢出 UB。超过 Java int32 范围后的周期不要求复现 Java 的负计数。 |
| 网络 | 源码确定 | `src/model/AmmoVisual.h:116` Message 新增布尔 tracer；`src/model/AmmoVisual.h:124` encode 总是写入，`src/model/AmmoVisual.h:131` decode 缺省 false、类型错误拒绝；v 保持 1。旧客户端忽略未知字段，新客户端接旧消息不画自然曳光。`src-server/server/BulletSystem.cpp:173` 在原 sendVisual 中赋值；未增加消息调用次数、网络包或修改 91 字节 bullet-drive v1。 |
| 光束尺寸 | 源码确定 | `J/client/renderer/entity/EntityBulletRenderer.java:88` width=.005；`J/client/renderer/entity/EntityBulletRenderer.java:90` length=.85*当前速度；`J/client/renderer/entity/EntityBulletRenderer.java:92` 上限=.8*到射手插值眼位距离；`J/client/renderer/entity/EntityBulletRenderer.java:117` size override 默认 1；`J/client/renderer/entity/EntityBulletRenderer.java:118` width 乘 max(1,distance/3.5)。本项目 `src/gun/TracerCounter.h:17` 纯逻辑实现，客户端 size 固定 1；driver 当前速度优先，尚无 driver 时沿用伴随消息速度（`src-client/client/render/AmmoEffects.cpp:487`、`src-client/client/render/AmmoEffects.cpp:582`）。 |
| 姿态/门限 | 源码确定 | Java `J/client/renderer/entity/EntityBulletRenderer.java:119` Ry(yaw-180)*Rx(pitch)，`J/client/renderer/entity/EntityBulletRenderer.java:121` 非第一人称平移 (0,-.2,length/2)，再缩放；`J/client/renderer/entity/EntityBulletRenderer.java:124` 用非插值射手眼位判 age>=5 或 distance>2。客户端 `src-client/client/render/AmmoEffects.cpp:701` 同样计算，眼位以 Bedrock getHeadPos 加插值位移近似；宽长使用插值眼位，门限使用当前眼位，均要求原生 actor 存在且在 mActorRenderQueue（`src-client/client/render/AmmoEffects.cpp:694`）。光束沿 +Z 拉到弹丸后方。 |
| 颜色 | 源码确定 | Java `J/client/renderer/entity/EntityBulletRenderer.java:53` 先 gun display，再 `J/client/renderer/entity/EntityBulletRenderer.java:70` ammo display；本项目 `src/pack/AmmoVisualAssets.cpp:13` 直接复用 `src/pack/HoleAssets.cpp:5`，即 gun.ammo.tracer_color → ammo.tracer_color → 白色。`src/model/BulletHole.h:98` 严格解析 #RRGGBB，空白 gun 值回退 ammo，非空但非法 gun 值为白色。颜色写入网格顶点，白色 1x1 纹理相乘，shader tint 保持白色（`src-client/client/render/AmmoEffects.cpp:534`、`src-client/client/render/AmmoEffects.cpp:711`）。 |
| 第一人称 | 源码确定 / 本步缺口 | Java `J/config/client/RenderConfig.java:89` 默认 FirstPersonBulletTracerEnable=true，`J/client/renderer/entity/EntityBulletRenderer.java:82` 识别自己第一人称，`J/client/renderer/entity/EntityBulletRenderer.java:94` 应用枪口偏移。本步相机距本机射手插值眼位 <.75 格时跳过自己的光束，force 也不绕过；第三人称及其他玩家可画（`src-client/client/render/AmmoEffects.cpp:705`）。不调用 `src-client/client/render/GunRenderer.h:17` muzzleOffset；第二步补。 |

## 网格、材质与资源生命周期

| 项目 | 证据等级 | 方案、差异和边界 |
| --- | --- | --- |
| 程序化网格 | 源码确定 / 设计选择 | `src/pack/AmmoVisualAssets.cpp:7` 使用既有 boxVertices 生成 6 面/24 顶点闭合单位长方体，中心在原点；UV 为非退化单位四边形，保证 native tangents 可生成，之后按 width/length 拉伸。没有新 RP 文件，也不依赖参考树部署。理由：最小几何可直接复用现有 Tessellator 和上传路线，减少模型解析/负尺寸及贴图依赖。 |
| 与 Java basic_bullet 差异 | 源码确定 | `JR/models/bedrock/basic_bullet.json:18` 为负尺寸外壳加 `JR/models/bedrock/basic_bullet.json:30` 的内部小立方体，两组 UV，贴图在 `JR/textures/entity/basic_bullet.png`。本步只有单壳实色长方体，不复制其内外层、柔边/贴图花纹、energySwirl 动画；尺寸公式相同不代表视觉一致。 |
| 材质和亮度 | 源码确定 / 待实机 | Java `J/client/renderer/entity/EntityBulletRenderer.java:126` energySwirl 与 Bedrock 并非同一材质。本项目 `src-client/client/render/AmmoEffects.cpp:691` 复用普通后端 item blend、其它后端 moving-block blend；`src-client/client/render/AmmoEffects.cpp:710` block/sky 均 15，UV1 也是 15/15，PBR index=65535。满亮提交不是已验证的自发光/泛光；alpha=1，纯白纹理没有 Java 柔边。半透明混合、深度遮挡、曝光、远距离可辨性及三个后端能否正常显示全部待实机。 |
| 缓存/释放 | 源码确定 | 光束资产与普通弹药同放 state.assets，内部 ID 加 RGB 作为缓存键（`src-client/client/render/AmmoEffects.cpp:493`）；每颜色一张 1x1 纹理、一份满亮 mesh。`src-client/client/render/AmmoEffects.cpp:230` release 统一释放 mesh/纹理并 unloadTexture；`src-client/client/render/AmmoEffects.cpp:272` sync 在世界/维度/枪包 generation 改变时 clearLocked；`src-client/client/render/AmmoEffects.cpp:683` RenderResourceKey 在 texture group、buffer service、frame builder 或 lighting 改变时 release，键定义见 `src/model/RenderResourceKey.h:9`。 |
| 失败关闭 | 源码确定 / 待实机 | 资产上传异常在 `src-client/client/render/AmmoEffects.cpp:525` 标记失败且一次日志；绘制异常在 `src-client/client/render/AmmoEffects.cpp:726` 关闭曳光直到资源/lifecycle reset，沿用外层 draw 的 try/catch `src-client/client/render/AmmoEffects.cpp:747`。未预判任一后端必定不可用，因此三后端均沿用相同提交路线；异常时不再提交光束，普通模型继续。GPU 驱动级故障或可见性错误无法由 C++ 异常证明安全，仍需实机。 |
| 客户端诊断 | 源码确定 | `/taczammo tracerforce 1` 把当前客户端已追踪、原生驻留的全部可见子弹当曳光；`0` 关闭，默认关，世界/维度/枪包 clear 时也归零。仅影响渲染，不改服务端计数/弹道，不发包，不绕过射手存在、第一人称和近距离门限。命令见 `src-client/client/render/AmmoEffects.cpp:763`；首次后端提交及故障各记一次日志。未新增服务端 tracerforce。 |

## 实机验收步骤（全部待执行）

以下为设计建议，执行时由主会话/用户部署已审阅产物；本任务没有操作游戏/BDS。

| 步骤 | 操作与预期 | 源码依据 |
| --- | --- | --- |
| BDS 自然曳光 | 找一把枪包 bullet.tracer_count_interval>=0 的枪（默认包许多枪为 0，可先只读检查实际使用包），关闭 force；第二客户端观察射手，或射手切第三人称开火。interval=0 每颗可画；1/2/4 需要可控测试包验证每 2/3/5 颗。 | `src/pack/GunPackParser.cpp:237`；`src-server/server/BulletSystem.cpp:621` |
| 强制光束 | 客户端执行 `/taczammo tracerforce 1`，选择禁用曳光的枪，第三人称/旁观应显示；`0` 后消失；服务端玩法、计数不受影响。自己第一人称应保持不画。 | `src-client/client/render/AmmoEffects.cpp:763` |
| 周期与多人 | 两玩家交替开火验证独立计数；连续射击和换弹后周期延续；切枪、换维度、退出重进后从零开始；霰弹按每颗分别推进，interval=2 且六颗时第 3/6 颗为曳光。 | `tests/TracerTests.cpp:9`；`src-server/server/Shooter.cpp:434`、`src-server/server/Shooter.cpp:472`、`src-server/server/Shooter.cpp:1492` |
| 几何与颜色 | 短距离 <2 格、age<5 时不画；远处变宽、尾长不会穿回眼位；运动中的射手/垂直射击观察旋转。分别验证 gun 颜色覆盖、ammo 回退及白色回退，明暗处记录效果。 | `src/gun/TracerCounter.h:17`；`src/pack/HoleAssets.cpp:19` |
| 移除与回收 | 打墙、命中、寿命结束后光束不残留；连射后退出、重进、换维度、重载资源与枪包后不崩溃、无旧纹理、force 复位。 | `src-client/client/render/AmmoEffects.cpp:263`、`src-client/client/render/AmmoEffects.cpp:570`、`src-client/client/render/AmmoEffects.cpp:611`、`src-client/client/render/AmmoEffects.cpp:683` |
| 三后端 | 普通 → deferred → RTX → 普通各重复以上关键项，记录 backend 日志、颜色、遮挡、alpha、发光/曝光、帧率及资源回收。发现后端明显不可用应提供日志/截图并在后续补明确禁用回退；本步仅实现异常关闭。 | `src-client/client/render/AmmoEffects.cpp:683`、`src-client/client/render/AmmoEffects.cpp:723`、`src-client/client/render/AmmoEffects.cpp:726` |
| 玩法回归 | 换弹、连射 RPM、散布、伤害/命中、霰弹、爆炸弹和既有弹药模型/粒子保持原结果。 | 本提交只在 `src-server/server/BulletSystem.cpp:621` 插入独立标志判定；未改 BulletPhysics、BulletPacket 或伤害分支。 |

## 离线验证与剩余不确定性

| 项目 | 状态 |
| --- | --- |
| 验证范围 | doctest 覆盖 interval -1/0/1/2/4、短路不计数、独立玩家/霰弹/重置、int32 边界与 uint64 回绕、门限/长度/宽度/第一人称、v1 新旧消息/错误布尔类型、真实程序化网格的尺寸和 UV 基、颜色覆盖。见 `tests/TracerTests.cpp:10`、`tests/AmmoVisualTests.cpp:192`。 |
| 构建/测试 | 双端 Release 全部通过，最后回 client 配置；**809 用例 / 16,605,536 断言，0 失败**。最新源码 TracerCounter.h 为 2026-11-14 00:33:12.558 +08:00，测试 EXE 为 00:34:02.449，client DLL 为 00:33:54.630，server DLL 为 00:36:45.392，均晚于源码。构建脚本为工作树外 `../feat-tracer-full.ps1:1`，日志 `../feat-tracer-full.log:1`；产物 `../feat-tracer-artifacts`，逐项证据在其 `verification.json:1`、`build-and-tests.log:1`。 |
| 符号 | 两端 symbol_missing=0、weak=0；与 0.4.68 upgrade-artifacts 的 DLL 导入表比较：client 仅新增 CRT lroundf（RGB 缓存键取整），server 无新增，**没有新增 MC/LL 导入**。证据：产物 `client/symbol_missing.json:4`、`server/symbol_missing.json:4`、`import-comparison.json:1`。 |
| client SHA256 | `95C81ED6284FB45B507CE1D70086C1638492F3CB8261978B5E185666D79CCB3F`，产物 `client/tacz/tacz.dll`。 |
| server SHA256 | `C15FF7099FCE1DD55F8F126902D42C337C8B4899DB3CC0DE2C7897B7CAAC7E76`，产物 `server/tacz/tacz.dll`。 |
| 文本与版本 | 全部 19 个改动文本经字节检查为 CRLF、UTF-8 无 BOM；版本 xmake/tooth/BP/RP header、modules、dependencies 与版本测试均为 0.4.69，LL 依赖断言仍为 26.60.7，README 仅替换当前版本句（`tests/ItemTooltipTests.cpp:47`）。 |
| 包检查 | `python scripts/check-packet-handlers.py` 已核对 25 packets，0 missing required receiving handlers，0 errors；脚本检查入口 `scripts/check-packet-handlers.py:1`。 |
| 尚不确定 | full-light/SingleBlock 的渲染状态仅源码推断，三个后端没有本轮实机证据。相机距眼位 <.75 是第一人称近似识别，极近碰撞的第三人称也可能被跳过；Bedrock head position 与 Java eye position 未逐姿态校准。网格/纹理不是 Java 内外层柔边，未实现脚本 tracerSize/Color override。很快命中且 actor 未进渲染队列的子弹仍可能完全看不到。源码依据分别见 `src-client/client/render/AmmoEffects.cpp:694`、`src-client/client/render/AmmoEffects.cpp:703`、`src-client/client/render/AmmoEffects.cpp:710` 与 `src/pack/AmmoVisualAssets.cpp:7`。 |
