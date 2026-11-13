# 第一人称曳光弹：0.4.71

第一人称光束已实现，**2026-11-14 用户 BDS 实机测试全部通过**（用户原话"测试全部通过"，未逐项回报具体项，涵盖本文实机步骤清单）。0.4.69 普通、光追、灵动视效三后端可见及 AK47 淡红色同样由用户实测；本次沿用该网格、材质与颜色路线。

`J/` 表示只读 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；本地引用以本提交为准。证据等级：“源码确定”只表示代码行为；“设计建议”是本项目适配/验收策略；“待实机”不表示已经通过。

## Java 契约与实现

| 项目 | 证据等级 | Java 1.2.0 | 本项目 |
| --- | --- | --- | --- |
| 第一人称识别 | 源码确定 / 待实机 | `J/client/renderer/entity/EntityBulletRenderer.java:82`：cameraType.isFirstPerson 且 shooter 为 LocalPlayer。 | `src-client/client/render/AmmoEffects.cpp:708`：owner==本地 player 且相机至插值眼位距离 <0.75。全树 src-client 未有 getCameraMode/isFirstPerson/thirdPerson 用法，按任务允许保留已有距离回退；这不是精确 cameraType 判定。贴墙第三人称/特殊相机可能误判，蹲姿/骑乘眼位也未校准。 |
| 开关 | 源码确定 | `J/config/client/RenderConfig.java:89` 默认 true；`J/client/renderer/entity/EntityBulletRenderer.java:83` 关闭时跳过。 | `src-client/client/render/AmmoEffects.cpp:206` 默认 true，`:784` 增加客户端 `/taczammo tracerfp 0\|1`；错误值拒绝。`:273` clearLocked 与 tracerforce 同时重置，tracerfp 回到默认 1，tracerforce 回到 0；世界退出、维度/枪包 scope 重置均沿用现有路径，不持久化、不发包。 |
| 每发锁定 | 源码确定 | `J/client/renderer/entity/EntityBulletRenderer.java:97` 首次渲染取 offset、相机 X/Y 并存入 bullet；字段见 `J/entity/EntityKineticBullet.java:686`。在 `:124` 的可见性门限之前锁定。 | 每个 Visual 有独立 `firstTracer`（`src-client/client/render/AmmoEffects.cpp:179`）；`:712` 第一次允许的第一人称绘制且取得有效 muzzleOffset 时 capture，亦在 beam 门限之前。`src/gun/TracerCounter.h:37` 拒绝第二次 capture，不随后续相机/枪口/FOV 改写。不是开火时锁定。 |
| 角度来源 | 源码确定 / 设计建议 / 待实机 | `J/client/renderer/entity/EntityBulletRenderer.java:100` 直接读取主相机 getXRot/getYRot。 | `src-client/client/render/AmmoEffects.cpp:714` 取 LocalPlayer::getRotation() 的 x=俯仰、z=偏航，沿用 `src-client/client/animation/ViewTurnInertia.cpp:37`、`:55` 的已有方式，没有新增 hook/LL 符号。它是玩家角度近似，不保证等于插值后的渲染相机角度；`src-client/client/gameplay/ClientRecoil.cpp:160` 已记录 native camera look 下一帧才复制到 actor rotation，因此快速转头/后坐力可能有一帧差异。相机动画、骑乘及转向时的枪口对齐待实机。 |
| 衰减与矩阵 | 源码确定 / 待实机 | `J/client/renderer/entity/EntityBulletRenderer.java:105`：r=max(0,50-disToEye)/50；顺序为 Ry(-(Y+180))*Rx(-X)*T(offset*r)*Rx(X)*Ry(Y+180)。 | `src/gun/TracerCounter.h:36`、`:45` 同顺序，distance 为弹丸至射手插值眼位。`src-client/client/render/AmmoEffects.cpp:728` 在弹丸通常的 Ry(yaw-180)*Rx(pitch) 之前应用。数学顺序有离线验证，Bedrock 相机方向/坐标约定等价性待实机。 |
| 光束几何与门限 | 源码确定 | `J/client/renderer/entity/EntityBulletRenderer.java:88` 长宽公式、`:119` 通常弹丸旋转、`:121` 第一人称平移 (0,0,length/2)，非第一人称为 (0,-0.2,length/2)；`:124` 当前眼位判 tickCount>=5 或 bulletDistance>2。 | `src/gun/TracerCounter.h:19` 保留门限、长宽，增加末尾默认 true 的 firstPersonEnabled 参数，原调用参数位置不变；`:53` 区分两种平移，`src-client/client/render/AmmoEffects.cpp:718` 以当前 head 距离做 gate、插值眼位距离做尺寸和衰减。head 与 Java eye 仅近似等价。 |
| 生命周期 | 源码确定 | offset 随每个 bullet 生命周期存在。 | `src-client/client/render/AmmoEffects.cpp:232` release 清除所有 firstTracer；后端/纹理/资源键变化沿用 release；scope clear / removed / 超时沿用 Visual 容器销毁。后端重建后仍在飞行的弹丸会重新锁定，属于显式适配差异。 |

## 1.2.0 偏移补偿与旧 viewOffset

| 项目 | 证据等级 | 计算/理由 |
| --- | --- | --- |
| Java 1.2.0 | 源码确定 | `J/client/renderer/item/GunItemRendererWrapper.java:283` 从枪口 posed matrix 的 m30/m31/m32 取相机相对平移；`:299` lateral = itemTan>1e-6 ? worldTan/itemTan : 1；输出 (x*lateral,y*lateral,z)。z 保持真实深度。 |
| 旧 API | 源码确定 | `src/model/MuzzleFlash.h:79` viewOffset 仍为 (x,y,z*tan(item/2)/tan(world/2))，既有 `tests/MuzzleFlashTests.cpp:152` 完全不改。两方案的理想透视屏幕投影可相同，但深度、遮挡、插值不同，不能当作同一个世界坐标。见 `docs/GUNDIST-DIAG.md:169`。 |
| 独立字段 | 源码确定 / 设计建议 | 新增 `src/model/MuzzleFlash.h:87` tracerViewOffset 和 Offset.tracerView（`:99`）；`:104` publish 同时计算旧 view 与新 tracerView。选择新增字段，保留旧 API 行为和测试，避免未来消费者误认旧 depth 补偿已被全局替换。曳光只消费 tracerView。 |
| 输入和 FOV | 源码确定 / 待实机 | `src-client/client/render/GunRenderer.cpp:1050` 的 modelView 不含投影校正 Q；`:1060` 仍传 modelView*骨骼世界矩阵、实际平滑模型 FOV 与 worldRenderFov。因此没有把 Q 后的伪 model 坐标再补偿一次。实际世界 FOV hook 的采样时序、ADS 过渡及 RenderDragon 屏幕对齐仍只能实机验证。 |
| 纯逻辑边界 | 源码确定 | `src/gun/TracerCounter.h:28` 直接测试 itemTan 极小回退；生产 `tracerViewOffset` 另外拒绝非有限数和 (0,180) 外的 FOV，不发布坏缓存。有限但极小 itemFov 仍按 Java 回退 1。 |

## 锁定时机和已知差异

| 项目 | 证据等级 | 处理与边界 |
| --- | --- | --- |
| 首次渲染不是首次可见 | 源码确定 | Java 在 renderTracerAmmo 中先锁再判可见；本项目也先 capture 再 beam。近眼的不可见候选可锁定，不等到第 5 tick。关闭 tracerfp 时不锁定，重开后在下一次允许绘制时锁定；已锁定的仍沿用旧值。 |
| 原生队列门禁 | 源码确定 / 待实机 | `src-client/client/render/AmmoEffects.cpp:697` 先验证 actor 身份/removed，`:699` 必须在 mActorRenderQueue；所以消息/driver 到达不是锁定点。actor 晚进队列就晚锁定，使用那次渲染的枪口和玩家角度，不伪称复原了开火帧；很快命中且从未排队的弹丸仍可能看不到。 |
| 当前枪口不可用 | 源码确定 / 设计建议 / 待实机 | `src-client/client/render/GunRenderer.cpp:1332` 校验当前 world/selection/resource；`src/model/MuzzleFlash.h:115` getForTracer 允许当前或紧邻上一动画帧的完整枪口样本，拒绝未来帧和更老帧。因为实体 pass 可能早于当前手部 pass，不能只接受当前帧；Java 也读取最近一次枪模渲染的共享缓存。旧 get 的严格帧规则未改。`src-client/client/render/AmmoEffects.cpp:713` 缺样本不锁虚构零值，`:722` 暂缓并在后续 draw 重试。上一帧样本可能有一帧动作延迟，首次样本到达时序及整体等价性待实机。 |
| 资源重置 | 源码确定 / 设计建议 | 本项目为防跨后端/资源沿用旧样本，release 清锁；普通转动视角、ADS/FOV 变化本身不清锁。重置后对仍存活弹丸重新 capture，和 Java 永久跟随 bullet 字段不同。 |
| 视觉外观 | 源码确定 / 待实机 | 沿用 0.4.69 实色 box、1x1 白纹理、满亮与 moving-block blend 路线。不是 Java basic_bullet 内外层柔边/energySwirl 完整复刻。三个后端已验的是此前非第一人称光束可见，不能推出本次枪口对齐和遮挡正确。 |
| 范围 | 源码确定 | 无新 hook/RVA/LL 符号/网络包/手写修饰名/MCNAPI；不改 src-server、伴随消息、弹道或伤害。已有客户端 getter 的新调用由导入比较核对。 |

## 实机验收（设计建议，全部待执行）

由主会话/用户审阅后部署，本任务不部署、不启停游戏或 BDS。

| 步骤 | BDS 操作与预期 | 重点记录 |
| --- | --- | --- |
| 自然曳光 | AK47，`/taczammo tracerforce 0`、`/taczammo tracerfp 1`，第一人称朝远处开火；淡红光束应从枪口方向飞出，50 格内线性汇入准星弹道。近眼 age<5 且距离<=2 不画属契约。 | 起点、落点与遮挡；不能仅凭满亮判断正确。 |
| 开镜 | 腰射和完全开镜各一次，再在开镜/退镜过渡中射击。 | 模型与世界 FOV 变化时枪口对齐，无二次 FOV 放大。 |
| 动作 | 腰射、冲刺动作、换弹动作中观察仍存活的上一发弹丸；按既有玩法门禁尝试开火。 | 旧弹光束不追随新动作枪口；不开辟原玩法禁止的开火路径。 |
| 开关 | tracerfp 0 开火应隐藏自己的第一人称光束，1 后新发恢复；第三人称/他人光束仍可见。退出重进后默认 1。 | 0/1 有效，其他值报错；tracerforce 不绕过 tracerfp。 |
| FOV | 改世界 FOV 后分别腰射、ADS 开火；有枪包 model_fov 差异时也测。 | x/y 补偿与 z 深度、近墙遮挡；修改 FOV 不应改已锁弹丸的 offset。 |
| 连射与转头 | 连射同时水平/俯仰转动；单发后立即转头。 | 每颗首次渲染独立锁定，先前光束不随当前相机绕射手转动；记录 actor/枪口缺样本导致的延迟。 |
| 三后端 | 普通、光追、灵动视效各完整重复上述关键项；飞行期间切换后端。 | 可见性、颜色、发光/曝光、深度、切换后重锁、资源回收。 |
| 生命周期 | 击中、移除、退出重进、换维度、枪包/资源重载。 | 无旧光束残留或崩溃，tracerfp 回默认，force 回 0。 |

## 离线验证

| 项目 | 状态 |
| --- | --- |
| 纯逻辑 | `tests/TracerTests.cpp:55` 起新增四个用例：lateral 各分支、xyz 补偿、0/25/50/>50 衰减、两种平移、第一人称门限/开关、独立每发/首次锁定、角度变化不改已锁 offset、Java 矩阵顺序和缓存双字段/无效 FOV，以及当前/上一帧读取、未来/过期帧和 world/selection/dimension/resource/gun 不匹配拒绝。旧 MuzzleFlash 测试未改。 |
| 双端构建与测试 | 双端 Release configure/build、最后回 client 配置均通过；**817 用例 / 16,605,736 断言，0 失败**（基线 813 + 新增 4）。后台脚本 `../feat-tracer-fp-full.ps1:1`，日志 `../feat-tracer-fp-full.log:1`；产物 `../feat-tracer-fp-artifacts`，证据 `verification.json:1`、`build-and-tests.log:1`。 |
| 时间戳 | 2026-11-14 +08:00：最后源码 `tests/TracerTests.cpp` 01:10:11.046896；测试 EXE 01:11:08.053154；client DLL 01:11:01.047552；server DLL 01:13:39.906742。三者均晚于最后源码修改，逐文件纳秒比较见产物 `verification.json:1`。 |
| 符号与导入 | 两端 symbol_missing=0、weak=0（产物 `client/symbol_missing.json:4`、`server/symbol_missing.json:4`）；与 0.4.69 feat-tracer-artifacts 的 DLL 导入表比较，两端新增/移除均为空，未新增 MC/LL 导入（产物 `import-comparison.json:1`）。 |
| client SHA256 | `C0F2B91AC496E2910FB2945E51FCF50E047ACFAA4BBC3CE5B9C13FBC62B90020`；产物 `client/tacz/tacz.dll`。 |
| server SHA256 | `483E57CCDF5AC64BC0D177E494B9111B50A7140D91AEE2599385DE102405A0E3`；产物 `server/tacz/tacz.dll`。 |
| 文本与版本 | 16 个改动文本全部字节检查为 CRLF、UTF-8 无 BOM。xmake/tooth/BP/RP header/modules/dependencies 和 ItemTooltip 版本测试同步 0.4.71；LL 26.60.7 断言未变，README 只改版本句，不改文档链接。未修改服务端、网络或原有 MuzzleFlashTests。 |
| 包检查 | `python scripts/check-packet-handlers.py`：25 packets，0 missing required receiving handlers，0 errors。 |
| 不确定性 | 相机角度等价性、距离第一人称判定、首次排队/枪口样本时序、FOV 屏幕对齐全部仅源码推断，必须按上表实机；离线测试不证明 GPU 外观或实际第一人称可见。 |
