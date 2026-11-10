# 0.4.57：M3 V 键附带打击（stock bash / push）

基线 dev@1dee53e（0.4.56），分支 feat-melee-m3；MC 1.26.60 / LeviLamina 26.60.3。
2026-11-09。只做离线验证，未部署、启停游戏/BDS、push 或合并 dev。

## 范围与用户决定

本版接通 A 路径：键盘输入、服务端接受与前摇、M1 多目标几何、普通伤害、
Java 式速度击退、权威冷却、两个可选包。B 路径刀类仍走 shoot/calcSpread，
没有改 CycleTasks 或既有双泵算法。没有新 native hook、RVA、LL 符号申请，
没有构造 KnockbackParameters；SyncedShooterData 保持 revision 5 和原键布局。

| 用户决定 | 实现 |
| --- | --- |
| 服务端不比 Java 加严动作政策 | 仅 current gun、draw、bolt、melee cooldown；不按 ADS、残余 aimingProgress、冲刺/sprintTime、reload、shoot cooldown 或 charge 拒绝 |
| 必须的安全检查 | 真实 sender、生命/旁观/世界/维度、slot/GunId、槽 revision、单调序号、有限数值及预算 |
| 客户端 Java 门禁 | clientStateLock、isCharging、主手枪、display、当前 isAim；已有 pending burst/bolt 保持，不被近战取消 |
| 保守持枪身份 | 换槽/ID/生命/维度/世界/枪包 epoch 作废；复用卸弹常驻 listener 的 SlotStamp，不加库存 hook |
| 击退先于伤害 | 0.4.54 velocity 公式，目标玩家显式 motion，HurtParameters(false,false)；创造飞行/旁观不推 |
| 仅本体来源 | resolver 保持 muzzle/stock/default 接口；两附件指针为 nullptr，M5 接来源 |
| 表现延后 | GunAnimation::meleeAction 收到接受/拒绝；接受只退出 inspect，不播 melee 动画/声音/粒子，M4 接 bayonet_* |
| 旧端静默无功能 | 两包 Optional=true，各自真实 handler；不将可选包当全版本兼容保证 |

## Java 逐项对照

J 表示只读 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`。

| Java 源码 | M3 对照 / 差异 |
| --- | --- |
| client/input/MeleeKey.java:18；util/InputExtraCheck.java:9 | 默认 V；精确修饰键、前台/游戏 HUD/文本焦点检查，按下边沿 latch，经既有 frame 派发 |
| client/gameplay/LocalPlayerMelee.java:34–76 | clientStateLock/isCharging/IGun/display；只查当前 isAim，不查残余进度或 sprintTime；仅 default 来源 |
| LocalPlayerMelee.java:78–112 | 先取得 Melee 锁，再发可取消 CLIENT GunMeleeEvent；取消不发请求；声音动画留 M4 |
| entity/shooter/LivingEntityMelee.java:36–57 | currentGun、draw==0、!bolting、melee cooldown==0，可取消 SERVER GunMeleeEvent；没有增加 ADS/reload/charge 门禁 |
| LivingEntityMelee.java:61–85,89–103 | N=(int)(prep*20)；N>0 递减并 return，下次观察 N==0 才结算；prep 未完而冷却已零也拒绝新请求，不覆盖 |
| LivingEntityMelee.java:106–146 | float 总 cooldown×1000 截断，再减接受以来毫秒和 5ms，max(0,...)；复用 M1 cooldownRemaining |
| entity/shooter/ShooterDataHolder.java:127,137 | selection/life/dimension/world/库存 revision/枪包 epoch 取消旧 prep；额外安全保护 |
| item/ModernKineticGunItem.java:230–277,502–561 | M1 后移顶点三维锥角、当前攻击者 AABB inflate(L)、内球排除、严格角度 <；全部符合目标均可命中，没有最近目标限制 |
| ModernKineticGunItem.java:513–545 | 仅来源 damage；没有 Java 属性 modifier 求值 |
| ModernKineticGunItem.java:565–574 | 先 knockback(k,sin(yaw),-cos(yaw))，再直接攻击者 EntityAttack 一次 hurt；无爆头、穿甲拆段、无敌帧清除、衰减；附魔/饱食度/粒子未做 |
| entity/sync/ModSyncedEntityData.java:21；mixin/common/LivingEntityMixin.java:236 | 既有 MeleeCoolDown producer 改为权威剩余毫秒，不增同步键；tickMelee 在 bolt 后 heat 前，每真实 tick 一次，与任务双泵无关 |
| network/message/event/ServerMessageGunMelee.java:17 | M3 owner 接受/拒绝私发；追踪观察者广播延后 |

`src/events/GunMeleeEvent.h` 是同步、可取消的项目事件，含 actor ID、gunId、来源、
server 布尔；不会保存原生 Actor/ItemStack。服务端发布事件时释放 shooter mutex，
回调后重新 fetch 并检查同一 scope/生命/门禁；序号在回调前已消费，异常不重复结算。

## 配置与输入

`mods/tacz/config/aim.json` 新增 `"meleeKey": "V"`；禁用使用 `"Disabled"`。
支持既有卸弹键语法 A–Z、0–9、F1–F12、Space 与 Ctrl/Alt/Shift 精确组合；
例如 `Ctrl+Shift+U`。G/R/H 保持原绑定；为避免旧行为冲突，本版拒绝以 G/R/H
为主键的任何近战组合，拒绝与 unloadKey 完全重复。非法/错型回默认 V 并记录一次
加载诊断；若 V 已被卸弹占用，近战回 Disabled。配置文件无法解析时保留两键默认
并由既有 config catch 记录一次诊断；其它配置键沿原方式保留。重启/re-enable 生效。

长按不重发；快速按下再松开保留一次已发生的意图；松键清 down，失焦/离世/死亡/
维度与玩家变化清 latch。同帧卸弹优先，其次近战；已忙碌动作保留。近战选择在
charge input 转发前；取得锁后不同时发新的 shoot/reload/fire-select/inspect。
普通 R、Alt+R、G、H 的原入口保留，没有迁移到新绑定表。

本地 Melee 锁沿用 250ms 响应窗口及同步 busy 状态；拒绝结果只解除本次 Melee
pending 锁。超时只恢复本地响应，不授权攻击。迟到结果若 pending 已失效则静默丢弃。

## 两个包与重放保护

`src/net/MeleePackets.h`，两者 PacketVersion=1，均 Optional=true。PacketBase 自动
注册；C2S/S2C 使用不同类型，满足单人进程共享 handler 表规则。

| 包 / 方向 | 有界线格式（小端） | 真实 handler |
| --- | --- | --- |
| MeleeRequestPacket C→S | u32 revision、u64 requestSequence、u8 selectedSlot、u16 字节长度+gunId；最大 271 字节 | MeleeRequestHandler，src-server/server/Shooter.cpp |
| MeleeActionPacket S→C | u32 revision、u64 world、u64 life、i32 dimension、u64 requestSequence、u64 serverActionSequence、u64 actorRuntime、u16+gunId、u8 来源、u8 accepted、u8 reason；最大 309 字节 | MeleeActionHandler，src-client/client/gameplay/ClientShooter.cpp |

gunId 为规范 namespace:path，1–256 字节；slot=0..8；requestSequence=1..INT64_MAX，
因此把负数按 u64 编码也拒绝。所有 bool/enum 有界，截断、尾随字节、版本不符、
超长 ID 整包拒绝。来源枚举线值 Muzzle=0、Stock=1、Default=2；本版仅 Default。
reason 为 none/disabled/replay/identity/life/drawing/bolting/cooldown/preparing/no_source/
budget/event_cancelled/cancelled，accepted 必须恰好对应 none。

world 是服务端世界代际，life 使用库存常驻绑定的非复用 generation（维度/容器重绑
也会变化）。不把客户端世界数字与服务器数字误当同一计数器：网络回调把本地 world
token 与结果一同入有界 256 项 inbox；帧上先匹配本地 world/runtime/维度/slot/GunId/
库存动作 serial/枪包 epoch/请求，再按 actionSequence 去重并拒绝已观察到的旧 owner
world/life。无世界/持枪匹配不触发事件、声效或 NBT 修改。

请求 ledger 按连接存活，不随选槽/生命重置，严格递增，先消费再进事件回调。
重复/乱序返回 refused(replay)，不会再准备或伤害；拒绝也推进高水位。每玩家每 tick
最多处理/回复 32 个请求，超预算静默丢弃且消费序号，本地超时释放响应。
每服务器 tick 最多接受 16 个动作；结算最多 16 挥，256 个去重 living 候选/挥，
溢出的整次扫描取消，不任意挑 256 个目标。每目标最多一次 LOS；每次 clip 长度≤128、
步数上限256。M1 数值限额保持 L≤16、damage≤1024、knockback≤4、prep≤10s、
cooldown≤60s，拒绝非法数据，不 clamp 成更强动作。

可选包意味着缺 handler 的旧端不因这两个包而握手失败，近战无回执/请求时静默不可用；
不承诺任意旧 SyncedShooterData schema 能兼容。现有必需同步包没有改 revision/布局。

## 状态机、时钟与身份

```text
客户端：V press → latch → frame Java gate → Melee lock + CLIENT event
       → Request → pending(≤250ms响应窗口)
       → 匹配 Action(accepted/refused) → GunAnimation seam / 拒绝解除本次锁
       → 超时或生命周期改变 → 丢弃 pending（服务端权限不变）

服务端：真实 sender → ledger消费 → 生命/持枪scope + Java gate + source
       → SERVER event → 重新验证 → accepted(timestamp,prep=N)
       → 每真实tick：scope失效则cancel；N>0减一并return；N==0置-1
       → 保存值/ID → 释放shooter mutex → 每目标重新fetch/revalidate
       → 几何+LOS → push → 重新fetch → damage>0 hurt一次 → 成功HitFeedback
       → cooldown从接受时算，prep与cooldown互相独立
```

ActionClock 使用服务端 steady_clock 毫秒，绑定世界 epoch。既有 server tick 中观察
Level::getSimPaused，暂停不推进 prep/冷却；两次有效采样间最多计50ms，回调缺席后的
长间隔不补跑暂停时间，低TPS时冷却因此按动作时钟变慢（相对Java实时时钟的有限差异）。
暂停/恢复采样边缘最多丢一 tick 的毫秒；实机须同时记录 accepted/prep/HP/冷却。
prep 只按实际回调推进一次，绝不因冷却时钟补发多个伤害。世界停止/disable 重置时钟
并提升 world；枪包 reload 在修改 registry 前提升 packEpoch，捕获动作保存数值而非
GunData 指针，下个复核作废。

接受时保存 world/life/selectionGeneration/dimension/slot/GunId/SlotStamp/packEpoch；
每 prep tick、每目标、motion 后 hurt 前重新复核。常驻 listener 已观察到的库存变化
使 stamp 不匹配；模组精确自写凭据沿用卸弹，不因热量/弹药正常写回误取消。
不宣称它是完整原生实例身份：绕过 Container 通知的同槽同 ID 等值替换仍不可区分。
没有加新库存 hook 或用 NBT hash 冒充实例身份。

## 伤害、击退与 LOS

候选为 region.getEntities + 同维度 forEachPlayer，按 ActorUniqueID 去重并保存 ID；
排自身、tacz:bullet、非 Mob 且非 Player、旁观、死亡、跨维度和 removed。
攻击者创造可用；创造目标交引擎 hurt，创造飞行目标不手推；不特判队伍、宠物或友伤。
攻击者当前 feet + Java 姿态眼高（1.62/1.27/.4），当前服务端 Actor pitch/yaw；
目标眼位为 getHeadPos。请求无角度/命中点/目标/伤害，未做客户端时间回溯。

`Melee.cpp` 使用 M1 hit 原函数；每目标眼到眼独立 Collision clip，液体不阻挡，
所有可碰撞 shape 均参与阻挡，没有复用子弹 iron_bars/fence/leaves 透射名单。
大实体只需 AABB 与预筛框相交，未增加眼到眼≤L 球面限制。

击退复用 gun::bulletknockback::velocity 与 sendBulletMotion：抗性乘 (1-r)，
旧水平速度折半，地面 Y=min(.4,vy/2+s)，空中保留 Y；方向为 sin(yaw),-cos(yaw)。
非玩家 lerpMotion + sendMotionPacketIfNeeded；玩家工厂创建 SetActorMotion，runtime/
PlayerInputTick/ReplayState 全来自目标，定向发目标本人，跳过玩家 IfNeeded，避免双发。
这里的 push 明确在 hurt 前，不能照子弹“hurt成功才推”的 gate。

伤害是 ActorDamageByActorSource(attacker,EntityAttack) + HurtParameters(false,false)
单次调用；不改 mInvulnerableTime/mLastHurt。原生回调后按 ID 再取目标/攻击者。
正伤害 hurt 成功才给攻击者 HitFeedback(headshot=false,killed=当前生命)。
damage<=0 仍 push，但不调用 hurt(0)：0.4.54 已记录 Java/Bedrock 零额副作用差异，
本轮未运行游戏，不能伪称验证过；实机用 meleediag 和 HP/速度 A/B 验证。

## 与 Java 的已知差异及未核实项

| 项目 | 本版边界 / 待测 |
| --- | --- |
| 属性/附魔/暴击 | 只用配置 damage，不计算 realDamage 属性系统或 doEnchantDamageEffects；不伪造 modifier；无新增暴击公式 |
| 饱食度 | Player::causeFoodExhaustion(float) 在26.60.3为 MCNAPI，未调用、未新增 hook/符号申请；每挥 .1 exhaustion 未支持 |
| 零伤害 hurt | damage<=0 只击退；尚未验证 Bedrock hurt(0) 副作用，保持保守退路 |
| 关系/友伤 | 不特判，交引擎 hurt；Java先推后hurt意味着引擎拒绝伤害时仍可能已推（创造飞行/旁观除外）；PvP/队伍/宠物待实测 |
| LOS | Collision shape、液体不挡；玻璃/树叶/栅栏/半砖/门与Java hasLineOfSight尚未逐点证明等价 |
| 姿态/实体 | Java攻击者眼高常量，目标getHeadPos；Bedrock分类、盔甲架/multipart/自定义大实体/骑乘眼高待测 |
| 观察者广播 | 仅owner动作回执；没有tracking广播、第三人称人物动画或远端声音，留M4/阶段8 |
| 本体与附件 | 仅default；muzzle/stock接口保留为空，effects未接，M5/阶段7处理 |
| 本地表现 | 只保留接受/拒绝seam与inspect退出，无melee_*声音/挥击动画/粒子，M4处理 |
| 同槽同ID | 已观察revision变化取消；绕过通知的等值替换不能证明，列保守语义限制 |
| 时钟/预算 | 低TPS冷却按最多50ms/采样前进，暂停边缘一tick误差；16挥/tick、256目标/挥/128格LOS安全预算与Java无限候选不同 |
| motion网络 | 源码一次目标owner发送，不保证引擎稍后不补发；玩家回放tick、晚到回拉需BDS及单人验收 |

## 开关与诊断

- `/tacz rdebug meleeenable 1|0`：默认1，0拒绝新请求并在tick取消旧prep；无参数回显。
- `/tacz rdebug meleediag 1|0`：默认0，无参数回显；每动作最多32行。
- 日志 `[meleediag] request / accept / request/refuse(reason) / prep_tick /
  resolve(targets,hit,damaged,overflow) / cancel(reason)`，含sequence、tick、玩家和GunId。
- 玩家击退另用既有 `/tacz rdebug ammosync 1` 观察目标本人的ID40，必要时与
  recoil-sync诊断对齐目标runtime/tick；不把攻击者的motion日志当受击者证据。

## 已安装枪包样例（只读）

读取 `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/mods/tacz/gunpacks/`
的 index→data 路径，只保存派生数字。本轮默认包为1.2.0的70索引，安装合计341索引；
其中281把普通枪有本体default，加 sword_life 共282 default。这里的“stock bash”是
A路径统称，213个stock动画、69个push动画，并非全部都配置 melee_stock。
任务引用的325索引/265把普通枪/266 default（201 stock、65 push）是旧54枪默认包
快照，详见DESIGN第4节；本轮没有用它覆盖实读值。可用 `/tacz guns` 看实际加载ID。

| GunId | 本体distance / default.distance / 总长 | 基础cooldown / 来源cooldown | prep | damage | knockback | angle | animation_type |
| --- | --- | --- | --- | --- | --- | --- | --- |
| tacz:ak47 | 1 / 1 / 2 | .7 / 0 | .1 | 1 | .5 | 40 | melee_push |
| tacz:m870 | 1.25 / 1 / 2.25 | .7 / 0（缺省） | .1 | 2 | .6 | 30 | melee_stock |
| tacz:m9a4 | 1 / 1 / 2 | .7 / 0 | .2 | 1 | .5 | 40 | melee_push |
| tacz:deagle | 无melee对象/default | 不适用 | — | — | — | — | 无动作，作为反例 |

deagle 是任务建议样例但本机实读没有default，不能伪写正向数字。M870/AK47的prep=.1，
接受后连续两次prep tick只减计数，第三次观察0才结算；接受与第一次tick相位待实机。
原始派生数字和七组复跑统计保存在工件 evidence，提交不包含官方/用户包资源。

## 实机验收矩阵（尚未执行）

先测 BDS 双端0.4.57，再逐组复测单人；单人不能替代握手/延迟/玩家owner motion。
本轮不操作用户存档；用户在隔离测试环境自行执行。

| 组 / 环境 | 步骤 | 通过条件 |
| --- | --- | --- |
| BDS优先：握手/开关 | 核对两端DLL SHA256与manifest，连接；查询开关默认1/0，开meleediag；0禁用再1恢复 | 无新必需handler断开；禁用无新伤害，旧prep取消；恢复新请求可用 |
| 输入/配置：BDS+单人 | AK47/M870单击V、长按、快速松按；deagle/空手；改Ctrl+U、精确修饰/Disabled/坏值/重复unloadKey；聊天/容器/失焦/暂停 | 一次边沿一意图，长按不连打，坏值一次诊断回默认/冲突Disabled，deagle不发动作；G/R/H/Alt+R仍原行为 |
| 冷却/prep：BDS先 | 保存accept/prep_tick/resolve/HP与冷却；.1/.2 prep、.5/1.2 cooldown；测试源prep>cooldown和零cooldown；重复/乱序/高延迟 | N次递减return后下一次才伤害；冷却从accept算含5ms；pending不覆盖、同tick只接受一次；拒绝/晚回执不永久锁 |
| 几何/LOS：BDS+单人 | L边界/严格角边界/贴脸/身后/侧后/上下pitch/大实体/多人同锥；墙、玻璃、门、半砖、栅栏、树叶、水逐项 | 每目标单独LOS；不沿子弹穿透名单；大实体与预筛规则一致；记录Java形状差异 |
| 伤害/关系：BDS优先 | 裸甲/护甲/无敌帧/受伤后再砍；PvP开关、队伍/宠物；创造攻击者/创造地面与飞行/旁观目标；零伤害测试源 | 一次普通伤害、无爆头穿甲/清帧；关系交引擎，飞行创造和旁观不推；零源只推无hurt，明确待测差异 |
| 击退：BDS优先+单人 | 地面/空中/已有速度/0、部分、完全抗性/贴墙/骑乘；玩家目标本人录速度与ID40窗口 | yaw方向、水平折半、地面Y≤.4、空中Y保留；target runtime/inputTick；一次显式motion、无双推/回拉，完整窗口排除稍后补包 |
| 互斥：BDS+单人 | reload/bolt/charge/ready/pending burst插V；同帧V+左键/R/G/H/Alt+R；ADS当前/退出残余、冲刺后V | 既有忙碌动作保持，V不取消；当前ADS客户端拒绝，残余/冲刺不额外拒绝；服务端伪造请求按Java门禁；同帧一个新动作且先于charge |
| 生命周期/协议：BDS先 | prep中换槽/换ID/库存同ID替换/同tickA→B→A/死亡重生/维度/重进/世界切换/包reload；旧回执晚到 | 旧prep不结算；已观察revision作废；无旧结果事件；无同ID等值替换的越界保证；再按能恢复 |
| 暂停：单人必须 | accept后暂停5秒再恢复，及无目标空挥后暂停；低TPS另测 | 不补发多次伤害，不把暂停5秒计冷却；记录边缘tick/低TPS差异 |
| 回归：BDS+单人 | AK47普通射击/ADS，M870霰弹和泵动，M107 recoil push，Taurus R/开火打断，Minigun供弹热量charge，刀类右键重击与trident末击，crawl | 既有通过项不退化；A无表现不等同没伤害，B动画/伤害仍原路径 |

## 离线验证与交付

`tests/MeleeStockTests.cpp` 覆盖codec边界/负序号/版本、重放乱序/预算、prep tick/冷却
5ms/prep>cooldown/同tick、scope逐项取消、world结果cursor/去重/超时、锁、Java门禁、
可改键/禁用/重复冲突、latch、几何多目标/身后/贴脸/大实体/LOS、抗性/Y/先推后hurt/
零正伤害分支；保留M1 oracle与既有完整707用例。原生适配源码契约检查覆盖玩家owner
与非玩家路径、无清帧、无子弹透射名单、charge前动作选择。

最终 client/server Release 均真实编译链接通过，symbol_missing=0、weak=0。
完整回归 **723用例 / 13,836,653断言，0失败、0跳过**，比基线707增加16用例。
测试EXE最后修改时间为2026-11-09 15:19:08 UTC，晚于全部源码/测试/资源和xmake.lua；
SHA256为 `04b3cf5b8ee0ead501c39647fb9e49c3fab5a901b41e4cf5121d60b2ed72c847`。

| Release DLL | SHA256 |
| --- | --- |
| client/tacz/tacz.dll | `9595f98361f9abdaed5c257d7f34bd25d514ea3a29eff689fd3a2e4b2a43aabb` |
| server/tacz/tacz.dll | `1c51deaec47d7d8e0cfa97fb9675b0ede67aab5c17eed77099748cd0ac5509f6` |

`check-packet-handlers.py`：24 packets; 0 missing required receiving handlers; 0 error(s)。
原生hook宏计数58→58；24个变更文本均CRLF / UTF-8无BOM，git diff --check通过。
两端工件各28文件，BP/RP逐文件hash与项目一致；各有SHA256SUMS。
最终收尾将每tick接受预算计数移到prep成功建立后，事件回调后的最终拒绝不消耗接受额度。
构建与复跑日志、EXE时间戳/校验值、主树干净状态、worktree清单见evidence/validation-summary.json。
离线测试不证明真实PvP/友伤、零伤害副作用、LOS全部方块或网络时序已验收。

工件根 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-melee-m3-artifacts`，
client/server各自tacz DLL/PDB/manifest与项目BP/RP、SHA256SUMS、evidence。
构建依次暂存client再server，最后恢复client配置；官方参考/用户枪包未复制进提交或工件。

## 0.4.59 逐目标诊断

新增默认关闭的逐目标几何/LOS 日志、原始旋转及 Python 汇总，不改判定、伤害或击退。
字段、预算、M870/AK47 对照步骤及代码初判见 [MELEE-DIAG-0.4.59](MELEE-DIAG-0.4.59.md)。
