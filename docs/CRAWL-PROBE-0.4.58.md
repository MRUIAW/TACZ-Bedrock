# 0.4.58：原生爬行只读诊断 crawlprobe

基线 `dev@1dee53e`，MC 1.26.60 / LeviLamina 26.60.3。实现依据为 [DESIGN-CRAWL-KEY](DESIGN-CRAWL-KEY.md) 第 5 节；本版只能取证原生转换，**C 键仍无行为，按 C 不会趴下**。开阔地通过客户端输入与服务端状态持续趴下仍未证明，不能从只读相关性外推注入输入或写 flag 的效果。

没有新增 native hook、RVA、LL 符号或游戏/自定义网络包，不写姿态、动作、flag、键状态或净空，不构造/发送诊断游戏包。既有 origin 参数、返回、调用次数与顺序保持；诊断锁均在 origin 之前释放或返回之后取得。没有部署、启停游戏/BDS、push、合并 dev 或访问用户存档。未复制官方参考资源。

## 开关与身份

| 位置 | 命令 | 效果 |
| --- | --- | --- |
| 服务端管理员/BDS 控制台 | `/tacz rdebug crawlprobe 1` | 开启服务端新 revision，下一次已有 tick 建身份 |
| 服务端 | `/tacz rdebug crawlprobe 0` | 汇总并关闭、清空样本 |
| 服务端 | `/tacz rdebug crawlprobe` | 回显开关、revision、world、玩家数、窗口、installed、丢样 |
| 客户端本地聊天栏 | `/taczcrawl diag 1` | 开启客户端新 revision，等待合法 client tick 建立独立身份 |
| 客户端 | `/taczcrawl diag 0` | 汇总并关闭、清空样本 |
| 客户端 | `/taczcrawl diag status` | 本地回显身份、安装情况与剩余窗口 |

两端开关默认 false、不持久化，重复 1 递增 revision 并重置样本与预算，不回放旧窗口；两端 revision 是各自的计数，开始测试前核对组号，不假定它们天然相等。单人也必须两端分别开，不通过网络远程打开。

客户端 scope 包含 shooter 的 world generation、exact client/actor/sender、subId、dimension、runtime、life、revision；输入组件地址只作身份比较，不通过保存的地址解引用。身份来自 client tick 的 local player，与 aim snapshot、持枪、gun display、sprint gate 无关，空手可用，不为观察修改 sprint gate。服务端 world generation 与 actor/runtime/dimension/life/subId 独立建立；sender 是 NetworkIdentifier 的 typed hash，另保存独立值副本并用 `equalsTypeData` 精确比较，hash 不单独授权身份。服务端没有 ClientInstance，`client=unavailable`。

死亡/重生、断线、换维度、退出世界、disable 或身份变化清空影子输入、快照、相邻采样，旧 life 不再输出。服务端复用既有死亡/复活/断线事件与 changeDimension hook 的观察点；客户端用 tick 的生命/维度及 frame 已有的生命/维度标量交叉失效。未新增生命周期 hook；若一次死亡与复活完全发生在全部已有采样之间，无法证明捕获该生命变化。退出世界走既有 clear。生命周期不补充本 revision 的额度。

## 相位与线程

| 相位 | 执行域和读取纪律 |
| --- | --- |
| server `pre-native-subTick` | `Shooter.cpp` 已有 ServerLevelTickEvent，先 beginTick 建立当次执行线程/tick，再逐玩家采样。核对当前线程一致后才读 ECS。它在原生 subTick 之前，不是已完成移动/ACK |
| server `received-pre-native` | 已有 ServerNetworkHandler AuthInput hook，原调用之前；复用原路径已读的 receiptTick，复制包值。先匹配最近 tick 的 exact actor/subId/network 值副本。只读包与诊断标量，不从包线程读取额外 ECS；`threadMatchesTick` 记录真实比较 |
| client `client-level-tick` | 由现有 ClientLevelTickEvent 给出 Level，重新取得当前 exact local client/player，核对 world/Level，再读 ECS。只把完整值快照交给 frame，不传 ECS 引用 |
| client `frame-tick-snapshot` | 现有 frame 已拿到玩家且尚未持枪门禁处；只比较身份与既有 life/dim 标量、读取完成 tick 快照。`snapshotCompletedTick` 是快照来源；frame 不按裸 Actor* 强读额外组件 |
| client `inputHandler-pre/post` | 已有回调参数中的 MoveInput/ActorDataFlag 可读；使用独立输入组件身份。post 用局部析构观察覆盖原有全部返回分支，原来每条分支的 origin 不变；不拿诊断锁跨 origin |
| client `raw-post-native` | 已有 raw hook 原调用刚返回后，读原参数。发生在既有 sprint raw 过滤之前，不改变过滤行为 |
| client `send-pre/post` | pre 在既有 AimSprintPacket 入口，post 沿 HitInput::sent 进入。只读 fully constructed AuthInput；pre 在既有 sprint 过滤之前，post 是原 send 返回后。sender/subId 必须匹配 tick 值身份 |

日志的 `thread` 是实际 C++ 线程 ID，不等于猜测线程角色。input/send 回调即使线程不同，也只读合法参数与已经复制的值；actions/request 在这些回调降级 unavailable，不通过 cached Actor* 追读。服务端 currentUpdate 只是该相位的组件值，可能不是本 tick 活跃处理的输入。

## 字段可读性验证结果

“真实可读”在此表示目标双端 Release 已编译链接，不等于本轮有实机阳性。optional 组件逐个查询，`Component=absent` 与字段 `false` 分开；缺值统一 `unavailable`。以下来源均未写入。

| 字段 | 结果/来源 | 退路与边界 |
| --- | --- | --- |
| world/life/dim/runtime/revision | 双端真实可读：独立 scope、getDimensionId/getRuntimeID；世界 generation 独立 | 两端 world/life/revision 不直接互相等同 |
| actor/client/sender/subId | client tick 真实可读；server typed UserEntityIdentifier/NetworkIdentifier 真实可读 | server client unavailable；没有 identity 的服务器玩家 subId=-1，收包不能匹配 |
| 27 位 raw/current、11 位 move flags | client inputHandler pre/post 与 raw 后参数真实可读 | 没有 CrawlDown/40/41，也没有独立 raw swim；对应 start/stop/rawSwim unavailable，不能把 40 写进 27 位 |
| raw sneak/sprint/jump 与 moveSneaking/Sprinting/Jumping | 参数位集真实可读；同时保留全部原始字符串 | 不把 raw 输入值当已执行姿态 |
| AuthInput start/stop 40/41 | client send pre/post、server receive 真实可读 | 不依赖 AuthInputRing；本诊断镜像独立有界，无包构造/复制发送 |
| AuthInput swim 29/30、sneak 8/9/27/28、sprint 4/20/25/26、jump 3/6/31 | 双端包参数真实可读，另存完整 66 位 authBits | inputHandler 无 AuthInput，所以这些包字段 unavailable |
| packetInputTick/pos/delta/inputMode/subId | 包参数真实可读，delta 是包报告的速度/位移状态原值 | 不是自行推算相邻位置差；send 不证明交付 |
| receiptTick | server 原 hook 已读的 Level tick 标量，真实可读 | 不是输入消费 tick；与 clientTick 分列 |
| serverTick/clientCompletedTick | server Level current tick / 原 client completed 计数真实可读 | 两种计数轴绝不互相替代 |
| currentUpdateTick/currentStart/currentStop | server tryGetComponent<ServerPlayerCurrentMovementComponent> 真实可读 | 缺组件 unavailable；不是 ACK，不证明本 tick 活跃；client 不使用此服务端组件 |
| replayTick | 双端 tryGetComponent<ReplayStateComponent> 真实可读 | 只复制 mCurrentTick；无组件 unavailable，不解引用 history/policy |
| getStatusFlag(Crawling)/isCrawling | 双端 tick 真实可读 | isCrawling 内部也是同一 flag，不是两份独立证据 |
| swim/sneak/sprint/glide/sleep/onGround/乘员 | 双端 tick getter 真实可读；乘员= getVehicle()!=nullptr | 没有猜任何 getter thunk/decorated name |
| raw ActorDataFlagComponent.mValue | 双端 tick 和 client input 参数真实可读，输出 131 位 | 缺组件 unavailable；用位集的正常 typed test |
| poseSource/gunNativeCrawl/horizontal | `poseSource=nativeFlags`，derived=`crawl&&!swim`；horizontal 用 hasComponent 查询 | 无通用 pose getter；不把 PositionMode/PoseIndex 冒称 SWIMMING pose；空 marker 用 tryGetComponent 无法编译，hasComponent 仅检查存在 |
| mUnblockedToStand/Sneak/Crawl | 双端 tick tryGetComponent<PlayerInputRequestComponent> 真实可读 | absent 与 false 分开；input/send 不跨线程追读，unavailable |
| breathingInLiquid/riding | 同上真实可读 | 不通过水/乘骑状态倒推净空 |
| AABB min/max/height、mBBDim | 双端 tick 真实可读，height=max.y-min.y | shape absent 时所有几何量 unavailable；不设置尺寸 |
| getBoundingBoxSize | SynchedActorDataAccess MCAPI 双端真实可链接 | 仅 getter；未调用任何 setter |
| getPosition/getPosDelta/getEyePos/getHeadPos | 双端 tick 真实可读/链接 | eye/head 分列，不用 Java .4 规则伪造测量 |
| eyeFromAabbMin | 双端真实读取的 eye.y-aabb.min.y | 不用 actor position 代替 AABB 基点 |
| Offsets mHeightOffset/mEyeOffset | 双端 tick tryGetComponent 真实可读 | mEyeOffset 是 Vec3；absent 为 unavailable |
| actionsRaw、candidateStart32/Stop33 | 双端 tick tryGetComponent<PlayerActionComponent> 真实可读，39 位原串与候选位 | 不调用 readIntoComponent/setFromComponent；标出 actionPhase。零记 notObservedAtSample，不能证明整个 tick 无动作；input/send 回调线程不允许额外 ECS 读取，unavailable |
| SetActorData runtime/tick/items/flags/CollisionBox | **降级 unavailable：未实现可选 S→C 发送观察分支** | 不增加 AmmoSyncSend crawl owner，不新增 client receive hook，不额外发包。拒绝/阻止 Stop 的 metadata 判据本版没有阳性来源 |

首次构建发现 brstd::bitset 不提供 to_string，改为 typed test 逐位生成字符串；horizontal 空 tag 用 hasComponent。均是编译错误，不是链接错误。双端已用到的 getter 未出现 LNK2019/LNK2001，没有需向 LL 申请的符号；不生成虚构 link-errors.txt 或申请名。

## 预算与日志

- 每次 1 最多接纳 64 个玩家；server 从下一次已有 tick 起 `[0,399]`，client 最多 `[0,3999]` 个 frame。换 life/world 不延长本 revision 窗口；到期仍显示 enabled/expired，必须再 1 才重开。
- 每玩家每 revision packet/input 合计最多 1024 条；server 普通状态每 server tick 最多一条；client 状态按变化及每 4 帧心跳，只输出每 completed tick 一条。input/packet 按位变化及每 4 completed/server tick 心跳，40/41 等转换优先，包值先镜像再决定输出。
- **进程全局最多 128 行/秒**，包括单人 client 与 integrated server、summary/control/status。普通样本在 96 行停止，余下 32 行保留给转换/汇总。重复开关不重置进程限速；超过限制的样本/summary 只计丢失，不回放旧样本。
- 汇总 attempted/emitted/suppressed/dropped，server 另有 globalDropped（未建身份或玩家上限）与 summaryDropped；组件 present/absent、installed/identityMatch、phase/thread/revision 全部显式。限速导致 summary 本身缺失时 status 可查 summaryDropped，脚本把无双端 summary 的窗口判不完整，重新开组重测。
- 退出/死亡/换维度/关闭/到期输出 summary，关闭后每个观察入口先 relaxed atomic false 早退，不读组件、不加锁、不分配。命令显式切换与安装通知允许做必要状态管理，不冒称绝对零分支开销。

每条输入/状态/汇总都带以下公共字段（缺值写 unavailable）：

```text
side phase world life dim runtime subId revision sequence localMonotonicMs
serverTick clientCompletedTick packetInputTick currentUpdateTick replayTick
actor client sender thread identityMatch installed
```

三个前缀为 `[crawl-probe-input]`、`[crawl-probe-state]`、`[crawl-probe-summary]`，全部 key=value、单行，无空白的值。sequence 在同端进程单调递增；localMonotonicMs 使用本机 steady_clock，**不可跨进程相减**。server state 的 packetInputTick 明确来源 currentUpdate；client state 来源快照建立时的 lastSentAtSnapshot，只作邻近相关，不能称为该状态确切的模拟输入或 ACK。

以下为缩短后的格式示意，不是实机日志：

```text
[crawl-probe-input] side=client phase=send-pre world=1 life=1 dim=0 runtime=55 subId=0 revision=1 sequence=9 localMonotonicMs=500 serverTick=unavailable clientCompletedTick=3 packetInputTick=102 currentUpdateTick=unavailable replayTick=unavailable start=true stop=false swimStart=false swimStop=false
[crawl-probe-state] side=server phase=pre-native-subTick world=1 life=1 dim=0 runtime=55 subId=0 revision=1 sequence=20 localMonotonicMs=800 serverTick=40 clientCompletedTick=unavailable packetInputTick=102 currentUpdateTick=102 replayTick=102 poseSource=nativeFlags crawl=true swim=false sneak=false unblockedStand=false unblockedSneak=false unblockedCrawl=true aabbHeight=0.600000 eyeFromAabbMin=0.400000 actionsRaw=000000000000000000000000000000000000000
[crawl-probe-summary] side=server phase=summary world=1 life=1 dim=0 runtime=55 subId=0 revision=1 sequence=30 localMonotonicMs=900 serverTick=50 clientCompletedTick=unavailable packetInputTick=unavailable currentUpdateTick=unavailable replayTick=unavailable reason=toggle attempted=20 emitted=20 suppressed=0 dropped=0
```

## 汇总与候选判读表

```text
python scripts/summarize-crawl-probe.py "<BDS>/logs/console.txt" "<客户端>/logs/latest.log" --context 4
```

脚本只读 UTF-8/可带 BOM 的双端日志，剥 ANSI。按 revision/runtime 分组，以各端 sequence 保留相位顺序，以 packetInputTick 列出转换前后 ±4 input ticks；serverTick/clientCompletedTick/replayTick 不替代 input tick。world/life/dim/subId 在每端必须只有一个 scope，否则拒绝拼接。两端 revision 值不同时，应按实测组号分别提取对应窗口并核对，不能自动把不同组相配；runtime 也必须一致。日志重启后 revision/runtime 可能复用，先拆日志。

每个转换展示 start/stop、server crawl/swim/sneak、净空三元组、AABB/眼高和 actions。任一缺样、suppressed/dropped 非零、缺 summary、summary 的 attempted/emitted/suppressed/dropped 不可读、身份变化或 malformed 行都会降为不完整。“预测/请求/确认”候选必须有完整窗口，客户端 send-post 与服务端 received-pre-native 的 start 使用同一 packetInputTick，且服务端低姿态的 currentUpdate 采样 tick 不早于请求；只有 send-pre 不足。`complete=True` 仅表示该脚本的结构检查通过，不保证所有引擎通路/瞬态动作都被观察。

| 日志现象 | 候选标签/支持的判断 | 不能得出的结论 |
| --- | --- | --- |
| 客户端低姿态/Start 与服务端同 input tick 后 crawl | prediction-request-confirmation：预测/上报/确认链相关 | 不证明 start 单独足够，不排除服务器独立空间重算 |
| start 后 server 不 crawl/不缩 AABB 且本人 metadata false | request-refusal：该样本拒绝候选；**本版缺 metadata** | 不归因为空间足够；不能证明开阔地所有样本必拒绝 |
| 服务端转换而完整收到/currentUpdate 无 start | server-recompute：服务器重算候选 | 先排遗漏/其他动作/初始同步/上一 tick，不能断言不使用 AuthInput |
| start 后允许 stand、stop 后起身 | automatic-stand：自动起身可能妨碍主动保持 | 不排除所有无新 hook 方案，不能直接加 doIntentTick |
| stop 到达、净空不够、仍 crawl 且本人 metadata true | blocked-stop：物理安全拒绝候选；**本版缺 metadata** | 不允许为松 C 强清 flag/撑大 AABB |
| crawl flag 转换但 AABB/眼位不变，或所有者预测异常 | geometry-prediction-gap：尺寸/预测不完整候选 | 采样相位也可能造成相关，sent/动画不能算物理通过 |
| 包有 40/41、tick actions 始终零 | transient-actions-unobserved：瞬态动作可能在别的相位 | 不得写无 action 路径；若必须定位须另批只读 hook |
| 无 start/stop 或无原生转换/有效阳性 | insufficient-positive-control：试验无效或覆盖不足 | 不判 SDK/原生不可用，先修身份/步骤/预算 |

脚本只给“支持/不能证明”的候选标签，多个可以共存。未实现 metadata 时绝不从 flags/几何反推一个伪造的 SetActorData 拒绝。本次没有为了阳性额外发送包，也未申请 doIntentTick。

## 用户实机步骤（待执行）

1. 用户自行在独立测试环境加载同版 client/server，记录 DLL SHA256、MC/LL 版本、网络模式/延迟、枪包、组号和录屏。单人与远端 BDS 分开，保留完整 BDS `logs/console.txt`、客户端 `logs/latest.log`。本任务未部署/启停实例。
2. 两端分别 `/tacz rdebug crawlprobe 1`、`/taczcrawl diag 1`；用无参数 server 命令和 client status 确认 enabled、installed、runtime/life/world、revision 与窗口。等下一次 tick 建身份后再开始，首个身份建立前的包可能记 globalDropped，丢样组重测。
3. 空手开阔地静止 5 秒、走动、按下/松开潜行、跳跃各一次，作为非 crawl 阳性。**本版 C 没有行为，不期待按 C 趴下**。观察正常输入包与站立/潜行/跳跃尺寸；不要把无 crawl 当观察失败。
4. 准备地板到顶净空**恰 1 格**的短通道与开阔出口。使用已经能成功的原生压低方式进入，例如活板门压下，或游泳进入后出水留在低顶；记录方块、实际净空和按法。每次稳定趴下至少 2 秒，再爬向出口，分别出口停住/继续走。空手至少 3 次、持枪至少 3 次。400 server tick 约 20 秒，任一子组接近窗口末尾就两端重复 1。
5. 每大组两端重复开启 1 新 revision。洞口另分“只前进”“潜行前进”“前进+跳跃”三组，成功/失败都保留。不得预设哪一种必成功，也不把游泳状态持续当 native crawl 阳性，不把 0.6 AABB 高度当触发净空阈值。
6. 水陆组两端重开：在真实水中前进+冲刺游泳，到陆上低顶再退回水中，记录 crawl/swim 共存与退出。不要伪造水或调用 startSwimming。
7. 潜行对照组两端重开：进出 1.5 格潜行空间，比较 sneak、净空、AABB 与眼高，确认与 crawl 不同。低顶中松潜行/尝试跳跃、开阔地跳跃、切空手/合法枪/can_crawl=false 枪可以附加；不改变原生动作。乘船/睡眠/滑翔只作额外原生对照。
8. 每组 status 检查预算和 dropped/suppressed；输出不完整就减少玩家/操作并新 revision 重测，不据缺行做阴性结论。双端 revision 不同要记录对应组号，不能跨 scope 拼窗口。
9. 结束服务端 `/tacz rdebug crawlprobe 0`、客户端 `/taczcrawl diag 0`，确认关闭并保留从开启前到关闭后的全部日志。运行上述汇总脚本，附原日志、组号/按法/净空、视频与 DLL hash。按 packet input tick 比较各相位，不按跨进程 steady_clock 差值判断因果。
10. 只读证据不足时先报告缺口。doIntentTick、写动作/flag、注入 40/41 或自定义意图包均须用户另批，本版不自行升级探针。

## 离线验证与工件

2026-11-09 完成离线验证，原始输出保存在 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-probe-artifacts/evidence`。worktree 从 dev@1dee53e 创建；路径已用 git worktree list 核对，未落入 F:/home：

```text
F:/MyProject/Minecraft/TaCZ-Bedrock                                1dee53e [dev]
C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-probe       1dee53e [feat-crawl-probe]
```

| 验证 | 真实结果 |
| --- | --- |
| 显式 `xmake build -r -y tacz-tests` 后直接执行 EXE | **714 用例 / 13,837,592 断言通过**，0 失败、0 跳过；基线 707 / 13,836,291，增加 7 / 1,301 |
| 诊断 C++ 测试 | atomic 关闭 mock/计数器零读组件/锁/分配，revision 重置、400/4000 边界、128 限速与优先额度、1024 行、tick 去重、死亡/维度/世界 scope 失效、unavailable、转换与心跳、计数恒等式 |
| Python 全量 | 13 用例通过（crawlprobe 9 + 既有 task 4）；ANSI/公共字段/对齐、unavailable、scope/revision/runtime、缺样/缺 summary/缺计数、8 行判据、typed owner metadata、生产观察入口 atomic 首行静态核对、客户端 send-post 与服务端同 tick start 匹配 |
| 最后 C++ 源码 UTC | `src-server/server/HitInput.cpp`，`2026-11-09T15:14:46.8668333Z` |
| 重建测试 EXE UTC | `2026-11-09T15:16:53.7755312Z`，严格晚于所有 C++ 源码/头文件 |
| packet handler audit | 22 包，0 缺失 required receiving handler，0 错误；没有新增网络包 |
| client / server Windows x64 Release | 均构建链接成功，**missing=0 / weak=0**；未发生真实缺失链接符号 |
| 工件/版本/项目资源 | 两端 manifest=0.4.58 且 platform 正确；各 25 个 BP/RP 文件与项目 packs 逐个 SHA256 一致 |
| hook/protocol 差异核对 | 只扩展已有回调；AuthInputRing 与 net 文件无差异；没有 setter、包工厂或新增 hook 宏 |
| 行尾/编码 | 变更文本 CRLF、UTF-8 无 BOM；git diff --check 通过 |
| 主树/禁区 | 主树保持干净，dev HEAD 仍 1dee53e；未部署、启停、push、合并或访问用户存档 |

DLL SHA256：

```text
client 2F9654977F6944C807D08B205771A0BAC9EC958949DE15A683E39BE63D19E4F1
server 5BF71E3918085AB40FD95EADCE67729BC2BE3033ACD4B93995D3CFA5BBAE3A4A
```

先 client 构建并复制，再 server 构建并复制，最后已回 client 配置。工件包含两端 `tacz/` 的 DLL/PDB/manifest、项目 BP/RP、汇总脚本、本文与 SHA256SUMS；不含参考官方资源。evidence 保存最终/首轮构建、双端 symbol_missing、完整 C++/Python 测试、包审计、时间戳、实际 worktree 列表与资源验证。单提交目标为 `feat: add read-only crawl probe diagnostics (0.4.58)`，提交号见工件 evidence/commit.txt。

仍未核实：当前二进制成功进入的确切按法、动作生成与包位时序、currentUpdate 活跃相位、客户端 tick snapshot 与实际预测输入的关系、开阔地注入能否被接受/持续保持、所有者/旁观者同步及高延迟回放。本轮 getter 可链接不能代替这些实机证据。
