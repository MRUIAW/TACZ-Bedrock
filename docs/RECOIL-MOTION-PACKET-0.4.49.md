# 0.4.49 — recoil push 显式原版运动包

状态：**🟨 已修复待实机验收**。从 `dev@a1a34f3`（0.4.48）建立
`fix-recoil-motion-packet`，worktree 为
`C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-recoil-motion`。
目标 Minecraft 1.26.60 / LeviLamina 26.60.3。
本任务不部署、不启停游戏/BDS、不 push/合并 dev、不访问 hi3 或用户存档；Java 参考只读。

## 根因证据与 Java 对照

本次实现以任务提供的 **0.4.48 BDS、M107、蓝冰、21 次实际推力取证**为依据：

- `lerpMotion + sendMotionPacketIfNeeded` 后服务端速度读回等于请求总速度，说明状态写入成功。
- 既有 `AmmoSyncSend` 窗口观察到 17 个库存包，阳性对照成立；
  SetActorMotion(40)、CorrectPlayerMovePrediction(161)、MovePlayer(19) 均为 0。
  这是该所有者发送观察点的结论，不宣称已排除引擎绕其它 PacketSender 路径发送。
- 客户端本地 velocity/displacement 始终为 0；服务端先移动再被拉回，净位移约 0。
  连发积累到一定幅度后才一次性同步。仅服务端有速度不足以让所有者预测运动。
- authority 原始四位 `0000`，replayMode=2、history=40、delay=(5,10)、
  thresholds=(0.5,2.5e-05,0.005)；样例 lastReceivedAuthInputTick/replayCurrentTick=2369/2369。
  pre-native-subTick 相位 currentUpdateTick=absent，最近收到 tick 本身不等于已处理 tick。

Java 只读参考 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/item/ModernKineticGunScriptAPI.java:234–237`
先 `setDeltaMovement(getDeltaMovement().add(push))`，再向本人 connection 显式发送
`ClientboundSetEntityMotionPacket(serverPlayer)`。Java 客户端没有 TACZ 专用推力处理。
本版采用对应的 Bedrock 原版 SetActorMotion，不建立第二套客户端增量推力。
调查边界与 SDK 证据见 [DESIGN-RECOIL-PUSH-SYNC](DESIGN-RECOIL-PUSH-SYNC.md) 第 4、5、8、8.1 节，
旧诊断说明见 [RECOIL-SYNC-DIAG-0.4.48](RECOIL-SYNC-DIAG-0.4.48.md)。

## 实现与生命周期

`Shooter.cpp::applyRecoilPush` 保留既有 `gun::recoilPushMotion` 的强度选择、公式、
总速度合成与一次 `lerpMotion`。仅实际非零 push 进入发送分支，每个合法 cycle 最多调用一次显式发送。
air/crawl/sneak、非 Player、乘员、pellet 与 heat/ammo 门槛不变；AmmoExplosion 路径未修改。

开启时调用 `MinecraftPackets::createPacket(MinecraftPacketIds::SetActorMotion)`，
检查 shared_ptr 非空和 `getId()`，随后使用 `static_cast<SetActorMotionPacket&>` 的公开 payload：

| 字段 | 内容 |
| --- | --- |
| mRuntimeId | `player.getRuntimeID()`，开枪玩家本人的 typed ActorRuntimeID |
| mMotion | 与 `lerpMotion` 相同的 float 总速度，保留开枪前已有速度；绝非本次增量 |
| mTick.mValue | 下节选择的输入/replay tick |

工厂构造完整原生对象并管理真实 vtable；`ll::PayloadPacket` 公开继承 payload，字段公开可写。
没有直接调用 payload 构造函数、`$vftable`、手写修饰名、假 vtable、字节缓冲伪装或 reinterpret_cast 写布局。
通过现有虚入口 `player.sendNetworkPacket(*packet)` 定向发送给本人，不广播、不新增 LL 自定义包。
工厂失败记录 error 与 `explicitPacket=failed`，不在失败时偷偷走另一条同步路径。

发送前在同一调用栈再次检查 `isAlive && !isDead`、`mRemoved`、
ServerPlayer 的 `mIsPendingDisconnect`、当前维度与本次进入时维度相同、
不存在 `PlayerChangeDimensionRequestComponent`。服务端玩家由既有 `Level::fetchEntity` 解析；
短路拒绝 client-side 对象后才读取 ServerPlayer 字段，不持玩家/包指针跨 tick。
既有 sameHold/selectionGeneration 防止换维度、换生命和换枪后的旧 cycle 执行。
维度请求组件存在时，即使处于 ECSTransferComplete 仍保守跳过，直到请求移除。

紧邻发送前无条件重读 `getPosDelta()`，与刚写入的 float 向量逐分量比较。
若不一致记录独立 warn（不依赖诊断开关），仍发送本次已写入总速度。
未新建重试、延迟队列或再次相加，避免旧增量在新生命/维度重放。

## tick 来源及取舍

`recoilMotionTick(Player const&)` 在写速度和发送的同一上下文调用已开放的
`PlayerInputTick(player.getEntityContext())`，并只读 `ReplayStateComponent.mCurrentTick`。
无 SDK 依赖的 `gun::recoilmotion::selectTick` 集中处理来源选择：

| 条件 | 选择 | tickSource |
| --- | --- | --- |
| Replay 组件缺失 | 原生 typed 构造取得的值 | PlayerInputTick |
| 原生值与 Replay 当前 tick 相等 | 原生值 | PlayerInputTick |
| 两值不一致（含原生为 0、Replay 非零） | Replay 当前 tick | replayCurrentTick |

理由：官方目标版本协议说明要求玩家使用最近已处理 AuthInput tick，允许 0 但可能闪动。
0.4.48 实测相位没有 currentUpdate，而 Replay 当前 tick 可读且与样例输入时间轴一致。
优先使用原生 API；出现相位分歧时，Replay 是已有处理帧状态候选，优于接收队列或项目回调计数。
**原生 API 的真实函数体与本版运行时两值关系尚未实测**；条件回退是本版的防守选择，
不能把 2369/2369 的单个旧样例当本版已证明的 ACK 或已通过的 tick 语义。
诊断同时输出 nativeInputTick/replayCurrentTick/packetTick/tickSource，供实机对齐再调整小函数。
不加减 1；不用 Level tick、recoilPushTick、触发包 sent tick 或 lastReceivedAuthInputTick 替代。
0、最大 u64、组件缺失与两个方向的差异均有离线测试。

## 开关、诊断与避免双发

行为开关 `/tacz rdebug recoilmotionpacket 1|0`，进程内 atomic，默认 **1**，不持久化。
这是服务端行为开关，适用于 BDS 与单人集成服务器，和诊断完全独立。
设为 0 时保持 0.4.48 的 `lerpMotion + sendMotionPacketIfNeeded` 调用顺序与参数，
不构造显式包、不读取新 tick 来源；用于同环境 A/B。

开启路径跳过同一玩家的 `sendMotionPacketIfNeeded`，只保留 `lerpMotion`。
源码可证明每个 cycle 一次显式 send 调用，**不能离线证明 lerpMotion 不会导致引擎稍后自动补发**。
相同总速度是状态写入而非再次加增量，但晚到旧总速度仍可能回拉；必须验收完整窗口，不能只数同步调用栈。

诊断仍默认关闭：服务端 `/tacz rdebug recoilsync 1`，客户端 `/taczrecoil diag 1`。
显式包走已有 ServerPlayer 虚发送入口，安装既有 AmmoSyncSend 后应看到
`[recoil-sync-send] pktId=40`（行内另有 player 等字段），runtime 必须等于 ownerRuntime。
`[recoil-sync-call]` 扩展 `explicitPacket=sent|skipped|failed packetTick=… tickSource=…`
及 nativeInputTick/replayCurrentTick；sent 仅表示调用完成，不是客户端收到的回执。
发送点会先输出 ID40，之后 call 行输出 sent；按玩家、shot、runtime 与 tick 关联。
关闭行为开关时记录 skipped 和 absent，不会伪造一次显式发送。
旧窗口预算、summary、阳性对照、限速与客户端零位移心跳保持。

双发验收：每组重新启用诊断，单发后保持至少 5 秒且观察完整 400 tick 窗口及 summary。
排除其它受伤/爆炸等运动来源，核对同 runtime 的 ID40 在本发及后续 tick 合计只有 1 个，
motion 与即时写入值一致；连发组应每个合法 cycle 一个，总数等于实际推力次数。
库存阳性、suppressed=0、summaryDropped=0 均是有效取证前提。
若存在额外 ID40、旧总速度晚到、tick 偏离或客户端回拉，保留完整双端日志，不能宣称实机通过。
本任务不新增 hook、RVA、LL 符号或自定义网络包来掩盖未核实项。

## 离线验证与构建证据

双端 Windows x64 Release 构建链接通过；`MinecraftPackets::createPacket` 与
`PlayerInputTick(EntityContext const&)` 的新增 MCAPI 引用可用，无 LNK2019/LNK2001。
两端 `symbol_missing` 均 missing=0、weak=0。声明不含 LL_PLAT_C/LL_PLAT_S 限制；
这两个成员已开放，不需要也未向 LL 重复申请。未引入 MCNAPI 构造或 vftable 引用。
原始构建输出与 symbol_missing JSON 保存在工件 evidence。

纯函数覆盖发送资格、开关回退、tick 来源、float 写入读回比较；
总速度合成继续复用已测 `recoilPushMotion`，覆盖非零旧速度与连发叠加，
非 Player/乘员/趴下零强度没有包，生命/断线/换维度不发送。
最终显式 `xmake build -r -y tacz-tests` 并直接运行 EXE：
**653 用例 / 13,686,741 断言通过**，相对 649 / 13,686,158 增加 4 用例 / 583 断言。
最后源码 `src-server/server/Shooter.cpp` UTC `2026-11-08T05:38:13.6544728Z`，
测试 EXE UTC `2026-11-08T05:40:41.9712450Z`，严格较新；详见 evidence/timestamps.json。
`python scripts/check-packet-handlers.py`：22 包，0 缺失，0 错误。

```text
client DLL SHA256 0413E9D2120AE693A9E929EE254488A4E6817F05F3DDBD667BD3E47D0742D06C
server DLL SHA256 6AF7AEE3F78253B9071A123CA78DE952BC808A508A2594AB0FC51A3ACE955E2A
```

工件根 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-recoil-motion-artifacts`；
client/server 各自 `tacz/` 含 DLL、PDB、0.4.49 manifest、项目 behavior_packs/resource_packs。
先构建暂存 client，再构建暂存 server，最后恢复 client 配置；packs 逐文件 SHA256 与源码一致。
根 SHA256SUMS 覆盖交付文件，evidence 保留原始构建、链接、测试、时间戳、SDK 核对与 worktree 输出。
工作文件 CRLF / UTF-8 无 BOM；Git 按既有文本规则归一化提交。
没有复制官方参考资源到提交或工件，没有运行游戏/BDS。

## 用户验收步骤（尚未执行）

1. 用户自行在隔离测试环境准备双端 0.4.49，记录 DLL SHA256、MC/LL 版本、枪包、网络条件、
   创造/生存模式及地面。使用 M107 并装足弹药；诊断前站定至少 5 秒，不按移动键。
   BDS 保存控制台或 logs/console.txt，客户端保存其 latest.log，不只摘取成功片段。
2. 服务端 `/tacz rdebug recoilmotionpacket 1`、`/tacz rdebug recoilsync 1`，
   客户端本地 `/taczrecoil diag 1` 与 `/taczrecoil diag status`。
   可另开 `/tacz rdebug recoilpush 1` 对比旧日志。远端 BDS 命令不会开启客户端诊断。
3. 蓝冰上水平单发 3 次，每次至少间隔 5 秒并自然停稳。每发应平滑向后推走并滑行，
   单发后客户端 velocity 非零并随后续 tick 衰减，位置持续累计，累计位移约等于服务端位移，
   不要求含重力/摩擦/网络延迟的每个浮点采样完全一致；不能出现先推再被反向拉回、等待多发才突跳。
4. 每大组两端重新执行诊断 1 以刷新 revision/预算（16 次 push、400 tick 窗口）。
   蓝冰连续合法点射 3 组，每组 3 发，组间至少 5 秒；应逐发叠加，不出现一次双推。
   比较每 cycle 一个 ID40，motion 为总速度，packetRuntime=ownerRuntime，
   packetTick 与 nativeInputTick/replayCurrentTick 以及 auth 日志输入时间轴匹配。
5. 分别测空中水平单发（配对相同跳跃不射击基线）、蹲伏单发、普通完整方块单发，
   空中 .25、蹲伏 .025、普通 ground .05；均应平滑响应。低顶/墙碰撞与主动移动另作回归。
6. 原生趴下 M107 crawl=0 应正常开枪但无推力、无本 cycle motion 包；乘船/矿车不推乘员。
   真实游泳不误选 crawl。无弹/拒射/heat 失败、换枪、死亡复活、换维度、断线重进不得出现旧包/旧增量。
7. 在同样蓝冰条件设 `/tacz rdebug recoilmotionpacket 0`，两端重开诊断并重复单发，
   应复现 0.4.48 对照行为（旧 IfNeeded 路径、explicitPacket=skipped）；再设 1 重复确认恢复。
   对照组若未复现，也保留日志与环境，不能删去不符合预期的样本。
8. 核对每发完整窗口 ID40 只有一次且无稍后旧速度补发；连发包数与实际非零 push 数一致。
   summary 丢样为零，并结合客户端 velocity/pos 与服务端轨迹共同判断，单独 sent 或服务端速度非零不算通过。
   最后一发保留至少 5 秒心跳，需要到期 summary 时等窗口起点后至少 21 秒。
9. 再在单人世界重复蓝冰单发/连发、空中、蹲伏、普通方块、趴下和乘船及开关 A/B。
   单人不代替 BDS，BDS 不代替单人；记录不同延迟下的表现，尚未测的项目保持待验收。
10. 完成后关闭 `/tacz rdebug recoilsync 0`、`/taczrecoil diag 0` 和旧 recoilpush 诊断，
    恢复行为开关 1。提交双端完整日志、组号与视频/观察，不在有丢样时报告“只有一个包”。

风险仍包括原生 tick 的相位含义、Replay 回退与引擎回放顺序、客户端网络交付、
引擎绕现有发送 hook 的路径和稍后自动补发、换维度组件移除时机。
离线编译/测试无法替代上述实际游戏验收，本版没有运行或部署实例。
