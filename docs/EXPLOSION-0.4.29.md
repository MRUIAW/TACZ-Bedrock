# 爆炸弹药 0.4.29

日期：2026-11-07。基线 dev `aa92235`，独立分支 `mech-explosion`。目标 LL 26.60.3 / Bedrock 1.26.60；**已实现待用户实机验收**，没有部署或启停客户端/BDS。以下 Java 引用均来自主树 `_reference/TACZ/src/main/java/com/tacz/guns/`。

## Java 行为与移植

| 项目 | Java 源码和行为 | 本次实现 |
| --- | --- | --- |
| 开启及数值 | `entity/EntityKineticBullet.java:198–213`：explode 显式开启，伤害乘 DAMAGE_BASE_MULTIPLIER（默认 1），伤害/半径非负；delay 秒转 tick | 从已解析 ExplosionData 拷贝每颗弹的参数，伤害/半径非负；项目暂无全局倍率配置，保持默认 1 |
| 爆炸伤害 | `util/block/ProjectileExplosion.java:106–180`：先用 floor(center ± radius ± 1) AABB 查询（不是 2radius 查询），内部 radius *= 2；生物 15 点射线取最短无遮挡距离，strength=distance/原始 radius，damage=(1-strength)*power；非生物按实体位置距离且不测遮挡 | 相同查询盒、15 点、线性公式、非生物分支；复用现有 fixedHitbox/DisplacementHistory（无玩家延迟回溯）；补入玩家并去重 |
| 遮挡 | 同文件 123–160，`util/block/BlockRayTrace.java:25–44`：COLLIDER / Fluid.NONE，bullet_ignore/PASS_THROUGH_BLOCKS 可穿透；全遮挡无伤害 | 相同碰撞形状/忽略流体，复用项目铁栏杆/栅栏/树叶名称映射；无全局 PASS_THROUGH_BLOCKS 配置 |
| 击退 | 同文件 171–195：包围盒中心向外（非生物 eye/TNT feet），delta += unit*(1-strength)*power*(2radius)/500，blast protection 最大等级每级减 15%；AmmoConfig 默认开启且需包 knockback=true | 相同公式/最高护甲附魔等级，自行加现有速度并走 typed lerpMotion/sendMotionPacketIfNeeded；原生 hurt 禁用自动击退；和 Java 一样不以 hurt 成功为前提 |
| 方块与火 | `util/ExplodeUtil.java:19–35` 明确 KEEP/DESTROY，`config/common/AmmoConfig.java:23–29` 全局破坏 true、点火 false、击退 true | 暂无等价用户配置，按 Java 默认；destroyBlock 仍需枪包 opt-in，fire=false；明确 DESTROY 不受 mobGriefing 控制，弹药不要求 tntExplodes。掉落/抗爆规则由 Bedrock 原生执行 |
| 自伤/友伤 | ProjectileExplosion 不排除 owner/队友，只排除 exploder、ignoreExplosion；伤害来自 Explosion 的原生 explosion DamageSource | 包含射手、友方和玩家；ChildActorSource(EntityExplosion) 保留子弹/owner 来源，原生 hurt 决定 PvP、护甲、创生免疫。无额外队伍免伤；不是复用直击 isTarget 的 shooter 排除 |
| 实体命中 | EntityKineticBullet 394–460：靶实体特殊回调直接返回；Pre 取消/空目标不爆炸；常规先直击/点燃、清直接目标 invulnerableTime、再爆炸。347–352 无论配置 pierce 都 discard | 常规直击后清直接目标 cooldown，再爆炸；弹药 pierce 固定为 1，最近实体后结束，排除后方方块；项目尚无 Java ITargetEntity/EntityHurtByGunEvent.Pre 对应系统 |
| 方块命中 | 同文件 478–495：AmmoHitBlockEvent 取消则返回，继续外层移动/寿命；未取消时原生方块回调，然后爆炸/discard/return，无弹孔/点火 | 保留现有事件取消分支，不爆炸、不 discard、不重置引信；未取消爆炸分支在弹孔前 return。原生 onProjectileHit 继续按既有决定搁置（PROJECTILE-BLOCK-26.60），未绕过组件门禁 |
| delay | 同文件 207–213、297–305：发射起算，int(delay*20)，负 tick 变 INT_MAX，最少 1；tick 开头先检查旧计数，>0 减一，否则原地引爆/discard。命中始终立即爆炸 | 同一顺序，包括 delay=0 第二个 tick 才引爆、-0.01 秒先截断为 0 后钳为 1；不是命中后等待，取消事件继续耗引信 |
| 寿命 | 同文件 287–289：飞行寿命到期直接 discard，不强制爆炸；默认 M320 life=5s/RPG life=3s，delay=30s | 保留原运动寿命；这两枪通常先命中或寿命结束，不会自动到 30 秒空爆 |
| 客户端 | ExplodeUtil 15–17 仅 ServerLevel 执行，37–39 默认 192 格发 Java 爆炸包 | 所有判定在服务端（含单人集成服）；原生爆炸产生 Bedrock 表现/网络，无客户端重复判定/新自定义爆炸包 |

`ExplosionModifier.java:36–79` 允许配件显式开启 explosion，并修改半径、伤害、击退、破坏、delay；无数据时 cache fallback(false,0.5,2,false,30,false)。已有 ExplosionData 的缺省字段由 Gson 置零（不是构造器默认 30 秒）。本次只消费现有枪包参数，不在此轮实现完整配件 modifier/Lua property override 系统，也不改 Shooter/ClientShooter/SyncedShooterData/ScriptApi/动画输入，方便其它机制合并。

审计表 `GUNS-0.3.19.md` 共 14 把：ccrp:lmt_m203、ccrp:m4_bolter、classicr:mgl_40mm、cyber_armorer:copperhead_psalm、grad_05、grad_borzaya、sfms:m109、m202、mgl320、mgl40、mgl416、tacz:m320、rpg7、twx:twx_nyp。通用路径覆盖 explosion=true 的弹；sfms:mgl416 每次 20 弹仍按 Java 每颗弹分别爆炸，不把爆炸伤害除以弹丸数。默认 M320 爆伤 50/半径 6/不破坏，RPG7 爆伤 120/半径 3/破坏；两者击退 true。

## Bedrock typed 接口选择

实际 server SDK 包 `.../levilamina/26.60.3/82fcbbb50d8d4c1db9747f6043bc696b/include`，client 包 `.../levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include`；已逐项核对相同的 ExplodeComponent 字段和 MCAPI 声明，两端均编译链接。所有对象来自该 SDK 正式声明。

| 接口 | 声明/链接边界 | 决定 |
| --- | --- | --- |
| `Level::explode(BlockSource&,Actor*,Vec3 const&,float,bool,bool,float,bool)` / `Level::explode(Explosion&)` | Level.h:711–722 虚函数，`$explode` 是 MCAPI | 第一种不能分别关闭实体伤害/击退；第二种需要合法 Explosion 实例，因此不采用 |
| `Explosion` | Explosion.h:46–55 构造器只声明、没有 MCAPI；析构 MCNAPI；explode(IRandom&) MCAPI；字段有 mDamageScaling、mKnockbackScaling | 不伪造/手写构造器，不借 TypedStorage 绕过对象生命周期 |
| `ExplodeComponent::explode(Actor&,Vec3 const&)` | mc/entity/components_json_legacy/ExplodeComponent.h:45 **MCAPI**，两端可编译链接；完整 aggregate，无 vtable | 选用；本地真实 aggregate 零初始化后显式赋全部相关字段，原生 damageScaling=0、knockbackScaling=0，使用正式实例方法构造/执行原生爆炸 |
| `BlockSource::clip` / `getEntities` | 既有 SDK typed API / LL helper | 自定义 Java 几何和查询，玩家另合并；无 ExplosionParameters 声明，BlockSource 本身无 explode 成员 |
| `Actor::hurt`, ChildActorSource, EnchantUtils::getEnchantLevel | 伤害/来源/附魔查询 MCAPI；构造/析构均使用完整 SDK 类 | 使用 EntityExplosion 保留护甲/爆炸保护处理；不使用未导出的 getTotalProtectionLevels(MCNAPI) |
| `Actor::lerpMotion`, `sendMotionPacketIfNeeded` | Actor.h:394、546 正式虚接口，MCNAPI `$` thunk 不直接调用 | 正常虚调用，编译器处理 this/vtable；无次基类 reinterpret_cast、无手工 vtable |

取舍：Bedrock 原生伤害随爆炸强度变化，其公式/遮挡不是 Java 自定义 power/radius。故实体只由 Java 公式 hurt；原生组件负责方块/粒子（声音见下）。

声音（后续修正）：原生爆炸声近处衰减过快、远处拖到 64 格以外，与 Java 不符。现关闭原生组件声音（`LevelSoundEvent::Undefined`），由服务端照 Java 播放：`ExplosiveAmmoVisibleDistance`（默认 192）内的玩家收到 `tacz.explode`，音调 `(1 + (r1 - r2) * 0.2) * 0.7`，音量按玩家头部距离线性衰减（0 格 1.0，64 格 0，即 Java 的 volume 4、LINEAR 衰减）；半径 ≤ 0 不出声。`tacz.explode` 定义在 `tacz_rp/sounds/sound_definitions.json`，关闭引擎距离衰减，引用原版 `sounds/random/explode1-4`，不带音频文件。差异：资源包直接替换这 4 个音频文件会生效（同 Java）；只改 `random.explode` 定义指向其它文件则不会影响 TaCZ 爆炸声（Java 改 `entity.generic.explode` 会生效）。Java 1.2.0 `ExplosionData` 无音效字段，枪包不能自定义爆炸声。方块抗爆、掉落、粒子大小/可见距离采用 Bedrock 原生语义，不保证 Java 同块破坏集合或 192 格可见距离。特别需要实机确认 zero scaling 没有原生二次伤害/击退，以及玩家速度同步；双端链接证明接口可用，不等于已经实机验证零缩放语义。

没有新增 hook、RVA 运行时调用、占位类型按值传参、手写 vtable 或 LL 符号申请。原生爆炸执行器只使用传引用的真实 aggregate。局部 build/native-analysis 的只读探索不属于生产实现；未修改安装 SDK 缓存或其它 worktree。

## 锁与生命周期

tickAll 收集 PendingExplosion 值快照（Bullet、目标 ID、命中位置），子弹从 active vector 移除并发送移除消息；复制上一个 PRE 样本后更新 targetHistory，再释放 bullet mutex。同一服务端 tick 随后重新 fetch bullet/owner/target，定位最终命中点、直击、范围伤害、原生爆炸，最后 remove。每个原生伤害回调后重新 fetch 目标和后续 bullet，不持有 bullet mutex 调用新增 hurt/explode/motion 路径；不缓存跨 tick Actor*/Level*/BlockSource*。server-stop/disable 清空现有 bullets/history。原本非爆炸子弹 tick 的锁策略不在本轮重构。

这是同 tick 的批处理，多个同 tick 子弹先收集命中再依序执行爆炸；极端多弹同时打同一目标/破坏遮挡的处理次序与 Java 单实体立即 tick 有差异。既有直击 hit feedback 在 splash 前生成，爆炸自身暂不额外发送枪械击杀提示；实际 hurt/击杀仍由服务器完成。原生伤害能否准确对应 Java ignoreExplosion、创造飞行玩家冲量、阵营规则、不同版 blast protection 防御差异，均以实机验证为准。当前已知不会以 shooter/队友身份主动过滤伤害。

## 验证与实机验收

Synthetic 覆盖：线性伤害端点/501 个距离，十五采样点与全遮挡/单侧露出，Java 查询盒 floor，径向冲量与最高爆炸保护，delay 0/负数/NaN/无穷/小数截断/计数边界，寿命先到不强制爆炸，pierce 与 explosion 互斥；沿用弹孔 eligibility 与解析器字段缺省测试。最终构建、测试数量、哈希见本文末及 staging evidence。

用户在 client 集成服和远程 BDS 分别检查：

1. M320 打地面与实体：爆炸表现一次，无弹孔/重复伤害；普通 AK 等直击/穿透/弹孔回归；实体后方方块不能再次爆炸。
2. RPG7 对同样方块：可破坏软块、保留抗爆块；M320 不破坏、不点火；对比 mobGriefing/tntExplodes 开关（Java 弹药不受这两条约束）、doTileDrops 开关对原生掉落的影响。
3. 无甲目标位于半径内/边缘/外，无遮挡距离衰减；墙全挡/只露出一个角、铁栏杆/栅栏/叶子、水中目标；看原生 explosion damage scaling=0 是否仍有二次 hurt/击退副作用。
4. 射手近距离自伤，第二玩家/友方，pvp true/false、创造/旁观、坐骑、移动目标；爆炸保护护甲伤害与冲量，玩家是否同步冲量/重连后无残留。
5. 临时测试枪包 life 大于 delay、delay=0/0.1 秒：分别第二/第三个 tick 起始原地爆炸；命中先于引信立即爆炸；默认 M320/RPG delay=30 秒不应误判为触地后等 30 秒。
6. 插件取消 AmmoHitBlockEvent：没有爆炸/弹孔/discard，继续飞行且引信继续；不取消恢复立即爆炸。已有 onProjectileHit 仍搁置。
7. 多颗/高 pierce 爆炸弹、20 pellets、连续射击、退出世界/切维度/返回菜单/重连，确认无死锁/残留子弹/延迟任务；只服务端结算一次。客户端观众观察原生声音/粒子距离。

最终验证：server → client Release 编译/链接退出码均 0，symbol_missing 两端 missing=0；tacz-tests 构建/运行退出码均 0，**499 用例 / 1,330,659 断言全过，0 失败、0 跳过**。最终配置 `target_type=client`、`mode=release`。测试比原基线增加 6 个用例（5 纯逻辑 + 默认枪包集成）。

产物在 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/mech-explosion-artifacts/`：server/tacz 与 client/tacz 各含 DLL/PDB/manifest，packs 含 tracked BP/RP，evidence 含日志、真实退出码、symbol_missing 报告及此文；`SHA256SUMS` 覆盖全部 staged 文件。

| DLL | SHA256 |
| --- | --- |
| server/tacz/tacz.dll | `FED0E958DD7AE018DBB86D4EFA5BDA091D71F1AF1D0E1D2807196F2D1E45BC76` |
| client/tacz/tacz.dll | `90768F189718A8C1316F57936E517CFB9C621B8116DBD7EEA06F2D47A78E0E86` |
