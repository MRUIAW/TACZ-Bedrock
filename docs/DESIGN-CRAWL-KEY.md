# C 键主动趴下：Bedrock 可行性与只读取证设计

**结论【设计建议 / 待实机】：可以研究，但目前不能交付“任意开阔地按 C、空手也能保持趴下”。优先批准一次不新增 hook、不新增网络包的只读诊断；尚未证明现有入口不够，因此现在不申请新增 hook。** 原生协议已有 Start/StopCrawling、服务端接受/拒绝和碰撞箱同步；现有发送 hook 的原版 AuthInput 可写，但现有原始输入结构没有 Crawl 按键位。新发现的已开放 `SynchedActorDataAccess::setActorFlag` 是 flag setter，并非已证明的完整 crawl setter。先查清原生动作生成、校验、起身和尺寸更新，再选择受控行为探针。证据：`src-client/client/gameplay/ClientAim.cpp:160–230`；`S/input/MoveInputState.h:12–46`；`S/world/actor/provider/SynchedActorDataAccess.h:18–34`；`P/json/PlayerActionType.json:59,71`。

**分级【设计建议】：a 的“原始输入直接置位 40/41”不成立，原版包/动作入口有条件可行、待验证；b 只能复用原生低顶/水陆转换，不能满足任意位置主动保持；c 的 flag 写入有 typed 入口，但手工拼完整姿态不建议直接产品化；d 需要批准新包且仍缺可靠姿态执行器；e 只在现有观察点确实不足时申请最小只读 hook。** 本轮只新增本文，不实现诊断、不改运行代码/版本/ROADMAP/CHANGELOG，不添加 hook/RVA/LL 符号/包，不构建、部署或启停游戏/BDS，不 push、合并 dev 或访问 hi3/用户存档。

## 1. 固定基线、证据等级与引用

【项目现状】主树 `F:/MyProject/Minecraft/TaCZ-Bedrock`，`dev@be840b144236ef5f365a29c88503d867463ff88e`（0.4.49 验收记录）。文档分支 `design-crawl-key` 从该 dev 创建，worktree 为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/design-crawl-key`。创建后 `git worktree list` 的相关实际输出如下，其余已存在 worktree 未操作：

```text
F:/MyProject/Minecraft/TaCZ-Bedrock                                be840b1 [dev]
C:/Users/MRUIAW/AppData/Local/Temp/opencode/design-crawl-key       be840b1 [design-crawl-key]
```

【项目现状】只读 Java 参考 HEAD 为 `618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`。以下引用均为本轮读取的固定文件及 1 起始行号，不引用工作区后续并行变更。

【项目现状】已先读取原设计第 4 节与第 6.2 节（`docs/DESIGN-1.2.0-STAGE4-REMAINING.md:160–208,268–294`）、两份 crawl 消费文档、`docs/VALIDATION.md:23–36` 及 0.4.49 运动包说明；本设计保留原先“先原生输入、后条件审批 hook”的边界，并补充 provider setter 与目标版本官方协议证据，不将旧设计建议当作已获批准。

| 前缀 / 等级 | 含义 |
| --- | --- |
| `J/` | 主树 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/` |
| `S/` | `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include/mc/`，客户端安装 SDK |
| `SS/` | 同版本服务端包目录 `82fcbbb50d8d4c1db9747f6043bc696b/include/mc/` |
| `P/` | Mojang `bedrock-protocol-docs` 的 `v1.26.60`，本轮读取的 ref SHA `0879ab5c4c70be1bd520e32a8c49ea4a155616d6` |
| 源码确定 | 实际读取的 Java/项目实现，或明确标为“官方协议说明”的上游文档；后者不等于已读引擎函数体 |
| SDK 声明 | 类型、布局字段、MCAPI/MCNAPI/平台标记；不保证链接、执行顺序或运行效果 |
| 项目现状 | 固定提交中的实现、验收汇总或历史诊断覆盖；不冒称本轮重新实测 |
| 设计建议 | 拟议流程、策略、估算或候选；不是批准 |
| 待实机 | 本地预测、服务端接受、尺寸/眼高联动、延迟与回放等未核实行为 |

【源码确定（官方协议说明）】官方来源可按以下 URL 与文件行号复查；只提交分析，不复制官方 JSON/资源。`P` 内 JSON 的元数据写 `1.26.60-beta.0 / protocol 2225`（如 `P/json/PlayerActionType.json:5–7`），故只作目标版本 ref 的协议契约参考，不把它当作当前安装二进制的实现证明。

| 来源 | URL / 引用定位 |
| --- | --- |
| 固定协议 ref | `https://github.com/Mojang/bedrock-protocol-docs/tree/0879ab5c4c70be1bd520e32a8c49ea4a155616d6` |
| Crawl 接受/拒绝 | `https://raw.githubusercontent.com/Mojang/bedrock-protocol-docs/v1.26.60/json/PlayerActionType.json`，`P/:59,71`；后文统一写完整 `P/json/PlayerActionType.json` |
| 输入位号 | `https://raw.githubusercontent.com/Mojang/bedrock-protocol-docs/v1.26.60/json/PlayerAuthInputData.json`，枚举名 `:49–50` 与对应 binary value `:115–116` |
| 预测与回放 | `https://raw.githubusercontent.com/Mojang/bedrock-protocol-docs/v1.26.60/additional_docs/PlayerMovementOverview.md`，`:10–12,19–37,62–79,85–95` |
| 原生 crawl 初始机制 | `https://www.minecraft.net/en-us/article/1-20-10-update-available-bedrock`，2023-07-11，EXPERIMENTAL FEATURES → Crawling；网页无稳定源码行号，以该节定位 |
| 原生 crawl 正式启用 | `https://www.minecraft.net/en-us/article/minecraft-1-20-30-update-now-available-bedrock`，2023-09-19，NEW FEATURES → Crawling |

【SDK 声明】已对 S/SS 的 `SneakTriggerSystem.h`、`ValidateClientPlayerActionSystem.h`、`UpdateBoundingBox.h`、`PlayerInputRequestComponent.h`、`PlayerAuthInputPacketPayload.h`、`SetActorDataPacketPayload.h`、`SynchedActorDataAccess.h`、`PlayerActionComponent.h`、`ServerPlayerInputSystem.h` 比较文件 SHA256，均相同。其未标单端的声明仍需双端真实构建/链接确认；本轮没有链接探针和可申请的缺失符号。纪律见 `docs/VALIDATION.md:30–36`。

## 2. Java C 键的准确目标

【源码确定】默认 C；HoldToCrawl=true、EnableCrawl=true、EnableCrawlWithoutGun=true。键盘事件与每次 END tick 的 hold 重读共同驱动；toggle 只在按下切换。hold 不允许时要退出，松键不能被冷却吞掉。来源：`J/client/input/CrawlKey.java:25–30,46–84`；`J/config/client/KeyConfig.java:17`；`J/config/sync/SyncConfig.java:110–113`。

【源码确定】本地进入后冷却 10 tick，只在未爬行、冷却结束且 canCrawl 通过时进入；退出分支先执行，不受冷却、切枪、离地阻挡。只在状态变更时写 forcedPose=SWIMMING / 清理自己的 forcedPose，并发 bool；每 tick 若被其他姿态覆盖或资格消失就退出，绝非不断抢写 pose。来源：`J/client/gameplay/LocalPlayerCrawl.java:16,25–54,78–87`。

【源码确定】双端拒绝死亡/旁观/乘员、jumping/真正游泳/离地、睡眠/滑翔/自旋；持枪检查 can_crawl 与 common index，本地另检查 client index；非枪主手由 EnableCrawlWithoutGun 控制。服务端读当前实际主手，不要求曾经 draw 过枪；只在状态变化写 pose。C→S handler 入服务器线程后重新校验。来源：`J/client/gameplay/LocalPlayerCrawl.java:31–38,60–75`；`J/entity/shooter/LivingEntityCrawl.java:20–65`；`J/network/message/ClientMessagePlayerCrawl.java:25–35`。

【源码确定 / 设计建议】不能把“切枪总退出”或“趴下与 ADS/换弹/拉栓全部互斥”写成 Java 规则：canCrawl 没有这些统一禁令，切枪后是按新主手资格重新判定。空手与合法枪之间切换可继续符合资格；Bedrock 若额外打断动作须明示产品差异。来源同上 `canCrawl`；与现有消费者关系见第 7 节。

## 3. 原生爬行触发链：已经知道什么

### 3.1 玩家操作与客户端预测

【源码确定（官方机制说明）】官方 1.20.10 Crawling 节描述在 1 格高空间内进入爬行、离开后自动站起或潜行、进入水里切到游泳及反向转换；1.20.30 Crawling 节宣布移除实验开关并修复部分服务端触发情形。这里的“1 格”是环境净空示例，不能混同玩家实际碰撞箱高度。

【源码确定（官方协议说明）】`P/json/PlayerActionType.json:59` 明确 StartCrawling 是客户端站立时认为空间不够而发送，对应 AuthInput bit 40；服务端预期回 SetActorData 的碰撞箱更新，并以 Crawling=true 接受或 false 拒绝。`:71` 的 StopCrawling 是原来趴着、客户端认为可以起身时发送，对应 bit 41；接受为 false，拒绝仍 true。因此它是客户端对空间/状态转换的预测请求，并非原始 C 键，也非“服务器只看碰撞、客户端完全不报告”。

【源码确定（官方协议说明） / 待实机】一般协议在客户端模拟之后上报输入、预测位置和 tick，服务端据输入模拟并可纠正回放（`P/additional_docs/PlayerMovementOverview.md:10–12`；`P/json/PlayerAuthInputPacketPayload.json:114–121`）。这支持“本地空间判断/预测 → 动作/输入包 → 服务端再判定”的模型；未证明本二进制 crawl flag 在包构造前哪个具体函数里置位、与 AABB 写入孰先，也未证明服务端逐位盲接 40/41。

【待实机】“面对 1 格洞前进就一定自动进入”“必须前进+跳跃”“必须低于 0.6 格才触发”均无本轮充分证据。低顶由活板门压入、游泳进入后出水保持低顶，是可安排的原生样本；面向洞口前进、潜行前进、跳跃前进应分组记录成功/失败，不能预写唯一按法。0.6/0.625 的碰撞高度资料也不能直接当触发阈值；本版本以 AABB 实测为准。参考：上述官方说明；`S/entity/components/PlayerInputRequestComponent.h:19–23`。

【设计建议 / 待实机】目前证据支持原版主要是避碰和水陆姿态转换，没有证明存在开阔地按独立键保持 crawl 的原版功能。Java 的 C 键属于额外主动姿态控制；这不等于 Bedrock 必须重造动画/碰撞系统，只说明必须证明能持续控制原生转换与预测。切勿仅凭枚举名宣称任意位置已经可用。

### 3.2 SDK 可见的服务端路径

| 证据等级 / 声明与位置 | 能确定的边界 |
| --- | --- |
| SDK 声明：`S/network/ServerNetworkHandler.h:512,1013`，`void handle(NetworkIdentifier const&, PlayerAuthInputPacket const&)`；`$handle` 为 MCAPI | 原版 AuthInput 接收入口；项目已 hook，见 `src-server/server/HitInput.cpp:45–75` |
| SDK 声明：`S/entity/components/ServerPlayerMovementComponent.h:22–27,44–46` | authority、队列，以及 MCNAPI `addPlayerAuthInputPacket(PlayerAuthInputPacket&&)` / `(PlayerAuthInputPacketPayload&&, SubClientId)`；无函数体 |
| SDK 声明：`S/entity/components/MovementPackets.h:18`；`ServerPlayerCurrentMovementComponent.h:14–18` | 队列元素含 optional AuthInput，当前组件含完整 mCurrentUpdate 与 mShouldCorrectForSneaking |
| SDK 声明：`S/entity/systems/ServerPlayerInputSystem.h:23–30` | MCNAPI `_tickPlayerMovement(StrictEntityContext&, ServerPlayerMovementComponent&, EntityModifier<ServerPlayerCurrentMovementComponent, ServerPlayerInventoryTransactionComponent, ServerPlayerInteractComponent> const&)` |
| SDK 声明：`S/network/packet/PlayerAuthInputPacketPayload.h:133–136` | MCNAPI `PlayerActionComponent readIntoComponent() const`，客户端另有 `void setFromComponent(PlayerActionComponent&)`；提示动作与包有转换边界，但未证明具体 bit 映射实现 |
| SDK 声明：`S/entity/components/PlayerActionComponent.h:20`；`S/network/packet/PlayerActionType.h:39–46` | 动作为 bitset<39>；Start/StopCrawling 枚举 32/33。可记录整串，并将按 32/33 解码标为待核实映射；不存在 typed addCrawl helper |
| SDK 声明：`S/entity/systems/sneak_trigger_system/SneakTriggerSystem.h:26–36` | doIntentTick 读取 moveInput/inputRequest/actorData，写 actions；确切两端调用顺序未证 |
| SDK 声明：同目录 `DetermineStatusArgs.h:23–30`、`PlayerStatusTransitions.h:11–13` | 带 mIsCrawlingEnabled、是否在水中/乘骑，产物结构有 optional 新 sneak/crawl/swim；未找到生成此结构的 typed 函数声明 |
| SDK 声明：`S/entity/systems/ValidateClientPlayerActionSystem.h:25–34` | comparePlayerActionComponent 同时读 serverPlayerAction、currentMovement，并有 dirty flags/attributes/send modifier；存在校验边界，不能当作已知 crawl 拒绝条件 |
| SDK 声明：`S/entity/systems/update_bounding_box/UpdateBoundingBox.h:64–82` | 尺寸转换读 flags 与 optional horizontal pose，再联动请求、AABB、actor bounding data、dirty flags、depenetration；不是单个 flag 字段 |

【设计建议 / 待实机】待验证的逻辑图是：客户端输入/空间探测 → SneakTrigger 生成动作 → 本地姿态与尺寸预测、动作进入 AuthInput → server handle/队列/currentUpdate → 服务端同类空间判断与动作比较/执行 → ActorFlags + 尺寸/偏移更新 → SetActorData 接受/拒绝 → 所有者回放。箭头表示研究模型，并非从头文件确定的调用图；服务端可能并行推导动作，不能武断写成“readIntoComponent 之后无条件执行 StartCrawling”。证据为上表及 `P/json/PlayerActionType.json:59,71`。

【SDK 声明】`UpdateServerPlayerInputSystem.h:5`、`ServerPlayerMovementSystem.h:5`、`ProcessPlayerActionPacketSystem.h:5` 只有空壳，不能据名字构造函数签名或申请 hook。全 `S/` 搜索 Crawl 只找到输入位、动作枚举、转换字段、开启字段、净空字段、isCrawling 和 ActorFlags；未找到 `setCrawling/startCrawling/stopCrawling`、`Player::setPose`、`ActorPoseComponent`、`ActorDimensions`。这是本 SDK 搜索范围的否定结果，不证明引擎内部没有实现。

### 3.3 项目已验收与旧日志覆盖

【项目现状】0.4.43 原生消费者已在 0.4.44 修复连接后的 BDS 环境验收：动画、LIE、镜头倍率、游泳不误判及普通动作回归通过；0.4.47 pitch 也有验收汇总。证据是固定 HEAD 的 `docs/ROADMAP.md:123–125,298–299`。单版文档 `docs/CRAWL-NATIVE-0.4.43.md:3,49–61`、`docs/CRAWL-PITCH-0.4.47.md:3,84–91` 仍保留当时待验文字；本文引用其设计/步骤，不把旧待验文字覆盖后来验收，也不修改这两份文件。

【项目现状 / 待实机】已有记录能确认原生低顶趴下消费者正常、游泳区分正常；不能恢复精确进入按法、退出延迟、共存帧、服务端拒绝分支。`CRAWL-NATIVE:57` 只给“1 格高通道由原生机制穿过”的步骤；验收汇总没有完整双端姿态输入时间线。不得编造一次已有 C 键或空手主动进入试验。

【源码确定 / 项目现状】0.4.48 recoilsync **没有直接记录 isCrawling**：服务端 auth 行只含位置、速度、authority/replay/tick（`src-server/server/RecoilSync.cpp:140–168`），客户端只含位置/速度/位移、lastSentTick/onGround（`src-client/client/RecoilSync.cpp:56–74`）；AuthInput 观察仅传 tick。旧 recoilpush 的 type=crawl 是规则分类，不是 raw flags 时间线；非零推力才武装窗口，M107 crawl=0 时通常没有该窗口（`src-server/server/Shooter.cpp:462–475`；`docs/RECOIL-SYNC-DIAG-0.4.48.md:36–44`）。

【项目现状】仓库可读历史摘要 `docs/RECOIL-MOTION-PACKET-0.4.49.md:11–21` 记 0.4.48 的 21 次推力取证，但没有 crawl flag；更早 `docs/DESIGN-RECOIL-PUSH-SYNC.md:86` 的 ground=40/air=8/sneak=1/crawl=0 属另一份较早日志，不能混作 0.4.48 的计数。本轮未访问游戏日志目录或用户存档，不能据“没有这个字段”推断玩家当时未爬行。

## 4. a–e 候选路径逐项评估

### a. 复用现有客户端输入与原版 AuthInput

【SDK 声明 / 源码确定】现有 typed hook 为 `ClientInputUpdateSystem::inputHandlerUpdatePlayerState(..., MoveInputComponent&, ...)` 与 `extractRawHIDInput(..., MoveInputComponent const&, ..., RawMoveInputComponent&, ...)`，SDK 均 MCAPI（`S/client/entity/systems/ClientInputUpdateSystem.h:41–58`），项目已装并通过 static_assert（`src-client/client/gameplay/ClientAim.cpp:160–209`）。前者 input 可写；后者 input const、raw 可写；synchedActorData 均 const，不能 cast-away-const 改。

【SDK 声明】MoveInputComponent 自身为 11 位，仅 sneak/sprint/jump 等；其中 mInputState/mRawInputState 和 RawMoveInput.mRawInput 都是 MoveInputState，27 位，Count=27，**没有 CrawlDown/StartCrawling**。AuthInput 则独立 EnumSet<66>、40/41；动作是第三套 bitset<39>、32/33。直接把 40/41 写入前两者不是该方案的可用 typed 入口。证据：`S/entity/components/MoveInputComponent.h:14–42`；`RawMoveInputComponent.h:13`；`S/input/MoveInputState.h:12–46`；`S/network/packet/PlayerAuthInputPacketPayload.h:67–68,96,111`。

【源码确定 / 设计建议】已有 `LoopbackPacketSender::$sendToServer(Packet&)` hook 在 origin 前可改构造完成的 AuthInput.mInputData.mContainer；现已如此过滤 sprint，因此扩展同一 hook 的原版 40/41 字段不需要新增 hook/LL 符号/自定义包（`src-client/client/gameplay/ClientAim.cpp:210–230`）。但它是出站边界：仅改包不会倒流为已完成的本地模拟，也不能证明会改变本地 PlayerAction、flags、AABB 或相机。`src-client/client/HitInput.cpp:16–25` 是 origin 后只读观察 tick，不能把该函数误认作另一个可写输入 hook。

【设计建议 / 待实机】a 的下一层候选：在已有 exact-player 回调中读取 PlayerActionComponent，核实原生 32/33 何时出现、setFromComponent 与姿态执行谁先；若以后批准行为探针，再评估在正确消费相位产生原生动作并由原流程写姿态/包。组件可访问不等于任意 frame 可安全写；本轮不直接调用 MCNAPI readIntoComponent/setFromComponent，不写 action、不屏蔽原生 StopCrawling。

【设计建议 / 待实机】开阔地一份 Start 请求可能被 BDS 拒绝，也可能短暂接受后下一次原生空间判断立即 Stop；仅“第一帧趴下”不能通过 hold。协议允许接受/拒绝，未规定 BDS 必须接受不受限空间请求（`P/json/PlayerActionType.json:59,71`）。若客户端一直判能站，单改包即使服务端暂时 crawl，也可能出现所有者预测相反/来回纠正。应证明静止、移动、松键、低顶退出以及往返网络延迟下双端稳定，再决定是否够用。

【设计建议 / 待实机】纯原版 40/41 不带“TACZ C 键”来源或 gun/配置资格；服务端无法仅从它区分主动请求与低顶被迫转换。a 若要求服务端强制 EnableCrawl/can_crawl，同时保留原版低顶避碰，必须再证明可由受控主动状态/空间条件准确区分；不能一律拒绝 can_crawl=false 玩家的所有 StartCrawling。若只依赖客户端门禁，需明示没有对应服务端主动入口资格保证；此差距可能使后续 d 的意图通道必要，但当前未足以决定加包。来源：`S/network/packet/PlayerAuthInputPacketPayload.h:67–68,101–119`；`docs/CRAWL-NATIVE-0.4.43.md:32`。

【设计建议】单人与 BDS 均有研究价值，单人仍是两个实体/模拟上下文，不能用集成服务器共享进程误认共享本地姿态；BDS 还需远端所有者/旁观者同步。**分级：原始输入直接置位不成立；已有包/action 原生路径有条件可行、待实机，尚无新增 hook/包/符号的必然需求。** 初期只读验证不要求改变包；按 C 的行为试验须另批。

### b. 借原生游泳、低顶与空间受限机制

【SDK 声明 / 项目现状】Actor/Player 有普通虚函数 startSwimming()/stopSwimming()，其直接 `$` thunk 为 MCNAPI（`S/world/actor/Actor.h:550–552,1425–1427`；`S/world/actor/player/Player.h:710–712,1381–1383`）。普通虚调用不自动等于需新增导出，但 swimming 是另一原生状态；项目 nativeCrawl 明确排除 swimming（`src/gun/NativeCrawl.h:6–8`）。伪造水中状态既不等价趴下，也会绕开已验收消费。

【设计建议 / 待实机】可复用真实水陆转换、活板门/低顶作为诊断阳性对照；不通过生成假方块、临时改世界、传送、假液体或强行 startSwimming 来冒充任意地点 C 键。这些办法改变环境/玩法，且无法保证离开空间后继续保持。适用于单人与 BDS 的原生低顶行为，无需新 hook/符号/自定义包；**分级：原生 crawl 可用，任意位置主动保持不满足目标，不建议作为产品方案。** 来源：第 3.1 节官方机制、`docs/CRAWL-NATIVE-0.4.43.md:21–32,57–60`。

### c. 服务端写 Crawling + 尺寸/偏移

【SDK 声明】未找到 Actor::setStatusFlag，但找到已开放双端 provider：

```cpp
// S/world/actor/provider/SynchedActorDataAccess.h:18,24,32,34
MCAPI bool getActorFlag(EntityContext const&, ActorFlags);
MCAPI Vec2 getBoundingBoxSize(EntityContext const&);
MCAPI void setActorFlag(EntityContext&, ActorFlags, bool);
MCAPI void setBoundingBoxScale(EntityContext&, float);
```

【SDK 声明 / 待实机】`Actor::getEntityContext()` 有 const/non-const inline（`S/world/actor/Actor.h:123–124`），故存在正常 typed 调用形态，无须猜地址；setActorFlag 是否标 dirty、触发水平姿态/尺寸请求、在下个模拟被覆盖，仍未知。`Actor::synchronousSetSize(float w,float h)` 为 MCNAPI，`_refreshAABB()` 也是 MCNAPI，不能预写为已开放 setSize（同头 `:663,1141`）。setBoundingBoxScale 是缩放，不是已证的玩家 crawl 高度设置器，不应整体缩小玩家代替姿态。

【SDK 声明 / 设计建议】完整一致性至少要观察/维护以下集合；优先让引擎原生执行链维护，不手工逐项写死：

| 集合 | 来源及只改 flag 的缺口 |
| --- | --- |
| crawl/swim/sneak/sprint 与生命/乘骑等资格 | `Actor.h:211–216`；`ActorFlags.h:38,63,82,120`；姿态覆盖和重新推导会改变它们 |
| 动作、原始输入、净空与起身选择 | `PlayerActionComponent.h:20`；`PlayerInputRequestComponent.h:19–23`；停止意图不意味着低顶允许站起 |
| 水平姿态 marker、尺寸请求 | `IsHorizontalPoseFlagComponent.h:5`；`ShouldUpdateBoundingBoxRequestComponent.h:14–39`；后者 UpdateFromValue 仍为 UntypedStorage，不能自行猜布局 |
| 实体 AABB、mBBDim、定义尺寸与脱嵌 | `AABBShapeComponent.h:13–14`；`components_json_legacy/CollisionBoxComponent.h:12`；`UpdateBoundingBox.h:64–82`；直接改 definition 不等于给某玩家写临时姿态 |
| eye/head/breathing/height 等偏移与水下判断 | `S/deps/vanilla_components/OffsetsComponent.h:12–18`；`PlayerInputRequestComponent.h:23–25`；枪械 Java .4 眼高不是原生相机/碰撞眼高 |
| actor bounding metadata、dirty flags、尺寸/状态发送 | `UpdateBoundingBox.h:72–81`；`SynchedActorDataEntityWrapper.h:25–28`；`SetActorDataPacketPayload.h:21–24`；只改 ECS bit 不证明写入同步 |
| 所有者本地预测/历史、tick 与服务端拒绝回退 | `P/additional_docs/PlayerMovementOverview.md:10–12,19–37,64–79`；只改服务端 AABB 不能更新未来本地模拟 |

【SDK 声明 / 待实机】`Actor::getAABB()` 返回 const&（`Actor.h:175`）；组件布局可写不等于任意线程可写或副作用齐全。现有 `getEyePos()` MCAPI、getHeadPos LLNDAPI 可用于读取（同头 `:140,792`）。未发现一个同时保证“flag+眼高+碰撞+起身检测+预测同步”的公开 typed 原子操作。

【设计建议】单人/BDS 服务端均能研究 provider；不需新 hook 来调用公开 setter，但完整所有者行为仍待验证、可能要协同。**分级：flag setter 可用性为 SDK 声明；完整姿态有条件可行但未证，手拼 flag+AABB 不建议交付。** 在纯只读诊断后，应先考虑另批一次 setActorFlag 是否自然走引擎尺寸链的受控探针，再决定是否需要尺寸调用/新 hook。没有真实链接错误，不申请 synchronousSetSize、_refreshAABB 等符号。

### d. 新 crawl 意图 C→S + 原版姿态同步

【设计建议】若 a 无法表达持久的主动意图，才提独立 CrawlIntent 请求：启停意图、服务端生成的生命/世界 scope、递增序号；持枪时附 slot/gunId 仅作拒绝陈旧请求的辅助，空手也能建立 scope。客户端不能授权资格/尺寸；服务端每 tick 重验实际主手和环境，重复/旧请求不重执行，死亡/离世/换维度作废；hold 松键/失焦优先发退出并处理失联。可另提 S→C 接受/拒绝结果以纠正 toggle/冷却与意图显示；这是另一包类型，须一并批准，不能偷塞到现有动作包。参照 `docs/VALIDATION.md:25`、`J/network/message/ClientMessagePlayerCrawl.java:25–35`。

【SDK 声明 / 源码确定（官方协议说明）】SetActorData 没有独立 mCrawling/mFlags 字段：payload 是 runtimeId、`vector<unique_ptr<DataItem>> mPackedItems`、PropertySyncData、PlayerInputTick；flags/尺寸通过 actor metadata 序列化。`S/network/packet/SetActorDataPacketPayload.h:21–24,36–42` 的 MCAPI 构造签名为 `(ActorRuntimeID, SynchedActorDataEntityWrapper&, PropertyComponent*, uint64 tick, bool packAll)`；`Actor.mEntityData` 是已有 wrapper（`Actor.h:258`），不是新造 wrapper/手拼 bit 段。`ActorDataIDs.h:85,136` 的 PoseIndex/CollisionBox 不证明前者是玩家 pose setter，flag 114 也不是 DataItem id 114。协议支持 SetActorData 携 runtime/tick（`P/json/SetActorDataPacketPayload.json:10–24`）。

【设计建议 / 待实机】0.4.49 已证明“引擎工厂 + typed payload + 原生 send”可解决运动所有者同步，不代表 SetActorData 已证明：`MinecraftPackets::createPacket(MinecraftPacketIds::SetActorData)` 可作候选构造方式，须验证其实际打包元数据的路径；工厂默认对象不会凭空装入玩家数据，MCNAPI 移动赋值也不能假设可链接。替代可评估 MCAPI payload 构造配 SetActorDataPacket 包装，但完整包 vtable/链接仍需真实验证。先观察原生 dirty 发送是否够用，避免再补一份旧 tick 数据。来源：`S/network/MinecraftPackets.h:18`；`SetActorDataPacket.h:23–34,114–116`；`Actor.h:665` 的 MCAPI `_sendDirtyActorData()`；`docs/RECOIL-MOTION-PACKET-0.4.49.md:36–48,63–79`。

【设计建议 / 待实机】AddPlayer 包含 `mUnpack` actor data（`S/network/packet/AddPlayerPacketPayload.h:28–41,58`），用于玩家建立/追踪时初始化，不能重复 AddPlayer 给本人来“切姿态”。持续变化优先原生 SetActorData，既要本人，也要正常追踪者；owner 与旁观者效果分别验。SetActorData 是带 tick 的历史状态，不能拿最近收到 tick 直接充作已处理 tick（`P/additional_docs/PlayerMovementOverview.md:19–37,64–75,89`；`src-server/server/HitInput.cpp:49–74`）。

【设计建议】单人与 BDS 都须更新客户端/服务端，独立测试可选包/版本契约和拒绝回退。**分级：需要批准新包；执行器仍取决于 c 或原生动作路径，不能凭 bool 包解决强制起身/预测覆盖。** 不必然新增 hook/符号；若所需执行点不可达则另列证据申请。默认关闭、默认不排入实现。

【设计建议 / 待实机】客户端协同还需同一可靠原生执行器参与本地预测，或证明服务端带 tick 的 actor data 足够改变后续本地模拟；只收到一次姿态同步后又被本地空间判断起身仍算失败。客户端预测资格不作服务端授权，拒绝后释放 owned intent；不要用额外本地 flag 写入掩盖错误 AABB，也不把服务器已发包当客户端已经接受。

### e. 仅在无新 hook 观察不足后考虑

【设计建议】目前不满足“无新 hook 路径已证明不够”的前提：a 的原始位写法已排除，但原版动作路径、provider 联动尚未观测；现有 hook 能观察输入、包、双端状态及部分动作。下面只是用户要求的候选清单，全部未批准、不安装、不取地址、不填 RVA/修饰名。只读取证批准也绝不包含写动作/改 flags。

| 候选 / typed 签名（均 SDK 声明、MCNAPI） | 需要它的具体条件 / 最小只读用途 |
| --- | --- |
| `SneakTriggerSystem::doIntentTick`，完整签名见下；`S/entity/systems/sneak_trigger_system/SneakTriggerSystem.h:26–36` | 现有 tick/包日志抓不到 transient action 或分不清空间判断产物时，围绕 origin 对比 actions、只读输入/flags/request；定位原生“保持/自动 Stop”的产生点。优先候选 |
| `PlayerAuthInputPacketPayload::setFromComponent(PlayerActionComponent&)`，void、LL_PLAT_C；`S/network/packet/PlayerAuthInputPacketPayload.h:135–136` | 仅当已有发送/动作日志无法确定序列化边界，比较原调用前后 actions 和包 40/41；不改参数。还需证明真实调用及副作用，不能在只读探针中手动调用 |
| `PlayerAuthInputPacketPayload::readIntoComponent() const -> PlayerActionComponent`；同头 `:133` | 仅当要区分收到意图和解码动作、现有 currentUpdate 采样不够；观察原返回中的位。返回对象的复制/析构依赖另验，不为取证新增手写构造 |
| `ValidateClientPlayerActionSystem::comparePlayerActionComponent(StrictEntityContext const&, PlayerActionComponent const&, ServerPlayerCurrentMovementComponent const&, ActorDataDirtyFlagsComponent&, AttributesComponent&, Optional<ActorUniqueIDComponent const> const&, Optional<AbilitiesComponent const> const&, EntityModifier<SendPacketsComponent> const&) -> void`；`S/entity/systems/ValidateClientPlayerActionSystem.h:25–34` | 若确定客户端发了 start 而服务端状态相反，但拒绝/重算来源未清楚，比较 server actions/current input/dirty 的原调用前后值；不取消校验 |
| `UpdateBoundingBox::transformPlayerSizeRequest(ShouldUpdateBoundingBoxRequestComponent&, CollisionBoxComponent const&, Optional<IsHorizontalPoseFlagComponent const>, ActorDataFlagComponent const&, float sneakHeight) -> void`；`S/entity/systems/update_bounding_box/UpdateBoundingBox.h:64–70` | 仅当 flag 与高度不一致、现有前后采样不足，观察请求种类、horizontal/flags/定义尺寸；不解码或写未知 UpdateFromValue。是尺寸边界候选，不能代替 crawl 意图入口 |

【SDK 声明】第一候选为命名空间 free/static 入口，而非 Player 成员：

```cpp
void SneakTriggerSystem::doIntentTick(
    StrictEntityContext const&,
    MoveInputComponent const& moveInput,
    ActorGameTypeComponent const& actorGameType,
    PlayerInputRequestComponent const& playerInputRequest,
    ActorDataFlagComponent const& actorDataFlag,
    PlayerActionComponent& actions,
    Optional<WasInWaterFlagComponent const> wasInWaterFlag,
    Optional<PassengerComponent const> passenger,
    OptionalGlobal<BaseGameVersionComponent const> const& baseGameVersion,
    ExternalDataInterface const& externalDataInterface);
```

【设计建议 / SDK 声明】未发现 PlayerStatusTransitions 的生成函数签名，不能凭结构名增加候选函数；Player::setPose/ActorPoseComponent/ActorDimensions 同样无证据。`Actor::onSynchedFlagUpdate(bitset<131,uint64> const&)`（`Actor.h:1014`）过宽，`ClientInputUpdateSystemInternal::tickUpdateClientInputView(...)`（`S/client/entity/systems/ClientInputUpdateSystemInternal.h:206–225`）参数多且含碰撞视图，暂不优先 hook；可留静态调用链核实。`synchronousSetSize` 是执行候选而非必要观察 hook。

【设计建议】所有候选先限定 exact player/world/端别，只复制标量，不跨回调留 ECS 引用，不持诊断锁跨 origin；确认 registry/thread/真实调用与生命周期。MCNAPI 只是声明标记，不构成已需 LL 符号申请的证据；将来获准构建探针且有真实缺失链接错误后，才按 `docs/VALIDATION.md:30–36` 逐条办理，客户端/服务端分别核实，禁止 guessed mangling/RVA。

## 5. 最小下一步：默认关闭、无新 hook 的只读诊断设计

### 5.1 范围、命令和身份

【设计建议】拟新增 `/tacz rdebug crawlprobe 1|0`（服务端）与 `/taczcrawl diag 1|0|status`（本地客户端）；全部默认 false、不持久化、重复 1 增 revision 并重置预算。本轮仅设计，命令现在不存在。服务端命令沿 `src-server/server/ServerProbe.cpp:232–236` 结构，客户端沿 `src-client/client/RecoilSync.cpp:18–53`。两端分别开启，单人也不共享开关，不通过包远程开启，不借 recoil 非零 push 武装窗口。

【设计建议 / 项目现状】scope 至少 world generation、exact actor/client/sender/subId、维度、life、runtime、revision；诊断在客户端 `ClientShooter::frame` 已取到玩家且尚未要求持枪处采样（`:463–478`），服务端现有 tick 对所有玩家采样（`src-server/server/Shooter.cpp:1002–1011`）。不依赖 aim::snapshot/gun display 才工作：现有 `sprintPlayer/sprintSender/sprintInput` 在没有持枪/冲刺阻止时为 0（`ClientAim.cpp:313–319`），必须用独立只读身份匹配，不能为了空手观察将 sprint gate 置真。

【设计建议】死亡/重生、断线、换维度/玩家、退出世界或 disable 清空标量缓存并失效旧窗口；重新启用不回放旧样本。默认关闭在每个入口 atomic false 早退，不读组件、不加锁；不改变原 hook 参数、返回、调用次数/顺序，不构造/复制发送游戏包，不设置姿态/键状态。

### 5.2 拟记录字段与可读性退路

| 相位 / 等级 | 只读记录及来源 |
| --- | --- |
| 客户端 inputHandler pre/post、raw origin 后【设计建议】 | 已有 `ClientAim.cpp:166–209` 回调复制 27 位 raw/current、11 位 move flags；如在已核实 ECS 执行域能取得 exact-player 的 actions/request/flags 则记录，否则 unavailable，不在别的线程按裸 Actor* 强读。输入 hook 参数没有 AuthInput，要明确字段来源 |
| 客户端 send pre/post【设计建议】 | 复用 `ClientAim.cpp:210–230`，在 origin 前记录完整包 40/41、swim/sneak/sprint/jump 原始相关位、tick、pos/delta、inputMode/subId/sender；origin 后沿 `client/HitInput.cpp:16–25` 观察。Start/Stop 只作读取，不新造 AuthInput，不吞 Stop |
| 服务端 received pre-native【设计建议】 | 复用 `src-server/server/HitInput.cpp:45–75`，复制包相关位、clientTick/receiptTick、位置/速度、player/runtime/subId，原调用不变；不把收到当已处理，不跨 origin 锁 |
| 服务端 tick 与 currentUpdate【设计建议 / SDK 声明】 | 在已有 ServerLevelTickEvent/pre-native-subTick 相位读 flags、当前 input 的 40/41/tick、Replay current tick；`ServerPlayerCurrentMovementComponent.h:14`、`src-server/server/RecoilSync.cpp:45–47,140–161`。缺组件 absent，非活跃 currentUpdate 不能当本 tick 已处理 |
| 双端姿态【设计建议 / SDK 声明】 | 记录 getStatusFlag(Crawling) 与 isCrawling、isSwimming/isSneaking/isSprinting/isGliding/isSleeping/onGround/乘员；raw ActorDataFlagComponent.mValue 也可在合法相位镜像。isCrawling 内部就是同一 flag，两个读数不构成独立证据（`Actor.h:207–216`、`ActorDataFlagComponent.h:9`） |
| 双端“pose”【设计建议 / SDK 声明】 | 无通用 pose getter，输出 `poseSource=nativeFlags` 的组合原值与 derived gunNativeCrawl，并单列 IsHorizontalPoseFlagComponent 的存在；不要把 PositionMode.Normal 或 ActorDataIDs.PoseIndex 冒称 SWIMMING pose。`PlayerPositionModeComponent.h:8–12`；`IsHorizontalPoseFlagComponent.h:5` |
| 净空【设计建议 / SDK 声明】 | PlayerInputRequest 的 mUnblockedToStand/Sneak/Crawl、breathingInLiquid、riding；均 `tryGetComponent` 且 absent 与 false 区分。S/SS 字段一致不保证合法采样相位（`PlayerInputRequestComponent.h:18–29`） |
| 几何/相机【设计建议 / SDK 声明】 | getAABB 的 min/max 与 height=max.y-min.y、AABBShape.mBBDim、getBoundingBoxSize、getPosition/getEyePos/getHeadPos；眼高记录 `eye.y-aabb.min.y`，同时保留 eye 与 actor position，避免坐标锚点混淆。Offsets 可读时记录 mHeightOffset/mEyeOffset；MCAPI getter若探针失败降级 unavailable，不能猜偏移。`Actor.h:140,175,792`；`AABB.h:20–25`；`OffsetsComponent.h:12–18` |
| 动作【设计建议 / SDK 声明】 | PlayerActionComponent.mPlayerActions 整个 39 位字符串和候选 32/33；采样时点必须标出，零不等于本 tick 没发生，映射还需原生 start/stop 阳性对齐。`PlayerActionComponent.h:20`；`PlayerActionType.h:39–46` |
| S→C actor 数据（可选复用已有发送 hook）【设计建议】 | 已有 AmmoSyncSend 增 crawl 所有者引用，与 ammo/recoil 独立开关；只观察 SetActorData runtime/tick、可可靠 typed 解码的 flags/CollisionBox、总项目数，缺解码则保留字段 unavailable。不能为凑阳性额外发包，不新增 client receive hook；原 hook 覆盖不全仍须声明。参照 `docs/RECOIL-SYNC-DIAG-0.4.48.md:25–34` |

【源码确定 / 设计建议】现有 AuthInputRing **未保存 Crawl/Swim/Sneak 等输入位**：AuthInput 只有 pos/rot/headYaw/clientTick/receiptTick（`src/gun/HitInput.h:15–21`），receive 另拿 HandledTeleport，不保留完整 mInputData（`src-server/server/HitInput.cpp:57–68`）；client HitInput 也只保存 lastSentTick。因此“复用 ring 看 40/41”不能直接实现。建议在既有收发观察处新增有界诊断值镜像，不动弹道/散布/teleport ring 的行为；不可从历史位置倒推 bit。

【设计建议】先做合法回调/线程验证再读 ECS：现有服务端相位为 pre-native-subTick（`Shooter.cpp:995–1009`），客户端 tick 与 frame 可不同线程，既有 listener 用完成 tick 标量交换（`ClientShooter.cpp:112–117,804–811`）。不能宣称 tick snapshot 能捕获整次动作；动作只在未确定相位缺失时应标 `notObservedAtSample`，以后若非加 hook 无法观察才用第 4.e 节候选。

### 5.3 预算、日志与判据

【设计建议】每次开启最多 64 玩家、400 server tick / 4000 client frame 的窗口；packet/input transition 每玩家最多 1024 行、普通状态每 tick 至多一行、客户端先按状态变化和每 4 帧心跳采样。全局限速如 128 行/秒；需要完整窗口时单玩家、少量字段并按丢样重测，不承诺多点每帧全量无损。动作/flag 转换优先，另记 attempted/emitted/suppressed/dropped、组件可用性、installed/identityMatch、phase/thread/revision，关闭/到期汇总。参考既有预算纪律 `docs/RECOIL-SYNC-DIAG-0.4.48.md:36–54`。

【设计建议】建议每行包含 `side, phase, world, life, dim, runtime, subId, revision, sequence, localMonotonicMs, serverTick/clientCompletedTick, packetInputTick, currentUpdateTick, replayTick`；同机 tick 也不要混成一个轴，跨进程单调毫秒不可直接相减。示意：

```text
[crawl-probe-input] side=client phase=send-pre runtime=... inputTick=... start=... stop=... swimStart=... jump=... rawMove=... revision=...
[crawl-probe-state] side=server phase=pre-native-subTick runtime=... currentInputTick=... rawCrawl=... crawl=... swim=... horizontal=... unblocked=(stand,sneak,crawl) aabbHeight=... eyeFromAabbMin=... actionsRaw=... candidateStart32=... candidateStop33=... revision=...
[crawl-probe-summary] revision=... observed=... emitted=... suppressed=... dropped=... unavailable=... reason=...
```

【设计建议 / 待实机】以下判读只用双端同玩家/输入 tick 对齐的完整窗口；任一采样缺失、scope 变化、限速丢样均先重测。只读相关性不能证明因果，也不能最终证明“开阔地 injected bit 会被接受”，那是后续另批的行为探针。

| 日志现象 | 支持的判断 | 不能得出的结论 / 后续 |
| --- | --- | --- |
| 本地空间判断改变，出现 start；客户端低姿态在发送前/附近出现；服务端收到同 tick 后变 crawl | 支持客户端预测请求经 AuthInput 上报、服务端确认；符合官方契约 | 不能排除服务端同时按碰撞独立推导，也未证明 start 单独足够 |
| 收到 start，但服务器 crawl=false、AABB 未缩，且观察到本人 SetActorData 拒绝 | 支持该样本被拒绝 | 不能仅凭此归因为空间足够；还可能水/乘骑/版本/其他资格，需净空与动作对照 |
| 服务端 crawl 改变，完整收包窗口无 start、已有 currentUpdate 也无 start | 支持服务器可由碰撞/状态重算的候选 | 先排采样/别的原生动作通路/初始同步/上一 tick，不能立即断言“完全不使用 AuthInput” |
| 收到 start 且变 crawl，但随后 stand 净空为 true、native actions/出站出现 stop 并站起 | 支持自动起身链可能妨碍主动保持 | 不证明禁止所有无新 hook 方案；须定位生成/执行边界，再另批行为探针 |
| stop 到达而低顶仍 crawl，SetActorData 继续 true、AABB 仍低 | 支持碰撞阻止起身，属于可预期安全拒绝 | 不应为了松 C 强制清 flag/撑大 AABB；主动意图退出与物理仍趴着应分离 |
| flags 改变但 AABB/眼位不同步，或所有者反复纠正而旁观者正常 | 姿态执行或本地预测链不完整 | 发包 sent/外观动画不能算物理通过；需要尺寸链/历史 tick 的新证据 |
| tick actions 始终 0，但客户端包有 40/41 且双方姿态正常 | 瞬态动作可能不在该采样相位可见 | 不写“无 action 路径”；若必须知道相位才申请 doIntentTick 只读 hook |
| 两边都看不到 start/stop，原生进入也未发生或没有有效输入阳性 | 试验无效/覆盖不足 | 先修观察身份、步骤和预算，不能判 SDK 或原生 crawl 不可用 |

## 6. 用户实机步骤（仅未来诊断版获准后执行）

【设计建议】本轮无诊断 DLL、未部署，以下命令为拟议接口。用户以后在独立测试环境加载同版 client/server，保留完整双端日志、DLL hash、MC/LL 版本、模式/网络延迟/枪包与组号；不使用用户正式存档。单人与远端 BDS 分开验证，必要时第二客户端只观察第三人称。

1. 【设计建议】两端分别开 `/tacz rdebug crawlprobe 1`、`/taczcrawl diag 1` 并 status 确认身份、预算。空手在开阔地静止 5 秒、走动、按/松潜行、跳跃各一次作为非 crawl 阳性；此版 C 没有行为，不期待按 C 趴下。
2. 【设计建议 / 待实机】准备地板到顶净空恰 1 格的短通道及开阔出口。优先使用已能成功的原生压低方式（例如活板门压下或游泳进入后出水）；记录确切方块/净空与按法。每次稳定趴下至少 2 秒，再爬向出口，分别在出口停止/继续前进，检查自动站起或潜行；空手至少 3 次，持枪至少 3 次。
3. 【设计建议 / 待实机】分组试洞口只前进、潜行前进、前进+跳跃；成功与失败均保留。不得将“未能进入”当没有输入包，也不能把游泳+低顶持续 Swimming 当成功 crawl。低于 1 格的可控净空只作附加测量，先确认几何允许，不强行把 0.6 定成触发条件。
4. 【设计建议】在真实水中前进+冲刺游泳，游到陆上低顶再退回水中；记录 swim/crawl 是否共存、优先级及水陆退出。单独在 1.5 格潜行空间进出，对比只有 sneak 的输入、AABB、眼位，证明观察点确实能区分。
5. 【设计建议】每大组两端重复 1 新 revision；检查无丢样、收发 tick 阳性与 scope 一致。以 packet inputTick 对齐客户端预测、发送、服务端收到、currentUpdate、服务端状态与 S→C 数据，不能跨机器按 wall-clock 直接排序为因果。
6. 【设计建议】再测低顶中松潜行/尝试跳跃、开阔地跳跃、切空手/另一合法枪/can_crawl=false 枪，补乘船/睡眠/滑翔等原生姿态对照；此版不改变退出行为。结束关闭两端诊断并提交完整窗口和观察视频，保留所有失败/拒绝组。只读结果不足时先提交证据缺口与最小候选，不自行加 hook。

## 7. 与已有功能及未来状态机的关系

### 7.1 已有消费与 can_crawl 接点

【源码确定 / 项目现状】只要主动方案最终让本地/服务端各自稳定取得真实 `isCrawling && !isSwimming`，现有动画/慢速、LIE、镜头倍率、持枪 pitch 与 recoil push crawl 分支可自然跟随，不需新增一套“C 键动画 pose”。接点：`src/gun/NativeCrawl.h:6–12`；`src-client/client/animation/GunAnimation.cpp:178–181,444–482`；`src-server/server/Shooter.cpp:341,468`；`src-client/client/gameplay/ClientRecoil.cpp:92–93`；`src-client/client/gameplay/ClientAim.cpp:135–158`。双端采样相位不同，仍不能保证同帧。

【源码确定 / 设计建议】canCrawl 已解析、缺省 true（`src/pack/GunData.h:144`；`docs/CRAWL-NATIVE-0.4.43.md:21–32`）。它应接入未来主动进入和活动期间每 tick 的实际主手资格；false 不应阻止低顶原生被迫趴下，不可清 native flag 伪站立。主动意图结束仍可能因低顶而物理保持 crawl，消费者继续读原生；只清 TACZ 拥有的意图，不抢回被其他系统接管的姿态。

【源码确定 / 待实机】现有枪械弹道使用 `javaEyeHeight` 的 .4（`src/gun/HitInput.h:84–86`；`src-server/server/BulletSystem.cpp:550`），是 Java 适配规则，不是原生眼位测量；主动方案必须单独证明原生相机/AABB/输入锚点正确。散布 prepareRound 与实际 fireRound 的姿态时机保持原约定（`docs/CRAWL-NATIVE-0.4.43.md:28–30`）。

### 7.2 输入、冷却、退出与互斥建议

| 规则 / 证据等级 | Bedrock 对应及建议 |
| --- | --- |
| 默认 C、可改键、hold/toggle【源码确定 / 设计建议】 | Java 规则见第 2 节；复用 KeyInputEvent，独立 crawl input latch。现有 G/R/H 的 heldGun 门禁不能照抄到空手（`ClientShooter.cpp:790–798`）。每真实 client tick 重读键态/受控 latch，窗口失焦/UI清理；不要按渲染帧计冷却 |
| 10 tick 本地进入冷却、退出优先【源码确定 / 设计建议】 | 以现有 completed client tick 标量或合法 tick 状态机计数（`ClientShooter.cpp:804–811`），成功进入后 10 tick；toggle 拒绝需回退，hold 冷却中松键立即清意图，不堆 pending enter。是否加服务端限速属于另一个防滥用策略，不冒称 Java 已有相同冷却 |
| 禁用、死亡/旁观、离世/换维度【设计建议 / SDK 声明】 | 服务端检查真实玩家，每 tick 与生命周期清 owned intent；Actor.isAlive/isDead/isSpectator、world/life identity 复用已有框架。退出不受 EnableCrawl=false 门禁，清理后不发起强站 |
| 乘员、跳跃/离地、游泳【源码确定 / 设计建议】 | getVehicle、isOnGround、isSwimming；jump 用 MoveInputComponent::Jumping 与 auth Jumping/JumpDown/StartJumping 的区别分别核实（`S/entity/components/MoveInputComponent.h:19`；`PlayerAuthInputPacketPayload.h:30,33,58`）。canJump 是能力，不是正在跳跃。服务端重判，不信客户端 false 来跳过资格 |
| 睡眠/滑翔/自旋【SDK 声明 / 待实机】 | isSleeping/isGliding 已有；自旋可候选 `ActorFlags::Damagenearbymobs`（SDK 实际大小写）与 Start/StopSpinAttack。官方说明将急流自旋请求对应 DAMAGENEARBYMOBS，但该 flag 是否也被其他行为使用、状态寿命仍需核实。`S/world/actor/ActorFlags.h:62`；`S/network/packet/PlayerActionType.h:30–31`；`P/json/PlayerActionType.json:67,78`；不读未知偏移模拟 Java isAutoSpinAttack |
| 切枪与空手【源码确定 / 设计建议】 | 读取实际主手与资源索引；持枪 can_crawl=true 且资源有效才主动进入，非枪主手由 EnableCrawlWithoutGun=true 允许，含从未持枪玩家。切到 false/未知枪退出 owned intent；合法枪/空手间不无条件强退。不能依赖 gun/display 存在才能初始化 crawl scope |
| 潜行【设计建议 / 待实机】 | 分开记录用户 sneak 意图和被迫潜行；crawl 优先的物理转换由引擎决定。松 C 后若只够蹲则蹲、只够趴则趴；不吞用户真实 Shift，不为 crawl 伪造长期 SneakDown |
| 疾跑【设计建议 / 待实机】 | 主动 crawl 时应避免同时站立疾跑，沿既有 sprint gates 验证；按 sprint 是退出 crawl 还是保持 crawl 拒绝 sprint 属产品决策。Java canCrawl 本身没有 sprint 检查，不写成必须照搬的互斥（`J/entity/shooter/LivingEntityCrawl.java:34–51`） |
| ADS【源码确定 / 项目现状】 | 允许持枪趴下 ADS，fully ADS 仍 AIM（`src/gun/ShootRules.h:134–136`）；既有灵敏度缩放再 pitch 限制保持。进入 crawl 是否结束 inspect/draw 动画只按现有动作系统处理，不附带清 ADS |
| 换弹、拉栓、射击/蓄力【源码确定 / 设计建议】 | Java canCrawl 没有统一 reload/bolt/ADS 禁令；本端保持原枪械动作锁，crawl 不清 cooldown、不加弹、不取消 pending cycle、不用姿态键绕过状态锁。若枪包约束禁动作按原逻辑，原生爬行中这些动作已有基础回归（`docs/ROADMAP.md:123`）；主动状态切换中仍补测 |

【设计建议】建议未来状态机区分 `inputDesired`、`ownedIntent`、`nativeObserved`、`serverAccepted/unknown`；hold 根据实际键态得 desired，toggle 在接受/拒绝后修正。所有清理先释放 ownedIntent，若 native pose 已被 swimming/bed/riding 等接管则不回写；若低顶禁止起身则观察物理 crawl 保留。不得为了保持 C 每 tick 重写 flags 或永久清掉原生 Stop；持久控制必须选择已验证的原生决策接点。

## 8. 推荐顺序、工作量、批准事项与未核实项

【设计建议】推荐顺序：①本文审阅 → ②批准第 5 节无新 hook 只读诊断，先空手/持枪低顶、游泳、潜行阳性与输入/尺寸时间线 → ③依据数据选择已有动作路径或 provider 的小范围、默认关闭行为探针，单独批准 → ④仅证明无法在现有点观察/稳定执行时，申请第 4.e 的一个最小只读 hook → ⑤执行器成立后才判断自定义意图/结果包是否必要。没有把只读批准升级为写姿态的授权。

| 交付阶段【设计建议】 | 熟悉本项目的一名开发者净工作量 / 结束门槛 |
| --- | --- |
| 无新 hook 诊断实现与双端构建 | 1–2 人日；字段可用性、身份/预算、关闭早退、纯值日志，无法读的字段明确降级 |
| 用户取证配合、日志分析 | 1–2 人日；另计用户部署/测试等待，双端阳性、相位和局限能解释；合计首轮 2–4 人日 |
| 已有动作/provider 路径受控行为探针 | 1–2 人日；先证明开阔地进入/保持/退出、AABB/眼位和接受/拒绝，失败即停止该路径 |
| 若无新 hook 路径通过，主动输入/资格/冷却实现 | 再 3–6 人日；空手、持枪、hold/toggle、scope、原生避碰、拒绝回退与既有动作兼容 |
| 新只读 hook 或新增协议（条件分支） | 每项另估 1–3 人日取证/协议工作，不含等待导出；复杂预测维持或执行器重建应重新评估，不承诺总工期 |
| 双端/单人/BDS 验收回归 | 1–2 人日配合，用户等待和网络环境另计；低顶/水陆/空手、快速操作/生命周期/延迟/他人观察全覆盖 |

【设计建议】需要用户逐级批准的事项清单：

- 第一项只批准诊断实现/双端构建与工件，不自动部署或启停实例；默认关闭、只读、无新 hook/符号/包，用户自行实机。
- 取证后若要改已有 hook 的包/action、调用 setActorFlag 或控制原生起身，另批默认关闭行为探针的确切写入点与安全退出范围。
- 只有给出现有观察点不足的证据才审批新 hook，优先 doIntentTick；setFromComponent/readIntoComponent/comparePlayerActionComponent/transformPlayerSizeRequest 是备用，不一次全装。
- 只有原生通道无法承载持久主动意图才审批 CrawlIntent 与可选独立结果/能力同步包；双端协议契约、空手 scope 与不兼容端行为一并审查。
- MCNAPI 若实际链接缺失，再按真实双端错误申请符号；当前清单为空，不批准猜测修饰名或 RVA。
- 确认 Bedrock 差异策略：低顶松键继续物理趴着；sprint 键是否退出主动 crawl；服务器 EnableCrawl/WithoutGun 与可改键/hold 配置范围。默认建议保持原生避碰、允许空手，不额外互斥 ADS/换弹/拉栓。

【待实机】关键未核实：当前二进制原生进入的准确按法；客户端何时生成 32/33 与包 40/41；doIntentTick 两端顺序；服务端是否、如何按空间/资格重算并拒绝；setActorFlag 是否自动带出 horizontal/尺寸/眼位/dirty；开阔地能否保持；低顶退出的安全动作；包 tick 与回放；空手身份/线程和瞬态动作可读性；所有者/追踪者同步；高延迟、乱序/失焦/重进的状态恢复。仅 SDK/协议声明无法消除这些未知。

【项目现状】本轮产物限 `docs/DESIGN-CRAWL-KEY.md`，中文、工作文件 CRLF / UTF-8 无 BOM；Git 遵循现有 `.gitattributes:5,23` 归一化文本。提交目标为单提交 `docs: design C-key crawl feasibility`。没有运行诊断、修改配置/版本/路线图、复制官方资源、申请符号、部署/启停实例、访问 hi3/用户存档、push 或合并 dev。
