# TACZ 近战设计：刀类主攻击与枪械附带打击分别交付

基线：`dev@be840b144236ef5f365a29c88503d867463ff88e`，0.4.49，MC Bedrock 1.26.60 / LeviLamina 26.60.3。调查日期：2026-11-08（会话环境日期；用户本地日期为 2026-11-07，America/Los_Angeles）。本文仅为设计，不改变功能或验收状态。

**结论【源码确定】**：本次包中的刀类没有独立的 Java 刀物品子类。它们与枪共用 `ModernKineticGunItem`，但**主要攻击并不共用 V 键枪托打击算法**：螳螂刀、武士刀等通过左键 `shoot` → `shootOnce(false)` → `calcSpread` → 短寿命弹丸模拟挥砍；V 键则走 `LocalPlayerMelee` → `LivingEntityMelee` → `ModernKineticGunItem.melee`，按枪口配件、枪托配件、枪本体 default 选择来源。刀物品也可另外配 V 键动作，例如 `sfms:sword_life`。不能以有 `melee` 对象识别真近战，也不能以枪托打击完成代表刀类完成。证据见第 2、3 节。

**推荐【设计建议】**：M1 纯数据/规则（候选 0.4.50）→ M2 真近战物品的射击脚本兼容（0.4.51）→ M3 枪械附带打击的输入、服务端伤害与冷却（0.4.52）→ M4 附带打击的动画/声音（0.4.53）；M5 配件刺刀和枪托留阶段 7、届时独立 patch。号码仅相对于本文基线的建议，不占号、不改版本；合入按 dev 已用号码顺延。将刀类提前，是因为其关键缺口是 `calcSpread`，可复用已有 ShootPacket，没必要等新近战包。

**接口预算【设计建议 / 待实机】**：推荐路径新原生 hook=0、RVA=0、新 LL 符号申请=0；刀类主攻击新自定义包=0。附带打击建议新增 C→S `MeleeRequestPacket` 与 S→C `MeleeActionPacket` 两个独立类型，复用现有 `MeleeCoolDown` 同步键；本文没有声明、注册或发送这些包。精确 Java 原生击退映射尚未证明，已有运动路径只能支持明确标注差异的方案。

**后续须用户批准【设计建议】**：①上述实现顺序与版本边界；②两个新包的字段、端别及必需性；③附带打击增加双端权威互斥、目标模式/友伤策略、暂停时钟策略；④如无法证明 Java 属性/附魔和 knockback 等价，是否接受“配置伤害 + 纯规则速度击退”的有限首版；⑤异常数据上限。未获批准不新增 hook/符号/包，不以本文自动授权实现。精确 knockback 参数布局研究是条件项，详见第 8 节。

## 1. 证据、范围和可复核输入

本文统一使用四级标记：**源码确定**＝已读 Java/枪包源文件；**项目现状**＝本基线实现或已有验收记录；**设计建议**＝尚未实现的方案/政策；**待实机**＝离线阅读不能证明的行为。SDK 声明归“项目现状（仅声明）”，不等于链接或运行验证。

| 对象 | 固定输入 / 引用约定 | 等级 |
|---|---|---|
| Bedrock | 上述 HEAD；本文项目相对路径/行号均针对该基线 | 项目现状 |
| Java 1.2.0 | `_reference/TACZ-1.2.0@618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`；下文 `J/` 表示 `src/main/java/com/tacz/guns/` | 源码确定 |
| Java 1.1.8-hotfix2 | `_reference/TACZ-1.1.8@b482eff8c94a733ac8d0910193fca3893954027c`；`J118/` 表示相同 Java 前缀 | 源码确定 |
| 默认包 | 两版各自的 `src/main/resources/assets/tacz/custom/tacz_default_gun/`，记为 `P120/`、`P118/` | 源码确定 |
| 本机 user packs | `F:/Games/Minecraft/LeviLauncher/versions/1.26.51.01-LeviLamina/mods/tacz/gunpacks/`；仅该 gunpacks 目录只读，记为 `U/`，不访问存档或 hi3 | 源码确定 |
| SDK | `%LOCALAPPDATA%/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include/`；下文 `S/` 表示其 `mc/` | 项目现状（仅声明） |

【项目现状】先读的背景：`docs/ROADMAP.md:122` 明确近战仍未完成、tick_heat 分发不构成验收；`docs/TACZ-1.2.0-AUDIT.md:83,132,182` 区分旧近战数据、GunTime 与粒子；`docs/DESIGN-1.2.0-STAGE4-REMAINING.md:296` 要求独立分支/逐 patch、维护已有时序；`docs/VALIDATION.md:23` 规定双端包处理器、实机边界和 LL 申请证据。后者顶部历史版本不是本次基线版本。0.4.49 recoil push 的实机状态以 `docs/ROADMAP.md:124` 的后续记录为准；`docs/RECOIL-MOTION-PACKET-0.4.49.md:3` 保留实施当时“待验”标题，二者是记录时间不同。

【项目现状】本次只新增本文和 `scripts/audit-melee.py`；后者用 Python 标准库只读统计，不构建、不运行包 Lua、不解密。没有运行游戏/BDS、部署、启停、push、合并 dev，未复制官方代码/资源/包数据到提交。文档引用的是文件位置和派生统计。

## 2. Java：两条攻击路径逐文件语义

### 2.1 A 路径：V 键附带打击（stock bash / push / 配件刺刀）

| 接点 | 已读语义 | 等级 |
|---|---|---|
| `J/client/input/MeleeKey.java:18` | 默认 V，无修饰键，Forge KeyMapping 可改键；控制器按下也调用同一入口。`isInGame`、player 非空、非 spectator、`!operator.isAim()` 才调用 | 源码确定 |
| `J/util/InputExtraCheck.java:9` | 拒绝 overlay、GUI、未捕获鼠标、窗口不活跃；MeleeKey 自己没有显式存活检查，不能补写成 Java 已检查 | 源码确定 |
| `J/client/input/GunInputHandler.java:21,79` | 1.2.0 集中注册/分发键鼠，近战为 PressBinding，只按 PRESS；卸弹优先且命中后消费，避免 Alt+R 穿透 R | 源码确定 |
| `J/client/gameplay/LocalPlayerMelee.java:34` | 拒绝 clientStateLock 或 isCharging；主手必须 IGun、display 可用。先查 MUZZLE 的附件 melee，再 STOCK，再 gun.melee.default；缺 default 就没有本体动作 | 源码确定 |
| 同文件 `:78,86,99,112` | 接受前上锁，谓词为同步 melee cooldown>0；发可取消 CLIENT GunMeleeEvent，取消则不发包/不播声/不发动画，但先前的锁已取得。三路分别选 bayonet/stock/push 声和动画输入 | 源码确定 |
| `J/network/message/ClientMessagePlayerMelee.java:10` | 无字段包；校验接收侧，enqueueWork，取真实 sender，再调用 operator.melee；没有客户端命中列表/伤害/方向 | 源码确定 |
| `J/mixin/common/LivingEntityMixin.java:138,227`；`J/entity/shooter/GunScriptGuard.java:26` | operator 外层 guard 检查枪 ID/当前主手及脚本失败状态，LuaError 时取消 script state、暂停到下次 draw；不是完整 ItemStack 实例身份校验 | 源码确定 |
| `J/entity/shooter/LivingEntityMelee.java:36` | 直接门禁只有 currentGunItem、draw cooldown==0、非 bolting、melee cooldown==0；可取消 SERVER GunMeleeEvent 后先向 tracking 发动作事件，再记录时间/准备 tick | 源码确定 |
| 同文件 `:61,89` | 按相同 MUZZLE→STOCK→default 选择 prep；`N=(int)max(0,prep*20)`。每 tick N>0 时减 1 并 return，只有下一次观察到 N==0 才置 -1、调用物品 melee；不能写成精确 prep 秒到时立即伤害 | 源码确定 |
| 同文件 `:106` | 无持枪返回0，非 IGun 返回0，找不到 gun index 返回-1；总冷却=`max(0,(long)((baseCooldown+sourceCooldown)*1000)-(GunTime.nowMillis()-meleeTimestamp)-5)`，5ms 容差，从接受动作时开始，未额外加 prep | 源码确定 |
| `J/mixin/common/LivingEntityMixin.java:236`；`J/entity/sync/ModSyncedEntityData.java:21` | 服务端 tick 在 reload/aim/sprint/bolt 后执行 tick_melee，再 heat，再发布 MELEE_COOL_DOWN；同步键不是伤害请求 | 源码确定 |
| `J/entity/shooter/ShooterDataHolder.java:127,137` | cancelGunScriptState 清 prep；initialData 清 timestamp/prep，切枪重置路径与 guard 共同影响延迟动作 | 源码确定 |
| `J/network/message/event/ServerMessageGunMelee.java:17` | S→C 带 shooterId、ItemStack，在客户端发 GunMeleeEvent；是观察者事件，不能当成给所有者的可靠接受/拒绝 ACK | 源码确定 |

【源码确定】本地 `default.animation_type == "melee_stock"` 才走 stock，其它字符串都走 push；MUZZLE 有 melee 数据则 bayonet，STOCK 有数据则 stock。`GunMeleeEvent` 可取消（`J/api/event/common/GunMeleeEvent.java:23`），不等于 Lua 有 `melee(api)` 回调。

### 2.2 数据名称、默认值与来源优先级

下表均为【源码确定】，逐文件读取 `J/resource/pojo/data/gun/GunData.java:108`、`GunMeleeData.java:7`、`GunDefaultMeleeData.java:5` 和 `J/resource/pojo/data/attachment/MeleeData.java:8`。

| 层 | 字段与默认值 | 消费语义 |
|---|---|---|
| gun.melee | distance=1、cooldown=1、default=null | 枪本体提供基础长度/基础冷却；整个 melee 缺省仍初始化 GunMeleeData，default 缺省则没有本体近战 |
| gun.melee.default | animation_type=melee_push、distance=1、range_angle=30°、cooldown=0、damage=0、knockback=.2、prep=.1秒 | 长度/冷却加在本体上；伤害、角度、击退、prep 是来源自身值；default 不含 effects |
| attachment.melee | distance=1、range_angle=30°、cooldown=0、damage=0、knockback=0、prep=.1秒、effects=[] | 来源整套替换 default，不与 default.damage/knockback 等叠加；仍加 gun 的基础 distance/cooldown |

【源码确定】本次 POJO 没有 `melee_cooldown`、`prepare`、`melee.bayonet`、`melee.stock` 字段。实际键是 `melee.cooldown`、`prep`；stock/bayonet 是附件槽/ID/动画语义。Bedrock 目前保存 raw JSON 不代表解析过这些不存在的键。统计中这些键确实均为0（第 4 节）。

【源码确定】三处 resolver（本地动作、服务端准备/冷却、实际伤害）都按 MUZZLE melee→STOCK melee→default 优先，非空附件不一定有 melee；没有 melee 才继续回退。实际 melee helpers 直接取 common/client attachment index，**没有走 exclusive attachment override/cache**（`LocalPlayerMelee.java:127`、`LivingEntityMelee.java:150`、`ModernKineticGunItem.java:594`）。`GunItemDataAccessor.java:278,298` 又区分 builtin display ID 与已装 NBT：melee 使用后者的 `getAttachmentId`，不能擅自把 builtin/exclusive 里出现的数据当成已参与近战。阶段 7 需分别验证这些路径，不能照其它属性的 modifier 覆盖规则推定 melee 也覆盖。

### 2.3 服务端命中形状、筛选和遮挡

【源码确定】`J/item/ModernKineticGunItem.java:230,502`：总长度 L=gun.distance+source.distance；F 为攻击者当前 pitch/yaw 生成的单位前向；E 为当前眼位；球心 C=E−L·F。先取攻击者自身 AABB 每方向 inflate(L) 内相交的全部 LivingEntity，再对每个目标当前眼位 T 计算 V=T−C、r=|V|，r<L 跳过；角度 `acos((V·(L·F))/(r*L))` 转度后须严格小于 range_angle/2，最后 `user.hasLineOfSight(target)` 才调用伤害。它是**后移顶点的三维锥角 + AABB 预筛 + 内球排除**；不是水平扇形、单根射线、扫掠刀骨，也没有额外 `|T−E|<=L` 球形上限。

【源码确定】因此只要目标 AABB 与扫描箱相交，眼位可能比 L 更远仍入选；大实体、竖直高低差和贴脸目标与普通距离球不同。所有符合条件的实体均可受击，没有“只打最近一个”或受击个数上限。当前算法也没有按动画刀尖逐帧采样。角度边界严格 `<`；Java 没显式 clamp acos 输入或保护 L=0，非法数据不可照搬给原生查询。

【源码确定】扫描层没有队伍/驯服/盟友/创造/旁观/死亡的显式排除，最终只显式排攻击者自身（`:561`）；hurt 使用原生 playerAttack/mobAttack，PvP/创造/无敌/队伍及事件拒绝的最终效果由原版/Forge 决定。**不能把“此函数没过滤”写成 Java 一定能伤创造玩家或允许友伤**。knockback 在 hurt 之前执行，即使 hurt 拒绝也已经调用过击退。LOS 的具体原版方块 Shape/液体细节不在这份 TACZ 文件内，本轮未读 Minecraft Java 实现，列待核实。

### 2.4 伤害、属性、击退、效果和粒子

【源码确定】`ModernKineticGunItem.java:513` 的 realDamage 按一次挥击 memoize：如果攻击者没有 ATTACK_DAMAGE 属性就用来源 damage；否则临时把该属性 base 设0，加临时 ADDITION(damage)，读取属性最终值，再 finally 恢复 base、移除临时 modifier。等价于对“配置 damage + 原来保留的 ADDITION modifiers”继续应用属性系统的乘法/上下限等规则，**不是玩家原基础攻击力 + 配置 damage**；不能只给一个恒定 D 就宣称完整等价，也不能在 Bedrock 临时改原生属性以免事件重入污染。

【源码确定】`:565` 先调用 `target.knockback(k,sin(yaw),-cos(yaw))`，再按玩家/非玩家构造 playerAttack/mobAttack 并 hurt 一次；随后无论 hurt 返回是否成功调用 `user.doEnchantDamageEffects(user,target)`。此处没有子弹的穿甲两段、爆头倍率、暴击/跳劈倍率、攻击冷却条乘数、清 invulnerableTime 或距离伤害衰减。属性/附魔可另外影响结果，但不是在此写死暴击公式。每挥击调用 `causeFoodExhaustion(.1)`，即使未命中也在这步消耗。

【源码确定】活目标再施加附件 effects：注册表查 ID，time=max(0,秒*20)，amplifier=max(0,值)，按传入 hide_particles 构建；源码直接将 hideParticles 作为最后 visible 参数，名称与可见性直觉不一致，移植不偷偷反转。最后存活目标发送 DAMAGE_INDICATOR，count=(int)(realDamage*.5)，位置 target Y(.5)，offset(.1,0,.1)、speed .2（`:574`）。死亡提前 return，不到此粒子分支。异常或 hurt 回调可能删实体，Bedrock 需按 ID 重新解析。

【源码确定】跨版核对：三个 melee POJO 在1.1.8/1.2.0无差异；`LivingEntityMelee` 主要将 System.currentTimeMillis 换成 GunTime；`LocalPlayerMelee` 增加 isCharging 拒绝；按键改集中分发。`J118/item/ModernKineticGunItem.java:452,511` 与1.2.0`:502,561` 的实际近战几何、伤害和 DAMAGE_INDICATOR 相同。1.2.0 changelog `changelogs/changlog-1.2.0.md:78` 宣称可配置命中特效和近战粒子，但**不能据此说 melee 命中函数换了粒子公式或新增 melee POJO**；新动画 particle_effects 体系与可配置命中表面粒子是另一层（`docs/audit-tacz-1.2.0/animation-sound.diff:184`，`J/client/resource/pojo/display/ammo/HitSurfaceParticle.java:8`）。本次未证明每个近战动画的新视觉效果。

### 2.5 Lua、动画事件及状态互斥的实际边界

| 项目 | 已读结论 | 等级 |
|---|---|---|
| Lua `melee(api)` | `ModernKineticGunItem.melee:230` 直接计算；没有 lookup script.get("melee")；不能为兼容凭空新增该回调 | 源码确定 |
| `shouldMeleeMove`、`isMelee…`、`melee_sound` | 在本轮两版 Java/本项目相关 bridge 没找到这些 API；不能按名字假设引擎已有实现。第三方脚本可有同名局部计数器，但不是核心接口 | 源码确定 / 项目现状 |
| 动画输入 | `J/client/animation/statemachine/GunAnimationConstant.java:14`：bayonet_muzzle / bayonet_stock / bayonet_push；不是一个统一字符串 melee | 源码确定 |
| 默认动画 | `resources/tacz/default_state_machine.lua:248`（项目现有对应脚本）：muzzle 轮流 melee_bayonet_1/2/3；stock→melee_stock；push→melee_push；主轨0.2混合，PLAY_ONCE_STOP，返回 idle | 项目现状 |
| 第三人称事件 | `J/compat/playeranimator/animation/AnimationManager.java:345` 消费 CLIENT GunMeleeEvent，为人物随机 melee_upper / melee_2_upper / melee_3_upper；不是第一人称三连计数 | 源码确定 |
| 本地锁 | `LocalPlayerDataHolder.java:118,137` 以 GunTime 计250ms响应窗口；同步 cooldown>0后锁持续到其它 busy 状态也清除。250ms超时不能授权服务端攻击 | 源码确定 |
| 近战→射击 | `LocalPlayerShoot.java:188,209` 显式拒绝 synced melee cooldown!=0；但 `LivingEntityShoot.java:89` 没有对应 melee 检查，别把客户端互斥写成服务端也做了 | 源码确定 |
| 换弹/拉栓 | 本地普通锁挡近战期间的换弹等入口；服务端 `LivingEntityMelee.java:36` 不查 reload/shoot cooldown/sprint/ADS/charge，`LivingEntityReload.java:33` 也不查 melee cooldown；原代码并非对称的全权威互斥 | 源码确定 |
| ADS/冲刺 | MeleeKey 在当前 isAim 为true时拒绝，但未检残余 aimingProgress；`LocalPlayerAim.java:97`、`LivingEntityAim.java:38,115` 没有 melee 专用 ADS/冲刺禁用条件。接受后再 ADS/冲刺并非该函数明确禁止 | 源码确定 |
| GunTime | `J/util/time/GunTime.java:10` 提供单调 clock/epoch，单人随暂停、专服推进；近战 cooldown/锁用该时钟，prep 用服务端 tick。`LivingEntityMelee` 自己没有显式 epoch/shouldTick 条件，不能混同射击异步任务的门禁 | 源码确定 |

【设计建议】Bedrock 应补服务端互斥与生命周期检查，明确记录为防伪造请求的增强；不能声称 Java 已有相同门禁。刀类右键/ADS 重击是 B 路径玩法，不应被 A 路径的“ADS 禁近战”规则一并封掉。

## 3. B 路径：真近战物品通过射击脚本挥砍

【源码确定】`J/resource/pojo/GunIndexPOJO.java:25` 的 item_type 缺省为 modern_kinetic，type=pistol/rpg 是分类；`J/init/ModItems.java:27,57` 注册 `ModernKineticGunItem`，该类继承 AbstractGunItem（`:56`）。本次六个近战物品索引都未指定其它 item_type，因此是**同一个枪物品类型的不同 GunId**，不是 ModernKineticGunItem 的刀子类。`CommonGunIndex.java:48` 要求 ammoId 非null、ammoAmount>=1、rpm>=1、bolt/reload有效、fire_mode非空且不能含 UNKNOWN/null；没有“ammo/fire_mode为空时自动当刀”的分支。Bedrock `src/pack/GunPackLoader.cpp:117` 也有这些校验。

【源码确定】令 `C/`＝`U/Cyber Armorer-1.1.5_for114/`；`M/`＝`U/[Tacz1.1.8+]MS-Mobius Gunspack v1.5.8/`。以下是最少可复核样例，均为只读资源引用：

| 物品 ID / 文件 | 主攻击与数值特征 | V 键本体动作 | 等级 |
|---|---|---|---|
| `cyber_armorer:mantis_blade`、`mantis_blade_maxtac`；`C/data/cyber_armorer/index/guns/mantis_blade.json:1`、`data/guns/mantis_blade_data.json:1` | ammo=cyber_armorer:melee，semi，open_bolt，ammo_amount=1；7枚、life=.1秒、speed=60；`scripts/mantis_blade_logic.lua:26,57` 的 shoot 记4 tick倒计时、tick_heat补1发并 shootOnce(false)，末连段可发两次；calcSpread 按序号排出刀弧 | 两个 data 都无 melee.default；附件另论 | 源码确定 |
| `sfms:katana`；`M/data/sfms/index/guns/katana.json:1`、`data/guns/katana_data.json:1` | ammo=sfms:inf，auto/semi，open_bolt，ammo_amount=1；20枚、life=.18秒、speed=15；`scripts/katana_logic.lua:3,9` 用 calcSpread 返回横向角偏移，延迟300ms后 shootOnce(false)；R 换弹脚本用于 power 开/闭（`:19`） | 无 melee 对象 | 源码确定 |
| `sfms:sword_life`；`M/data/sfms/data/guns/sword_life_data.json:13,25,91` | ammo=sfms:inf，semi，5枚、life=.1、speed=60；`scripts/kastham_knife_mk1_logic.lua:31` 以 ADS进度分轻/重/连段，多次 safeAsyncTask、adjustShootInterval、shootOnce(false) | 独立 melee_push：基础1+来源3，总4格；基础冷却.6、伤害3、prep .17 | 源码确定 |
| `sfms:emergency_baton`、`sfms:trident_dea`；对应 `_data.json:13,20,25` | 警棍/三叉戟，广义近战而非刀刃；分别4/5枚、life=.1；`bamboo_mk1_logic.lua:29`、`jumonji_yari_mk1_logic.lua:29` 同样 shoot/calcSpread/异步连段 | 无本体 default | 源码确定 |

【源码确定】`ModernKineticGunScriptAPI.java:161` 在每合法 cycle 发事件、可选扣弹、逐 pellet 调 `doBulletSpread`；`ModernKineticGunItem.java:359` 查脚本 `calcSpread(api,bulletCnt,inaccuracy)`，table 的1/2两项为旋转偏移，否则默认散布。弹丸序号从0开始（ScriptAPI`:196`）。`EntityKineticBullet.java:228` 为多弹丸除以数量；随后普通弹道命中、距离伤害、爆头和穿甲两段（`:535,575,592`）。所以 katana 的100不是20×100的保证伤害；可命中几个 pellet、速度/寿命/遮挡共同决定结果。近战刀的伤害和可爆头性遵循 B 路径数据，不能套 A 路径“无爆头”。

【源码确定】`shootOnce(false)` 只表示实际 cycle 不扣弹，不绕过最外层射击的有弹门禁；mantis 用 tick_heat 补弹，katana/sword 等依赖当前1发维持。虚拟 ammo ID 也不是空 ammo。为兼容把这些刀改成“空弹也能 V 键砍”会改变玩法、右键重击、R变形、连段和伤害来源。

| 对照维度 | A：枪械附带打击 | B：刀/棍/戟主攻击 | 等级 |
|---|---|---|---|
| Java 物品 | ModernKineticGunItem | 同一物品类，不是独立刀类继承 | 源码确定 |
| 输入/请求 | V / ClientMessagePlayerMelee | 左键射击 / ClientMessagePlayerShoot；右键可用于重击条件，R 可作形态切换 | 源码确定 |
| 数据 | melee基础+选中来源，prep/cooldown | rpm、bullet、ammo、fire_mode、script/script_param | 源码确定 |
| 命中 | 当前眼位、后移锥角、多 LivingEntity+LOS | 多条短寿命弹丸、脚本角偏移、逐 tick线段 | 源码确定 |
| 伤害/冷却 | 属性修饰后的来源damage，一段；MeleeCoolDown | 子弹穿甲/爆头/多弹丸分摊；ShootCoolDown+脚本时序 | 源码确定 |
| Lua | 没有核心 melee 回调 | shoot、calcSpread、tick_heat、safeAsyncTask、adjustShootInterval | 源码确定 |
| 动画 | bayonet_* 输入→melee_stock/push/bayonet_*片段 | INPUT_SHOOT→自定义挥砍/连段片段；mantis同样可叫 melee_stock_1/2/3，名字不决定算法 | 源码确定 |
| 可重叠性 | 普通枪和刀都可选择配 | sword_life 同时有 A 和 B，两者独立验收 | 源码确定 |

【源码确定】动画引用：`C/assets/cyber_armorer/scripts/mantis_blade_state_machine.lua:270` 在 INPUT_SHOOT 中循环 melee_stock_N；`M/assets/sfms/scripts/katana_state_machine.lua:290` 消费 INPUT_SHOOT 播对应动作，display 绑定见 `M/assets/sfms/display/guns/katana_display.json:12`。不能仅 grep 动画名字决定是否触发 V 包。

## 4. 包统计：把功能分类与字段分布分开

【源码确定】重跑命令（从文档 worktree）：

```powershell
python scripts/audit-melee.py --reference-root F:/MyProject/Minecraft/TaCZ-Bedrock/_reference --gunpacks F:/Games/Minecraft/LeviLauncher/versions/1.26.51.01-LeviLamina/mods/tacz/gunpacks
```

【项目现状】原 `scripts/audit-gunpacks.py:36` 会构建生产审计器，本轮使用新增的无构建只读脚本。按每个物理包 index→data 引用计数，不对跨包相同 ID 去重；默认两版作为不同快照，不相加为已安装数。全部七个输入组 JSON 读取错误=0。脚本支持本批 JSONC、尾逗号、正号，但不是生产 Gson 的完整替代，不表示运行加载或 `/tacz guns` 本次已实测；既有命令入口见 `src-server/server/ServerProbe.cpp:125`，历史325索引审计见 `docs/GUNS-0.3.19.md:6`。

【源码确定】“广义真近战”是逐个审阅的六个主玩法物品；“刀刃”子集四个（mantis两把、katana、sword_life），警棍和三叉戟另2。脚本以这六个 ID 明列分类，并输出名字/ammo/短寿命候选供复核，不能推断任意未来第三方包的全部刀。普通枪的“带近战键动作”在此只统计 **无附件时有 melee.default 的枪**，不代表动作现已能在 Bedrock运行，也不包含潜在可装刺刀的枪。

| 输入快照 / 物理包 | index | 广义真近战（刀刃） | 普通枪含default | melee对象 | default | stock动画 / push动画 | 等级 |
|---|---:|---:|---:|---:|---:|---:|---|
| Java默认1.1.8 | 54 | 0（0） | 42 | 42 | 42 | 33 / 9 | 源码确定 |
| Java默认1.2.0 | 70 | 0（0） | 58 | 58 | 58 | 45 / 13 | 源码确定 |
| U/tacz_default_gun | 54 | 0（0） | 42 | 42 | 42 | 33 / 9 | 源码确定 |
| U/ClassicRCCRP 1.1.6_release_hotfix2 | 164 | 0（0） | 147 | 147 | 147 | 102 / 45 | 源码确定 |
| U/MS-Mobius v1.5.8 | 58 | 4（2） | 42 | 45 | 43 | 32 / 11 | 源码确定 |
| U/Cyber Armorer-1.1.5_for114 | 35 | 2（2） | 20 | 20 | 20 | 20 / 0 | 源码确定 |
| U/TWX_T1.1.0[无配件] | 14 | 0（0） | 14 | 14 | 14 | 14 / 0 | 源码确定 |
| U合计（只计安装快照） | 325 | 6（4） | 265 | 268 | 266 | 201 / 65 | 源码确定 |

【源码确定】U 中319个非真近战物品里265把有本体附带动作；另外 sword_life 也有 default，所以266个 default不等于266把普通枪。MS 的 `sfms:inf_x`、`sfms:inf_xj` 仅有基础 melee，无 default，不能算本体可打。两版默认包均没有 `tacz:katana`；准确 ID 是 `sfms:katana`。四个第三方包合计271索引、6广义近战、223把普通枪有default。

以下均为【源码确定】，统计显式数值；基础distance/来源distance以方块计、cooldown/prep以秒计。default.cooldown缺失有效值为0；表内范围将该默认值也计入，非 default 的空对象不计来源伤害。stock/push计数是 animation_type，不是数据子对象。

| 快照 | 基础distance | default.distance | 有效总长 | 基础cooldown | default.cooldown | 有效总cooldown | default.damage |
|---|---|---|---|---|---|---|---|
| 默认1.1.8 / U默认 | 1–3 | 0–2 | 1–3 | .5–1.2 | 0–.2 | .5–1.2 | 1–10 |
| 默认1.2.0 | 1–3 | 0–2 | 1–3 | .5–1.2 | 0–.2 | .5–1.2 | 1–10 |
| ClassicRCCRP | 1–3 | 0–1.25 | 1–4 | .5–1.15 | 0–.2 | .5–1.15 | 1–6 |
| MS-Mobius | 0–2 | 0–3 | 1–4 | .5–1.2 | 0–.2 | .5–1.2 | 1–5 |
| Cyber Armorer | 1 | 3 | 4 | .7 | 0（全部缺省） | .7 | 6 |
| TWX | 1 | 1–1.25 | 2–2.25 | .5–.7 | 0 | .5–.7 | 1–2 |

| 快照 | default.range_angle | default.knockback | default.prep | 等级 |
|---|---|---|---|---|
| 默认1.1.8 / U默认 / 默认1.2.0 | 30–60° | .4–1.5 | .1–.2 | 源码确定 |
| ClassicRCCRP | 30–50° | .4–1.5 | .1–.35 | 源码确定 |
| MS-Mobius | 30–40° | .4–1 | .1–.17 | 源码确定 |
| Cyber Armorer | 45° | .6 | .1 | 源码确定 |
| TWX | 30–40° | .5–.75 | .1 | 源码确定 |

【源码确定】全部输入的 gun 顶层 `melee_cooldown`、melee内部 `melee_cooldown`、`bayonet`、`stock` 个数均为0；顶层melee内直接 damage 个数也为0，伤害在default或attachment。典型文件为 `P120/data/tacz/data/guns/ak47_data.json:312`、`m107_data.json:102`、`M/data/sfms/data/guns/sword_life_data.json:91`，不是自创 schema。

【源码确定】独立 attachment.melee 文件：默认1.1.8/U默认8个（bayonet_6h3、bayonet_m9、oem_stock_heavy/light/tactical、stock_carbon_bone_c5、stock_militech_b5、stock_tactical_ar，均 `_data.json`）；默认1.2.0为10个，增加 `oem_m1897_bayonet_data.json`、`oem_stock_removed_data.json`。Classic2个（`flash_data.json`、`stock_haenel_sand_data.json`）；MS8个（oem_stock三种、`stock_ebr_data.json`、`stock_ms4s_data.json`、`stock_msar_data.json`、`stock_ubs_data.json`、`test.json`）；Cyber2个（`mod_blood_data.json`、`mod_hurt_data.json`）；TWX0个。默认1.2.0另有 `mk18_data.json`、`urgi_data.json` 的 exclusive oem_stock_tactical.melee 各一处，其余输入exclusive melee为0。独立文件存在不代表装到了多少把枪，不能将文件数当刺刀枪数。

【源码确定 / 设计建议】第三方附件的距离可达5（MS stock_ubs、Classic flash）、伤害0–17、角度30–80°、prep .1–.3；默认来源总长已达4，不能把最大合法长度硬设3。已读数值未见非有限/负值，但这不是任意包安全保证；Classic flash伤害0仍含effects，不能以后用 damage<=0 直接否决整个配件动作。配件效果交付留阶段7。

## 5. Bedrock现有零件和缺口

| 层 | 已有消费 / 缺失 | 等级 |
|---|---|---|
| 数据 | `src/pack/GunData.h:171` raw melee；`GunPackParser.cpp:432` 原样保存，无 typed GunMeleeData、默认值/单位/有限性校验，无伤害消费者 | 项目现状 |
| 冷却同步 | `src/gun/SyncedShooterData.h:22` 已是ProtocolRevision=4，有MeleeCoolDown/ProducedKeys；`ShooterCooldowns.h:24` 对已知枪恒0、未知-1，无 melee timestamp producer；`Shooter.cpp:958` 发布此占位结果 | 项目现状 |
| 本地门禁 | `src/gun/ClientStateLock.h:9,28,54` 已有Melee锁与射击precheck；没有动作取得该锁，测试只验证锁/占位语义（`tests/ClientStateLockTests.cpp:157`、`ShooterCooldownsTests.cpp:72`） | 项目现状 |
| 输入 | `ClientShooter.cpp:774,789` 左键统一拦原版挖掘/攻击，G/R/H边沿派发，`:564` 帧消费；没有V派发。键仍硬编码，无现成持久化可改键表可直接引用 | 项目现状 |
| A动画 | `src/lua/AnimationStateMachine.cpp:215` 已注册INPUT_BAYONET_*；默认脚本/片段存在；`GunAnimation.h:17` 无近战公开动作入口，客户端没有调用近战trigger | 项目现状 |
| A声音 | `GunPackParser.cpp:597` 已补三种默认声音键；`src-client/client/sound/GunSound.h:18` 可按display key播放；不需再造melee_sound字段 | 项目现状 |
| 服务端 | 无handleMelee/prep tick/权威命中/伤害路径；`src-server/server/Shooter.h:12` 的旧注释也不能代替当前完整功能审计 | 项目现状 |
| B脚本 | `GunLogic.cpp:274,403,485,512` 已有shootOnce、异步任务、shoot、tick_heat；`Shooter.cpp:830,1030` 即使无heat data也分派tick_heat，因此mantis计数器有驱动零件 | 项目现状 |
| B关键缺口 | `ModernKineticGunItem.java:359` 的calcSpread未移植；`BulletSystem.cpp:566` 每pellet直接spreadVelocity，刀的确定性弧线缺失；不是新增近战锥判定可弥补 | 项目现状 |
| B伤害 | `src/gun/GunStats.h:87` 已有多弹丸分摊/爆头/穿甲，`BulletSystem.cpp:330` 现成hurt；仍需按每个刀包实测，不把有代码当刀类验收 | 项目现状 |
| 生命周期 | `Shooter.cpp:206,374` 有actor/维度/generation/slot/GunId；同槽同ID替换不能靠这些识别。`InventoryWatch.h:5` 仅诊断接口，没有可供权限使用的权威scope生产接口 | 项目现状 |

【项目现状】`src/mod/TaczMod.h:11`、`.cpp:28` 没有现成通用键配置加载器；当前 G/R/H 是键事件框架，不是“已经可改键”。建议在现有事件/帧框架上添加小型动作绑定配置，后续沿用已批准 Alt+R 的可改键原则；不得在本设计任务新增配置或顺带接卸弹。Alt+R主动入口仍未接通，`UnloadRequest/Result` 可选前置包不应被借作近战动作。

## 6. 实现建议：两条路径共用基础设施，保持语义独立

### 6.1 B：刀类主攻击先复用射击系统

【设计建议】保留物品ID、modern_kinetic注册、ShootPacket、Lua shoot/tick_heat/safeAsyncTask、弹药门禁和子弹damage；新增受限 `calcSpread` 分派，在**每个实际cycle的每个pellet**按0起序号调用，提供同一份cycle pitch/yaw和准备期基础inaccuracy。返回两数table才覆盖散布，nil/非table回默认，table缺项/错误按Java失败边界制定测试；拒绝非有限值、限预算。不能把它写成“Lua melee回调”，不能回调一次后把一个角度用于所有pellet。

【设计建议】将返回的偏移换算成与Java `shootFromRotation(...,Vector2d)` 相同的方向/单位，读取对应发射函数进一步核对符号、旋转顺序及是否保留继承速度；本轮没有把该底层旋转公式冒充已移植。纯数值逐点比较是M2前置。`calcSpread` 可读/改脚本缓存，因此须与GunLogic同VM、正确safeguard执行，不把Lua闭包/原生指针跨线程传入子弹循环。

【设计建议】刀类动画继续接INPUT_SHOOT，声音继续用作者关键帧/现有sound；HUD和枪口特效按真实display/locator行为单独验，不能因“刀”自动加枪口火焰或弹壳，也不能据名字擅自删除作者display字段。刀类主攻击无MeleeCoolDown，不强制套V键ADS禁止；katana R用于power、sword右键重击仍按原包。新建自定义刀物品类、空ammo特判、把左键改发MeleeRequest都不是本次推荐。

### 6.2 A：V键、可改键与客户端gating

【设计建议】默认V，新增Melee动作绑定（键码、精确修饰键、可禁用），复用 `KeyInputEvent` 的边沿latch→主线程帧派发。G/R/H也可迁入同一绑定表以避免两套规则，但保持默认和原语义，是否一同迁移列入该实现patch范围审阅。配置损坏回默认并记录一次诊断，重复绑定拒绝或明确优先级；只在持枪/主手有来源/游戏有焦点/无GUI时消费。松键、失焦、离世清latch，长按不OS重复。

【设计建议】本地先验当前枪display/来源、生命/非旁观、无draw/reload/bolt/charging/chargeReady/pending cycle/未完成射击冷却、无melee pending和权威冷却；ADS当前或残余进度>0、冲刺及sprintTime>0拒绝。后两项以及服务端对称检查是比Java更严格的建议，须批准。动画是否存在不决定服务端命中资格；缺片段允许有诊断的退化表现，不影响伤害权威。

【设计建议】一次接受使用现有Melee锁等待权威状态；服务端拒绝通过action结果解除pending，不能仅等待>0（零cooldown来源未必出现正值）。250ms超时只恢复本地响应，不跳过服务端限速。与射击/蓄力输入同帧的动作选择需先于当前 `ClientShooter.cpp:569` 的charge input转发；优先级建议已有忙碌动作保持、近战不取消它们，同帧只接受一个新动作。不要先发charge再在帧后部拒绝Melee。

【设计建议】Alt+R保持当前未接入口；Melee配置也不占用R。未来接卸弹时按精确修饰键先匹配卸弹组合，不让失败回退为Reload或Melee；不使用为卸弹准备的optional包传近战。键冲突、鼠标改绑/手柄支持范围以及V与原版/第三方绑定需实机，首版只承诺键盘可改键。

### 6.3 A：服务端权威几何与生命周期

【设计建议】handler只把合法发送者意图转交既有服务端动作/20TPS框架，使用真实选中物品、注册data、当前生命/维度。服务端接受与prep到时均复核身份、存活/非旁观/维度及忙碌状态，且每次只结算一次。接受时固定选中的来源数值和持枪scope，实际打击时采当前服务器眼位/朝向/目标眼位，接近Java“准备后重新读取位置”的时机；附件改变/枪包reload使动作失效，不能在prep后换附件偷换伤害。

【设计建议】纯规则首先复刻第2.3节原算法，AABB预筛仍用攻击者当前真实碰撞箱inflate(L)，不追加未经说明的L球形上限。候选复用 `BulletSystem.cpp:294` 与 `AmmoExplosion.cpp:64` 的**region.getEntities + 同维度forEachPlayer + 去重**，因为既有LL扫描遗漏玩家。保存ActorUniqueID集合，再逐个fetch/revalidate，别持Actor*跨hurt/插件回调或跨tick；排攻击者、tacz:bullet、非living、旁观、死亡、跨维度。以 `ActorCategory::Mob` 加显式isPlayer覆盖玩家/生物，盔甲架、multipart、自定义living覆盖与Java LivingEntity差异待实测。

【设计建议】朝向使用服务器当前Actor rotation/已有AuthInput捕获适配，不给MeleeRequest新增客户端命中位置/角度；本轮不做客户端时间回溯。既有 `HitInput.h:84` 的Java姿态眼高和 `BulletSystem.cpp:550` 的射击中点origin是不同采样策略，不能直接把中点子弹origin当当前melee眼位。优先真实当前feet+姿态眼高，目标用getHeadPos适配，按原生crawl、swim、sneak、骑乘分别校核；如果选引擎眼位则明确与Java常量差异。0.4.43 crawl已验不代表目标眼高/近战时序已验。

【设计建议】LOS复用已调用的 `BlockSource::clip(...ShapeType::Collision...)` typed入口，查询攻击者当前眼位→目标眼位；使用**阻挡视线的独立block策略**，不能直接沿用子弹的iron_bars/fence/leaves穿透名单（`BulletSystem.cpp:225`）。第一版建议solid碰撞遮挡、液体不阻挡；玻璃/栅栏/树叶/门/半砖/洞口需与Java LOS逐点对照后记录差异。每个目标一次LOS，不能只对正前方射一条线后让整个锥穿墙；也不把“任何AABB角点可见”的爆炸采样直接替代Java眼位LOS。

【设计建议】目标策略建议：攻击者可创造（便于原玩法/测试）、目标创造/旁观跳过；玩家PvP与队伍友伤服从服务器规则/原生伤害许可，未知关系先拒绝或作为明确差异，不能只因hurt拒绝便继续强制推走玩家。Java原顺序是先推后hurt，按权限先拒绝整次命中是防滥用差异，须批准；不要在未证明canAttack可链接前偷偷绕开规则。宠物/盟友如何处理同样需明确政策。

【设计建议】普通selectionGeneration+slot+GunId不足以证明同槽同ID替换身份，沿用 `Shooter.cpp:215` 只能得到已有最低保护。Melee prep需与生命/维度scope绑定；完整等值替换问题不能因没有返物而忽略。首版可选在已批准的保守持枪语义下交付（换槽/ID/生命/维度必取消、已观察库存变化取消、同槽同ID等值替换列限制），或在权威库存身份方案成立前停M3；必须由用户选定，不能将只读invwatch诊断升格为已证实覆盖的权限令牌，也不要求为此自行新增库存hook。

### 6.4 A：伤害来源与击退选型

| 需求 | 建议路径及与现有代码的关系 | 等级 |
|---|---|---|
| 应用伤害 | 同样用 `Actor::hurt(ActorDamageSource const&,float,HurtParameters const&)`；以 `ActorDamageByActorSource(attacker,EntityAttack)` 标识直接攻击者，一次普通护甲伤害，无bullet child、无穿甲拆段、不清无敌时间、不爆头 | 设计建议 |
| 能复用什么 | `BulletSystem.cpp:236` 的hurt调用方式/状态读回、命中反馈框架、归属者解析可参考；不能原样复用其applyDamage：它强制清无敌帧并构造子弹子实体来源 | 项目现状 / 设计建议 |
| 来源声明 | `S/world/actor/ActorDamageByActorSource.h:67` 为已开放MCAPI构造；`S/world/actor/Actor.h:910` hurt也MCAPI；`S/deps/shared_types/legacy/actor/ActorDamageCause.h:11` EntityAttack=2 | 项目现状（仅声明；新引用待双端链接） |
| 属性伤害 | 精确实现需读取Bedrock对应攻击属性的modifiers/操作顺序并证明Java语义；首版若只用来源D，明确不支持额外属性/附魔。不要伪造Java attack modifier或篡改基础属性 | 设计建议 / 待实机 |
| 直接native knockback | `S/world/actor/Mob.h:109`：virtual `void knockback(Actor*,float damage,float xd,float zd,KnockbackParameters const&)`；`:447` 有MCAPI `$knockback`，但parameters全是UntypedStorage且构造未开放（`S/entity/utilities/KnockbackParameters.h:5`），目前不能安全构造精确强度，**不作为可立即接通入口** | 项目现状（仅声明） |
| 非玩家运动备选 | `AmmoExplosion.cpp:117` 已使用 `getPosDelta()`→加impulse→virtual `lerpMotion(Vec3 const&)`→`sendMotionPacketIfNeeded()`；可应用纯规则算出的Java式水平/竖直knockback速度，但该函数不自动等价原生knockback的抗性/随机/ground规则 | 项目现状 / 设计建议 |
| 玩家运动同步 | 在目标玩家上借用0.4.49路径：总速度lerpMotion后，引擎工厂构造SetActorMotion，runtime/PlayerInputTick属于**目标**，发目标本人；不要用攻击者tick、不要同时IfNeeded和显式双发 | 设计建议 / 待实机 |

【项目现状】`Shooter.cpp:442,462` 的0.4.49实现已验证recoil push对玩家有效（`ROADMAP.md:124`）；它是自身反冲，不等于受伤玩家击退也已通过。非玩家AmmoExplosion现有运动路径可复用，但爆炸impulse公式不能当Java melee knockback公式；`HurtParameters(true,...)` 只能开关默认hurt击退，不能表达包中.4–1.5任意强度。

【设计建议】首选明确强度的独立速度应用时用 `HurtParameters(false,false)` 避免原生hurt再加一次；先证明Java基础knockback的速度折半/抗性/离地规则，再决定纯规则适配范围。若其证据不足，就把首版标为“配置强度的Bedrock近战击退”，待用户接受，不写Java精确等价。伤害回调后重新fetch目标；若要保持Java先推后hurt，应在权限和来源预检查通过后按该顺序执行。饱食度/附魔首版是否包含也须列明，不能以调用hurt自动保证Java doEnchantDamageEffects已执行。

### 6.5 A：冷却、动画context与GunTime

【设计建议】保留 `MeleeCoolDown` 键，替换占位producer，新增服务端接受时间/epoch、prep剩余tick、动作scope/sequence；5ms容差和prep分开计算。不可接受客户端cooldown、damage、distance或reported hit作为授权。冷却到0但prep仍未结束时仍拒绝下一次攻击，且不覆盖旧pending；零/负/极端数据由M1规则处理。准备大于冷却时要么一直保持pending busy，要么拒绝配置，不能用cooldown=0覆盖prep制造无限命中。

【设计建议】A路径在准备及冷却期间服务器对shoot/reload/bolt/charge/ADS/sprint实行选定的对称门禁，客户端同步做响应保护；取消不回滚已经应用的伤害，换枪/死亡/换维度/离世清prep和待播放结果。B路径保留shoot状态机，不能因脚本缓存字段名含melee而套A冷却。Lua动画需要什么就给什么：现有默认脚本只需bayonet_*输入；将来若有真实包依赖isMelee/getMeleeCoolDown，可从权威snapshot+本地pending快照提供，但本轮没有证据要求新API或新sync键。

【项目现状 / 设计建议】当前ClientShooter `:74` 仍用steady_clock，Java近战改GunTime。推荐先定义服务端20TPS动作时钟+生命/世界epoch，集成服暂停不补发准备命中/不过快走完冷却；专服继续。prep按实际tick递减，不按渲染帧；本地锁超时可用单调实时时间用于网络响应，但需与游戏时钟分开命名。全项目GunTime统一属于独立基础设施任务，不能为单个近战patch暗改已有射速/charge时钟。恢复暂停的具体策略和两端对齐需批准并实测。

【设计建议】M4给 `GunAnimation` 加来源枚举到bayonet_*输入的入口，复用现有context、主轨与片段，不造一个“melee轨道”覆盖所有作者脚本；若附加context fields只从当前session快照刷新。按接受结果触发可减少拒绝时假动作；若选择本地预测，action sequence去重，拒绝时停止仅本次动作、恢复正确idle/ADS，不能播两遍。B的shoot动画单独验，先前已存在的片段可播不代表伤害已完成。

### 6.6 音效和粒子可分期

【设计建议】A按解析来源播放 `melee_bayonet` / `melee_stock` / `melee_push`，复用GunSound和已解析SoundData/关键帧；Java随机pitch为 .9+random*.125（`SoundPlayManager.java:210`）。一个动作只触发一次基础声，作者关键帧声保留，不把两者人为去重成丢音。缺声按现有默认/空ID契约处理；B仍消费作者挥砍shoot关键帧。声音缺失不会授权或撤销伤害。

【项目现状 / 待实机】`GunSound.h:14` 明确当前为非定位播放；本地owner声音能直接复用，远端近战3D/距离衰减不能称已就绪。M4最小验收是第一人称；完整第三人称人物动画和声音按现有阶段8/渲染边界另列，不借新包擅自扩人物hook。

【设计建议】DAMAGE_INDICATOR及1.2.0动画粒子继续依 `ROADMAP` 第四节/审计受限项搁置，可延后，不阻塞规则、服务端伤害和已有模型动画/声音；不得为近战自行恢复SnowStorm/particle hook。验收报告明确“无粒子首版”，不将粒子空缺写成近战命中失败，也不宣称1.2.0粒子对齐。

## 7. 网络设计：新增与复用清单

| 类型 | 方向 / 建议字段 | 是否新增 / 用途 | 等级 |
|---|---|---|---|
| MeleeRequestPacket | C→S；packet version、单连接requestSequence、selected slot、gunId（长度有界） | 新增候选；只传意图。Java/ReloadPacket式无字段在技术上可行，但迟到请求可能作用当前新枪，推荐带身份提示并服务端重验；不传伤害、目标列表、prep或客户端cooldown | 设计建议 |
| MeleeActionPacket | S→C；owner scope、requestSequence、server actionSequence、actor runtime、dimension、gunId/displayId、来源枚举、accepted/refused及有界原因 | 新增候选；owner接受/拒绝与远端表现。owner拒绝私发；接受发owner并按追踪/可见范围发观察者，客户端丢旧世界/维度/持枪结果，按actionSequence去重 | 设计建议 |
| SyncedShooterDataPacket | 既有MeleeCoolDown(ms) | 复用；不新建冷却包、不复用ReloadState假扮近战。只改变已有键producer不需要改Revision=4布局；动作包有自己的PacketVersion且两端同更新 | 项目现状 / 设计建议 |
| ShootPacket / ChargeInputPacket | 既有B路径左键和蓄力（包定义在GunPackets/ChargePackets） | 复用刀类主攻击；不是把近战type塞进timestamp/chargeSequence | 项目现状 / 设计建议 |
| HitFeedbackPacket | 既有GunId/headshot/killed | A可复用成功受伤反馈但headshot=false；B仍原子弹反馈，不能让多目标反馈当客户端授权 | 项目现状 / 设计建议 |
| 原版SetActorMotion | 引擎构造→目标玩家owner | 复用0.4.49既有typed路径；它不是新LL PacketBase类 | 项目现状 / 设计建议 |

【设计建议】sequence只阻止重放/重复，不自动解决实体/持枪身份：连接重建必须换scope；服务器自己取生命/维度/当前枪。请求slot/gunId不是权威实例证明，也不信客户端generation。接受后的action scope可由服务端生成、S→C发送；如果产品要求请求也携带服务端预发的严格持枪scope，须另扩持枪同步或能力包，并先证明同槽同ID替换被覆盖。此增强不在“两个包就解决全部身份”的承诺中。

【设计建议】推荐M3不增加SyncedShooterData新键。若以后确有需求增加MeleeScope/IsMeleePreparing，须修改Key/KeyCount/ProducedKeys/codec上限、全量/增量及默认值，ProtocolRevision由4升至下一可用号并同步PacketVersion，双端升级/旧端明确拒绝，不能保持4而悄悄添键。可把scope与prep状态放MeleeAction事件，而长效权限仍需服务器实时校验。新包即使不动shooter schema也有握手兼容影响，不能声称旧端可无损连接。

【项目现状】自动注册陷阱见 `docs/UNLOAD-PACKET-OPTIONAL-0.4.44.md:13`：继承PacketBase会经StaticRegistrationAnchor自动注册；默认Optional=false要求接收端handler。**“只写类型、不显式register”也会改变握手**，0.4.42的“未注册前置包”正因此使BDS连接断开。处理器注册又是独立路径。

【设计建议】本轮只写文档，不添加任何PacketBase子类。将来M3在同一patch提供接收端真实handler与完整动作；若先提交实验类型则必须Optional=true且不发送，不能用空handler骗握手。完整功能包建议Required（Optional=false）并双端升级，具体由用户批准。遵守 `VALIDATION.md:25` 的集成服共享处理器表，C2S与S2C必须不同类型；运行 `scripts/check-packet-handlers.py`，再双端Release真实构建与BDS/单人连接验收。脚本通过不替代握手。

## 8. Hook、typed入口与LL需求清单（供后续批准）

| 接点/签名 | 用途、证据和替代 | 新增请求 | 等级 |
|---|---|---|---|
| `KeyInputEvent`、已有 `MinecraftGame::update` 帧hook、`ServerLevelTickEvent`、既有Shooter handler生命周期 | 接输入/动作/tick，不新增原生hook；Lua calcSpread在项目自有分派层实现 | 0新hook、0RVA | 项目现状 / 设计建议 |
| `ActorHurtResult Actor::hurt(ActorDamageSource const&, float, HurtParameters const&)`；`ActorDamageByActorSource(Actor const&, ActorDamageCause)` | 前者已在子弹/爆炸用；后者SDK MCAPI；用于直接EntityAttack来源，需后续双端链接但不应重复申请导出 | 0已知新LL符号申请 | 项目现状（声明+既有调用） |
| `Vec3 const& Actor::getPosDelta() const`；virtual `void Actor::lerpMotion(Vec3 const&)`；virtual `void Actor::sendMotionPacketIfNeeded()` | 已在AmmoExplosion使用；非玩家速度适配备选。Player用现有显式motion路径 | 0新hook/符号 | 项目现状 / 设计建议 |
| `Mob::knockback(Actor*,float,float,float,KnockbackParameters const&)` | SDK有typed虚函数/MCAPI thunk，但参数结构未知，不能直接用于配置强度。优先现有速度路径；若要求精确原生行为，另批只读布局/构造语义研究 | 条件项：KnockbackParameters完整字段/构造；本轮不申请、不写布局 | 项目现状（仅声明） |
| 关系/属性/附魔精确映射 | Java属性计算、友伤许可、doEnchantDamageEffects未证明Bedrock等价。先查已有typed能力；不能凭近战设计新增全局hurt/attack hook | 暂无可证明必需的新hook或符号；需另立取证后评审 | 待实机 / 设计建议 |
| MeleeRequestPacket / MeleeActionPacket | 项目自有类，无MC typed签名/LL导出可申请；字段见第7节 | 2个新包候选；仅设计待批准 | 设计建议 |

【项目现状 / 设计建议】Mob knockback不能以`{}`、memset、固定字节或假vtable凑KnockbackParameters；普通虚调用不等于直接`$knockback`/取址hook可用。没有真实探针链接错误就没有可提交的LL符号申请清单。将来按 `VALIDATION.md:30`：从双端各自真实LNK2019/LNK2001原始输出提取修饰名，验证目标版本/端别/MCAPI标记，禁止猜名或套旧RVA。布局缺失与函数导出分开申请；本文不构建此类探针。

## 9. 分阶段交付、验收和工作量

每阶段均为【设计建议】，由一名熟悉项目的开发者执行；估算含针对性规则/VM/codec测试、必要双端构建和一次实机配合，不含等待批准、LL支持、素材修复、完整多人阶段8验收。实现任务须另获授权；本文没有运行游戏或替用户验收。

| 阶段 / 候选版本 | 独立范围和验收步骤 | 估计 |
|---|---|---:|
| M1 / 0.4.50 | typed melee解析与来源/冷却/prep/几何纯规则；不接输入、包或原生伤害。离线：POJO默认/显式null/错型；L相加、来源替换、5ms边界；0/1/多tick prep、prep>cooldown；前后左右/上下pitch、角度严格边界、扫描箱相交但眼位远于L、大实体、LOS回调真/假；用Java公式逐点比较并记录NaN保护的差异。七组统计重跑。结果只叫规则完成 | 2–3人日 |
| M2 / 0.4.51：真近战 | 接calcSpread到已有B路径，保留原包shoot时序/不耗弹/多弹丸伤害。离线VM验证0起pellet序、cache变化、nil/default、异常、异步切枪/死亡取消；双端Release。实机先mantis两变体三连及4tick延迟/末段双cycle，再katana300ms延迟、auto/semi、R power切换，再sword/警棍/三叉戟轻重连段。检查弹量、弧线、总伤害/爆头/护甲/穿墙/寿命、声音动画；普通霰弹枪回归。通过只能标这6物品支持，A仍未接 | 4–6人日 |
| M3 / 0.4.52：附带打击功能 | 新增获批的V/改键、两个包、权威来源/命中/伤害/击退、MeleeCoolDown producer和互斥；先选无配件样例。离线规则/codec/重放/锁/生命周期；check-packet-handlers、双端Release；单人及BDS各测请求接受/拒绝、有效伤害与无目标空挥、冷却和prep、切枪/死亡/维度/同ID替换、PvP/创造/旁观、玩家/生物击退。未通过身份或权限门槛就不接发送入口 | 4–6人日 |
| M4 / 0.4.53：附带打击表现 | 接bayonet_*输入/现有片段与声音；无配件首版stock/push，bayonet以隔离测试数据验证分派但不宣称配件系统完成。对照M3伤害实际tick、声音只播一次、拒绝不播成功/去重、检视退出、主轨/ADS/跑/bolt/reload交错；三渲染后端代表枪。粒子明确延后；无远端人物系统则报告第一人称完成边界 | 2–3人日 |
| M5 / 阶段7独立patch（不占0.4.54） | 依赖配件索引/安装槽/NBT/权限能力；实现并验证MUZZLE→STOCK→default优先、配件effects、base长度/冷却加来源；精查exclusive/builtin与Java直接index读取差异。装拆、切枪中prep取消、无melee附件回退、flash伤害0/effects、MS5格、Cyber14/17伤害逐项验；不顺带恢复粒子 | 前置完成后3–5人日，复杂效果另估 |

【设计建议】M1–M4共12–18人日；如精确属性/附魔、KnockbackParameters或完整持枪身份必须先解决，增加2–4人日只读取证，实施另估，不承诺固定交付日。优先M2解决用户“主要挥砍”的刀类；M3/M4是第二条独立枪托打击任务，不把M1的共享数据规则当阶段4全部完成。M5受阶段7约束，不阻止无配件来源交付。

### 9.1 M3/M4详细实机矩阵（尚未执行）

| 组 | 步骤与通过条件 | 等级 |
|---|---|---|
| 输入/配置 | V单击、长按、快速重按、改键、修饰键、聊天/容器/暂停/失焦；每次一个意图，原G/R/H不重复、Alt+R仍未接主动卸弹；空手/无来源不发伤害 | 待实机 |
| 冷却/前摇 | 选.5/1.2秒、prep .1/.2等样例；保存接受tick、伤害tick、cooldown同步；连按不覆盖prep或提前砍；延迟/重复/乱序请求不重复伤害，拒绝后不永久锁住 | 待实机 |
| 几何/LOS | L边界、角度边界、贴脸、身后、侧后、大实体、多人同锥、蹲/趴/游泳、不同眼高；整墙/半砖/玻璃/门/栅栏/树叶/液体分别验证；不误用子弹穿透 | 待实机 |
| 伤害/关系 | 裸甲/护甲/无敌帧、受伤中再砍、友伤开关/队伍/宠物、创造/旁观目标；A无爆头/穿甲；B维持作者爆头/穿甲；记录属性/附魔未支持差异 | 待实机 |
| 击退 | 静止/已有速度、地面/空中/墙、玩家目标/生物、抗性/骑乘；目标本人收到motion且不双推/回拉，受伤拒绝时按获批策略不推；不能用攻击者运动日志代替受击者 | 待实机 |
| 互斥 | reload/bolt/ADS/冲刺/charge ready/异步burst各阶段插V；再在近战prep/cooldown期间尝试这些动作；按批准策略一致拒绝，B的右键重击仍可用 | 待实机 |
| 生命周期/协议 | 同槽同ID等值替换、切槽/切ID、死亡复活、换维度、重进/断线、包reload、旧结果晚到；无旧伤害/旧动画。旧端/缺handler连接按明确协议失败，不出现意外必需包缺失 | 待实机 |
| 回归 | AK47/M107/普通霰弹/逐发换弹/Taurus/Minigun；已验0.4.43 crawl、0.4.49 recoil push、供弹/charge/热量和世界代际不退化；单人不替代BDS，BDS不替代高延迟阶段8验收 | 待实机 |

## 10. 风险、仍未核实项与批准边界

| 项目 | 已知边界与处理建议 | 等级 |
|---|---|---|
| 非有限/极端包数值 | 参考 `AmmoExplosion.cpp:55`：解析与应用两处拒绝NaN/Inf；double计算再安全转换，L<=0拒绝，angle限制(0,360]、prep/cooldown非负并防溢出；限制扫描箱/候选/每tick预算避免DoS。合法范围不能只按默认包3格；初始建议L<=16、D<=1024、k<=4、prep<=10s、总cooldown<=60s，超界禁该动作并一次诊断，均须用户批准，不默默改平衡 | 设计建议 |
| acos / 数据兼容 | 对有限数dot/(rL)做[-1,1]数值保护、零长度拒绝；这是Java未显式做的健壮性差异；非有限string转换、显式null及错误对象类型需遵循项目parser风格，不把非法值默认成强攻击 | 设计建议 |
| 实体/API覆盖 | getEntities漏玩家已有证据；Mob分类与JavaLivingEntity、ArmorStand/multipart/大型自定义实体、原生队伍关系许可未全面验证，需列支持范围 | 项目现状 / 待实机 |
| 姿态/眼位 | Java当前眼位与Bedrockauth输入锚点/中点origin不同；crawl .4、蹲1.27等是项目Java兼容常量，不保证所有实体getHeadPos等价 | 项目现状 / 待实机 |
| 权限/反作弊 | 本地冷却不可信；服务器重验gate/scope/频率/来源/目标/LOS；sequence防重复不防换枪身份误用；0cooldown也必须最多一个pending，必要独立入包速率上限 | 设计建议 |
| 持枪身份 | invwatch仍诊断性质；同槽同ID替换/库存回调覆盖未证明。与卸弹相同根问题，须明确交付门槛/有限语义，不能为近战偷偷新增库存hook | 项目现状 / 设计建议 |
| 物理/伤害 | typed Mob::knockback参数结构不可构造；velocity方案不自动有原生抗性，直接hurt不自动等价Java属性/附魔/PvP顺序；首版差异需显式批准 | 项目现状 / 待实机 |
| 时钟/暂停 | 当前项目多时钟，Java1.2.0 GunTime与1.1.8实时时钟不同，prep/cooldown/本地响应锁不能混用；暂停恢复和网络晚到需验 | 源码确定 / 项目现状 / 待实机 |
| 刀包作者行为 | mantis最后段SIGNAL存在分支细节、sword部分延迟达10000ms，trident多层任务更长，不能“修正常数”当移植；取消/VM预算/异常要验。calcSpread缺失的修复不能证明所有刀已完成 | 源码确定 / 待实机 |
| 配件/扩展 | 只读统计不运行Arcana/神化扩展；force_melee_weapon等字段不是TACZ核心刀类型；exclusive/builtin存在不等于此melee路径消费，阶段7复核 | 源码确定 / 设计建议 |
| 表现/粒子 | 老版本与1.2.0的实际melee伤害粒子函数相同，changelog并非每个运行路径证据；可配置粒子和远端人物/3D声留后续，不影响本轮纯设计 | 源码确定 / 待实机 |

【设计建议】下次实施前的具体批准单：M2刀类兼容可作为无新包/新hook的独立任务；M3需批准两个包及Required策略、库存身份门槛/有限退路、权限过滤和双端互斥增强；精确属性/附魔/击退或有限首版的选择必须说清；M5继续阶段7。若最终必须新hook/新LL能力，按第8节拿真实证据后另行提交清单，本文没有预批准任何函数或RVA。

【项目现状】本轮交付检查只针对文档/统计工具：统计七组共449个索引读取（54+70+325，快照有重复，不是449把已装枪），0读取错误；仅两个新增路径，UTF-8无BOM、工作文件CRLF。未构建运行mod/测试EXE，不将已有测试或0.4.49验收冒充本设计的实机结果。
