# 0.4.48 — recoil push 运动同步只读取证

基线 `dev@a51d0789b9c2dbc3caf53e3f008728825091f2b9`，目标 MC 1.26.60 / LeviLamina 26.60.3。
本版仅观察，不修复 recoil push，不修改任何推力、参数、调用顺序、输入、库存或网络包。
未部署、未启停游戏/BDS、未 push/合并 dev，未访问 hi3 或用户存档。
设计与证据边界见 [DESIGN-RECOIL-PUSH-SYNC](DESIGN-RECOIL-PUSH-SYNC.md) 第 4–6、9–11 节。

## 命令与开关

| 位置 | 命令 | 效果 |
| --- | --- | --- |
| 服务端管理员/BDS 控制台 | `/tacz rdebug recoilsync 1` | 开启本进程服务端诊断；每个玩家等待下一次实际非零 push 武装窗口 |
| 服务端 | `/tacz rdebug recoilsync 0` | 关闭、清空玩家窗口与输入影子，释放发送 hook 的 recoil 引用 |
| 客户端本地聊天栏 | `/taczrecoil diag 1` | 开启客户端位置/速度心跳；不向 BDS 传递诊断开关 |
| 客户端 | `/taczrecoil diag 0` | 关闭客户端采样并清空本次预算 |
| 客户端 | `/taczrecoil diag status` | 本地回显开关、remaining、world/life/dimension/alive、suppressed、revision |

全部默认关闭、不持久化。重复执行 1 也会 revision++，使旧窗口/预算失效并重新武装。
服务端与客户端使用独立状态；远端 BDS 的命令不会开启客户端。单人进程也要分别开两个命令。
原 `/tacz rdebug recoilpush 1|0` 及 `[recoil-push]`、`[recoil-push-follow]`、旧客户端日志保持原样，
可以同时开；这些旧日志的格式不因本版而增加 revision。以下所有新增诊断日志均带 revision。

## 观察点、生命周期与预算

没有新增 native hook、RVA、LL 符号或网络包，也没有修改既有自定义包 codec。
扩展已有 `AmmoSyncSend(ServerPlayer::$sendNetworkPacket)`，独立分支在 ammoSync 条件之外、origin 之前。
只读完整 typed 包，必定继续原 origin，不保存 Packet/Player 指针、不持诊断锁跨 origin。

发送 hook 由 `SendOwners` 两个布尔引用持有：ammo 与 recoil，各最多一个，总数 0–2。
第一个引用安装成功才认领；安装失败可重试。最后一个引用释放才卸载。
原代码在 AmmoItem 启用时安装整个 ammo 诊断组（尽管其输出开关默认关闭）；现在仅发送 hook 延迟到
任一开关开启，其他既有 ammo hooks 的安装/卸载与过滤不变。`ammosync` 命令先取得发送引用，
再按原 `setAmmoSync` 重置各路径预算；关闭一个开关不会打断另一个，模组 disable 释放两者。
hook 安装/卸载期间也不持诊断锁。操作应来自既有服务端命令/模组生命周期线程，未验证并发热卸载。

- 服务端按 uniqueID 隔离，最多 64 个玩家预算，scope 还含世界、actor 身份、维度与存活状态；只保存标量身份。
- 每 revision 每玩家最多接受 16 次非零 push。第一个 push 开 400 个 Level server tick 的窗口，
  年龄 `[0,399]` 可采样；窗口内后续 push 更新 shot，**不延长窗口、不重置包行数**。
  过期后下一次 push 若仍有次数额度可开新窗口。第 17 次以后仍照常施力，但不再武装诊断。
  死亡/重生/断线删除该绑定，世界停止清空全部绑定；新生命/会话从新预算开始。
- 发送 Motion/Correct/Move/Inventory 四类各最多 256 行/窗口；InventorySlot 与 InventoryContent 合计一类。
  auth 每个窗口内每服务端 tick 最多一次（最多 400 行），call 最多 16 行；三者共用全局每自然秒 128 行限制。
- counts 统计观察点实际看见的每类包，包括因行数/限速丢掉的样本；suppressed 记录未输出数。
  auth 是该相位采样尝试计数，不是 AuthInput 包数。重复 tick 不增加 auth 计数。
- 窗口过期、scope 改变、死亡/重生/断线、世界停止、命令切换时汇总。汇总独立每秒最多 64 行，
  有界纯值队列最多 128 项；超限 summaryDropped 累加，待后续汇总/控制行可见。
  关闭时未刷完的尾部汇总保留，下一次开启/tick 再刷，不重新激活旧窗口。
  任何 suppressed/summaryDropped 非零均代表证据不完整，减少并发玩家并降频重测。
- 客户端启用后在现有 ShooterFrameHook 里每 4 帧采一次，零位移也输出。
  每秒最多 32 行、每 scope 最多 4000 行；预算耗尽需重新 1，status 可查。
  world、actor、维度、存活状态变化都重置预算/节拍/相邻位置与 input tick，life 递增。
  退出世界立即清空 scope；死亡至重生若在帧之间完全不可见，纯帧观察不能证明捕获了生命变化。
- 禁用入口先读 atomic false 返回，不查玩家、不读组件、不取诊断锁、不扫描窗口；“零开销”指无观察工作，
  不声称没有新增分支指令。显式关闭/生命周期清理仍执行必要的纯状态清空。

## SDK 核对与字段可用性

核对 SDK-C `e3a0a9d742d44b83830e98abef0229d6/include`，服务端构建实际使用 SDK-S
`82fcbbb50d8d4c1db9747f6043bc696b/include`（均 26.60.3）。

| MinecraftPacketIds 枚举 | 实际 ID | typed 类 |
| --- | --- | --- |
| SetActorMotion | 40 | SetActorMotionPacket / SetActorMotionPacketPayload |
| CorrectPlayerMovePredictionPacket | 161 | CorrectPlayerMovePredictionPacket / 对应 Payload |
| MovePlayer | 19 | MovePlayerPacket / MovePlayerPacketPayload |
| InventorySlot / InventoryContent | 50 / 49 | 只作同 hook 的阳性对照，不额外发送 |

编译期 static_assert 固定这些 ID，SDK 升级必须复核。没有调用任何运动包构造函数、工厂、序列化或发送。

| 采样项 | 来源 / 可用性 / 边界 |
| --- | --- |
| packetTick | 对应 typed payload.mTick.mValue 原始 u64；库存包无此字段，记 absent |
| entityInputTick / currentUpdateTick | `tryGetComponent<ServerPlayerCurrentMovementComponent>()->mCurrentUpdate.mClientTick.mValue`；组件缺失为 absent。明确标 source=currentUpdate；只证明采样相位组件里的当前值，不证明刚处理结束或组件在该时刻活跃 |
| lastReceivedAuthInputTick | 既有 ReceivedAuthInput hook、native handle 排队前只读镜像；独立于 AuthInputRing，不调用可能处理 teleport 超时的 snapshot；缺失为 absent，绝不当已处理 tick |
| authority / accept | ServerPlayerMovementComponent 的四位 bitset 原始字符串、optional 距离平方；无组件或空 optional 为 absent，不命名各位 |
| replayMode/history/delay/thresholds | 普通虚调用 Player::getMovementSettings().mReplay；依次原始 mode、history size、min/max delay、position threshold/acceptance/persuasion；双端链接可用，不调用 MCNAPI `$getMovementSettings` |
| replayCurrentTick | ReplayStateComponent.mCurrentTick；组件缺失记 absent；不解引用其未完整还原的 mHistory/mPolicy 指针 |
| lastSentAuthInputTick | 既有 Loopback sendToServer/AimSprintPacket → HitInput::sent 的同一包观察，只读复制 tick；尚未观察、换 scope、重开后为 absent；不是服务器 ACK，0 若真观察到则输出 0 |
| serverPos/velocity | getPosition / getPosDelta 即时复制；后者是速度状态，绝非位置差 |
| ownerRuntime/packetRuntime | 接收目标玩家 runtime 与包内 actor runtime；Correct/Inventory 无 actor runtime 时为 absent；不把其他 actor 的 motion 当开枪者本人 |

上述字段双端真实构建/链接均可读，没有降级为 unavailable 的字段，也没有 LNK2019/LNK2001。
初轮编译探针发现 TypedStorage 标量本身就是标量，修正了误用的 `.get()`；这是编译错误，非链接缺符号。
原始探针输出保留 evidence。若将来 SDK 类型/链接不可用，字段须降级 `unavailable` 并保留原始链接错误，
不能用 server tick/last received/last sent 顶替，不能手拼符号或加 hook。

## 日志格式

示意格式如下，实际浮点为六位小数；每个事件一行。

```text
[recoil-sync-hook] ammo= recoil= references= installed= operationOk= revision=
[recoil-sync-control] enabled= hookOperationOk= pendingSummaries= summaryDropped= revision= thread=
[recoil-sync-call] player= shot= requested=(x,y,z) afterLerpReadback=(x,y,z) afterSendReadback=(x,y,z) tick= revision= thread=
[recoil-sync-send] player= dim= pktId= pktName= motion=(x,y,z)|pos=(x,y,z)|positiveControl=1 packetTick= entityInputTick= entityInputTickSource=currentUpdate serverTick= shot= windowAge= revision= thread= ownerRuntime= packetRuntime= ownerSubclient= packetSenderSubclient=
[recoil-sync-auth] player= tick= serverHasMovementAuthority= acceptClientPosDistSq= replayMode= replayHistory= replayDelay=(min,max) thresholds=(position,acceptance,persuasion) currentUpdateTick= lastReceivedAuthInputTick= replayCurrentTick= serverPos=(x,y,z) serverPosDelta=(x,y,z) phase=pre-native-subTick revision= thread=
[recoil-sync-summary] player= dim= shot= startTick= counts{motion=,correct=,move=,inventory=} auth= calls= suppressed= summaryDropped= reason= revision= thread=
[recoil-sync-client-control] client recoil diag= remaining= world= life= dimension= alive= suppressed= revision=
[recoil-sync-client] frame= clientTick= pos=(x,y,z) velocity(getPosDelta)=(x,y,z) displacement=(x,y,z) lastSentAuthInputTick= onGround= world= life= revision= monotonicMs= suppressed=
```

call 的 requested 是传给 lerpMotion 的**总速度**，不是本次 impulse；两个 readback 分别紧跟原 lerpMotion、
原 sendMotionPacketIfNeeded 后读取，未改原参数和顺序。tick/serverTick/windowAge 使用 Level 当前 tick；
旧 recoilpush 的 tick 是项目回调计数，不能硬当相同数轴，应结合相邻日志/输入 tick。
shot 是本诊断全进程单调 serial；窗口内新 push 更新最近 shot，延迟发送只能按玩家/窗口关联，不能认定包必由该发产生。
send 是 origin **之前**的观察，不能证明交付或客户端处理；Inventory 行是原有正常库存包经过 hook 的阳性对照。
Correct 行另含 motion；Move 行另含原始 mode。ownerSubclient 来自 UserEntityIdentifierComponent，缺失为 absent；
packetSenderSubclient 是包头 sender 字段，不冒充目标 subclient。thread 是实际当前 C++ 线程 ID，并非线程角色推断。
clientTick 是已有 ClientLevelTickEvent 完成次数，frame 是 scope 内帧计数，monotonicMs 是本机 steady_clock 毫秒；
两端单调时钟不能直接相减。displacement 始终是相邻渲染帧位置差，尽管日志每 4 帧才输出，不能只把输出行相加求总位移。
life/world/revision 分隔后再按 lastSent/currentUpdate/packetTick 对齐；最新收到/已发送 tick 都不是 ACK。

## 用户操作步骤（待实机，需用户自行部署后执行）

1. 在隔离 BDS 测试环境使用双端 0.4.48，记录 DLL hash、MC/LL 版本、网络条件和实际枪包；
   BDS 服务端日志取**控制台或 `logs/console.txt`**，客户端取 **hi2 的 `latest.log`**。
   本任务没有复制文件至游戏目录，没有启动实例。准备 M107 与足够弹药、装填完成；创造模式也注意弹量。
2. 在开阔蓝冰上水平持 M107 站定，不按移动键，待至少 5 秒自然停稳。
   服务端 `/tacz rdebug recoilsync 1`，客户端本地 `/taczrecoil diag 1`，执行 status 确认 world/life 与预算。
   可另开 `/tacz rdebug recoilpush 1` 保留旧 3 tick 对照。记录组号与操作时间。
3. 蓝冰单发 3 次，**各间隔至少 5 秒**且重新停稳。每发检查有 call，窗口内正常扣弹/装填的
   InventorySlot/Content 行或 summary inventory>0 是阳性对照；不要为诊断生成额外包。
4. **组间至少等 5 秒**，每换一个大组都在两端重复 diag/recoilsync 1（新 revision），防 16 push 或 400 tick 额度跨组耗尽。
   M107 通过快速连续合法点射做 3 组连发，**每组 3 发**，遵守该枪原射速，不改数据；各组之间至少 5 秒并停稳。
5. 重新在两端 1，空中开枪 3 次；每次同样跳跃、空中水平单发，落地后至少等 5 秒。
   配对记录 3 次相同跳跃但不射击的基线；相邻记录若跨过 20 秒窗口，重新 1 后再测，不把窗口外阴性当没发包。
6. 换普通完整方块地面，至少等 5 秒后两端重新 1，水平站定单发 3 次，每次间隔至少 5 秒。
   记录地面变化，勿把主动走动/碰撞/飞行的位移当反冲。
7. 最后一发之后至少保留 5 秒客户端心跳；需要完整到期汇总时等至窗口起点后至少 21 秒。
   服务端 `/tacz rdebug recoilsync 0`，客户端 `/taczrecoil diag 0`，status 确认关闭；若开了旧 recoilpush，也关闭它。
   保留从两边开启前到关闭后的完整日志，不只摘某一行。suppressed/summaryDropped 非零则该组重测。

## 如何判读

先核对 requested 与两次 readback，再找相同玩家 ownerRuntime 的运动包；随后把 packetTick 与 currentUpdateTick、
replayCurrentTick、客户端 lastSent tick 放在各自时序里比较，结合心跳的速度和位置，不能只看 v 非零。

| 观察结果 | 对分支的支持与局限 | 下一步 |
| --- | --- | --- |
| 有 call 与库存阳性，整个窗口 motion=0 | 支持①“原路径没有在本 hook 发 motion”；**不能证明引擎完全没发**，可能绕过 ServerPlayer 路径 | 留存 counts/authority/位置回退；另行授权静态路由分析或外部被动记录，禁止本版补发/加接收 hook |
| 无 motion 且 inventory=0 | 覆盖阳性不足，不能归入① | 检查 hook installed、开关/预算/窗口、实际非零 push、目标 scope；用原本就会经过该 hook 的正常库存同步重测 |
| ID 40 且 packetRuntime=ownerRuntime、motion 等于即时总速度，packetTick=0 或明显偏离当前 update/replay 历史 | 支持② tick/时序不匹配候选；0 不等于必丢弃，currentUpdate 也不保证活跃/已处理结束 | 对齐最近收到、当前 update、客户端已发 tick；确定采样相位与历史范围，另行设计修复，勿凭经验 ±1 |
| 正确 ID 40/motion/runtime，非零 packetTick 与当前 update 对应，但客户端心跳无相应速度/位置或仅晚到纠正 | 支持③交付/客户端接收或回放候选；发送点不证明已收到，**不能仅此断言回放异常** | 先补交付/接收证据，再分析原生回放；此版不新增 hook，不向客户端加速度 |
| 只有 ID 161/19 晚到位置纠正与跳变 | 符合靠纠正补位置候选，不证明①，也不证明 AcceptClient | 结合完整窗口的 motion/库存计数、原始 authority/thresholds、双端输入时序再判断 |
| ID 40 正确且客户端及时连续移动、双方轨迹接近 | 该样本同步有响应，不能外推所有环境已修复 | 保留同条件单发/连发/空中/普通地面对照，重复复现原问题 |
| authority/currentUpdate/replayCurrentTick 为 absent | 对应组件在该相位缺失 | 保留 absent，不用别种 tick 顶替；缩小可证结论 |

## 验证与未核实项

纯头文件 `src/debug/RecoilSync.h` 不依赖 SDK，测试覆盖武装/次数/包行数/过期/revision/双玩家隔离、
atomic 关闭早退、全局限速/去重/汇总队列、发送 hook 双引用/失败重试、客户端零位移节拍/预算/生命世界重置。
最终测试、双端 symbol_missing、时间戳与 SHA256 见工件 evidence；构建链接可用性不等于实机验收。

最终显式 `xmake build -y tacz-tests` 后直接运行 EXE：**649 用例 / 13,686,158 断言全部通过**，
相对基线 641 / 13,669,498 增加 8 用例 / 16,660 断言。最后源码为
`tests/RecoilSyncTests.cpp`，UTC `2026-11-08T05:04:54.3429542Z`；EXE UTC
`2026-11-08T05:06:43.5561650Z`，严格较新。包处理器检查：22 包、0 缺失、0 错误。
双端 Windows x64 Release 构建链接通过，symbol_missing 均 missing=0、weak=0。

```text
client DLL SHA256 A6DE70E8886D1358660927B21FEC610225AFC44808A6D41520B7B0A73B80A590
server DLL SHA256 A0BE93717D3BA4CFD650DE9D15AD940C5476FD206A5FDE85812DBE426398F0D9
```

工件根 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-recoil-sync-diag-artifacts`，
两端各 `tacz/` 含 DLL、PDB、0.4.48 生成 manifest 与项目 BP/RP；所有项目 pack 文件逐个 SHA256 对比源码。
evidence 保存真实探针/最终构建、测试、时间戳、SDK 核对、worktree 与链接结论；根 SHA256SUMS 覆盖交付文件。
没有复制官方参考资源进提交或工件。先 stage client，再构建/stage server，最后恢复 client 配置。

仍未核实：IfNeeded 的真实条件、lerpMotion 的 dirty 副作用、是否绕路发送、owner 实际 motion tick、
当前 update 活跃相位、客户端交付与原生回放次序、运行实例实际 authority/replay 配置、位置回退原因、
异常跨线程 ECS 读取与热卸载。只有命令/现有观察回调内取证；thread 不同或生命周期异常时保留证据并停止该组。
没有创建/申请缺失符号、没有反汇编证明任何引擎分支，也没有实施设计文档的显式发包修复候选。
