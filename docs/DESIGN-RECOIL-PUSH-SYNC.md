# recoil push：玩家运动同步只读调查与修复设计

## 结论与决策边界

- **【设计建议；根因强推断，具体引擎分支待实机】问题首先指向服务端冲量没有可靠进入所有者的客户端预测，而不是推力公式错误。** 当前调用确实让服务端产生了运动，但小冲量的位置变化随后被抵消；大冲量或连发更容易留下服务端位移，客户端可能直到收到位置纠正才突然移动。最符合现有材料的链路是“服务端独自积分 → 与未获冲量的客户端预测分歧 → 小分歧接受/靠拢客户端位置，大分歧纠正客户端”。尚不能在“根本没向所有者发 motion 包”“包的时序/tick 不合适”“已发送但接收/回放异常”之间定案；不能宣称已证明引擎必定丢弃此包。证据展开见第 2–5 节。
- **【源码确定】`getPosDelta()` 是状态组件中的速度状态，不是 `position(t)-position(t-1)`。** 既有日志中速度衰减、位置却反向抵消的现象正好说明这两个量不能混称。没有证据支持“每个下一份 AuthInput 都无条件把速度清零”。见 `Actor.h:181–183`、第 3 节。
- **【源码确定（配置）；SDK 声明（架构）；待实机（有效值）】指定 BDS 文件中不存在 `server-authoritative-movement=`，不能报告成 false/client-auth。** 实有 `server-authoritative-movement-strict=false`、`player-position-acceptance-threshold=0.5`。26.60.3 SDK 是 AuthInput、movement policy、rewind/correction 架构；本会话的实际 authority 位、replay mode、已处理 input tick 没有运行时采样，单人世界也不能套用 BDS 配置。见第 2 节。
- **【设计建议】推荐最小路线：先复用已有发送 hook 做只读诊断，再验证方案 b：显式向所有者发送原版 `SetActorMotionPacket`，携带总速度与引擎对应的已处理 `PlayerInputTick`。** 候选用已开放 `MinecraftPackets::createPacket` 创建完整原生包，再填 typed payload，避开 MCNAPI 的 Actor payload 构造函数和 packet vftable。保留每个合法 cycle 一次服务端加速，不重复注入、不改枪包强度；消除重复原生发送是验证条件。不是已经验证的修复。
- **【SDK 声明 / 设计建议】推荐路线不要求新增 hook、RVA、LL 导出/符号申请或自定义网络包。** 会新增对已开放 MCAPI 的引用，仍需真实构建/链接验证；若工厂路径或 tick 取值无法按现有 typed API 验证，则停在证据上报，不自行申请符号或改用裸布局。本次只写文档，没有编译探针或运行修改。
- **【设计建议】需要用户另行授权的是后续诊断代码/修复实现与实机部署测试；方案 d 的新增自定义确认包，以及方案 e 如需新增预测 hook，必须单独批准。** 本文不授权这些动作，不更改服务端配置，也不为观察而新增发送/接收 hook。现有任务的文档与一个本地提交已在授权范围内。

## 1. 范围、基线与证据标记

**【源码确定】** 从主树 `F:/MyProject/Minecraft/TaCZ-Bedrock` 的 `dev@6554d30` 建立 `design-recoil-sync`，主树当时干净；`xmake.lua:6` 为 0.4.47。用户要求“6554d30 之后（0.4.47）”，实际 dev 恰好在该合并提交，版本条件成立，本任务未推进 dev 或另取更新基线。worktree 为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/design-recoil-sync`，创建后以 `git worktree list` 核对。引用项目行号均对应该基线，不是参考树同名文件。

**【源码确定（并发变动）】** 收尾检查发现另一会话已把 dev 推进至 `8a67c44`（仅 ROADMAP 验收记录）。本分支仍以创建时的 `6554d30` 为父基线；没有撤销、覆盖或合入该并发修改。下文“基线行号”不随该会话更新，当前主树状态以交付时的 worktree 输出为准。

本报告仅新增此文件，UTF-8 无 BOM、工作文件 CRLF；不改运行代码、版本、ROADMAP/CHANGELOG，不新增 hook/RVA/LL 符号，不部署/启停游戏或 BDS，不 push/合并 dev，不读取或修改 hi3 和用户存档，不复制官方资源进提交。文档遵循仓库既有 Git 文本归一化，提交 blob 的 LF 与工作文件 CRLF 分别检查。

证据等级统一如下，推论不因引用声明而自动升级：

| 标记 | 含义 |
| --- | --- |
| 源码确定 | 项目/Java 源码明确的调用、SDK 内联定义、配置文件文字；官方协议文档明确内容另注明“官方协议文档”，不冒充引擎实现 |
| SDK 声明 | 26.60.3 的类型、成员、签名和 MCAPI/MCNAPI 标记，不能证明函数体、阈值或真实包流 |
| 设计建议 | 解释模型、候选方案、诊断设计和推荐次序，尚未实现 |
| 待实机 | 必须通过有效状态/包流/客户端位置核实；其中“已有日志观测”表示用户日志确有该值，不表示其因果已经确定 |

引用根：

- `SDK-C` = `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include`；以下 `mc/`、`ll/` 相对此根。
- `SDK-S` = 同级 `82fcbbb50d8d4c1db9747f6043bc696b/include`。已对比两根的 `MinecraftPackets.h`、`SetActorMotionPacketPayload.h`、`PlayerInputTick.h`、`KnockbackParameters.h`、`PlayerMovementSettings.h`、`ServerPlayerMovementComponent.h`、`ForceSendMotionPacketComponent.h`，这些文件字节一致；不据此声称其余头文件或两端实现一致。
- `LL-REF` = 主树 `_reference/LeviLamina-26.60.0`。只读源码可作路径先例，不能作为 26.60.3 引擎函数体证据。
- `JAVA` = 主树 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`。
- `PROPS` = `F:/Games/Minecraft/BDS/LeviLamina-bedrock-server-1.26.60/server.properties`，只读，不含世界文件读取。
- `LOG` = `C:/Users/MRUIAW/AppData/Local/Temp/opencode/bds-0447.txt`，只读，未复制进提交。

**【源码确定（官方协议文档）】** 另只读查阅 Mojang `bedrock-protocol-docs` 的 `v1.26.60`，固定提交 `0879ab5c4c70be1bd520e32a8c49ea4a155616d6`。取证基址为 `https://raw.githubusercontent.com/Mojang/bedrock-protocol-docs/0879ab5c4c70be1bd520e32a8c49ea4a155616d6/`，以下 `PROTO/...:行` 是此提交原始文件的 1-based 行号。`json` 元数据写 `1.26.60-beta.0` / protocol 2225，按 tag 与本机 SDK 相互核对，不以最新 preview 冒充目标运行版本。`ConfiguringAntiCheat.md:25` 仍有旧“默认关闭”文字，不能单独用来判定本机当前 movement mode。

## 2. 移动权威模型：配置事实与实现边界

### 2.1 指定服务器配置

**【源码确定（配置）】** 完整读取 PROPS，未找到 `server-authoritative-movement=`、`player-rewind-history-size-ticks=` 或 `player-rewind-min-correction-delay-ticks=`。现有相关键如下：

| PROPS 行号 | 实际值 | 能说明什么 |
| --- | --- | --- |
| 157–159 | `server-authoritative-movement-strict=false` | 注释说明 strict=true 会更严格接受客户端位置并增加纠正；false 不是关闭服务端权威运动 |
| 161–167 | dismount/entity-interactions strict 均 false | 也是严格度开关，不能代替 movement 协议选择 |
| 180–183 | `player-position-acceptance-threshold=0.5` | 容忍双方位置差，注释举受伤击退/活塞异步为例；不是小于 0.5 的速度一律丢弃 |

**【源码确定（官方协议文档）】** `PROTO/additional_docs/AntiCheatServer.md:18–25` 说明该位置容差同时影响服务端向客户端位置靠拢、小差异直接接受客户端位置、较大差异发送纠正。它不是“0.5 格才发 motion”的阈值，也不能由它推导 sendMotion 的 IfNeeded 判据。文档列出的 rewind history=40、纠正最小间隔=5（同文件 10–16）只是官方默认说明，本机有效值还未读取。

### 2.2 SDK 的确存在服务器模拟与客户端回放

**【SDK 声明】** 当前声明的相互关联证据：

| 文件:行（SDK-C） | 声明证据 |
| --- | --- |
| `mc/network/packet/PlayerAuthInputPacketPayload.h:101–119` | 输入含预测 `mPos`、`mPosDelta`、移动向量及 `mClientTick`；不只是“客户端发一个位置” |
| `mc/entity/components/ServerPlayerMovementComponent.h:22–27,44–46` | 四位 `mServerHasMovementAuthority`、可选 `mAcceptClientPosIfWithinDistanceSq`、policy、排队的 AuthInput |
| `mc/entity/systems/ServerPlayerInputSystem.h:23–30` | `_tickPlayerMovement` 消费 movement component，并涉及 current movement 等组件；MCNAPI，本文不调用 |
| `mc/entity/components/ServerPlayerCurrentMovementComponent.h:14–18` | `mCurrentUpdate` 保存当前 AuthInput；“最近收到”与“当前处理”有不同容器 |
| `mc/entity/components/ServerCorrectionPolicy.h:21–39` | 纠正历史/config，`shouldCorrectMovement(... packet, frame, counter, isStrictMovement)` |
| `mc/entity/components/CorrectionMethod.h:5–9` | 分支包括 None / AcceptClient / CorrectClient，明确允许接受客户端位置 |
| `mc/entity/components/MovementCorrection.h:13–15` | correction 含方法、接受位置和 divergence counter |
| `mc/entity/components/ReplayStateComponent.h:22–28,34–42` | history、policy、currentTick、按 frame 应用 correction |
| `mc/entity/components/ReplayStateConfig.h:13–17` 与 `ReplayStateMode.h:5–9` | thresholds、Off/Always/Threshold、history size、最短/最长 delay；实际值不能靠枚举猜 |
| `mc/entity/components/ReplayStateConfigThresholds.h:9–11` | position threshold / acceptance / persuasion 三项 |
| `mc/network/packet/CorrectPlayerMovePredictionPacketPayload.h:15–21` | S→C 携带位置、速度、tick、onGround、prediction type |
| `mc/network/packet/MovePlayerPacketPayload.h:22–30` | 另有位置模式、teleport data、tick；不是原版速度设置包 |
| `mc/world/actor/player/PlayerMovementSettings.h:13–17`、`SyncedPlayerMovementSettings.h:9–10` | replay/player-tick 配置；同步结构含 rewind history size，未列旧 `ServerAuthMovementMode` 字段 |
| `mc/world/actor/player/Player.h:747`、`mc/world/level/Level.h:1243` | 可通过现有虚入口读取 player / level movement settings；本文未调用运行实例 |
| `mc/network/packet/StartGamePacketPayload.h:31,42` | level settings 与同步 movement settings；仅见字段不等于已抓到本会话 StartGame |

**【源码确定（项目）】** `src-server/server/HitInput.cpp:46–72` 已 hook `ServerNetworkHandler::handle(PlayerAuthInputPacket const&)`，在 native handle 排队之前记录包，随后照常 `origin`。所以 `AuthInputRing`/`ShootPacket.inputTick` 不是“最近已处理 input tick”的证据（`src/net/GunPackets.h:65` 明确写 last SENT / diagnostic only）。`ServerPlayer.h` 没有旧式 rewind 成员名，不表示无 rewind；这些状态已在 ECS 组件中。

**【源码确定（官方协议文档）】** `PROTO/additional_docs/PlayerMovementOverview.md:12,79,89–95` 描述客户端预测、服务器按 AuthInput 模拟并比较，再带相应 tick 纠正/回放的协议。`MovementProtocolDeprecation.md:9–19,30–35` 说明迁往 ServerAuthoritativeV3；但同一概览 `:91` 也指出第三方服务器可以使用这套协议却盲接预测位置，因此仅看到 AuthInput 并不能单独证明所有运行时权威策略。

**【设计建议 / 待实机】** 对此官方 BDS 应以“server-auth 协议 + 客户端预测 + 宽松的位置采纳/纠正”解释现象，证据强于“旧 client-auth MovePlayer 驱动”。本次未读活进程、不启动实例、不读 level 存档，无法把每个玩家的 authority bit 含义/值、ReplayStateMode、实际 history 与门槛升级为已测。单人世界也需在其运行实例独立读 settings；不能用 BDS properties 推定其默认模式。不要通过新增一个旧配置键或切换权威模式来修复模组同步。

**【待实机；直接回答覆盖问题】** `lerpMotion` 后续可能受到模拟、接受客户端位置、回放或纠正影响；声明没有“下一份 PlayerAuthInput 必定覆盖速度”的保证。已有日志更像位置被重新接受/调整，而不是速度每 tick 归零。要锁定具体分支，记录当前处理 tick、客户端上报位置/速度与所有者发送包，见第 6 节。

## 3. 用户日志：哪些已经观察，哪些只是解释

**【待实机（已有日志观测）】** LOG 共 49 条 `[recoil-push]`、147 条 `[recoil-push-follow]`、0 条 `[recoil-push-client]`；push 分类 ground=40、air=8、sneak=1、crawl=0。前导日志 `:48–49` 为 TACZ 0.4.47 server。不要把用户“趴下也类似”的肉眼反馈写成日志已经记录 crawl；当前默认 M107 crawl=0（`docs/RECOIL-PUSH-0.4.45.md:20`）。

| 现有样本（LOG 行号） | 服务端观察 | 解释边界 |
| --- | --- | --- |
| `534,537–539`，shotTick=13640 | `vBefore=(0,-.0784,0)`，`vAfter=(-.000196,-.076071,.049945)`；三个 z 位移 `.049946,-.049946,.012157` | 前两次完全抵消；三次合计 **+.012157**，不是严格零；不能从 3 tick 推导长期净位移 |
| `595,598–600`，shotTick=17333 | z 速度 `-.049376 → -.039048 → -.034823`，位移 `0,-.049377,+.044987`，三次合计 **-.004390** | 速度仍负却位置向正侧回跳，普通同向摩擦积分不足以解释 |
| `628,630,632–633`，shotTick=17466 | z 位移 `0,-.049961,+.049976`，合计 **+.000015**；age=3 z 速度仍 `-.035277` | 服务端位置几乎回原点，速度状态还在；不能说“速度直接被清空” |
| `613,615–618`，shotTick=17349 | 前发残留 z `-.036192`，加后 `-.086055`；位移 `0,-.086056,-.071758`，合计 **-.157814** | 连发累积更易留下可见位移；是否跨 correction 门槛未知 |
| `540,543–545`，shotTick=13693，air | z 速度 `.249475 → .222032 → .197060 → .174335`；位移 `.249474,.222031,.197060`，合计 **+.668565** | 服务端三次积分连续；不能据此判定客户端是否平滑或收到 motion |

**【源码确定】** 采样发生在 `Shooter.cpp:456–472,940–947` 的既有 server tick 前段；后面的 Lua task/cycle 与 native subTick 尚可能继续运动。`age` 是不同服务器 tick 的采样次数，不保证一帧一个 AuthInput（排队可延迟/批处理）。因而部分 age=1 位移为零、速度等于刚设置值是合理的相位现象，不能当丢包证明。`vAfter` 是函数参数，不是发送成功回执，也不是 `lerpMotion` 之后再次读回的速度（`:443–450`）。

**【设计建议】** 蓝冰单发小位移被接近相反的位移抵消，比“地面摩擦太大”更能提示同步/位置采纳问题。输入运动、碰撞、重力、创造模式/飞行状态、网络排队也能改变结果，现有日志没有逐包/逐预测帧对齐，不能排除全部。空中 `.25` 服务端连续移动、画面仍突跳，与“客户端未及时预测，后续靠纠正补位置”一致，但没有客户端日志或包流，仍是强候选解释。

**【设计建议】** 0.05 速度不是 0.05 总位移：无碰撞、无输入、固定衰减 r 的理想累计位移约为 `v0/(1-r)`；取 r=.89，.05 约 .455、.25 约 2.27。这只说明小/大冲量可能处在不同的位置容忍区间，不是本机引擎的精确公式。实际 ground 样本衰减并不固定（如 .049376→.039048 约 .79、下一步约 .89），不能把所有姿态统一写成每 tick ×.9。阈值 .5 控制位置分歧且有多个派生门槛，不能拿这些估算宣称某一发必然触发纠正。

## 4. `lerpMotion` 与 `sendMotionPacketIfNeeded` 的真实已知语义

### 4.1 能证实的虚派发与状态

**【源码确定】** 项目 recoil 路径是 `Shooter.cpp:434–453`：读取当前速度、计算一次总速度、普通虚调用 `lerpMotion(after)`，再普通虚调用 `sendMotionPacketIfNeeded()`。`gun/RecoilPush.h` 的规则与 Java 对照已记录在 `docs/RECOIL-PUSH-0.4.45.md:9–28`。`JAVA/item/ModernKineticGunScriptAPI.java:234–237` 明确做速度相加并显式发送 Java `ClientboundSetEntityMotionPacket`；参考源码能证明发送意图，Java 客户端 handler 的函数体并未在这段源码中证明，不能移植该调用名就认为 Bedrock 预测已经接纳。

**【SDK 声明】** `Actor.h:394` 声明虚 `lerpMotion`；本次检索 `Mob.h`、`Player.h`、`ServerPlayer.h` 未发现它们覆盖该函数。`Actor.h:546` 虚 `sendMotionPacketIfNeeded`，`Player.h:659` 明确覆盖，`ServerPlayer.h` 未另列覆盖。因此调用者虽然持有 Player/Actor 引用，发送行为不能直接套用普通 Actor 的实现。声明不能证明实际 vtable 函数体完全如何处理玩家。

**【源码确定（SDK 内联）】** `Actor.h:181–183` 的 `getPosition`/`getPosDelta` 分别读取 state vector 的 `mPos`/`mPosDelta`；`mc/deps/vanilla_components/StateVectorComponent.h:12–14` 还有独立 `mPosPrev`。所以 getPosDelta 是速度状态，与本项目从相邻位置做差的 `displacement` 不同。已有日志说明服务端能够带着设置后的速度推进；不证明同步标记已经设置。

### 4.2 仅凭这些头文件不能回答的部分

**【SDK 声明 / 待实机】** `Actor.h:1269,1421` 的 `$lerpMotion`、`$sendMotionPacketIfNeeded` 及 `Player.h:1348` 的发送 thunk 均 MCNAPI。普通虚调用能沿已有 vtable 派发，不代表这些 `$` thunk 已导出，也不允许绕过限制直接调用/新增 hook。头文件无函数体或发送条件注释，LL-REF 的 `.cpp` 搜索也没有上述引擎实现；本次没有取得同版本反汇编函数体。

**【SDK 声明 / 待实机】** `mc/entity/components/ForceSendMotionPacketComponent.h:5–9` 有 `mForceCompletion`；`mc/entity/systems/ActorMotionSyncSystem.h:13–23` 有 tick，但都是声明。未在已搜索 Actor/Player/运动组件中发现可据以确定判据的 `mMotionDirty` 或 last-sent motion 逻辑。不能据此猜测“lerpMotion 必置 dirty”“差值超过 .05 才发”“不移动就不发”“Player 的发送覆盖是空函数”，也不能擅自增加/修改 ForceSend 组件。

**【待实机；直接回答核心问题】目前不能确认这两行真的向开枪者发出了 SetActorMotion。** 既有 `[recoil-push]` 只记录调用参数，没有包 ID、目标连接、runtime id、motion、tick 或客户端接收证据；“爆炸走同路且肉眼通过”也不能替代发包取证。当前能报告的真实语义是“可调用的虚入口、服务端运动已出现、Player 有独立发送覆盖”；IfNeeded 的实际分支、lerpMotion 的 dirty 副作用、发送时机/目的地仍未核实。

## 5. 原版运动包的玩家语义与 tick

**【SDK 声明】** `mc/network/packet/SetActorMotionPacketPayload.h:19–21` 是 runtime id / motion / `PlayerInputTick` 三字段；`:31,37` Actor 构造及 thunk 为 MCNAPI；默认构造也只有未定义声明（`:25–26`），不能假定可直接 `{}` 构造再填字段。`SetActorMotionPacket.h:19` 继承 `ll::PayloadPacket<...>`，原版 ID 40（`MinecraftPacketIds.h:46`）。

**【源码确定（官方协议文档）】** `PROTO/json/SetActorMotionPacket.json:8,11–12` 明确它用于服务端设置客户端 actor 的速度，主要针对玩家或其控制的船/马等预测实体；多数其它 actor 类型不会受它影响。因此“这种包不适用于玩家本人”的说法与该版本协议说明相反；具体引擎调用是否生成它则是另一个尚待证明的问题。

**【源码确定（官方协议文档）】** `PROTO/json/SetActorMotionPacketPayload.json:18–21` 指定玩家/其控制的预测载具应使用最近**已处理** AuthInput 的 tick。`PROTO/json/PlayerInputTick.json:10–18` 解释该值用于修正包飞行期间发生的预测，玩家也允许 tick=0，只是可能闪动、纠正不够平滑。不能说默认/零 tick 必被丢弃、只能采纳一次或必等连发；本机原生发送到底填了什么 tick 未抓到。

**【源码确定（官方协议文档） / 待实机】** `PROTO/additional_docs/PlayerMovementOverview.md:64,75` 描述历史窗口内非零 tick 的回溯/重放，窗口外或不适用则立即处理；该概览列举包时未列 SetActorMotion，不能据此伪造它的精确 handler 分支。SetActorMotion 自身的 tick 注释支持按玩家输入时间关联的设计；精确应用顺序、同 tick 多包替换次序、未来 tick 行为、重放时是否再次覆盖/衰减，要靠同版本引擎或实机。故将它理解成“总速度状态，关联输入帧”，不设计成无去重的多次增量。

**【SDK 声明 / 设计建议】** `mc/network/packet/PlayerInputTick.h:14,24` 给出 `mValue` 和已开放 `PlayerInputTick(EntityContext const&)`。这是优先验证的 typed 时间来源；声明未展示它到底读取哪个组件/在当前调用相位的含义，需与 `ReplayStateComponent.mCurrentTick`、`ServerPlayerCurrentMovementComponent.mCurrentUpdate.mClientTick` 对齐观察。不要直接用服务器 `recoilPushTick`、Level tick、触发包 last SENT tick 或 `AuthInputRing` 最近收到 tick 代替；`HitInput.cpp:48,72` 清楚表明收到时 native 还只准备排队。

## 6. 不新增 hook 的只读诊断设计（本次不实现）

### 6.1 现有观察点与覆盖限制

**【源码确定】** `src/nbt/InventorySync.cpp:66–83` 已有 `AmmoSyncSend`，hook `ServerPlayer::$sendNetworkPacket(Packet&) const`，在 `origin(packet)` 前识别库存包。`:251–263` 安装、`:265–275` 卸载；它不是只能处理库存包的引擎接口，代码分支可以另行观察运动包。`ServerPlayer.h:188,457` 的虚入口及 MCAPI thunk 已是现用符号。

**【源码确定】** 项目中的 `LoopbackPacketSender` 发送 hook 在 `src-client/client/gameplay/ClientAim.cpp:210–230`，目标是 **sendToServer**；它能观察 C→S AuthInput（既有 `client/HitInput.cpp:15–23`），不是 BDS 的通用 S→C 观察点。本次搜索没有找到项目已经安装的 Loopback S→C sendToClient hook，不能把 SDK 中存在该方法当成“已有 hook”。库存的客户端 receive hook（`InventorySync.cpp:162–220`）也只覆盖库存包；要 hook SetActorMotion/CorrectPlayerMovePrediction 接收是新增目标，当前禁止。

**【设计建议】** 给已有 `AmmoSyncSend` 增加独立、默认关闭、按指定玩家/短时间/有限样本（例如 16 发、400 tick、每类 256 行）的只读分支，**放在 `ammoSync` 条件之外**，否则仅打开 recoilpush 仍看不到。过滤包 ID 40/161/19，记录目标 ServerPlayer 身份、dimension、runtime、subclient、packet runtime id、motion/position、packetTick、当前 entity input tick、server sample tick、诊断 revision、线程和既有上下文 shot serial（仅值，不持 Player 指针跨帧）。只读取完整包；不改值、不序列化/重发、不拦截 `origin`、不持 shooter/input 锁跨 origin。

**【设计建议】** 在原调用前后设计 `callBegin/callEnd` 参数/即时读回日志，明确 `afterRequested` 与 `afterReadback`。用 thread-local 的只读 trace context 标记是否在 recoil 调用栈，离开即清；延迟发送靠玩家+runtime+时间窗关联，不能硬记为同一发。已有 `syncReason` 的 scope 是先例（`InventorySync.cpp:35–40`），不得假定其当前包含 recoil 原因。

**【设计建议】** 在已有 `ReceivedAuthInput` 观察点记录收到的 tick/pos/posDelta；在既有 server tick 只读采样 `ServerPlayerMovementComponent` authority 位原始值/accept-distance、`Player::getMovementSettings()` 的 replay 配置、`ReplayStateComponent` currentTick、`ServerPlayerCurrentMovementComponent` 当前 tick 和 server pos/velocity。ECS 读取用项目现有 `getEntityContext().tryGetComponent<T>()` 范式（`HitInput.cpp:95`），只读复制，缺组件记 absent；编译前核对目标平台完整类型/可用性。不要给未知 bit 索引臆造命名；当前 update 可能已经清空/非活跃，必须记录 presence 和相位。

### 6.2 怎样才算证明“发出了包”

**【设计建议 / 待实机】** `AmmoSyncSend` 捕获到目标为开枪者、packet runtime 与其自身一致、motion 与 requested 相符的 ID 40，可证明引擎进入了**该发送路径**；记录 origin 返回后也只能证明调用完成，不代表网络交付/客户端处理成功。若没有捕获，不能直接写“引擎完全没有发”：引擎可能绕过 ServerPlayer sendNetworkPacket，从 PacketSender 直接发。用既有 `sendTrackedInventorySlot`（`InventorySync.cpp:226–230`）或其正常同步作阳性覆盖检查，只能证明 hook 安装，并不能证明运动必走相同路径。

**【设计建议】** 遇到阴性结果，先保留“本观察点未见”结论；经授权，可通过已有引擎静态分析材料或外部被动包记录补足路由/接收证据。若这些都不可得，就把全链路发包确认留为未核实，不偷加 Loopback sendToClient 或 motion receive hook。若显式工厂方案从同一个 ServerPlayer 入口发包，观察点可确定它确实被调用；客户端是否采纳还需下述已有本地采样与已发 AuthInput。

**【设计建议】** 客户端复用 `ShooterFrameHook` 的现有帧采样和 `AimSprintPacket` 的已发 AuthInput 观察，记录本地 pos、velocity、相邻帧 displacement、monotonic 时间、lastSentInputTick、world/life/revision。补“无位移也采样”的短窗口心跳，因为现有 `ClientShooter.cpp:483` 在 delta=0 时不打印。这个组合能说明本地模拟是否及时移动，不能直接声称抓到了 S→C 原生 motion 或位置纠正。

## 7. 与 AmmoExplosion、原生击退的对照

**【源码确定】** `AmmoExplosion.cpp:103–121` 先 `hurt(... HurtParameters(false,false))`，再重新查找 target，按 Java 公式计算 impulse，加 `getPosDelta()`，普通虚调用 `lerpMotion`、`sendMotionPacketIfNeeded`。没有 player 专用的 setPosDelta/push/addMotion/knockback 分支，target 为玩家时仍按其真实虚表派发。`:125–143` 的原生效果 `mDamageScaling=0`、`mKnockbackScaling=0`，意图只负责方块/声画；零缩放的真实内部副作用不能只靠字段值完全证明。

**【源码确定】** 爆炸大小与伤害 power、radius、距离和最高爆炸保护相关（`src/gun/Explosion.h:45–59`），默认 M320 的 power=50/radius=6、RPG7 120/3 的旧记录见 `docs/EXPLOSION-0.4.29.md:23`。无遮挡零距离无附魔时数学上分别是 .6 与 1.44 的速度增量，显著大于 M107 ground=.05；真实受击距离/方向/游戏模式未知，不声称用户验收就取到了这些最大值。

**【设计建议 / 待实机】** 用户已验收“爆炸径向击退”的反馈保留，但旧文档仍写待验（同文档 `:3,38,57`），没有与本次 BDS、同玩家、同地面、同包流配对的验收日志。爆炸还先经过 hurt，可能触发原生受伤同步或其它 motion 标记；不能把爆炸通过归因于纯冲量大小，更不能证明两行 API 单独对玩家可靠。应在同设置下对照：无伤 recoil、小/大幅度、爆炸有伤/拒绝伤害、实际包 ID/tick、第一视角与旁观者；实验幅度是诊断条件，不写回枪包。

**【源码确定】** 搜索项目 `src`、`src-server`、`src-client` 的 `lerpMotion`、`setVelocity`、`setPosDelta`、`knockback`、`applyImpulse`、`push(...)`：直接原生速度写入只见这两个服务端路径；`BulletSystem.cpp:236–240,335–336` 另通过 `HurtParameters(knockback,false)` 控制直击的原生伤害击退，不是可任意设精确向量的 API。容器 push/动画 push 不是玩家物理入口。

## 8. 五条修复路线比较

以下均为 **【设计建议】**，typed 入口与可用性只到 **【SDK 声明】**，效果均 **【待实机】**。

| 方案 | 做法、typed 入口与证据 | 新 hook / LL 导出或符号申请 / 自定义包 | 单人 / BDS、效果与主要风险 |
| --- | --- | --- | --- |
| a. 分 tick 持续注入 | 通过既有 `ServerLevelTickEvent`（`Shooter.cpp:940–973,1112`）把本次 impulse 分为 N 份，总预算固定；每次 `Player::lerpMotion` + `sendMotionPacketIfNeeded`（Actor/Player 声明见第 4 节） | 无 / 无（沿现有调用） / 无 | 两者都可排队，但发送判据/预测关联未修好时小份更容易被吞。总 impulse 相同不代表位移/节奏相同；不能真以“直到采纳”为退出条件，因为没有采纳 ACK。无限重试/每 tick 整份 .05 会改变总冲量，连发更糟。即便试验也须 cap、过期、生命周期隔离；不推荐作为首修 |
| b. 显式原版运动包 | 每个接受 cycle 服务端一次总速度写入，再 owner 定向发 ID 40，填同一总速度和引擎对应已处理 tick。`MinecraftPackets.h:18` 工厂 MCAPI，`SetActorMotionPacketPayload.h:19–21` typed 字段，`PlayerInputTick.h:24` entity 构造 MCAPI，`ServerPlayer.h:188,457` 已有 typed 发送 | 无 / 无新增申请，需验证新增 MCAPI 引用链接 / **无新增自定义包**（显式发原版包） | 两者通用，BDS 更能暴露延迟。直接解决“只改服务端/IfNeeded 可能不发”与输入时间关联，最小且最贴近 Java 的显式通知。风险：tick 相位、重复原生包/纠正、总速度过时；不能保证仅加一行就平滑 |
| c. 原生 knockback | `Mob::knockback(Actor*,float damage,float xd,float zd,KnockbackParameters const&)`（`Mob.h:109,447`），ServerPlayer 覆盖及 `$knockback` 为 MCAPI（`ServerPlayer.h:157–158,429`） | 入口不需新 hook/申请；但参数还原可能需要后续 SDK 支持，当前不请求 / 无自定义包 | 两者原生路径理论上更可能设置正确同步状态，但不是任意向量相加语义；`KnockbackParameters.h:9–16` 全为 UntypedStorage，`:20–23` 构造无实现。不能安全猜强度/竖直限制/阻力/来源字段或全零构造；暂无可直接落地的精确 recoil 适配，不优先 |
| d. 客户端确认后施加 | 新 S→C 轻量确认消息，LL `PacketBase/PacketHandlerBase`（`ll/api/network/packet/Packet.h:68–78,145–184`），网络 handler 只入队；本地安全线程按确认给 LocalPlayer 加速度（继承 Actor typed 入口），服务端仍保留权威 | 可复用已有 frame/inbox，不必立刻新 hook / 沿已开放 API 待链接 / **新增自定义包，必须批准** | 双端都装模组的单人/BDS；可让本地更早模拟，但收到确认已有 RTT，普通帧写速度仍可能被 rewind 覆盖。需预测帧事件与去重设计；单人不能因同进程双推。不作为首选 |
| e. 客户端预测路径复用点 | 候选现有 `ClientInputUpdateSystem::inputHandlerUpdatePlayerState` / `extractRawHIDInput` hook（`ClientAim.cpp:160–209`）、已有每帧回调（`ClientShooter.cpp:648–655`）；`LocalPlayer::_applyTurnDelta` hook 仅为架构先例（`ClientAim.cpp:135–159`） | 只扩展既有目标不新增 hook；若需要真正 movement replay hook 则须另批，禁止本任务决定 / 视最终入口而定 / 若依赖服务器确认则同 d 需新增包 | 两者都可能实现，但这些现有点分别是输入/角度/渲染帧，尚未证明每个预测 tick 或回放都会执行。不得在转视角时顺便加推力，否则不开鼠标不推、帧率相关、回放重加。需严谨验证后才能称可行实现 |

### 8.1 方案 b 的构造与链接可行性

**【SDK 声明】** `mc/network/Packet.h:194–203` 的 `ll::PayloadPacket` 公开继承 payload 并转发构造参数；不是“所有 payload 都能安全默认构造”的承诺。项目现有 `InventorySlotPacket{InventorySlotPacketPayload{...}}`（`InventorySync.cpp:229–230`）说明原生包 + typed player 发送的用法，不能证明 SetActorMotion 对应的 MCNAPI 构造/vftable 也导出。`SetActorMotionPacket.h:106` 的 vftable 为 MCNAPI，禁止手写假 vtable 或把字节缓冲伪装 Packet。

**【设计建议】** 优先候选是 `MinecraftPackets::createPacket(MinecraftPacketIds::SetActorMotion)` 获取由引擎创建的完整对象，检查非空和正确 ID，再仅按对应派生类型访问公开 payload，填 runtime/motion/tick，随后普通虚调用 `player.sendNetworkPacket(*packet)`。工厂负责真正构造与 vtable；不直接调用 Actor payload ctor、默认 payload ctor或 `$vftable`。此工厂是已开放 MCAPI，不是 LL 自定义 `PacketRegistrar::createPacket`，二者不要混用。

**【设计建议 / 待实机】** `PlayerInputTick(player.getEntityContext())` 先作为原生 typed 候选，在同一服务端安全相位与当前 processing/replay tick 比较后确定含义；禁止凭经验加/减 1，禁止拿接收队列最后一包顶替。若 caller 相位没有可靠对应已处理帧，应先记录并分析时序，不能随意把 shot 延后而继续发送旧总速度。一次 apply 的读/写/取 tick/发包要同一事件上下文；延迟则重算业务并保证一次性，不能重放旧速度覆盖玩家后来移动。

**【设计建议】** 实施前先证实原路径发送与否及延迟发送行为。候选 b 应保证服务端只相加一次，所有者只走一种明确 motion 通知；不能无条件在现有 `sendMotionPacketIfNeeded()` 后再补同一包，尤其不同 tick 的“重复 set 总速度”也可能造成重新加速/旧速度覆盖。若 `lerpMotion` 自身会安排稍后自动发送，须验证该重复是否可消除，未弄清前不声称 b 能直接落地。已有自动发送正确时，优先修正查到的 tick/路由问题，不另建第二条同步链路。

**【源码确定（规则）】** `docs/VALIDATION.md:30–36` 要求先核对 MCAPI/MCNAPI；任何符号申请必须来自真实探针 LNK2019 原始输出并逐条核对、区分平台。本文没有探针/链接错误，不列猜测修饰名、不申请符号。后续若上述工厂或 tick 入口实际链接失败，应保留原始错误、按规则报告并停止越界；“MCAPI 声明”不等于本次已经通过编译/链接。无需为本文运行双端游戏构建。

### 8.2 方案 c/d/e 必须保留的边界

**【SDK 声明】** 本机直接 knockback 入口在 Mob/ServerPlayer；没有查到可替用的 `Actor::knockback`，也未在 SDK `ll/` 找到 `ActorKnockbackEvent`。不能照 Java `LivingEntity` 类名编造 Bedrock API。事件即使存在也只是观察/修改入口，不自动等于一个施力 API；当前 `KnockbackParameters` 未还原是独立阻塞，不是“有 MCAPI 就能调用”。

**【设计建议】** d 的确认内容至少要有 server-issued cycle serial、world/session/actor/runtime/dimension/life、selection generation、处理 input tick、实际 impulse 和已接受状态；只确认真实成功 cycle，拒射不发，burst 每 cycle 一个，pellet 不重复。客户端网络线程只入 inbox，安全执行点解析当前本地玩家，过期/重复/换生命维度/旧枪 scope 丢弃。先定义消息是“加一次 impulse”还是“设置某帧总速度”，不能混用。原生 motion 与自定义施力必须选定单一融合规则，避免两套相加；可回放的事件不能用简单全局 consumed 导致 rewind 丢失，也不能每帧无限加。`ClientShooter.cpp:626–635` 已有 inbox 先例，但并未提供物理历史事件的实现。

**【设计建议】** e 仅列调查清单，不决定新 hook。`_applyTurnDelta` 的既有用途是角度/ADS，不是位置预测帧回调；在它内部施力没有时序依据。若为 d/e 需要新 replay hook、符号或自定义包，按原任务明确上报、另行批准，不能用“复用 hook”掩盖新增 hook 目标。

## 9. 客户端日志盲区与低成本开关

**【源码确定】** `/tacz rdebug recoilpush` 在 `ServerProbe.cpp:222–227` 只改当前进程 `debug::setRecoilPush`；`src/debug/RecoilPushDebug.h:6–11` 是进程内 atomic。`ClientShooter.cpp:469–490` 的只读采样也看此开关。`docs/RECOIL-PUSH-0.4.45.md:49–60` 已说明集成服共享、远端 BDS 不会自动开启客户端。所以 LOG 缺少 client 行不是“客户端绝对没动”的证据，当前帧采样还只在非零 displacement 时写日志。

**【设计建议；首选】** 仿现有 `/taczbullet` 客户端命令，用 `CommandRegistrar::getClientInstance()` 与 `ClientCommandRegisterEvent` 注册独立 `/taczrecoil diag 0|1` / `status`（命令名为设计示例，尚不存在）。先例 `src-client/client/BulletExperiment.cpp:146–182,300–301` 已能本地开关、日志与 `displayClientMessage` 回显。设置客户端自己的 recoilDebug/revision/预算，复用既有 frame 与已发 AuthInput 观察；进退世界重置、短窗口到期、status 明示 client/server 各自状态。**不需要新网络包、新 hook 或 LL 符号申请**，也不依赖管理员向 BDS 的命令传递；不复用同名服务端命令以免路由混淆。

**【设计建议；次选】** 在已有 S→C `SyncedShooterDataPacket` 加诊断 enable/revision/有效期元数据也能控制客户端（`src/net/GunPackets.h:126–145`，`Shooter.cpp:927–937`，`ClientShooter.cpp:626–635`）。它**没有新增包类型**，但会改变现有自定义包/codec 协议，必须更新 schema、PacketVersion/握手兼容与拒绝旧端策略，不能偷偷塞未知 key/尾字节：`src/gun/SyncedShooterData.h:22–38,128,146–156,201–207` 已做 revision/unknown-key/trailing 检查。现有 sync 默认发 owner 与 trackers，诊断位应只对 owner 有效，切换时要主动发布/复位，不能全局开所有客户端。成本高于本地开关，本次不实施，也不改任何版本号。

## 10. 后续诊断与实机验证计划（未执行）

以下全部 **【设计建议 / 待实机】**。必须由获授权的后续实现/测试任务执行；本任务不部署、不启动、也不改用户世界。

1. 先完成第 6 节只读日志与第 9 节本地开关；在已有发送 hook、server tick、已发 AuthInput 和 frame 回调内复用。输出安装状态/样本预算与两端开关，诊断默认关闭。建立发包阳性对照，明确阴性观察的覆盖边界。
2. 用户在隔离测试环境中分别测试 BDS 与单人；先记录有效 authority 原始位、replay/history/delay/threshold、处理 input tick、玩家 mode/飞行/姿态、维度、地面、RTT 和实际枪包值。不开输入移动，水平 M107/M95 蓝冰单发间隔到自然停稳，再每约 5 tick 连发；普通方块作对照，空中与同跳跃不射击基线配对。
3. 单发至少覆盖 10–20 个 server tick/对应 AuthInput 帧，不能只盯现有 age=1/2/3；客户端按发送 input tick 和帧号分别记录 pos/velocity/displacement，增加零位移心跳。保留原 `[recoil-push-follow]`，新增只读窗口日志要另标采样相位，不把多个采样区间重复相加当净位移。
4. 每发关联 requested impulse、服务端即时读回、entity input tick、收到/当前处理/客户端 lastSent tick、ID 40 目的地与内容、ID 161/19 内容（仅在现有 ServerPlayer 发送点可见时）。判断分支：看见正确 motion 发送但本地不动 → 继续查接收/回放；只见晚到位置纠正而无 motion → 支持缺少所有者同步，但无 motion 的阴性仍受路由限制；position 回退贴近当帧 client prediction → 支持 AcceptClient/靠拢分支，只有精确引擎/策略记录才升级为确定。
5. 实现获准后，先验证方案 b 的 typed 构建/链接与 packet 工厂 ID/类型、tick 来源、自动发送重复问题。原路径与候选分开测试，保持同一强度/一次 cycle 一次冲量，不以增大 ground 或降低服务器容差掩盖问题。比较单发累计服务端/客户端位移、逐 input tick 的速度、纠正数量、首人称与旁观视角；容差随地面/网络条件设置，不要求逐浮点完全一致。
6. 通过条件：单发后本地已发 AuthInput 的预测轨迹出现与冲量一致的速度/位置变化；双方轨迹持续接近，不再反复抵消到零或等多发后大跳；连发仍逐发叠加；空气更大冲量也平滑。单凭服务端 posDelta 非零、包被调用或“能推走”不算通过。未来 tick、0 tick、窗口外 tick 只在有控制的诊断比较中检验，不当默认策略。
7. 蹲伏 .025；默认 M107 趴下=0 应不推，若用户实际有非零 crawl 则先记录数据来源再测。上下俯仰、ADS、主动走动、碰撞、水、飞行、乘员、无 recoil 枪、拒射/无弹/heat 失败、burst/pellet、换枪/死亡复活/换维度/退出重进都检查；没有 stale impulse 或双推。爆炸按第 7 节独立配对，不能用先前验收代替。
8. 在 BDS 受控延迟/抖动条件复测，确认不需要增大 correction 频率维持运动；记录两端日志/视频和未通过项后关闭诊断。若必须新增 hook、申请符号、改自定义协议，停止实现并按具体缺口提交后续决策，不自动升级方案。

## 11. 尚未核实与交付检查

**【待实机】** 以下没有被本报告解决：Player 发送覆盖的真实函数体/IfNeeded 条件；lerpMotion 是否改变发送标记；引擎是否直接经 PacketSender 绕过已有观察点；本次原路径是否真正发 owner motion 以及 tick 值；客户端原生 handler 的实际处理/回放次序；本会话 authority/replay/config 有效值；位置回退到底由 AcceptClient、persuasion、外部纠正或其它输入产生；爆炸验收的玩家条件与包流；factory/tick 候选的真实链接与运行效果。

**【源码确定（交付范围）】** 本次没有运行游戏/服务端，没有二进制函数体证据或编译/链接实测，不把声明当已验收行为。只读检查加本文件与单个提交；交付时核对 `git diff --check`、唯一变更文件、工作文件 CRLF/UTF-8 无 BOM、提交题名与 worktree 绝对路径。本任务未修改主树/dev（并发更新见第 1 节），官方参考/日志/配置不进入提交。
