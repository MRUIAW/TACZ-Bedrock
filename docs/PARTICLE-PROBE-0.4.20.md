# 隔离自定义粒子探针 — 0.4.20，近处与有限距离样例部分通过

2026-11-04。在用户明确授权的隔离分支 `particle-probe-0420` 实现，基线
`dev@50bd925075d0d092d3366afd755653058e3df824`。这是可评审、默认关闭的样例，
没有接入弹药生产映射，也没有决定 AWP 首段方案。版本按本轮明确指令保持
**0.4.20**；若主代理将其提升为正式新特性，版本安排另行协调。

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
固定随机半尺寸 .3–.6、固定随机 12 行烟纹理之一。初速/加速度/寿命/fade/位置可参数化。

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
位置依次发一粒，间隔 20 client ticks。这是唯一显式**不套镜像门**的模式，用于测量
named API 自身；它不修改生产 `Level::addParticle(...,false)`，不修改 caps 或距离设置。
每个请求记录实际 camera distanceSqr、radius、wouldLevelReject。偏移距离不等于相机距离，
第三人称或移动相机可能改变内外分组，必须按日志实际值判读。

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
distance 每 20 ticks 一粒；无循环、自动重试、自动回退、枪 id/namespace 特判。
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
| `phase=initializer appended=true` | 该 token 对应 invocation 新增了粒子；记录真实初速/寿命、原始 initializer 位置和请求世界坐标、emitter 参数 | 两种位置未经空间换算不能求误差；后续运动、淡出、碰撞、实际可见时间、render/cull、回收 |
| summary observedAppends=0 | 窗口未关联到 append | 不能断言被32格门拒绝、cap满或资源不存在 |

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
  加速度运动尚无单独明确反馈。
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
当前正在运行的旧 DLL 仍可能输出旧字段，用户后续加速度/distance采样可继续，判读时忽略
旧 `positionError`；本修正未部署，不要求中断或重启。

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
用户没有单独明确加速度运动结果，**“都能看见”不作为加速度验收**；自然emitter回收仍未知。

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
