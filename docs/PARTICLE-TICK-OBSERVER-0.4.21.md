# 烟雾粒子 tick 边界诊断 — 0.4.21

本改动以 `2afe48d` 为基线，仅增加用户批准的 **一个** typed
`ParticleSystemEngine::tick(float,bool)` hook。不读取 E/P map，不判回收通过。
8/window、64/process、生产粒子范围/caps、AWP 时序和全部 RP 保持不变。
未改全局版本、ROADMAP、CHANGELOG 或袖层实现；主代理统筹后续版本与部署。

## SDK 与目标 Windows 证据

真实 client LeviLamina 26.51.9 `ParticleSystemEngine.h:131` 声明
`void tick(float a,bool paused)`。代码直接取 `&ParticleSystemEngine::tick`，
`static_assert` 精确 member pointer 类型；另断言 `mLastTickTimeValid` 是 bool，
在真实 SDK 布局中的偏移为 `0xb8`。字段按 SDK 直接访问，不按偏移读取。
构建通过意味着真实头文件的断言和 prelink/link 成功，不等于游戏内安装成功。
真实 SDK 编译出的 COFF 引用为 `__imp_?tick@ParticleSystemEngine@@QEAAXM_N@Z`；
保存在 artifact `evidence/sdk-tick-symbol.txt`，不是手写简化类的名字推导。

复核授权 hi2 镜像（没有接触 hi3、游戏进程或任何 IDA）：

```text
F:/Games/Minecraft/LeviLauncher/versions/1.26.51.01-LeviLamina-hi2/Minecraft.Windows.exe
SHA256 e3bd6b85f5f37c7814b131ba4e0c412957397e2804b71871e6180c773f69605b
```

本轮用 LLVM 独立重读 tick 入口、暂停及首次 clock 初始化分支。静态强匹配体
`0x14216d250..0x14216da85` 在 `0x14216d280` 保存 R8D（paused），
`0x14216d39f` 更新 timestamp 后 `0x14216d3a6/3a8` 检查 BL 并跳过模拟；
首次 `lastTickValid=false` 在 `0x14216d9d7/de` 只写 valid/time。
因此诊断仅在 **入口 valid=true、paused=false、origin 正常返回** 时增加 normal
序号，不以 timestamp 变化、返回次数或 origin 后的 valid 值代替。首次和暂停可同时为真，
计数可重叠。normal 证明本次模拟控制流完成，不证明正 dt 或回收。
VA 仅用于审阅证据，源码没有 RVA、vtable 槽调用、proxy 强转或 placeholder 按值调用。

更完整的局部数据流和限制见 [Windows 调查](PARTICLE-WINDOWS-SAMPLING-0.4.20.md)
以及 temp `particle-probe-evidence/counts-caller-20261104/REPORT.md`。
本轮没有补出同 engine 的 create/clear/析构/其他 tick/HashedString 缓存 getter
排他契约，所以没有添加任何 E/P getter 调用，也没有新增销毁 hook。

## 记录与界限

复用现有 `/taczparticle stream`（其他既有 probe preset 也可）。排队成功时才开启
10 秒窗口，旧 probe 的 200 client ticks/stop/scope/resource/disable 结束条件可更早停止。
tick、已有 AmmoInitialize 和已有 HoleEffects 各记录成对边界；render 在拥有 client
的 context 内只复制其 engine 指针的指纹，不解引用 engine。initializer 只观察现有
capture 已接受的 token，借用本次 emitter 内的 typed engine 引用得到标量指纹。
不把未收到/迟到的 token 视为完成。

所有持久和跨 origin 数据都是值类型。没有 native 指针缓存、地址转回指针或跨调用解引用。
每次新窗口分配单调 observation epoch；world/dimension/pack/reload/stop/disable
关闭旧 epoch，旧完成事件不能增加新 epoch 的序号。**epoch 是诊断窗口，不是 engine
generation**：同窗口销毁后同址重建、指纹碰撞和线程哈希碰撞仍不可判定。
按指纹累计的 sequence 只能用于比较此次观察记录，不能证明同一 native 生命周期，
也不能将重进世界的零或不同指纹的记录拼成 drain。

窗口内最多 8 个 engine 指纹、32 个同时活动记录、4096 次接受调用。每类最多每秒
一对 enter/exit，合计至多 28 对（56 行）和一行 summary；initializer 常在短 burst
发生，逐 token 详细日志仍沿现有 probe 输出，不承诺每个 token 都有独立边界行。
计数器汇总全部接受的边界，超限计 dropped。tick hook 安装后闲置路径只检查 armed，
菜单/无 world 不读 native clock 字段，不开启窗口。

`[particle-boundary]` 的 engine/thread 均为指纹/哈希；overlap 表示记录中同 engine
指纹的区间重叠且至少一个是 tick，包含同线程嵌套 initializer；crossThread 表示
重叠记录的线程哈希不同。同线程嵌套不是并发，跨线程区间相交也不自动证明 map
数据竞争；**同线程哈希或未观察到重叠更不是排他证明**。日志、锁竞争、边界采样都会
扰动时序，不能用此诊断证明性能或所有 writer 都被覆盖。

## 锁序、origin 与生命周期

tick origin 参数原样转发，始终恰好一次；异常完成标记后原异常继续抛出，不重试、
吞异常或改变原生流程。Scope 析构在已有 initializer/render 异常退出时记录失败。
记录/日志异常在 noexcept 诊断层内隔离。Scope 仅保存 ticket 标量。

已有 ammo beginTick 可能持 ammo mutex 提交 named API；probe 已在该 API 前释放自身
mutex。因此新增 hook 绝不获取 ammo/probe mutex，仅 `try_lock` 独立 boundaryMutex，
拿不到就丢诊断，不等待。boundaryMutex 只保护纯标量 tracker，释放后才日志，也从不
跨 origin、调用其他子系统或持有原生对象。控制路径允许 probe/ammo → boundary，
没有 boundary → probe/ammo 的反向顺序。完成事件丢失会设置 fault，下一次记录
关闭本窗口，避免遗留活动记录被当成真实重叠；summary 中 unfinished/contention
必须按不完整解释。arm/stop 控制路径持锁只操作 tracker。

disable 先停窗口，再在无 boundary/probe/ammo 锁时 unhook；之后移除 probe 命令、
清既有 probe 状态，保留原 budget 生命周期。world 原有原子 token 能撤销跨世界记录，
dimension/pack/reload 通过现有 probe clear/finish 撤销；这些撤销不等于 native 回收。
没有为退出添加新 hook。hook 安装失败仅报告 boundaryHook=false，旧探针仍按原预算工作。

## 验证与产物

新增 synthetic 覆盖 bool 暂停/首次初始化/异常正常序号、origin 恰好一次和异常传播、
同线程嵌套/跨线程区间/不同 engine、scope 撤销/旧完成/同址新窗口、内存调用上限、
低频日志对上限。测试使用游戏无关 Tracker 与实际 detour 使用的 invoke 模板；
不冒充 native 调度、真实 engine 生命周期或 map 排他验证。

双端 Windows x64 Release 成功：先构建并暂存 server，再构建 client；最终配置保持
client。`xmake build -y tacz-tests` / `xmake run tacz-tests` 全量 **451 用例、
1,253,020 断言通过，0 失败、0 跳过**（新增6个 synthetic 用例）。已有 sol2
错误分支异常输出属于预期测试覆盖。首次 client 编译发现 SDK TypedStorage 的 bool/
引用字段为直接别名，修正访问后编译通过；没有绕过断言。新增 hook 有与既有 hook
相同的 `_AutoHookCount` 未使用宏警告；其他旧 warning 未在本任务扩修。

产物独立保存于
`C:/Users/MRUIAW/AppData/Local/Temp/opencode/particle-tick-observer-0.4.21-artifacts/`：
server/client DLL、PDB、生成的 manifest，原样 packs 快照，测试日志、目标 LLVM 摘录、
SDK COFF 符号与 SHA256 清单。DLL 哈希和提交 ID 见该目录 `REPORT.md`。
没有部署、操作游戏、push 或合 dev。

## 精简实测

主代理审阅并部署本次 client DLL 后，使用已有相同 smoke_probe RP，无需新增/重部署 RP。

1. 进入世界并等一个 owning client tick；`/taczparticle status` 确认 boundaryHook=true。
2. `/taczparticle stream` 一次，等约 10 秒，保存 `[particle-boundary]`、summary 与原
   `[particle-probe]` token 日志；总额仍为 8，勿为收集边界额外反复发射。
3. 同一次窗口可短暂停菜单再恢复，核暂停记录不增加 normal；若该菜单不调用 tick，
   缺少 paused 日志也是合法的“未观察到”，不能据此判暂停语义失败。stop/退出/重载
   应关闭旧窗口，不出现跨 epoch 完成或无限日志；预算仍沿旧规则保留。

首次 clock 初始化往往在 probe 命令前已发生，实机窗口不保证能遇到；对应分支由
静态目标语义与 synthetic 覆盖。日志始终 `E=unread P=unread drain=unknown`。
当前成果是有界边界证据采集能力，**计数合法性和烟雾 native 回收仍未知**。
