# 0.4.31 蓄力（已实现，待实机验收）

基线：`dev aa92235`；独立分支 `mech-charge`；LL 26.60.3 / MC 1.26.60。日期：2026-11-07。版本直接从0.4.28到0.4.31，0.4.29爆炸、0.4.30过热由并行任务负责，本分支未混入它们。

## Java行为与实现对照

Java路径相对 `_reference/TACZ/src/main/java/com/tacz/guns/`。

| 项目 | Java依据与行为 | 本分支 |
| --- | --- | --- |
| 配置 | `resource/pojo/data/gun/GunData.java:123–130`：按FireMode存ChargeData，当前模式无配置则普通射击；`ChargeData.java:6–25` 默认auto、increase=.2/tick、decrease=.5/tick、decrease_on_fire=0、max=1、threshold=.6、charge_during_cooldown=true | 新增pack/ChargeData.h；GunData.charging为结构化map；GunPackParser逐字段解析。未知type保留null，由状态机拒绝 |
| 开始/维持 | `client/input/ShootKey.java:53–76`：客户端tick END按住且（连续模式或上次未成功）才蓄力；SEMI成功前可重复尝试，成功后按住不再蓄力 | ChargeState::input/tick/fired记录held/succeeded，每服务端tick一次，不随帧率增加 |
| AUTO | `client/gameplay/LocalPlayerShoot.java:80–88`：按住增长到max并请求射击，提前松开按decrease衰减，threshold不控制AUTO | 满蓄力后服务端发单次grant，客户端走原射击路径 |
| HOLD | 同文件89–99：按住增长但不自动发射；松开或canCharge不满足时，冷却允许且progress>=threshold才请求射击，此时不先衰减；不足则衰减 | 保留阈值等号、release前量、残量语义；被reload/draw/bolt/ammo门禁阻止时不授予有效grant |
| DELAY | 同文件100–108：按下后progress>0即继续增长，松开不取消，达到max请求射击 | 正常松开继续；生命周期边界仍强制取消 |
| 射后量 | 同文件168–175：DELAY归零，其它扣decrease_on_fire下限0；HOLD残量>=threshold时即使松开仍可继续发射（默认枪JSON明确说明） | progress与firedProgress分离，成功消费一次grant；连续AUTO可保留满蓄力 |
| 时间/冷却 | 每50ms增加绝对量，无独立duration；75–76行不允许冷却中蓄力时要求cooldown<50ms | 服务端20TPS时相同tick数，但grant仅冷却为0时授予；比Java预排<50ms保守，增加发布→客户端请求往返 |
| 门禁 | 181–237行检查reload/draw/bolt/melee/no ammo/overheat；冲刺只在最终射击检查，不阻止蓄力 | tickCharge复用本基线draw/reload/bolt/ammo，最终handleShoot保留原冲刺/射速/网络校验；heat/inventory并行合并点见下 |
| 换弹 | `LocalPlayerReload.java:69–89`：通过状态锁/100ms/弹药检查后清chargeProgress；蓄力本身不锁射击，所以可按R | 客户端reload获准时清本地scope，服务端实际开始reload后clear；保留原Lua取消换弹流程 |
| ADS/切枪/检视 | preCheck不禁ADS；`LocalPlayerDraw.java:104–116`清progress；默认inspect.update以isCharging退出检视；Taurus状态机以isCharging驱动charge_in/charge_out | ADS规则不改；切枪取消；真实动画输入驱动包脚本，不硬编码充能clip |
| 数据Lua | `item/ModernKineticGunScriptAPI.java:385–426`：getChargeProgress（击发前量，非射击期间无意义）、hasChargeData、getMaxCharge、getFireThreshold、getChargeRatio（0..1） | ScriptApi/GunLogic接五方法，按当前fire mode查配置；firedProgress在成功射击时写入 |
| 动画Lua | `GunAnimationStateContext.java:408–439`：isCharging/getChargeProgress来自客户端holder，max/threshold来自当前模式配置 | AnimationContext/GunAnimation填四真实值，收枪时清charging/progress |
| Java服务端 | `entity/shooter/LivingEntityShoot.java:104–107,153,161–221`：不追踪扳机，消息带float；校验finite、>=min(threshold,max)、理论上限+4ticks，再写ShooterDataHolder.chargeProgress | 按任务要求有意改为服务端权威，客户端不报进度/时间；服务端tick推进后发grant，不照搬Java宽松上限算法 |
| Java同步 | `network/message/ClientMessagePlayerShoot.java`发timestamp+progress；客户端progress与服务端firedProgress分开，原SyncedEntityData无charge键 | 沿用现有SyncedShooterData delta/full owner+tracking，追加progress/isCharging/ready/sequence/scope |

非法负值/非有限/max<=0/未知type不推进，避免NaN/Infinity进入同步；解析仍保留数值便于诊断。

## 网络与生命周期

新增required `ChargeInputPacket`，**Side=Server（接收端）**，包含active/held/slot/GunId/scope，只在输入改变时发送。服务端鉴权sender，匹配自己的槽位/物品；active=false区分菜单与HOLD正常松开，菜单不造成松开击发。scope仅标记客户端本次上下文以过滤旧同步，不参与计算；scope改变清旧状态。

ShootPacket追加服务端grant序号，PacketVersion=1。SyncedShooterDataPacket的schema追加五键，PacketVersion=1、ProtocolRevision=2；旧端必须由LL握手拒绝，不能混用。PacketContract加入新包方向断言；当前20包：Server11（required9/optional2）、Client9（required6/optional3）、Both0。

grant只接受一次，拒绝后下个符合条件tick重新发新序号；clear保留单调序号，切枪不复用。客户端仅为新grant播放一次原射击表现，普通枪原帧驱动不变。客户端旧scope同步不会给新枪发射；服务端仍再次检查draw/reload/bolt/sprint/ammo/network/cooldown。

复用现有世界、actor、life、dimension、selection reset，菜单inactive、fire-select、reload清理；服务端death/respawn通过原事件队列清理，避免射击中死亡回调重入mutex；disconnect、ServerStopping/disable清理。没有新增hook或跨帧保留actor引用。

## 六把审计枪与合并边界

`GUNS-0.3.19.md`静态审计包含 `ccrp:requiem`、`sfms:s10exodus`、`sfms:s10exodus_red`、`tacz:rhino357`、`tacz:taurus500`、`tacz:taurus943`。默认三枪是semi AUTO且不允许冷却中蓄力，Rhino/Taurus943 .1×3tick=.3（约150ms），Taurus500 .1×5tick=.5（约250ms）；均使用tacz:taurus500_state_machine。外部三枪没有作为本次测试依赖，未读取游戏mods目录；SFMS还依赖过热实现。

合并冲突定位：

- Shooter.cpp：ShooterState顶部；scriptApi初始/refresh；observeSelection清理；handleShoot校验/消费；handleReload清理；新增tickCharge；publishShooterData五键；tick调用；ChargeInputHandler；ShootHandler拒绝后重授；FireSelectHandler。
- ClientShooter.cpp：input/view scope变量与清理；reload；shoot附加序号；frame reset/lifecycle/input/charge分支；clearSyncedData；animationTiming。ClientShooter.h的AnimationTiming加四字段。
- SyncedShooterData.h：原八键后追加五键、类型/default/accessor/ProducedKeys；并行heat键要一起保留且双端顺序一致，schema tests也需合并。
- ScriptApi.h/GunLogic.cpp：五个charge方法与firedProgress；AnimationStateMachine.h/.cpp接四值，heat占位仍保留；GunAnimation.cpp填四字段。
- GunData.h/GunPackParser.cpp只改charging，其余字段不重排。
- **与过热/背包供弹合并后，tickCharge.canCharge必须改用最终ammo可用门禁（inventory/dummy/creative）并检查overheat locked；handleShoot保留并行heat检查。** 当前基线无对应状态/API，不能假造。默认三把蓄力左轮不依赖inventory/heat。

## 测试与验收

Synthetic覆盖三模式、阈值等号、提前松开、SEMI成功锁、连续AUTO残量、冷却策略、打断与旧grant拒绝、非法值、同步/world隔离、Lua五方法及动画四值；reference默认包验证三枪真实charging配置。完整`tacz-tests` **505用例 / 1,330,376断言，0失败、0跳过，退出码0**。这是离线逻辑和编译验证，不代表游戏内手感/时序/多人同步已验收。

用户实机清单（同版两端，单人与BDS）：

1. Rhino357短按不足3ticks不发，按住约150ms后一枪、继续按住不连发，松开再按再射；弹药/声音/后坐力只一次。
2. Taurus500约250ms、Taurus943约150ms；观察charge_in、短按charge_out、检视被充能打断，无Lua错误；评估权威往返延迟手感。
3. 冷却中按住/连点、空弹/最后一发、两种换弹及充能中R、ADS/松ADS、冲刺恢复射击。
4. 充能中切枪（同GunId不同槽也测）、开背包/聊天/暂停菜单、死亡重生、换维度、退出重进；旧充能不带入新枪/新世界，菜单不导致HOLD击发。
5. 独立临时测试包用HOLD验证阈值前/等号/满蓄松开及残量连射，用DELAY短按后完成且一枪、切枪/菜单/死亡取消。默认三枪均AUTO，不能据它们宣称HOLD/DELAY实机通过。
6. AK47/Glock/M16A4/Kar98开火、连发、换弹、拉栓回归；同版握手成功、旧版不兼容拒绝符合预期。

未部署/启停游戏或BDS/碰hi3或用户存档/push/合并dev。无新hook、RVA、按值placeholder类型或LL符号申请。

## 最终构建与产物

最终按server→client Release构建成功，symbol_missing分别0/0（40/63个对象），保留client Release配置。505用例/1,330,376断言全通过。产物为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/mech-charge-artifacts`，含双端DLL/PDB/manifest、packs、evidence日志/报告及SHA256SUMS。

| DLL | SHA256 |
| --- | --- |
| server/tacz.dll | `334C2CDEA0C96489E6B516C97159B3995F8111C786874FAB8904D3C0BB2CF423` |
| client/tacz.dll | `B1A907A81FAF9BDBEF4FF9F56A6DE8A558EDB8B12C4D79885238589AF98C33CC` |
