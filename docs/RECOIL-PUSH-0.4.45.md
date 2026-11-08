# 0.4.45 — 枪本体 recoil push

状态：**🟨 已实现待验收；运动应用待实机预测验证**。从 `dev@51ac607`（0.4.44）创建独立 `feat-recoil-push`，目标 LeviLamina 26.60.3 / Minecraft Bedrock 1.26.60。没有部署、启停游戏/BDS、修改存档、push 或合并 dev；官方参考只读，不进入提交或工件。

## Java 1.2.0 逐项对照

参考根 `_reference/TACZ-1.2.0`，Java 路径前缀 `src/main/java/com/tacz/guns/`：

| 源码 | 规则与本版接入 |
| --- | --- |
| `resource/pojo/data/gun/GunData.java:47–49,190` | `recoil_push` 缺省 null；旧包缺字段/null 不启用 |
| `resource/pojo/data/gun/GunRecoilPushData.java:9–25` | ground/air 默认 0；sneak/crawl 默认 null，分别回退 ground；per_projectile=false；projectile_multiplier=1 |
| 同文件 `43–89` | air → crawl → sneak → ground；选中项先 clamp[0,4]；per_projectile 时乘 `max(bulletAmount,1)*max(projectile_multiplier,0)`，最终再 clamp[0,4]；负 multiplier 归 0 |
| `item/ModernKineticGunScriptAPI.java:161–216` | 实际 cycle 先生命/原枪、允许击发、扣弹，再 heat，再瞄向/push，再 pellet loop；heat 失败、无弹和旧 cycle 没有 push；consume=false 的合法脚本 cycle 仍推 |
| 同文件 `219–238` | 只推 Player，乘员跳过；Java `crawling=!isSwimming && pose==SWIMMING`、`onGround=player.onGround || crawling`；速度为 `v-directionFromRotation(pitch,yaw)*strength`，保留垂直分量，不乘 elapsed，不传位置/teleport |
| `resource/modifier/custom/RecoilPushModifier.java:31–40` | Java 配件遍历最后一个非 null **整对象替换**；本版仅枪本体，阶段 7 再接真实配件缓存与遍历顺序 |

与 [设计第 3/6/7 节](DESIGN-1.2.0-STAGE4-REMAINING.md) 无核心规则冲突。设计表中的候选 recoil push 版本 0.4.44 已被 BDS 连接修复使用，本版按任务采用 0.4.45。Java getter 未全面显式拒绝非有限数；本版解析时严格拒绝任一非有限 recoil_push 数值，抛一个 ParseError，由现有 loader 对该数据文件报告一次并跳过；应用纯规则也拒绝非有限源值、方向或速度。非法数据处理是明确的健壮性差异，不称 Java 相同。有限正数倍率乘积溢出按 Java 最终 clamp 饱和到 4，零强度仍保持 0。

默认包只读复核：`data/tacz/data/guns/m107_data.json` 与 `m95_data.json` 均 ground=.05、air=.25、sneak=.025、crawl=0。`data/tacz/data/attachments/ammo_mod_overpressure_recoil_data.json` 和 `data/tacz/data/guns/db_short_data.json` 的专属配件含 .02/.1/.02/.02、per_projectile=true、multiplier=.35；**这些配件字段本版不生效**。AK47 的注释示例不启用功能。不复制官方 JSON/资源，测试直接读取参考树。

## 共享瞄向、运动与生命周期

`src/gun/RecoilPush.h` 是无引擎依赖的规则：姿态优先级、`nativeCrawl(isCrawling,isSwimming)`、crawl 当地面、乘员/非 Player 过滤、双重 clamp、pellet 倍率、非有限值拒绝与总速度合成。方向复用 `gun/HitInput.h::directionFromRotation`，yaw=0 面向 +Z、yaw=90 面向 -X，pitch 正向下；推力为该方向的负向。

`BulletSystem.cpp::roundAim(Player&)` 将原来 fire 内的 input 快照、真实 rotation、眼高与 feet 采样集中到一处，返回 `AuthInputRing + gun::RoundAim` 值。`Shooter.cpp::fireRound` 只在扣弹与 heat 成功后调用一次，并把同一份未散布 direction 给 push，把同一份 aim/input 给 `bullet::fire` 的所有 pellet 和命中诊断。准备期 `RoundInaccuracy`、auth-input 眼高/位置假设、零 shooter inheritance 及 heat 冷却既有语义保持。spawnEntity 失败也可能已经 push，这是 Java 生成前时机，不承诺事务回滚。

运动复用 `AmmoExplosion.cpp:117–121` 已有路径：读取 `getPosDelta()`，加负向 impulse 得到新的**总速度**，普通虚调用 `lerpMotion(Vec3)`，随后 `sendMotionPacketIfNeeded()`。不直调 `$` thunk，不新增 hook/RVA/LL 符号、自定义包、客户端加速度或第二次 push。`getVehicle()!=nullptr` 表示乘员并跳过（SDK 的 `isPassenger(Actor const&)` 是问指定实体是否为自己的乘客，不能当无参数状态用）。

HeldContext 额外保留比较用 actor 身份与 dimension，现有 sameHold 一起校验；换维度使 selectionGeneration 失效并取消旧 shots，死亡/复活观察也失效，防止延迟 cycle 在新生命/维度执行。离线 VM 覆盖无弹/脚本拒射/heat 失败/旧任务/死亡/consume=false；实际原生事件时序仍需验收。未声称解决主动卸弹所需的同槽同 ID 等值物品替换身份门槛。

推力立即应用，没有等待以后执行的增量队列。诊断只保留值（不持有 Player 指针），断线/世界停止随 shooter state 清理，死亡/actor 替换/换维度清诊断样本；关闭或重开诊断 revision 也废弃旧样本。客户端位置采样按 world token、actor、dimension、生命及 revision 分隔。

## 原生预测风险与 SDK 证据

SDK client 根 `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include/mc/`，server 同版本 `82fcbbb50d8d4c1db9747f6043bc696b/include/mc/`；两端分别链接复核：

| 声明 | 可证明 / 尚不能证明 |
| --- | --- |
| `world/actor/Actor.h:183,394,546` | getPosDelta 读状态组件；lerpMotion/sendMotionPacketIfNeeded 是虚函数，项目已有调用；需传总速度 |
| `world/actor/player/Player.h:659` | Player 覆盖 sendMotionPacketIfNeeded；没有证明所有者预测会接受此次 recoil |
| `world/actor/Actor.h:868` | getVehicle 为 MCAPI，已有爆炸/命中路径使用 |
| `network/packet/SetActorMotionPacketPayload.h` | 含 motion 和 PlayerInputTick；声明不足以证明游戏对主动射击反冲的预测合并行为 |

**没有“原生路径一定被预测覆盖”的 SDK 证据，也没有“已可靠推动本地玩家”的运行证据。** 双端链接通过只能证明调用可用。按设计先交付原生路径，等待用户实机；若原生速度写入后位置没有相应响应，停止升级，不加第二套客户端推力。候选后续是只读调查 PlayerInputTick、原生运动包的所有者路径与输入纠正；若最终需要自定义消息，须主代理另决策并设计权威 cycle/scope/去重及预测合并，不在本版实施。

## 只读诊断与如何判定预测吞力

默认关闭。管理员执行 `/tacz rdebug recoilpush 1` 开启，`/tacz rdebug recoilpush 0` 关闭；再次 1 会使旧 follow 样本失效。服务端每次非零实际 push 打印：

```text
[recoil-push] gun=... type=ground|air|sneak|crawl strength=... dir=(x,y,z) vBefore=(x,y,z) vAfter=(x,y,z) tick=... passenger=false player=...
[recoil-push-follow] gun=... tick=... shotTick=... age=1|2|3 posDelta=(x,y,z) pos=(x,y,z) displacement=(x,y,z) player=...
```

`vAfter` 是交给引擎的总速度；follow `posDelta` 是后续实际 `getPosDelta()`，`pos` 是服务端权威位置，`displacement` 是从上次样本到当前样本的位置差。现有 tick 为 **native subTick 前**采样；age 1/2/3 是 push 后三个不同服务端 tick，不冒充引擎移动后的同帧。零强度、无配置、乘员或失败 cycle 不出现 `[recoil-push]`，因此没有 follow。

单人/集成客户端共享该进程的诊断开关，在现有每帧回调读本地玩家位置变化，打印 `[recoil-push-client] tick= pos=(...) displacement=(...) posDelta=(...)`；只读，不添加速度。连接远端 BDS 时，服务端命令**不会开启另一客户端进程的开关**；没有为诊断新增包。本版远端主要看服务器权威位置和玩家实际观察。

判断方法：在平地开阔区域不按移动键，水平单发 M107/M95，比较开枪前后水平位移与不射击基线；再在空中水平开枪比较 .25 分支。先检查 `vAfter-vBefore == -dir*strength`；接着检查后 3 tick 权威位置是否出现对应负向位移、本地画面/位置是否一致。有设置值而后续速度立即恢复且权威位置没有相应位移，尤其空中也复现，是预测吞力的候选证据；收集完整日志与条件交主代理调查。`getPosDelta()` 非零本身不等于玩家已被推动。摩擦、重力、碰撞、主动移动和网络纠正都可能改变速度，不要求三帧速度恒等；地面 .05 很小，勿只凭一次肉眼感受断言失败。连续射击与普通移动日志会叠加，诊断完成后关闭。

## 离线验证与工件

新增 synthetic 规则/VM 测试覆盖 null/缺字段/默认值、sneak/crawl 回退、air 优先、crawl 视作 ground、双重 clamp、负 multiplier、pellet 负/0/1/多、非有限值、有限正乘积溢出、yaw 四象限和 pitch 上下、共享 aim 快照、非零初速度叠加、每 cycle 一次、consume=false、拒射/无弹/heat 失败/陈旧任务/死亡；M107/M95 从只读默认包加载。

最终显式 `xmake build -y tacz-tests` 并直接运行 `build/windows/x64/release/tacz-tests.exe`：**627 用例 / 13,663,892 断言全通过**（基线 619 / 13,663,603；新增 8 用例 / 289 断言）。最终源码 UTC `2026-11-08T02:18:21.1800572Z`，EXE UTC `2026-11-08T02:20:56.8343029Z`，严格晚于最后源码修改。首轮 626 用例全通过后补 loader 单诊断用例，最终全量重跑通过。`python scripts/check-packet-handlers.py`：22 packets、0 missing required handlers、0 errors。

双端 symbol_missing client/server 均 `missing=0`、`weak=0`。DLL SHA256：client `DE15C6D8BC94BCE236142523A5EE405C5445B30238CE4D4F399D6F71AD518E61`；server `4DACEE8084FF5A090F6198E949EEF0F24C8B9EED72F77EF1A4C7196B11A3A5F`。完整工件与 evidence 校验和在 artifact 根 `SHA256SUMS`。

工件目录为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-recoil-push-artifacts`，client/server 各自 `tacz/`，包含 DLL/PDB/生成 manifest 与项目 packs；evidence 保存原始构建、测试、符号报告、时间戳、包处理器检查，SHA256SUMS 覆盖交付文件。不是部署目录。

## 用户验收步骤（待执行）

1. 在隔离测试世界加载双端 0.4.45 与 TACZ 1.2.0 默认枪包，creative 给枪和弹药。先 `/tacz guns` 核对实际 ID，再例如 `/tacz give gun tacz:m107`、`/tacz give gun tacz:m95`（命令解析器若拒绝冒号，ID 加双引号，如 `"tacz:m107"`）；持枪 `/tacz ammo 64` 自动给予该枪对应的实体弹药，或 `/tacz give ammo "<ammoId>" <count>` 指定弹药 ID，然后装填。创造模式默认仍消耗枪内弹药，避免空枪误判。
2. 开 `/tacz rdebug recoilpush 1`，空旷平地水平单发：ground=.05；蹲伏=sneak .025。面向四个方向、向上/向下射击，推力应与未散布弹道方向相反，垂直分量正确；ADS 不改变本体强度。
3. 跳起空中水平单发应选 air=.25；比较相同跳跃不射击基线。静止、移动和连续射击都看 3 tick 权威位移，确认叠速且没有双推。墙/低顶、水中/飞行另测碰撞和重力影响。
4. 在一格高通道由原生机制趴下，M107/M95 crawl_strength=0，正常击发但不出现 push/follow；不按 C 主动控制。进水真正游泳不能误选 crawl。乘船/矿车可正常开枪但不推乘员，无 push 日志。
5. 单发/burst 每实际 cycle 一次；synthetic per_projectile 霰弹验证开关及倍率，默认包配件字段本版不生效。旧无字段枪（如 AK47）与之前行为相同。
6. 无弹、拒射、heat 回调失败、切枪后旧 cycle 不推；合法 consume=false 脚本仍随实际 cycle 推。快速切枪/死亡复活/换维度/退出重进后不得出现旧增量或旧 follow。常规换弹、热量/库存冷却、charge 与 LIE 散布回归。
7. 关闭诊断。记录实际位移、日志和环境；单人预测验收通过后才推进。BDS 多人延迟/丢包、其他玩家观察归阶段 8，未测不标通过；本任务不自行部署或启动 BDS。
