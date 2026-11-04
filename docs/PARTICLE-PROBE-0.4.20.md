# 隔离自定义粒子探针 — 0.4.20，本轮隔离能力实测通过，未接生产

2026-11-04。在用户明确授权的隔离分支 `particle-probe-0420` 实现，基线
`dev@50bd925075d0d092d3366afd755653058e3df824`。这是可评审、默认关闭的样例，
没有接入弹药生产映射，也没有决定 AWP 首段方案。版本按本轮明确指令保持
**0.4.20**；若主代理将其提升为正式新特性，版本安排另行协调。

最新实测（2026-11-04 12:00–12:02，主代理转述hi2日志）：用户确认下落正常、
8倍尺寸远距四档均可见、8粒短连续序列不卡顿，本轮隔离能力通过，无需重复这轮测试。
backend仍未注明；实际发射量、native回收、生产预算/映射/距离策略及首段补发语义尚待设计，
生产未接入，AWP漏首段未修。完整证据和结论边界见下文。

回收专项续查（2026-11-04）：已追目标 Windows 直接 E/P getter、tick 三层 caller
及现有 effects render 父边界，但同 engine 的 writer 排他/job join 尚未证明；getter
含 HashedString 缓存写入，timestamp 在暂停时也可推进。依前置条件未实现回收读取，
没有新增回收命令或消耗请求预算，没有 build/测试重跑；8/window、64/process不变。
具体地址和确切缺口见 [Windows 采样调查](PARTICLE-WINDOWS-SAMPLING-0.4.20.md)。
已有 `status`、`stream` 及 lease 归零均不能判定 native drain，无需重复已验运动/远距样例。

## 调用与类型证据

实际 client SDK 为 LeviLamina 26.51.9，包目录
`C:\Users\MRUIAW\AppData\Local\.xmake\packages\l\levilamina\26.51.9\f04924d4f7ae4527a4fb879ce97dfc54\include`。

| 边界 | 实现与证据 | 验证限度 |
| --- | --- | --- |
| named API | `mc/world/ParticleSystemInterface.h:32` 的 `void addParticleEffect(HashedString const&,Vec3 const&,MolangVariableMap const&)`；精确成员函数签名 static_assert；经现有 level/provider 取得 base interface | 返回 void；成功返回不是 append 或可见性证明 |
| map 创建 | `MolangSerializer.h:18` 的 `unique_ptr<MolangVariableMap> deserializeVariableMap(Json::Value const&)`，传自有空 JSON array；不使用未导出的默认 ctor | 当前 Windows Release prelink/link 通过；运行时检查非空且变量列表为空，否则停止 |
| copy/clear | SDK `MolangVariableMap.h:51` inline 深复制，`clear(): MolangVariableMap&`、native destructor；先在自有源写 token=-123，再 copy、clear 副本，确认源 sentinel 不变，副本填参后再次确认 | 不复制 actor 的可变 map；不伪造内存或 handle。sentinel 运行结果只有实测日志能证明 |
| 参数 | LLAPI 四参 `setMolangVariable(hash,name,arg,false)`，SDK float `MolangScriptArg`，native `getMolangVariable(hash,name)` 检查类型和值；每项失败即停止 | 使用完整小写 `variable.tacz_probe_*`。setter/getter roundtrip 不等于组件已消费；initializer 日志补充真实初速、寿命和 emitter map 值 |
| 线程 | 命令只排队纯数据；沿 `SoundCleanupTickHook` 原有 `ClientLevel::$_subTick` origin 后 → bullet tick → ammo beginTick 的 owning client/world 路径执行；当前 tick 取得 provider、player，不缓存指针 | 继承既有 client native update 调用契约；不从命令/网络/任意线程调用。SDK 未提供额外 thread-owner 接口；11-04 近处样例已实际调用并 append，不等于完整线程/重载契约验收 |
| 异步观测 | 仅扩展现有 `_emitNewParticle` hook 的只读观察；effect+map token+world+当前窗口匹配；origin 始终调用，观察异常不改变 native 流程 | 不保存 emitter/particle/map 指针，不要求同步 append；每个 token 最多一条 initializer 观察。无观察可由未加载、未发射、下游拒绝、未关联或窗口过期导致，不据此定因 |

此前只读报告在
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\custom-particle-feasibility.md`。
本轮 IDA 仅打开自己复制的 Education 二进制/IDB，session=`particle-probe-0420`，
副本目录 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\particle-probe-evidence`。
未采用或改动其他 IDA session。旧 Education 是跨版本静态辅助证据，不能冒充当前
Windows 执行结果：

- `0x1090d6310` 在 JSON array/null 类型检查后分配并初始化真实 map；空 array
  立即走迭代结束返回。`0x1007b5300` 检查 type=0 或 6。
- `0x1090da660` 深复制 map 的索引 vector、变量和 public 值；与当前 SDK inline
  copy 的语义一致。
- `0x10391b441` 使用完整变量名 `variable.particle_count` 调 setter；
  `0x1090d9fc0` 经名字索引查找后写值。完整前缀并非凭空猜测。
- named proxy `0x1039a3100` 复制 map，再调用 `0x10399b010`；后者移动自有 map
  到创建链，支持局部参数对象在调用后销毁。后续 Windows 近处样例已有调用、参数和 append 日志；这不等于动态证明内部完整所有权链。
- 本轮 hi2 只读 RTTI 搜索没有找到目标 proxy 类型名，因此未据此声称证明 Windows
  named API 内部距离或回收。没有 RVA 调用、新 hook 或空 placeholder 按值调用。

## 资源与默认近似

新增且需要随现有 RP 一并部署的唯一文件：

`packs/resource_packs/tacz_rp/particles/tacz/smoke_probe.particle.json`

identifier=`tacz:smoke_probe`，`emitter_rate_instant.num_particles=1`，
`emitter_lifetime_once.active_time=.05`。每次 API 调用对应一个一次性 emitter 请求。
复用 `textures/particle/campfire_smoke`，无需新 PNG、atlas、材质覆写或注册 hook。
材质为 `particles_blend`、local lighting、白色 tint、`rotate_xyz`。

默认 Gaussian sigma=.1 blocks/s（对应 Java .005 blocks/tick），各轴独立，由独立
C++ RNG 生成，生产 RNG 不受影响。定义再加 [0,.04) blocks/s 竖向初速，
加速度 `(0,-.0012,0)` blocks/s²；5 秒寿命，最后 3 秒从 alpha .95 连续淡至 .05。
sample/start/distance/stream 固定随机半尺寸 .3–.6、固定随机 12 行烟纹理之一。
range 显式使用8倍尺寸，半尺寸2.4–4.8（全宽/高4.8–9.6格）；request/control 和
initializer map 读回记录 sizeScale=8。RP 将尺寸倍率 clamp 到1–8，其余模式传1。
初速/加速度/寿命/fade/位置可参数化。

连续淡出是 Java 20Hz alpha 步进的近似，未实现 Java 横向随机游走和碰撞。
Gaussian 样本、provider 竖向 random、初始年龄与渲染插值也不保证逐帧一致。
恒定加速度在 5 秒的位移为 -.015 格，随机竖向初速额外贡献 0–.2 格；
这些量很小，另设明显的运动 sentinel 验证方向、单位和参数传递。
资源 JSON 测试只验证结构/约束，不能替代引擎 schema/Molang 编译及三后端画面。

格式依据沿用上述 2026-11-04 可行性报告中整理的 Microsoft Learn Particle Initial Speed、
Particle Motion Dynamic、Emitter Rate Instant、Emitter Lifetime Once 和 Mojang smoke 示例；
本实现轮没有重新联网核对全部官方格式页面。四参 setter 的官方 LeviLamina 源码另已读取。
原生单位沿既有 `docs/AMMO-0.4.19.md` 的 Windows 秒制证据。官方 once 语义是结束发射后
emitter 过期，但本样例仍不把格式描述当作目标引擎回收测量。

## 命令（客户端输入，全部参数必填）

```text
/taczparticle status
/taczparticle start
/taczparticle sample <dx> <dy> <dz> <vx> <vy> <vz> <ax> <ay> <az> <life> <fade> <spread> <count>
/taczparticle distance <dx> <dy> <dz>
/taczparticle range <dx> <dy> <dz>
/taczparticle stream
/taczparticle stop
```

`start` 使用默认配置，4 粒，间隔 5 client ticks。首个 owning tick 将 anchor 固定为
**玩家 getPosition() + (0,1,0)**，再加 offset，默认 `(2,1,0)`，即玩家位置 + `(2,2,0)`。
这些都是世界坐标轴，不随玩家视线旋转；命令不会移动玩家或操作游戏。
位置和运动参数分别为 blocks、blocks/s、blocks/s²，life/fade 是秒，spread 是
Gaussian sigma blocks/s，count 为整数。范围：offset 长度≤64，velocity 长度≤4，
acceleration 长度≤2，life .25–5，fade .05–life，spread 0–.25，count 1–8；拒绝非有限值。
默认 sample/start 在调用前镜像现有非 global 距离公式，门外记录拒绝且不调用 named API。

`distance` 的三参是非零方向；沿归一化方向，在同一固定 anchor 的 4/31/33/48 格
位置依次发一粒，间隔 20 client ticks。`distance` 和 `range` 显式**不套镜像门**，用于测量
named API 自身；它不修改生产 `Level::addParticle(...,false)`，不修改 caps 或距离设置。
每个请求记录实际 camera distanceSqr、radius、wouldLevelReject。偏移距离不等于相机距离，
第三人称或移动相机可能改变内外分组，必须按日志实际值判读。

`range` 同样接受长度 .001–64 的有限方向向量，归一化后只采用固定
**64/96/160/256格**，每20 client ticks一粒，共4粒，不接受自定义距离或数量。
life=5秒/fade=3秒/spread=0/velocity=0/acceleration=0，仍有定义内0–.04竖向微初速。
8倍尺寸是观察辅助，会影响覆盖面积与视觉负载，不能与原尺寸distance直接作性能比较。
方向为世界轴，不随视线；测试前自行选好空旷、已加载、无遮挡背景，发射期间固定相机。

`stream` 不带参数：固定 anchor+(0,1,4)，velocity=(1,0,0)，acceleration=0，
life=2秒/fade=1秒/spread=0/sizeScale=1；每client tick一粒，共8粒。
首末相隔7 ticks，在20Hz时约.35秒；无catch-up循环，每次tick最多一次请求。
它仍镜像非global距离门，不跟随移动玩家，且复用原8 leases / 64进程请求保护。

可直接复用的近处 sentinel（选择世界 +Z 有空地，玩家自行朝对应方向观察）：

```text
/taczparticle sample 0 1 4 1 0 0 0 0 0 2 1 0 1
/taczparticle sample 0 1 4 0 0 0 0 -0.2 0 3 1 0 1
/taczparticle sample 0 1 4 0 0 0 0 -0.0012 0 5 3 0.1 4
/taczparticle distance 0 0 1
```

每轮等窗口自动结束或 stop；此前请求还必须达到 160 client ticks **且** 8 墙钟秒
才能释放预算。stop 不代表立即清空已经产生的粒子。聊天 success 可能受项目已知客户端
输出问题影响，判读 `[particle-probe-control]` / `status` / `rejected` 日志。

## 有界生命周期与仍需验证的风险

每窗口至多 8 个请求，10 秒/200 ticks 任一先到停止；sample 每 5 ticks 最多一粒，
distance/range 每20 ticks一粒，stream 每tick一粒且总数8；无自动重试、自动回退、
枪 id/namespace 特判。所有模式每tick最多调用一次，排程迟到不会在单tick补发多粒。
请求即保守占用 lease，独立于生产 reservation；最多 8 个未退休 lease。
**每进程累计至多 64 个请求**，即使所有原生 emitter 都未回收，也不无限增殖；耗尽后
只能由用户决定重启客户端，本任务不操作游戏。token 单调不复用，float 精确范围内。

世界退出、维度、枪包 generation、资源包变化及 disable 取消 queued/run/观察记录，
清除 ready，下一 owning tick 才能重启；资源重载 origin 期间用现有 packs-changed hook
scope 标记拒绝请求。只保留 scalar leases/进程配额，不能靠 stop、重载或重进规避上限。
暂停没有 tick 时不会执行新请求，也不会靠墙钟单独退休旧 lease；恢复后先检查超时。
native API 调用期间释放探针 mutex，异步 initializer 不需等待该锁。

named API 不返回 emitter，本实现没有合法的定向 expire 链；不会全局清空原版粒子，
不会保留跨世界 native 指针。**自然短寿命/once 回收、世界退出和资源重载时的引擎实际
清理均未实测**。5 秒是定义内的最大 native simulation 寿命，暂停时不能承诺墙钟 5 秒消失。
没有原生 live-emitter 数量或销毁观察；`liveEmitters=unknown`，lease 不是实际存活计数。
64 次硬上限是回收未知情况下的限制，不是性能通过结论。

## 日志判读与用户验收

| 日志 | 能证明什么 | 不能证明什么 |
| --- | --- | --- |
| `phase=request mapRoundtrip=true copyClearSentinel=true` | 当前调用前参数读回和源/副本 sentinel 检查通过 | resource 已加载、emitter 创建或 append 成功 |
| `phase=returned returnType=void success=unknown` | named 调用已返回 | 实际创建、append 或渲染成功 |
| `apiDurationUs` / summary `apiTotalUs/MeanUs/MaxUs` | 仅 named API 调用的墙钟耗时，包含同步执行的initializer观察/日志；排除map准备、request日志和调用后的重获锁 | 完整请求成本、纯引擎成本、GPU或frame time |
| `phase=initializer-entry delayUs / delayClientTicks` | dispatch时间到匹配probe initializer入口的延迟及tick差；入口时间在观察锁前采样 | 不保证异步、不能当GPU延迟或粒子首次可见时间 |
| `phase=initializer appended=true` | 该 token 对应 invocation 新增了粒子；记录真实初速/寿命、原始 initializer 位置和请求世界坐标、emitter 参数 | 两种位置未经空间换算不能求误差；后续运动、淡出、碰撞、实际可见时间、render/cull、回收 |
| summary observedAppends=0 | 窗口未关联到 append | 不能断言被32格门拒绝、cap满或资源不存在 |

窗口 summary 按window id/mode记录 planned、scheduled、mirroredRejects、requests/apiCalls、
apiReturned、apiErrors、apiInFlight、apiTimed、initializerEntries、initializerCompleted、
observedAppends、initializerMissing、延迟样本及elapsedMs。entries是已匹配入口数，
completed是origin后完成观察数，每token最多一次；missing=已调用数−已匹配入口数，
不是失败诊断。提前取消时可能有in-flight，耗时仅汇总窗口结束前已返回的调用；
迟到返回单独记录原window和 `windowStillTracked=false`，不归入后续窗口。
窗口或生命周期结束会丢弃未完成关联，不能据缺失推断没有native工作。

复用 `GunRenderer::diagnoseFrame()` 既有秒级 `[anim-frame]` frames/seconds/rtx/deferred，
用户保持持枪及有效pose，按日志时间计算frames/seconds并对照发射前后同场景；无新hook
或每帧日志。未持枪/pose无效时可能没有这项日志。短stream落在约一秒桶内，只能提供粗略
相关性；8粒、诊断日志和map检查的开销不能证明RPG持续负载、GPU时间或生产性能通过。

主代理已部署首轮样例；后续仍由用户操作客户端，部署需 DLL **及上述新增 RP JSON**：

1. 固定第一人称、相机位置、粒子设置、view distance、backend；保存 content log 错误。
   确认 status ready=true，先执行 1 粒速度 sentinel；initializer vx 应约1、vy 在0–.04，
   lifeNs 应2e9，观察约2秒向 +X 运动/消失。任何 native 错误或异常立即 stop 并保留日志。
2. 等上一窗口/leases 结束，运行加速度 sentinel，再运行默认近 Java 样例。
   记录每粒 t0/2/4/5 秒位置、固定尺寸/纹理帧、透明叠加、背景透出和消失时间。
   normal/deferred/RTX 分别试验，明暗背景/光照分别记录；不以 append 当画面成功。
3. 面向 +Z 空旷且已加载区域，手动执行 distance 对照，不移动相机。
   请求按20 ticks间隔出现4/31/33/48格；记录每个 token 的实际距离、wouldLevelReject、
   initializer 和肉眼可见时间。若门外 append=true但不可见，只证明 append 边界通过；
   不能据此称 renderer 距离已解决。若门外可见，说明该试验路线与生产门不同，仍需后续
   显式距离政策决策，不自动接入弹药。
4. stop 后确认不再产生新粒子；用户自行测试暂停/恢复、退出重进、维度与资源变化，
   确认旧请求不重放。观察原有粒子自然尾部/回收；没有销毁测量时继续标为未知。
5. 保存所有 `[particle-probe` 行、content error、用户观察及 backend/settings。
   此后才讨论自有粒子是否可用以及 AWP 首段。该探针不修改 actor-ready 门禁、
   AWP age0 时序、驱动物理、生产映射、isGlobal=false 或 native caps。

## 首轮近处采样（2026-11-04 11:26–11:27，部分通过）

用户原话：**“烟看着和java的一样了，运动和消失看起来没问题。”**
本记录来自主代理转述的 hi2 `latest.log` 定时段摘录及用户反馈；本工作会话没有重读
正在增长的游戏日志，也没有启动/关闭游戏或干扰后续测试。采样 backend 未注明。

- tokens **1–11** 均为单粒 `sample`，输入 velocity `(1,0,0)`、acceleration `(0,0,0)`、
  life=2、fade=1、spread=0、count=1；近处 radius=32、distanceSqr=20。
- 每次 `initializer appended=true`；实际 vx=1、vy 约 .0015–.0383、vz=0，
  `lifeNs=2000000000`，`emitterParams=(0,0,0,2,1)`；map roundtrip / copy-clear sentinel 均 true。
- 因此当前未注明 backend 的近处样例，用户外观、运动、消失观察通过，日志支持初速、
  寿命及本组参数传递。不是三后端、加速度、5秒默认 Gaussian 样例、32格外距离或
  emitter 回收验收，也没有定量证明整条透明曲线/精确消失时间。后续 distance 结果单列如下；
  当时加速度运动尚无单独明确反馈；12:00–12:02后续采样已单独确认下落正常。
- `maximum=1000` 是本 instant emitter 的原生默认 capacity 读数，与每次定义发1粒、
  TACZ请求预算分属不同约束；不是生产 basic/mycelium=50、tall campfire=200 被改写。

### initializer 位置日志纠正与证据

首轮旧日志 `positionError` 约99–107，是直接计算
`length(CommonParticle::mPosition - requestWorldPosition)`；该计算没有建立同一坐标空间，
**不能称为真实世界位置误差**。其接近请求世界坐标模长，与原始位置接近局部零点相符，
但数值相似本身不证明变换公式。

实际 client SDK `CommonParticle.h:18` 只声明 `Vec3 mPosition`，不保证它是世界坐标。
`ParticleEmitterActual.h:74–77,105,271–275,290–295` 分别声明 emitter position、world
position、transform、`getParticleWorldPositionAndVelocity` 及 `particleOriginOffset`；
不能把这些不同字段/接口视为可直接相加的同空间值。

本轮只读取已保存的 Windows 原生反汇编，没有打开任何 IDA/游戏会话。证据目录为
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\ida-tacz\hole-evidence`：

| 文件 / 地址 | 可证明的空间关系 |
| --- | --- |
| `ammo-review-emitter-tick-win.txt:305–323`，`0x142158f49` / `0x142158f9b–0x142158fa1` | 自动 tick 使用只读零向量作为 origin offset 和 velocityAdd，调用 `_emitNewParticle`；不是直接传请求世界位置 |
| `ammo-emit-body-win.txt:227–272`，`0x14215a920–0x14215a999` | shape 回调输出位置与入参 origin offset 相加，再写 CommonParticle 首12字节；无 shape 时从零开始。这支持未附着 point/zero-offset 路线的局部初始量，不能直接拿来减世界请求位置 |
| 同文件 `:279–381`，`0x14215a9c6–0x14215ab7f` | 之后根据 entity binding / frame flags 条件施加矩阵变换；不能对所有路径假设同一空间或简单加 emitter 平移 |

诊断修正仅移除上述混空间范数，改记 `initializerPositionRaw=(...)`、
`positionSpace=native-initializer`、`requestWorldPosition=(...)`、`worldPosition=unobserved`。
不改粒子坐标、不调用额外 native 转换、不推导新的世界位置；生产弹药诊断保持原样。
跟进提交时正在运行的旧 DLL 仍可能输出旧字段，判读时应忽略旧 `positionError`；
当时未部署以免打断采样。本轮以已包含该修正的dev@cae9025为基线，部署由主代理安排。

## distance 采样（2026-11-04 11:31–11:32，有限距离通过）

用户对 distance 四档回复：**“都能看见”**。主代理转述的 hi2 `latest.log` 同期多组
distance 四请求均 `initializer appended=true`，对应 summaries 为4/4。backend仍未注明；
本会话未额外读取运行日志或操作游戏。

| tokens | 四请求实际 distanceSqr（按发射顺序） | append / 门外结果 |
| --- | --- | --- |
| 26–29 | 17 / 968.0095 / 1123.7367 / 2377.2969 | 全append；后两项 `wouldLevelReject=true`，radius32，实际约33.52 / 48.76格 |
| 22–25 | 17 / 966.4275 / 1169.8726 / 2436.1794 | 全append；后两项也超过32格半径，最远约49.36格 |

日志的实际距离和用户四档可见反馈共同支持：**当前样例 named API 在已测约49格内，
包括生产32格门外，仍可生成并显示粒子**；这条路线未被生产 `Level::addParticle(...,false)`
的32格 gate限制。命令的4/31/33/48是相对anchor偏移，判读使用实际相机距离。
不能外推无限距离、所有backend或设置、其它资源/生命周期，更不能称为生产AWP修复。
此结果为后续距离政策与AWP首段方案提供依据，本提交不改生产映射、距离门、caps或时序。
该次用户没有单独明确加速度运动结果，**“都能看见”不作为加速度验收**；
后续12:00–12:02采样单独确认下落正常，自然emitter回收仍未知。

## 本轮采样方案留档（range/stream，已完成本轮实测，无需重复）

2026-11-04，本轮开始独立worktree干净，`git merge --ff-only dev` 为already up to date，
基线 `cae902549499ed2570d56a8075b6d70fb6e64c7b`。保留上面近处和约49格结论，
实现提交时64–256格、加速度及8粒开销待测；主代理随后合入dev@0ba016c并安排采样，
12:00–12:02结果见下节。以下保留当时**新client DLL和新RP JSON**配套的命令及预期，
作为复现记录，不要求用户重复本轮。status用于检查ready、active、leases和processTotal。

每轮等summary（10秒或200 client ticks先到），并确认active=false、leases=0；
从最后请求起至少160 client ticks **且** 8墙钟秒才满足全部退休条件。
20Hz正常运行时，每轮起始至少间隔约12秒通常足够，低tick率/暂停时以status为准。
stop只取消未发请求，仍须等leases；64进程额度耗尽只能由用户决定重启。

| 顺序 | 单轮命令 | 预期与需反馈 |
| --- | --- | --- |
| 0 | `/taczparticle status` | ready=true；固定backend、粒子设置、相机；持枪采集发射前数秒已有anim-frame日志 |
| 1：单独加速度 | `/taczparticle sample 0 1 4 0 0 0 0 -0.2 0 3 1 0 1` | 1次调用/1 append目标，3秒内向下加速，理想加速度位移−.9格加0–.12格竖向微初速；最后1秒淡出。用户单独确认运动，不能用“都能看见”代替 |
| 2：旧档对照 | `/taczparticle distance 0 0 1` | 原尺寸，4/31/33/48格各1粒、间隔20ticks；对照此前约49格可见结果，记录实际相机距离和4/4关联情况 |
| 3：更远距离 | `/taczparticle range 0 0 1` | 8倍尺寸，64/96/160/256格各1粒、间隔20ticks；按发射顺序记录每档append与是否可见，避免重叠遮挡误判，末粒也留足5秒观察；256格未见不能直接定为API距离门 |
| 4：短连续序列 | `/taczparticle stream` | 8次调用，每tick1次，近处向+X漂移、2秒寿命；目标8入口/8 append，比较同场景发射前/中/后anim-frame及API汇总，记录可见连续性/卡顿 |

全部方向为世界+Z，stream速度为世界+X；用户自行朝正确方向观察。每轮保存
`[particle-probe`、`[anim-frame]`、content errors、backend/settings及逐档肉眼结果。
API返回void，4/4或8/8只是目标计数，真实结果以日志和画面分别记录。
normal/deferred/RTX需分别采样，缺少某backend数据继续标待测。
本轮仍不新hook、RVA/placeholder ABI，不更改actor guard、AWP时序、生产caps、
`isGlobal=false`或生产距离政策；8粒短序列仅是有限开销观察，不是RPG/生产性能验收。

## 加速度、远距与短连续采样（2026-11-04 12:00–12:02，本轮隔离能力通过）

用户明确反馈：**“下落正常，远处4个都能看到，连续发射不卡顿”**。
证据由主代理读取hi2 `latest.log` 后转述，dev已为
`0ba016cd74a662b3b313f63dafcb56d62eb1b715`；本记录会话未重读游戏日志或操控游戏。
backend仍未注明。

- **加速度**：sample windows1/2、tokens1/2各1/1 append；acceleration=(0,-.2,0)，
  lifeNs=3e9，参数一致。日志与用户单独的“下落正常”共同支持本组下落运动通过；
  不据此宣称测得精确位移曲线或所有参数/后端通过。
- **更远距离**：range windows3/4各4/4 append、apiErrors=0；sizeScale=8，
  沿固定方向的offset为64/96/160/256格。用户确认四档均可见。

| window | 按发射顺序的实际camera distanceSqr | 生产门对照 |
| --- | --- | --- |
| 3 | 4097 / 9246.751 / 25810.97 / 65793.8 | 全部wouldLevelReject=true，radius32；4/4 append |
| 4 | 4097 / 9342.444 / 26052.479 / 66163.53 | 全部wouldLevelReject=true，radius32；4/4 append |

最远实际相机距离约**257.2格**，不是整256格；256是相对anchor的预设偏移。
结论仅限**8倍尺寸样例**在本次已测距离可生成且可见，不代表原尺寸在256格可辨，
也不代表无限距离、所有backend或生产距离政策已确定。此前原尺寸约49.36格可见证据保留。

- **短连续序列**：stream windows5/6各8/8 calls、entries、completed、appends，
  initializerMissing=0、apiErrors=0；initializer均在同一client tick关联。

| window | API total / mean / max（μs） | initializer delay mean / max（μs） |
| --- | --- | --- |
| 5 | 44.8 / 5.6 / 7.8 | 604.2875 / 816.8 |
| 6 | 42.6 / 5.325 / 7.2 | 550.6 / 604.9 |

用户“不卡顿”接受本次每组8粒短序列的主观流畅性；API墙钟与initializer延迟的计时边界
沿用上文，不是GPU/frame time，也没有新增定量帧率结论。不得推广到生产RPG持续发射、
multiplayer负载或native回收。8 leases不是native live，64总请求不是生产预算。

新日志已将initializer raw位置（本次为0）与request world位置分列；没有新增位置误差判定，
不做混空间相减或猜测平移。本轮隔离加速度、远距四档和短连续能力通过，**无需重复这轮测试**；
三后端覆盖与native回收仍未知，生产未接，AWP漏首段未修。

## 生产接入前的最小剩余设计（仅记录缺口，未实现）

1. **实际发射量、生命周期回收与预算**：明确真实每tick/每发/并发发射量及尾部寿命，
   建立native回收的证据和生产预算/超限行为；当前8 leases与每进程64请求是隔离保护，
   不能直接作为生产方案，短序列不卡顿也不能替代持续负载评估。
2. **通用particle kind映射**：按实际particle kind定义资源与参数映射，保留不同粒子的语义；
   不能把AWP的mycelium直接换成本次烟粒子，也不做AWP枪id特判来代替通用设计。
3. **明确距离政策**：由用户明确选择生产距离策略后再设计预算与门限；
   本次named样例门外可见，不自动授权移除生产限制、修改caps或isGlobal。
4. **首段延迟补发语义另审**：单独评审actor就绪后的首段保留/延迟补发所用的时间、位置、
   数量、去重与过期/取消语义；本轮不改变AWP时序或actor guard，不宣称漏首段已修复。

以上是后续决策输入，不是生产改动授权；本提交只更新实测记录和设计缺口。

## 构建与检查

初始实现的 Windows x64 Release，先 server（30.781s），暂存 server，再 client；当时最终客户端修改后的
Release 构建通过（16.485s），最终配置为 client。全套 synthetic 测试 **441 cases /
1,244,949 assertions，0 failed / 0 skipped**；新增 5 项用例。构建中的既有 hook 宏
`_AutoHookCount` unused-variable 警告保留，没有据此声称零警告。

产物与归档日志位于
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\particle-probe-artifacts`，
其中 `server` / `client` 各含 DLL、PDB、manifest；client 下额外按资源包相对路径
存放上述 RP JSON。具体 hash 和 commit 见外部 `DELIVERY.md` / `SHA256SUMS.txt`。
新增 synthetic 用例覆盖输入范围、
两时钟窗口/lease、暂停、取消、进程硬上限、单位/淡出数值和 RP 契约。
初始实现轮没有部署、关闭/启动游戏、修改存档/zip、接触 hi3、push 或合并 dev。
采样跟进先在本 worktree 执行 `git merge --ff-only dev`；两端已同为 `2dde279`，结果为
already up to date。本轮仅修 probe 位置诊断及文档，**client Windows x64 Release 构建通过
（15.078s）**，最终仍为 client 配置；server代码与纯逻辑未改，未重复构建server或运行
既有441项测试。没有部署或操作游戏，也未 push 或将跟进提交合入 dev。

range/stream轮：Windows x64 Release按server→暂存server→client顺序完成，server **8.672s**、
client **28.297s**，补正queued取消汇总不沿用旧scheduled后，最终client重建 **13.25s**。
最终配置为client；server构建后只补了client诊断计数，server源未再变化。
全套测试 **444 cases / 1,245,031 assertions，0 failed / 0 skipped**，新增3项必要用例覆盖
远距方向/预设/尺寸边界与旧档兼容、8tick排程与保留lease、API/初始化延迟的独立聚合；
RP契约测试同步覆盖倍率表达式。既有hook宏unused-variable警告仍存在。
prelink普通stderr消息在PowerShell日志中显示NativeCommandError包装，但xmake最终exit0且build ok；
测试中既有Lua负例也输出异常文字，最终doctest为SUCCESS。
本轮产物位于上述artifact根的 `range-stream` 子目录，含两端DLL/PDB/manifest、
client相对路径RP JSON、构建/测试日志、SHA256SUMS与DELIVERY。DLL和RP必须同步更新；
只换DLL会缺少远距8倍尺寸。版本仍0.4.20；本会话未部署、操控游戏、push、合dev或接触IDA。

12:00–12:02实测记录跟进：独立树开始干净，HEAD与dev均0ba016c，ff-only结果already up to date。
仅更新本专题、CHANGELOG与ROADMAP；未改探针/生产代码或RP，按本轮指令不构建、不重跑测试。
上述双端Release和444项测试均为实现提交的既有验证；本次仅检查文档diff与空白。
