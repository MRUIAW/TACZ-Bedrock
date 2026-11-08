# 0.4.54：刀类击退、射程和延迟取证与修复

基线 `dev@2a1a549`（0.4.53），分支 `fix-melee-feel`，2026-11-08。目标为 MC 1.26.60 / LeviLamina 26.60.3。用户在 BDS 的 0.4.53 反馈是本次调查输入；本版本尚未部署或实机验收。已确认的击退强度丢失与碰撞边界差异已修；基础射程一致，不加速、不延寿；任务调度相位差异保留既有用户决定，未声称延迟全部修复。

## 取证输入与复核方式

- 先读 `MELEE-BLADE-0.4.52.md`、`DESIGN-MELEE.md` 第 3、6.1、8 节、`RECOIL-MOTION-PACKET-0.4.49.md`、`VALIDATION.md`，随后追读 `SHOOT-0.4.11.md:177–210` 的已接受调度相位差异。
- 下文 J 为只读 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；参考提交 `618c927`。用户包只读根为 `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/mods/tacz/gunpacks/`。M 为其中 `[Tacz1.1.8+]MS-Mobius Gunspack v1.5.8/data/sfms/`，C 为 `Cyber Armorer-1.1.5_for114/data/cyber_armorer/`。
- Java 原版体：本机 Gradle `forge_gradle/mcp_repo/net/minecraft/joined/1.20.1-20230612.114412/joined-1.20.1-20230612.114412-srg.jar`，用 `javap -c -p` 只读检查 `LivingEntity`、`AABB`。`m_6469_`=hurt、`m_147240_`=knockback、`m_82371_`=clip。补丁核对为 MinecraftForge 官方 1.20.1 分支 `patches/minecraft/net/minecraft/world/entity/LivingEntity.java.patch`，1386 行附近：event 替换参数发生在抗性乘法之前。未把官方类/脚本复制进提交或交付包。
- `scripts/melee-feel-evidence.py` 复算已安装样本的派生数值；`tests/MeleeFeelTests.cpp` 使用独立数值/平面 oracle。另直接编译 J 的 `CycleTaskHelper.java`，仅以临时可控 GunTime stub 替换时钟，得到下文延迟 CSV；临时 Java harness 在工件外的 `opencode/melee-java-oracle`，提交不含参考资源。

## 取证 A：击退链与数值

### 证据 → 结论

J `entity/EntityKineticBullet.java:447–455` 在 `tacAttackEntity` 外设置/恢复 `KnockBackModifier`。`mixin/common/LivingEntityMixin.java:269–282` 只是字段存取，**真正替换强度的是 `event/KnockbackChange.java:11–16` 的 Forge LivingKnockBackEvent 监听器**，没有另一处替换 knockback 参数的 TACZ mixin。Forge 在原版 knockback 入口以 event strength/ratio 覆盖参数，之后才乘 `(1−KNOCKBACK_RESISTANCE)`。

原版 hurt 的方向参数为攻击者世界位置减目标位置的 X/Z（不是弹丸方向，也不是攻击者 yaw）。J `init/ModDamageTypes.java:27–28` 将 bullet 放 directEntity，将 shooter 放造成伤害的 entity；原版 hurt 使用后者。近乎重合时水平距离平方 `<1e-4`，原版重复抽样 `(random−random)×.01` 直到满足阈值。knockback 将水平 ratio 归一化；strength<=0 直接返回，不对旧速度折半。

令 `s=k(1−r)`、`d=normalize(attackerXZ−targetXZ)`，原版总速度为：

```text
vx' = vx/2 − d.x*s
vz' = vz/2 − d.z*s
vy' = onGround ? min(0.4, vy/2+s) : vy
```

无抗性、静止、地面、攻击者在目标 −Z 方向：`k=.1` 一次为 `(0,.1,.1)` 格/tick；50% 抗性一次 `(0,.05,.05)`；100% 抗性速度不变。空中保留原 Y。固定方向、固定 grounded、无两次调用间物理积分时，n 次水平速度为 `2s(1−2^-n)`，不能用 `.1×20=2`。

| 调用数 n | k=.1、r=0 的水平总速度 | 固定地面时 Y |
|---:|---:|---:|
| 1 | .1000000000 | .1000000000 |
| 2 | .1500000000 | .1500000000 |
| 20 | .1999998093 | .1999998093 |
| 40 | .2000000000（约 .199999999999818） | 同左 |

**同 tick 次数证据**：J `EntityKineticBullet.java:592–605` 在普通段和穿甲段前分别清 `invulnerableTime=0`；没有 pellet/目标/tick 去重。原版 hurt 的“新受伤”分支因此每段都可能击退。katana 每 pellet 总伤害 100/20=5，普通/穿甲为4/1；若目标持续存活、所有20颗均命中且两段均获准，可达40次调用。原版/Forge 的保护、盾、取消事件、死亡会减少次数；20颗并不保证全命中。Bedrock `applyDamage` 同样每段清 `mInvulnerableTime/mLastHurt`，旧路径却只给普通段传 `b.knockback>0`，穿甲段 false。因此旧路径至多20次默认击退，新路径每个获准的正伤害段各按配置计算，至多40次，不做同 tick 去重。

**保留的伤害边界**：本移植原有 `amount<=0` 不调用 hurt，继续保留。Java 仍调用零额伤害的 hurt；原版外层即使内部伤害为零也可能产生击退/其它副作用。为防拒绝的 PvP/无敌目标被手动推动，新实现只在 Bedrock hurt 返回成功的正额伤害段应用；不声称完整复刻 Java 零额、盾/事件或插件副作用。katana 两段均为正，不受零段差异影响。致命段非玩家可写最终速度；玩家若已经死亡不会发 owner motion。

**Bedrock 默认量待实机**：SDK `HurtParameters.h:12–15` 只有 mKnockback、mIgnition、optional mAimDirection、mExtraKnockbackPower 声明，无强度语义函数体。现有验收记录没有默认 hurt 速度数字，不能声称默认一定 .4，亦不能声称已经测得“4倍/20倍”。若默认水平强度恰为 .4 且同样折半，则静止单次是 Java .1 的4倍、20次接近 .8 对 Java40次接近 .2，仍约4倍；这只是条件推算，实际倍数待日志。

### 修改 → 影响面

默认 `/tacz rdebug bulletknockback 1`：所有子弹普通/穿甲段都用 `HurtParameters(false,false)` 先让引擎决定伤害是否获准，成功后读取目标 `SharedAttributes::KNOCKBACK_RESISTANCE()` 的 typed 当前值，按上式写总速度。抗性缺失按0；异常/非有限值拒绝；正常抗性范围0–1。每段 hurt 后重新 fetch 目标与维度。非玩家使用既有 `lerpMotion + sendMotionPacketIfNeeded`；玩家使用0.4.49已验证路径的工厂创建 SetActorMotion，只发目标本人，runtime/input/replay tick 全部来自目标，发送前检查生命、移除、断线、维度请求并核对速度读回。没有构造 KnockbackParameters，没有增加 hook/RVA/LL 符号申请或自定义包。

开关0精确保留原强度开关策略：普通段 `knockback>0`、穿甲段 false。进程内 atomic，默认1，不持久化。另加 `/tacz rdebug bulletknockbackdiag 1|0`，默认0，每次开启最多512个伤害段日志，重新1可续采。行含 serial/tick/GunId/目标ID/part/amount/applied/strength/resistance/ground/ratio/before/after，故可用开关0直接量化引擎默认 hurt 运动；有限日志不能证明后续网络没有补发。

影响不按刀 ID 特判：安装默认 AK47 `knockback=0,pellets=1`，mantis为0/7，均保持不击退；M870为.15/9，katana为.1/20，sword为.15/5，baton为.1/4，trident为.2/5。普通枪过去有总体命中验收，没有逐枪击退强度/速度验收数字；**M870等正击退霰弹/普通枪会变化，必须回归**。爆炸范围伤害/impulse 的 `AmmoExplosion.cpp` 未修改；爆炸弹的直接子弹命中仍属于统一修复影响面。每个正额成功段可发送一次 owner motion，katana对高血量玩家最多40次/挥，包交付、同tick多包和晚到回拉须实机，未合并成一次冲量或做次数削减。

### 验收步骤

1. 同一物种、同一装备/抗性、相同地面、相同血量，目标站定。先用0并开diag，katana每次一挥，记录实际命中pellet与normal/piercing成功数及速度，再用1重复；排除AI行走、其它伤害、击杀、移动地面差异。单次默认增量以普通段 before/after 为准，不能拿最终位移倒推出强度。
2. 使用无抗性、部分抗性、完全抗性目标与空中目标，检查首段和连续段的公式、Y上限与空中Y保留；高血量目标用于覆盖20颗，普通生物死亡样本不能宣称40次齐全。
3. BDS与单人分别测玩家受击：核对目标runtime、目标已处理tick及客户端位移；不能只有服务端非零。每个成功段最多一次显式调用，但仍须排除引擎稍后补包和旧速度回拉。拒绝PvP/创造/死亡/切维度不强推。
4. 回归AK47、M870/多弹丸普通霰弹、M107 recoil push以及RPG/M320直接命中与范围爆炸。完成后关diag并恢复行为开关1。

## 取证 B：距离、步进与碰撞

### 证据 → 结论

J `ModernKineticGunScriptAPI.java:148–151`：AmmoSpeedModifier cache → AMMO_SPEED脚本修饰 → global倍率 → `/20` → projectileSpeedMultiplier → clamp `[0,Float.MAX_VALUE]`。**没有2格/tick封顶**。`config/common/AmmoConfig.java:74` 默认 global=2；`resource/modifier/custom/AmmoSpeedModifier.java:43–57` 先加 fire_mode_adjust.speed，再评估配件 modifier。inaccuracy只改方向/默认随机散布，不修改processedSpeed；barrel表示膛内弹/弹药门禁，不是速度上限。Bedrock `ShootRules.h::bulletSpeedPerTick` 同样 `(speed+fireModeAdjust.speed)×2/20`。完整配件与脚本属性速度修饰仍是既有未实现范围；下表是默认倍率、无速度配件/属性修改、静止射手、干燥环境和无随机散布的基础射线。

J `EntityKineticBullet.java:187,245–291,309–355` 先super.tick（tickCount增1）→扫描当前pos至pos+velocity，方块截断后查实体→移动→阻力/重力→`tickCount>=life−1`丢弃。life=max(1,(int)(秒×20))，实际扫描段数=max(1,life−1)。Bedrock 在同一次bullet tick先扫描 `next()`，之后`step()`增age/移动/衰减并按同一边界结束；**第一tick已检测，终止tick也已检测，没有少一段**。新生弹丸加入vector后等下一次既有bullet监听器驱动，不因原生视觉每5tick放置而等5tick才算伤害。

| 样本 | pack speed | life秒 | 两端格/tick | 两端life tick | 两端扫描段数 | Java总路径/Bedrock总路径（格） |
|---|---:|---:|---:|---:|---:|---:|
| katana | 15 | .18 | 1.5 | 3 | 2 | 2.9850000143 / 2.9850000143 |
| mantis_blade | 60 | .1 | 6 | 2 | 1 | 6 / 6 |
| sword_life | 60 | .1 | 6 | 2 | 1 | 6 / 6 |
| emergency_baton | 60 | .1 | 6 | 2 | 1 | 6 / 6 |
| trident_dea | 70 | .1 | 7 | 2 | 1 | 7 / 7 |

katana friction=.01F，首段1.5，次段 `1.5×(1−.01F)`；float减法结果推广为double。`calcSpread` 的横向偏移使离轴pellet前向投影更短；上述是路径长度上限，不能当所有20颗的正前方距离。静止宽.6目标中心在2/2.5/3格，正前向射线都能碰前表面（1.7/2.2/2.7）；中心3.3（前表面3.0）不碰。若“距离”定义为前表面，2/2.5命中、3.0不命中。离线oracle逐段对比这一差别，而非用目标中心与路径长度直接比较。

J `util/EntityUtil.java:30,62,94–96` 的 `inflate(1)` 是候选扫描，不是目标命中箱膨胀。Java子弹尺寸.0625×.0625；候选为当前位置子弹AABB沿完整velocity expandTowards再inflate(1)。两端精判均为线段与 `fixedHitbox` 求交，静止目标不额外inflate；站立玩家Y扩.0625，移动延展/−5velocity偏移相同（骑乘另−2.5，玩家+3等既有规则）。pierce=1取最近目标后消失；sword/trident实际pierce=99，mantis=2，不能全按1描述。

两处确定差异：旧Bedrock候选是无尺寸的起终点框±1，且方块截断后缩短；新候选采用Java .03125水平半宽/.0625高和完整velocity。旧 `BulletHit.h::clip` slab算法用1e-12方向阈值、无边缘容差、含终点；原版AABB逐进入平面用方向阈值1e-7、其它两坐标允许±1e-7、严格`0<t<1`。例如x在盒边外5e-8的平行射线，Java命中而旧实现漏；外2e-7则均漏；恰在段终点进入，Java漏而旧实现命中。另用本机原版SRG jar直接运行AABB四点探针，输出依次为 `true/false/false/false`（边外5e-8、边外2e-7、恰好终点、表面起步），保存于 `evidence/java-aabb-oracle.txt`。

### 修改 → 影响面 → 验收

以无游戏依赖的 `bulletScanBox` 和逐进入平面clip对齐上述边界；测试含10,000组独立六平面oracle、微小分量、边缘容差、端点、起点贴面/盒内、每tick位置与真实样本射程。**未修改速度、life、摩擦或目标尺寸**。共用clip也用于爆炸可视采样的相同几何运算，故只有上述极小边界语义随之对齐；爆炸伤害/impulse公式不变，既有爆炸测试全量回归。

这些微小边界修复不能证明已解决用户所有“稍短/不太对”观感。仍须站定/移动、高低差、贴身、窄目标、贴墙对照；Bedrock真实生物AABB/眼高、PRE相位的运动采样、PvP回溯缺失、射手零运动继承均为已有移植差异。使用 `/tacz hitdiag server 1` 和 `client 1` 逐挥重开（64行预算会被20颗消耗），保存raw/fixedGameplay/实际segment与目标距离，区分箱体、运动偏移和范围，不凭观感扩大数值。

## 取证 C：延迟来源与保留差异

### 字段/单位证据

M `scripts/katana_logic.lua:10–16` 读取 `shoot_delay=.3` 并自行×1000，传入safeAsyncTask的请求是300ms；data中的`heavy_delay=12`未在该脚本使用。M `jumonji_yari_mk1_logic.lua:29–112` 没有读取script_param；轻击600ms，第一次ADS重击并列700/4000ms，第二次重击600ms后嵌套8000→7000→8000ms，都是**毫秒字面量**，并有adjustShootInterval(300/2000)影响后续扳机冷却。没有heavy_delay被解释为tick、双乘1000或额外叠加的证据。

J `resource/pojo/data/gun/GunData.java:134` 是`Map<String,Object>`；`resource/index/CommonGunIndex.java:119–123` 用 CoerceJavaToLua 原值转LuaTable；`ModernKineticGunScriptAPI.java:727–729` 返回LuaTable，无任何时间单位转换。Bedrock `GunLogic.cpp::paramsFor` 同样将JSON对象原值转table。字段名不规定单位，单位由作者脚本消费决定。

J `safeAsyncTask:733–743` 明确主线程、TPS粒度，委托CycleTaskHelper，**不是ScheduledExecutor按毫秒准点执行**。J CycleTaskHelper和Bedrock CycleTasks均以float秒比较；delay分支每次减“从创建时刻起的累计elapsed”，却不更新timestamp，之后把delay清0再减它。这是现存Java算法的实际行为，不是单纯ceil(D/50)。Java 1.2.0时间来自GunTime单调clock、单人可暂停、epoch失效；Bedrock任务沿用既有steady clock与生命周期清理，没有全项目暂停clock移植。

### 实际检查点数字

直接编译J CycleTaskHelper，注入时钟初值1000ms。Bedrock在1050/1100/...各泵一次；Java示例START=1000/1050/...、END=START+10ms。这是确定输入的离线结果，**10ms END偏移是测试输入，不是实机测量**；实机不同相位/卡顿会改变值。

| 请求delay ms | Bedrock一次泵实发ms | Java双相位示例实发ms | 示例额外ms |
|---:|---:|---:|---:|
| 300（katana） | 150 | 110 | 40 |
| 600（trident轻击/重击2首段） | 250 | 160 | 90 |
| 700（重击1首段） | 250 | 200 | 50 |
| 4000（重击1后段） | 650 | 450 | 200 |
| 6000（对照） | 750 | 550 | 200 |
| 7000（重击2嵌套） | 850 | 600 | 250 |
| 8000（重击2嵌套） | 900 | 650 | 250 |

表格按单次任务、同一初始相位；嵌套累计不能直接把单任务数字相加当实测，因为每段创建相位不同。trident多段长延迟会放大这项已有差异，确能解释“格外高”的部分来源，但不足以排除网络/目标飞行时间/反馈声延迟。

| 阶段 | 代码与等待来源 | 是否另加脚本等待 |
|---|---|---|
| 左键→发包 | `ClientShooter.cpp` MouseInput原子latch→现有每帧frame→shoot；ready时直接ShootPacket并播本地动画；等待量为下一渲染帧，不是20TPS定时器 | 没有等待shoot_delay；首次无lastShot不等rpm。katana rpm150=400ms、trident120=500ms限制后续输入，draw/reload/sprint等门禁可拒绝，不会排队等ready再发 |
| 网络/服务端接受 | ShootHandler直接handleShoot/脚本；链路延迟和主线程包调度未知 | 无新准备计时；pendingShots仅实际Shot任务，Async不计pending，不会因600/8000ms回调阻挡首次接受 |
| 脚本任务 | 上表，Java START/END两泵、Bedrock一次；`shootOnce`首cycle同步立即执行 | 差异已存在；无单位bug |
| 生成→首次扫描 | 新弹丸等待既有bullet监听器；两监听器同属PRE-subTick，执行次序决定同tick/下一tick；离线不能保证固定顺序，20TPS预算0–50ms | 不立即在fire里扫，不新增hook；Java也等其实体tick，具体跨端相位未实测 |
| 飞行→伤害 | katana第一段1.5格、第二段到2.985；较远目标比首段多1tick=50ms；其它样本只有首段 | 命中扫描同调用栈hurt/击退/发送HitFeedback，未另延后一个伤害tick |
| HitFeedback→可见/声音 | GunHud.cpp::HitHandler即时入HUD队列，下一HUD帧显示；声音经ClientThreadExecutor，下次客户端tick，通常另0–50ms（20TPS），另加S→C网络 | 反馈声时间不等于hurt发生时间；未改HUD/声音线程策略 |

### 结论 → 修改 → 验收

脚本参数原值和safeAsyncTask算法与Java一致，**不改作者前摇/单位，不改300为更小值**。相位差异不是一致项，明确保留：`SHOOT-0.4.11.md:185–210` 记录用户已决定每tick一次泵；`Shooter.cpp:1171–1173`和既有测试固定此契约。禁止新hook的本任务内没有已证实的第二原生END接点；同一PRE强行调用两次也不等价真实START/END，并影响普通枪burst/其它脚本。因此本版不擅自改变全局泵率；若用户希望继续对齐，需另定检查点方案与所有脚本回归，不能宣称本次修好了trident全部延迟。

验收时分别记录：按键/本地动画、客户端发包、服务端spawn、首段/命中tick、HP实际变化、HUD与声音。katana在2.0/2.5/3.0中心距离分别拍录像，trident轻/重/完整连段各录；两端日志统一时区并记网络延迟，不用反馈声代替HP时间。先固定目标减少击退影响，再启用移动目标检查。`hitdiag` 提供triggerTs、spawn dt和segment age，`bulletknockbackdiag`提供命中tick及段成功；日志没有跨机器单调clock同步，绝对端到端毫秒仍待视频或同步观测。

## 验证与交付记录

新增8个synthetic用例：公式2000组逐点、抗性/Y上限/空中/方向、同tick多弹丸递推及正额hurt gate、五个样本逐段射程、中心/前表面oracle、clip平面10,000组与扫描箱、safeAsyncTask相位/单位、普通枪正零击退。既有普通枪/霰弹/爆炸测试全部运行；没有用“复制实现然后比较自身”的方式代替Java公式/平面oracle。真实玩家同步、引擎默认强度/位移倍数、网络补包、完整刀类手感仍待实机。

最终离线验证已完成（2026-11-08，以下时间均为UTC）：

| 检查 | 实际结果 |
|---|---|
| `xmake build -y tacz-tests` → `xmake run tacz-tests` | 691用例 / 13,803,587断言，0失败、0跳过 |
| 最后源码mtime | `tests/MeleeFeelTests.cpp`，08:25:17.032601 |
| 重建后测试EXE mtime | `build/windows/x64/release/tacz-tests.exe`，08:25:26.636397，晚于所有源码 |
| 测试日志mtime | 08:27:11.422432 |
| packet handler audit | 22包，0缺失 / 0错误 |
| client Release / symbol_missing | 成功，missing=0 / weak=0 |
| server Release / symbol_missing | 成功，missing=0 / weak=0 |
| 构建顺序与最后配置 | client构建并复制 → server构建并复制 → 恢复client配置 |
| 编码、差异与主树 | 变更文件UTF-8无BOM / CRLF；git diff --check通过；主树干净且HEAD仍为2a1a549 |

DLL SHA256：

```text
client 188a4b9ae32af41e76c6c535083fc5153c95656d524f4a7896dda9dbde61d643
server 8b53b42a482282b7d9084cf6798a0deb4a42669e54ce53dd1375f25051b09fa5
```

工件根为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-melee-feel-artifacts`；client/server各自tacz目录保存DLL/PDB/manifest及项目BP/RP，逐文件核对与项目packs相同、无额外枪包。evidence保留测试/Java CSV与AABB探针/派生包数字/packet audit/双端symbol_missing/工作树/时间戳/提交记录；SHA256SUMS覆盖最终交付文件（自身除外）。新增的8用例为游戏无依赖synthetic验证；现有参考包集成用例亦全量运行，不代表原生伤害或网络实机验收。

未部署、未启停游戏/BDS、未push/合并dev、未访问hi3或存档、未修改主树未提交内容。全部官方/用户资源只读，工件与提交不含其副本；最终配置回到client。
