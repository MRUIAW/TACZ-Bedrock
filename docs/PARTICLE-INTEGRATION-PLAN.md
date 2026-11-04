# 飞行粒子正式接入设计 — 0.4.20

> 0.4.22：用户已明确改为先接生产、直接实测；campfire-only 实现与当前规则见
> [生产尾迹](CAMPFIRE-TRAIL-0.4.22.md)。下文的“回收先行”与寿命分档是历史建议，非本次前置条件。

> 后续状态（0.4.21，2026-11-04）：下文为历史设计，执行状态以
> [tick 实机与调查收尾记录](PARTICLE-TICK-LIVE-0.4.21.md) 为准。
> 用户已批准的唯一 tick 边界 hook 已实现、部署并实测；E/P getter 未调用。
> 同 engine 的访问排他和 engine/scope 代际契约未获证明，计数读取路线当前阻塞，
> 有限静态调查已停止。生产接入、距离/容量调整、分档负载和 AWP 首段均未实施。
> 原文“未批准新 hook”和建议的后续采样步骤不代表当前状态或已满足前提。

状态：**2026-11-04 调查与待审方案；未接生产，未批准新 hook、容量或探针预算变更。**

建议先在不增加 hook 的条件下补齐目标 Windows 的 named emitter 回收观测，
再分档验证，最后只将 `campfire_signal_smoke` 接到独立 named effect。
`smoke`、`mycelium` 暂留各自原生路线；AWP 不换烟，漏首段仍未修。
距离推荐是：只在匹配且未移除的原生弹丸驻留时创建尾迹，不再对 named
请求另套旧 `Level::addParticle` 相机半径，不增加 256 格上限。
容量仍以 campfire 200、smoke/mycelium 50 为边界；一粒一个 emitter
不能成为绕过既有共享容量约束的办法。

本文在 clean 的独立 `particle-probe-0420` 工作树开始，HEAD 与
`dev` 均为 `6836cee`，`git merge --ff-only dev` 已是最新。
版本保持 0.4.20。没有代码/RP 修改、构建、部署、游戏操作、push 或合入 dev。
已通过的隔离外观、下落、远距和 8 粒短连续结果见
[探针专题](PARTICLE-PROBE-0.4.20.md)，不要求重复那些样例。

## 1. Java 实际契约和证据

源码根 `J/` 为本地完整 TACZ：
`F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ/src/main/java/com/tacz/guns/`。
本工作树的 `_reference` 不包含这些 Java 源码。
1.20.1 证据来自本机 Forge Gradle 的
`joined-1.20.1-20230612.114412-srg.jar`，SHA256：
`c1440f7a419aa1d871f4a54107a4dc17d5bf2ea9894fc672362cc1a39a529c05`。
使用 `javap -p -c`，不是按新版本网页源码推测旧版本。
以下行号指本轮导出的独立 `*.javap.txt`；长证据不放入仓库。

### 生成、距离与设置

`J/client/particle/AmmoParticleSpawner.java:39–84` 直接调用
`Minecraft.getInstance().particleEngine.createParticle(...)`，随后
`setLifetime(life_time)`。不是 server 粒子包或 `ClientLevel.addParticle`。

`ParticleEngine.javap.txt:673–754` 的链是：
`m_107370_`（createParticle）→ `m_107395_`（查 provider 并创建）→
`m_107344_`（加入 pending queue，带可选 group 检查）。
这条链没有相机距离、粒子质量设置随机降量或 `force` 分支。
因此不能把普通 `LevelRenderer` 粒子入口的 32 格/设置筛选套到 TACZ 尾迹。
此结论是生成规则，不保证任意距离都有可辨认的像素。

`ParticleEngine:903–1010` 按 render type 遍历粒子并调用 render；所检查的
这份 SRG 实现没有在此添加相机半径。渲染后的可见性仍受深度、视野、
像素尺寸和运行时 Forge/其他模组影响，不承诺无限可见距离。

count>0 时，每候选先取一个 uniform 插值和六个 Gaussian：
`position = bulletPos + u*bulletVelocity + gaussianPosition*delta`，
`velocity = gaussianVelocity*speed`；owner 存在且距离平方 **≤9** 时丢弃。
count=0 是一粒，位置为当前弹丸位置、速度 `speed*delta`，不做 owner 排除。
枪 display 的粒子优先于 ammo 粒子，不按枪 ID 分支。

### 数量分组与淘汰

`Particle.m_142654_():790–793` 默认返回 `Optional.empty()`。
所检查的 `CampfireSmokeParticle`、`SmokeParticle`/`BaseAshSmokeParticle`、
`SuspendedTownParticle` 及中间基类未覆写它，所以这三种尾迹**不使用
ParticleGroup 限额**。有 group 的其他粒子才走 `m_172279_` 的
`trackedCount < group.limit` 检查，入 pending 时加计数，死亡移除时减计数。
`ParticleGroup` 中的 1,000 常量不能解释 RPG 的本种粒子上限。

`ParticleEngine:756–848,1418–1422` 先 tick 已在队列中的粒子并移除死粒子，
再把 pending 粒子按 `getRenderType()` 放入 `EvictingQueue.create(16384)`。
容量是**每个 render type 共用 16,384**，不是每枪、每弹丸或每个 kind。
campfire 使用 `f_107431_`；smoke 与 mycelium 使用 `f_107430_`，后两者共享队列。
本机 Guava 31.1-jre 源码 `EvictingQueue.add` 在满时先 `delegate.remove()`
再 add，即最旧先淘汰。它没有逐个调用被淘汰粒子的 remove 回调。
三种尾迹无 group，因而不依赖 group 计数补偿；不把这段行为泛化为
任意 group 粒子的完美计数模型。createParticle 返回非空也不等于最终可见。

### 寿命、世界清理与出生 tick

`Particle.m_107257_:315–320` 只写 lifetime，TACZ 覆盖 provider 的默认寿命。
普通 `Particle.tick` 和 campfire tick 使用旧 `age++ >= lifetime` 判定；
`SuspendedTownParticle.tick:96–148` 则递减 lifetime 并在旧值 ≤0 时移除，
然后位移、速度乘 .99。不能把三种粒子的年龄语义完全等同。
campfire provider 初始 alpha=.95、vy 加 `[0,.002)` blocks/tick，tick 中有
x/z 微扰、y 重力 `3e-6`，最后 60 tick 每 tick 减 alpha .015，
alpha≤0 也能提前结束（`CampfireSmokeParticle:59–165`）。
smoke 由 BaseAshSmokeParticle 处理阻力 .96、尺寸增长、sprite 随年龄更新；
这些不是换一个贴图即可复现的行为。

`ParticleEngine.m_107342_:1015–1025`（setLevel）调用
`m_263560_:1255–1269`，清 render queues、pending、tracking emitters、group counts。
资源应用路径也调用此清理（:1441–1444）。`Minecraft:5523–5528,5578–5588`
在断开世界时传 null，经共用 setLevel 路径清粒子，不保留跨世界尾迹。

`J/entity/EntityKineticBullet.java:243–289`：super.tick → onBulletTick →
客户端生成粒子 → 位置加本 tick 速度 → friction/gravity → 寿命 discard。
它在已经存在的 entity 自己的 tick 中生成，没有历史段补发。
`ClientPacketListener:490–520` 创建并初始化 entity，再加入 ClientLevel；
`ClientLevel:595–613` 注册到 entity manager，`ClientLevel$EntityCallbacks:21–37`
在开始 ticking 时加入 EntityTickList；`ClientLevel:413–465` 再遍历并调用 entity.tick。
`EntityTickList:103–143` 使用迭代快照，迭代中新增不保证本次就 tick。
因此不声称出生必在接包同 tick 发粒子；关键是首次 entity tick 的前移位置仍可用。
本项目日志的 driver age0 是本地步进前编号，不能直接等同 Java tickCount=0。

## 2. named emitter 自然回收：已找到的链和准确阻塞

本轮只用自有 `particle-probe-evidence/minecraft-edu-particle.i64`、
IDA session `particle-probe-0420`；没有采用发现的其他 IDA 实例。
该旧 Education Mach-O 只提供静态机制证据，不冒充 1.26.51.01 Windows 实测。
下面地址只用于复核此副本，禁止把对象偏移或 vtable 槽搬到 Windows。

named route：proxy `0x1039a3100` → position `0x10399b010` → effect lookup
`0x10399acc0` → create `0x1039a03b0`。once 初始化
`0x1039abe20` 设置 emission duration 和零 sleep；不循环。
emitter tick 的 active period 到期经过 `0x10398eeb0`，非循环且未附着的
分支调用 `_setGracefullyExpire` 对应的 `0x1039903c0`，设置 expirationRequested。
**请求过期不等于已销毁**：`0x103990490` 的 hasExpired 还要求 particle vector 为空。

engine tick `0x1039a1cb0` 的明确顺序是：

1. `0x1039a22a7` 调用 hasExpired；满足时 `0x1039a22cc–22d1`
   递减 effect emitter count。
2. 更新 dense slot generation/索引，移除 unique_ptr；
   `0x1039a235c` 或 `0x1039a23ac` 调用 deleting destructor。
   emitter 析构链 `0x103990160` → `0x10398fba0` 释放 Molang 等存储，
   `0x103990029–0044` 释放粒子 vector 存储。
3. 随后才 tick 幸存 emitter（`0x1039a2580`），累加当前粒子数
   （`0x1039a259d–25cc`），更新 total 并交换 effect particle count map
   （`0x1039a25e1–25f9`）。粒子刚归零的 emitter 可多留到下一次 sweep。

create 在 `0x1039a1228` 增加 effect emitter count；它也包含尚未首次发射的 emitter。
getter `0x103995940/5970` 从所属 engine 的两个 effect map 查计数。
engine clear `0x1039a00e0` 在销毁门内析构所有 emitter，清容器和两份计数；
engine destructor `0x10399fe10` 再释放其余存储。故“计数归零”与 ownership
移除有可追的联系；不等于 GPU fence 已完成或进程工作集必回到精确原值。

### 无新 hook 的具体观测路线

实际 LeviLamina **26.51.9** 头文件提供：

- `ParticleSystemEngine.h:123–125`：`getEffectEmitterCount(name)` /
  `getEffectParticleCount(name)`；均不传/返回不完整 handle。
- `BaseActorRenderContext.h:74`：本次原生渲染调用的 typed engine 指针；
  已有 `BulletHoles.cpp:308–313` 的 HoleEffects hook 在 origin 后调用 ammo::draw。
- `LevelRenderer.h:115` 有 engine NonOwnerPointer；initializer 的
  `ParticleEmitterActual.h:126` 有所属 engine 引用，可仅在作用域内核对身份。

**优先在已有 HoleEffects/ammo::draw 边界低频采样 context.engine，
不跨回调存 raw pointer，不从 ParticleSystemInterface 强转 proxy。**
initializer 只发标量 token/engine 身份/线程记录；只靠 initializer 无法在最后一次
发射结束后证明 drain。每秒 10 次以内采两种 effect count、backend、采样线程、
frame/tick、scope generation，并在同一安全边界复制SDK的engine lastTickTime标量，
区分重复渲染帧与真实更新；采样继续到最后粒子寿命后，不依赖 run 标志退出。

这里仍有一个明确前置阻塞：目标 Windows 的 engine.tick 与该 renderEntityEffects
边界是否串行、是否已有 job join，尚未证明。getter 查 unordered_map，SDK 未声明锁；
`NonOwnerPointer::get()` 检查的 `mIsValid` 是普通 bool，既不锁住对象也不保护 map。
因此不能把在 owning client tick 提交 named 请求等同于可在那个 tick 任意读 engine map。
下一代码任务先静态核对目标 Windows 两个 getter、engine.tick 与现有渲染调用链的
同步点，并记录现有回调线程；若不能证明安全读边界，停止计数调用，报告具体缺失的
同步契约，不以轮询空指针或延长研究代替。无需为了取 engine 新加 hook。

2026-11-04 已完成一轮目标 Windows 只读追链，详见
[具体地址与缺口](PARTICLE-WINDOWS-SAMPLING-0.4.20.md)。直接 E/P getter 强匹配为
`0x1421605c0` / `0x1421608b0`，tick 为 `0x14216d250`；追到 caller
`0x1404ba090 → 0x1404ba840 → 0x1447f49a0`，以及 render
`0x144686e50 → effects override 0x1446d0c10`。两条链间覆盖 create/clear/析构的
串行/job join 仍缺证据，故没有实现计数读取。getter 还会写 HashedString 双向缓存，
必须排除并发查找的缓存写入。timestamp 在 paused 检查前推进，后续需另证非暂停更新，
不能只数不同 lastTickTime。

安全读边界通过后，沿现有 ≤8 requests/window、≤64/process 做**回收专项**：
专用 effect 先有两次零基线，记录请求数、native emitter/particle 峰值、最后 append
和最终两种计数归零；连续两次零必须属于同一个有效 engine/scope，且停止发射后
已超过配置 life 与至少两次正常 engine 更新。life=5s 用 8s/160 client ticks 双界
作为等待预算；超时判失败并停止，不把超时本身当归零。paused、无渲染或计数未推进
记录 inconclusive，不放行下一轮。世界退出时 engine 消失只能记 scope-ended，
不能记 drain-passed；重进新 engine 的零基线也不能证明旧 engine 自然回收。

这只验证新的回收目标，不重复已验收的运动/距离样例。离开世界/切维度/资源重载
另核原生 ownership 清理与新 scope 基线；不调用 engine.clear()，以免清掉其他粒子。
新统计代码本轮未写；manual-emitter 路线仍受 `slot_map_handle` /
`dense_slot_map` 空占位 ABI 阻塞，不猜布局、按值调用或持有偷取的 emitter。

## 3. 通用 kind 映射与初期行为

所有分派只按已解析 Java particle kind，接受有/无 `minecraft:` 前缀。
保持 gun display → ammo 的选择和枪包 count/life_time/delta/speed；
没有 AWP、RPG、ammo ID 或命名空间特判。

| Java kind | 初期推荐 | 后续条件 |
| --- | --- | --- |
| campfire_signal_smoke | 验证后使用独立 `tacz:trail_campfire_signal_smoke` named once/instant1 | 200 汇总上限、native 回收与三后端通过 |
| smoke | 保留 enum Smoke / 原生 basic_smoke / cap50 | 独立 smoke 定义核对阻力、增长、sprite 后再迁移 |
| mycelium | 保留 enum MyceliumDust / 原生 mycelium_dust / cap50 | 独立 mycelium 定义核对纹理、颜色、阻力和递减寿命后再迁移 |

未知 kind 沿已有一次诊断并跳过。smoke/mycelium 暂留原生距离门；初期不会
宣称三种尾迹的远距规则统一，更不会声称 AWP 已修复。
`tacz:smoke_probe` 仍是隔离探针，不能直接改名后作为生产定义。

campfire 定义沿已验的纹理/材质/一次一粒路线，但用生产参数命名；
速度 blocks/tick ×20，寿命 tick ×.05s；不继承 probe 的 [.25,5] 寿命 clamp、
sizeScale8 或 offset 探针参数。life=0 不能被悄悄延长为 .25s，先定义为不提交
可见粒子并单独验证与 Java 下一 tick 移除的差异。
初期以 Java campfire 的尺寸分布、vy 初扰动、重力和末60ticks淡出为目标，
逐 tick 随机 x/z 扩散与 Bedrock 连续积分的差异要明示；本轮加速度样例不等于
完整曲线验收。初期named只覆盖已验证参数范围对应的life_time 5–100ticks，
仍原样传值；1–4或>100保留原路线并诊断，不能截寿命或无界延长emitter。

named API 是 void 且初始化可晚于返回：使用已有 hook 的 effect+Molang 唯一 token
registry，区别 queued/requested/entered/appended/drain-pending；native计数不能
给出单token的expired状态，不伪造该状态。不复用生产同步
RequestScope 当异步成功证据。token、请求参数与预算在提交前建立，不跨原生调用
持 observer mutex；hook 仅读自己的 token 并输出标量。API 返回不算 append。
每 token 最多一次请求，无自动重试；超时不切 enum 重发，避免迟到的 named
粒子与 fallback 重复。所有 registry、scope、inflight 都必须有限。

### 距离推荐及一个备选

推荐在 `beforeDrive` 的现有前移段边界生成；要求同 world/dimension/pack、
serial/runtime/unique 匹配的 actor、`!mRemoved`，保留原生弹丸驻留/复制限制。
没有 actor 时停止生成；不按 driver metadata 单独向远处制造尾迹。
模型的原生 render queue 门仍是模型门，不额外要求粒子生成必须在镜头内。

在此范围内 named route 不再镜像旧粒子半径，也不改变 `isGlobal` 或原生视距设置。
这与 TACZ 的直接 createParticle 更接近，但**从旧32格粒子门放开是待审行为变化**。
256/约257.2格只是 size8 已测点，既不是 native 上限，也不证明原尺寸可辨。
已经生成的世界粒子可以随自己的寿命消失；弹丸失去驻留只停止新的生成。

若用户暂不接受该变化，唯一必要备选是 named 提交前保留旧半径镜像；
这样仍会有已知烟距截断，不能标成距离修复。不推荐人为加128/256格常量。

## 4. AWP 首段：先找正确边界，再考虑唯一 age0 快照

已测两发中 metadata age0 已应用、actor 缺失，age1 才首次 eligible 且25候选全距外。
named 可以解决后续段的粒子门，不能让已经错过的 age0 自动重现。

### 不重放的现有边界评估

`GunSound.cpp:89–96` 是原生 `_subTick` origin 后的 END 回调。
`BulletExperiment.cpp:178,200–222,269`：begin → resolve actor → State.tick 中
beforeDrive → 物理 step/写 actor → end。`State::tick:152–166` 即使 actor=null
仍推进 age；校正先后均有固定语义。
`AmmoEffects.cpp:439–454` 标记 driven 后，即使 actor=null，
`endTick:421–428` 也不会 fallback。简单改成 end 再查一次没有原生出生处理夹在
两者之间；即使另一线程碰巧发布 actor，driver 已过 age0，取当前 pos/vel
也不再是同一前移段。不能以此宣称无历史修复。

还存在可调查、无需新 hook 的**原生出生通知**：SDK
`Level::addListener/removeListener`、`LevelListener::onEntityAdded`，以及
`LevelAddedActorEvent`/`LevelEventCoordinator`。这些声明优于猜一个新 spawn hook，
但本轮没有证明目标 Windows 客户端通知发生在 getRuntimeEntity 可解析之后、
前移之前，或该回调适合提交粒子。先追实际客户端 addActor→索引注册→通知顺序，
只观察身份、线程、driver age 和 actor position。若它早于第一步且 metadata 已齐，
可以按真实 actor 前移段走一次正常生成，用 `(scope,serial,age)` 去重，
并先证明actor位置等于driver当次前移位置、速度为同一步输入；否则只观测不发射。
若 metadata 未齐则等正常 beforeDrive，不能为此回滚/等待 driver。
禁止在 packet callback 查 native actor 或发粒子。

在已测的“driver先步进、actor下一tick才可查”顺序中，后来出生通知本身也不能
恢复过去的真实段；现有 renderer hook 看到的则是更晚状态。结论是目前**没有已证
可用的无重放 age0 边界**。先核上述通知的静态顺序，若不满足即采用下述可审备选，
不取消 actor guard，不改物理/校正，不重启视觉时间线。

### 仅首段缓存的备选状态机（本轮不实施）

这是与 Java 不同的延迟补发，独立于 campfire 首期迁移，需要单独审查。
仅当原始 driver spawn age=0、metadata 已在本次 begin 应用、首次 beforeDrive
age=0 且 actor 缺失时创建一个 PendingFirst；晚跟踪 age>0、metadata 后到均不补。
一弹丸最多一条，全客户端最多64条，超出跳过；无 ages1+ 历史队列。

1. **捕获真实输入。** 在 State.tick 完成 before-step 校正后的 beforeDrive 中存
   精确 pos0、vel0、age0、captureTick、steady time、world/dimension/pack、
   serial/runtime/unique、owner ID 和当时解析到的 owner 位置/缺失状态。
   不用 `currentPos-currentVelocity` 重建，不保存 raw Actor 指针。
2. **冻结候选和随机数。** capture 当次按通用 count 生成一个 uniform+六 Gaussian
   的候选序列；count0 不取这些随机数。视觉首次建立时用进程随机salt与
   world/pack/serial/runtime/unique经固定mix生成每弹丸RNG seed，正常段与首段
   共用此RNG；重复metadata不重播seed，补发不再取随机数。
   会改变现有全局 mt19937 的跨弹丸序列，属于附带行为差异，须连同快照审查。
   实现不得声称与 Java seed 逐位一致。为避免极端枪包放大缓存，只允许 count≤50
   的快照，最多3,200候选；更大 count 跳过首段恢复且不改正常段 count。
   owner 排除按捕获时位置严格 >9；当时缺失则按 Java owner=null 放行，
   不用恢复时 shooter 位置重新筛。count0 不排除。
3. **严格期限。** 只允许捕获同 tick 的后置检查或下一 client tick、且实时时差≤100ms；
   任一超限即终态 Dropped，不等“两条件都超限”。暂停/低帧率超时不补。
   下一 tick 先检查身份和取消条件，再补首段，再处理当次 age1。
4. **原生身份不放宽。** 必须解析到完全匹配且未 removed 的 actor、仍有匹配 driver、
   当前 scope 相同；runtime 重用/unique 不同、未驻留、从未出现一律不能发。
   不用 viewer/camera/metadata 替代 actor。相机筛选采用提交时本 kind 的策略，
   旧 enum mycelium 仍受其原生门，因此快照也不保证 AWP 可见。
5. **粒子年龄而非重开寿命。** 名义历史年龄 `d=.05*(replayTick-captureTick)` 秒，
   原总寿命 `L=.05*life_time` 保留；剩余 `L-d≤0` 跳过。named 专用定义传
   elapsed，并用 effectiveAge=nativeAge+d 选择尺寸、sprite、alpha和剩余寿命，
   不只把剩余寿命改短后让淡出从零重新开始。初期不调用 tick 伪造历史物理。
   候选位置保持历史采样位置、速度保持捕获值，**粒子运动少经历 d 的积分**，
   这是明确近似；smoke/campfire 若需补历史运动另审，不套 `pos+=v*d` 假装精确。
   对原生 enum mycelium，目前仅现有 initializer 能赋剩余寿命，
   未验证递减寿命与材质年龄的等价关系；因此不放行该备选进入生产。
   应在独立 mycelium 定义通过后实现，保留 mycelium 的颜色/纹理/阻力语义。
   native初始化再晚超过两次正常tick则熔断；不能借native排队重新获得完整寿命。
   实现需在已有initializer作用域读请求标量时间，扣除提交后steady elapsed，
   非正剩余寿命设为立即到期，不调用未验证的删除API。
6. **去重与预算。** Pending→Consumed/Dropped 只有一次；normal age0、fallback、
   reentrant callback、重复 metadata 不能再次发。首段状态独立于现有单调
   particleAge，且必须先处理 pending 再处理 age1。预算占位在实际提交前，
   成功/未知请求都按上限计，预算不足丢余下候选，不在以后追补或挤掉旧粒子。
7. **取消优先。** 已入 inbox 的 remove、server hit/removal、local expiry、actor.mRemoved、
   失驻留、world/dimension/pack 变化、任何 native position correction（包括未匹配年龄）
   都先取消 pending。沿已有 absolute/delta observer 只传纯标量取消信息，
   不改变原包或持锁反向进入 driver；已排队校正在捕获前也使该次捕获失效。
   弹丸被校正后不能用旧首段补在穿墙位置。未来才到的命中/移除无法预知；
   已提交的粒子也无安全单粒子删除 API，不能承诺撤销。

Java 是 entity tick 当场生成并完整起算；此方案最多晚一 tick，owner 冻结、寿命年龄
折算、历史位置留存及 RNG 隔离都不同。推荐不与初期 campfire 路由一起实施。
后续 synthetic 应覆盖边界 age0/1/2、100ms、owner距离恰9、重复/迟到包、
correction/remove 与 replay 同 tick、scope变化、超限 count、容量不足及 native迟到初始化。

## 5. 预算核算与有限负载验证

RPG 参数 count10/tick、life100ticks＝5s。理想稳定流量为200 requests/s，
名义同时存活 `10*100=1000` 粒/emitters；一秒 API 测量均值5.325–5.6μs
线性外推约1.065–1.12ms/s **仅是量纲估算**，不含 map、后续tick、渲染或GPU，
不能作为生产成本结论。旧 age++ 边界/首次发射延迟还可能使实际峰值略高于1000。
单弹丸只飞 T tick 时名义峰值是 `10*min(T,100)`，不能假定每发必达到1000。

已测 stream 只8粒、1/tick、两窗口各8 calls，未测10/tick，更未测100tick平台期。
1000 是已测8的125倍、现行200的5倍。保留200且寿命100、无eviction时，
连续10/tick大约前20tick用满，之后等过期；长期可接纳平均约2/tick（≤20%），
实际留余量后更少。不能同时承诺完整count、完整寿命和≤200容量。
AWP count25/life50 的名义需求1250，对50上限约4%；named路线本身不解决该差距。

### 初期接入的上限语义

不改 native maximum/allowance，不创建无限 emitter。新增 named campfire 必须
有**整个 owning client、整个 kind 汇总≤200的 TACZ预算**，smoke/mycelium继续50；
不能每个新 emitter 各拿200。单粒 once 定义保持 `num_particles:1`；
不使用instant内部默认容量作为汇总准入额度，也不假设JSON有可设置的instant maximum字段。
既有每弹丸 `max(1,count)*max(1,life)` 和全局10000
reservation上界仍可作为附加门，不拿10000当已验证的named容量。

旧 campfire cached emitter 会与 vanilla/其他调用共享200槽；named新effect不共享同一容器，
是必须说明的隔离差异。安全计数可用后，还要将旧
`minecraft:campfire_tall_smoke_particle` 的占用纳入准入：
`legacyParticles + max(namedEmitters, heldNamedRequests) < 200`。
初期采用一个明确的保守批次：每次请求提交前增加heldNamedRequests，包含
未初始化、未append及异常请求；批次最多200，**不逐token推测native销毁后返还**。
等最后请求的最大寿命与margin双时钟到期、同engine连续两次E=P=0且至少
两次engine正常更新后才整批释放held；中途换scope不能返还未知旧engine占位。
释放前还必须对账全部已提交token：每个请求已确认唯一append，或有原生证据证明
不会再初始化。未初始化/异常请求即使E=P=0也仍未知，不能靠超时或零计数释放，
以免迟到初始化与下一批重叠；本轮尚未证明取消API，遇此情况保持占位并熔断。
旧scope须证明engine已销毁才撤销其负债，新scope默认不补发旧token。
这会先发一批再等整批drain，尾迹比理想滚动准入更断续，是首期可保容量的
明确代价；不是“持续满量”方案。要滚动释放需补足目标计数发布与请求归属契约再审。
getter可能滞后，因此只加大约束，不能仅按粒子计数空隙放新请求。
旧共享原生 emitter 与新请求并非原子准入，其他原生调用仍可能随后增占，
本方案只能约束本模组新提交，不能宣称改变了全引擎硬容量。

旧 reservation 到期只是本地估计。批次的margin先取最后请求后8s/160正常ticks
（已含最多5s寿命）；只能在完整drain后释放，不能在计时器到期就清空。
每份采样距提交时刻超过250ms则停止新增；没有可信采样时停止新增，
不能靠lease滚动永远发行。API异常、未知token、初始化超过两次正常client tick未到、
native emitter超过200或到期未drain均熔断当前窗口，保留未知占位等自然清理，
不立即退还重试。用户 stop 只取消pending，已发粒子自然到期；不得为清探针
调用全局engine.clear。需要平滑满量或Java oldest-first语义须另立方案，不能自动扩容。

### 待批准的分档试验（不是现有命令能力）

先完成第2节线程/计数契约及≤8回收专项，原保护8 leases/64总请求保持不动。
通过后才申请独立默认关闭负载模式；以下数字是明确待审预算，**本轮未提高**。
固定近处size1、同一backend/相机，life5s，每阶段3个不重叠窗口，
每窗口最迟10s/200ticks停止提交、总观察最多30s；两窗口之间同时等
8秒及160正常client ticks，并确认同engine连续两次零。任何阶段不通过就不升档。

| 阶段 | 每窗口总请求 | 每tick最多 | 提交持续 | 最大未回收请求 |
| --- | --- | --- | --- | --- |
| A | 16 | 2 | 8ticks | 16 |
| B | 32 | 4 | 8ticks | 32 |
| C | 64 | 8 | 8ticks | 64 |
| D | 128 | 10 | 13ticks（末tick8） | 128 |
| E | 200 | 10 | 20ticks | 200 |

三轮总请求 `3*(16+32+64+128+200)=1320`；独立负载运行进程总额建议1400，
任何时刻不超过200未回收请求，不与旧probe/生产粒子窗口并跑。
这是对原64/process预算的显式提案，不由文档自动授权。
E测10/tick的短峰与三次回收循环，**不代表100tick满量或多人压力通过**。
在200保护下另外模拟100tick的候选输入可以验证拒绝计数，不能发出1000粒。
更大平台期与多弹丸负载需用户另审容量、API批处理或manual handle修复路线。

每档记录以下相互独立的证据：

- CPU/API：参数构建+map总提交耗时及裸API p50/p95/max、同tick总开销、
  initializer延迟/append对账；已有微秒数字只覆盖裸调用，不拿它代替native tick。
- Native资源：专属effect emitter/particle曲线、峰值、最终drain时刻、跨三窗口
  基线是否抬高；进程private bytes/working set只能辅助，缓存不归零不等于泄漏。
- 帧与GPU：现有frame日志作CPU/帧间隔观察，固定场景基线≥5s；GPU必须有
  对应backend的GPU工具数据，未取到就写unmeasured。API/CPU不卡不等于GPU通过。
- 生产语义：候选、owner拒绝、容量拒绝、API请求、initializer和native live分列；
  不把单emitter默认容量或本地lease数当实时native数量。

建议熔断阈值：任意API错误或重复append立即停；同tick提交总耗时>2ms或单API>1ms停；
已有frame间隔连续3次>50ms且>基线2倍停；原生数量突破该档总额/200停；
最后请求提交后超过8s且160正常ticks仍无drain则失败（life5s及约3s余量）。GPU若可采，
连续3帧高于基线2倍且增加>5ms停。暂停/失焦/backend变化/scope变化取消本轮；
不得在渲染线程强制等待或阻塞GPU以满足统计。阈值是试验保护，不是已测性能承诺。
普通/deferred/RTX各自保留验收结论，不能把未注明backend的旧8粒结果当三后端通过。

## 6. 审查点与可执行顺序

主代理首先可安排**不提高8/64预算的回收观测补丁**：核目标Windows同步点，
在已有HoleEffects和initializer范围记录标量，验证effect计数最终drain。
这不需要生产切换、新hook、manual handle或操作其他IDA会话。
若同步契约不成立，给出实际缺少的join/所有权证据再审，停止native getter读取。

用户需要决定的行为仅两项，分开批准：

1. 是否接受campfire named route取消旧粒子半径，仅保留原生弹丸驻留；
   推荐接受，smoke/mycelium暂留原生。容量200保持，接受count受限、批次等待回收
   的断续行为与暂时不恢复Java淘汰。
2. 回收专项通过后，是否批准A–E有限负载模式的≤200/1400进程总额；
   推荐按档推进。没有这项批准仍限8/64，不安排1000粒测试。

AWP先完成出生通知边界核对；若只能历史补发，按第4节独立提交精确实现设计，
连同mycelium定义、RNG变化和年龄近似再审。本轮不把它捆绑为生产接入前提或既成修复。

审查通过的顺序：同步/回收统计 → ≤8回收证据 → 批准并运行有限分档 →
独立campfire定义与汇总准入 → 三后端/驻留/生命周期验收 → 主代理决定部署与合并。
本轮只交付设计和证据，不执行上述生产步骤。

## 本轮证据位置与复核

外部证据根：
`C:/Users/MRUIAW/AppData/Local/Temp/opencode/particle-probe-evidence/integration/`。
`java-artifact.txt`、独立javap文件、`EvictingQueue.java.txt`，以及
`engine-all.txt`、`engine-tail.txt`、`emitter-tick.txt`、`native-findings.md`
保存长证据；其上一级 `integration-research.py` 只读自有Mach-O副本/本地jar并导出。
Guava31.1-jre sources.jar SHA256：
`8ab1853cdaf936ec88be80c17302b7c20abafbd4f54d4fb54d7011c529e3a44a`。
once/instant的配置证据来自仓库现有探针定义；本轮没有留存Microsoft Learn
网页核对记录，不将其列为已核对来源。native析构与线程结论依上述本地证据，
不能由JSON格式推导。

本轮复核文档链接、源文件/字节码位置、native调用顺序、数量算式、变更范围与
`git diff --check`。没有代码变化，不build，也不重复既有444用例或已通过的隔离实测。
