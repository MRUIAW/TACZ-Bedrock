# 热量与过热 — 0.4.30

2026-11-07。基线 `dev@aa92235`，分支 `mech-heat`。实现待实机验收；0.4.29 留给并行爆炸任务。本提交不实现背包供弹、蓄力或近战。

## Java 行为与接入位置

下表 Java 路径相对 `_reference/TACZ/src/main/java/com/tacz/guns/`；调查以本地参考源码为准。

| 行为 | Java 证据 | 本移植 |
| --- | --- | --- |
| 热量参数 | `resource/pojo/data/gun/GunHeatData.java`；max=100、per_shot=3、cooling_multiplier=1、cooling_delay=1000ms、over_heat_time=3000ms，散布/RPM倍率默认1 | 沿用 `GunPackParser::parseHeat` 和 `GunData::heat`，不改解析 |
| 接受扳机 | `entity/shooter/LivingEntityShoot.java:119–152`：无弹检查后过热拒绝，再检查手动/闭膛；接受时写 `heatTimestamp=System.currentTimeMillis()`，在 shoot Lua 前 | `Shooter.cpp::handleShoot` 加过热门禁，保留现有墙钟时间戳；拒绝不刷新时间戳 |
| 每发加热 | `item/ModernKineticGunScriptAPI.java:151–177,216–225`：每个 cycle 成功扣弹后、生成弹丸前；非消耗射击同样加热；不是每个 pellet 加热 | `fireRound` 扣弹后分发 `handle_shoot_heat`；默认 `min(amount+per_shot,max)`，到 max 锁定；`HeatRules.h::addShotHeat` |
| 已开始连发 | 上述 cycle 仅检查生命、持枪、扣弹，不重复过热检查 | 锁只拒绝新扳机，已经排队的 burst 继续；不额外阻断 `shootOnce(false)` |
| 普通冷却延迟 | `item/ModernKineticGunItem.java:228–263`：amount<=0 直接返回；elapsed>=cooling_delay 才减热 | `HeatRules.h::coolHeat`，边界为 >=，非 > |
| 冷却公式 | 同文件 `:245–260`：每 tick 减 `(float)(now-heatTimestamp)/10000f*cooling_multiplier`；时间戳不前移，未减去 delay，不是 delta-time | 完全保留累计时间每 tick 重复扣除的语义；停火后逐渐加速。墙钟倒退时仍按 Java 的延迟判断 |
| 过热锁 | 同文件 `:243–253`：等待 over_heat_time 后才减热，热量降至零才解锁；不是等待结束立即解锁，也不是掉到 max 以下解锁 | `coolHeat`；script 人为设置 amount=0、locked=true 时保留 Java early-return，默认不会自行解锁 |
| Lua 覆盖 | `ModernKineticGunItem.java:209–225`；`ModernKineticGunScriptAPI.java:170–177`；`checkFunction`：nil 才 fallback，函数完整替代默认，不叠加；错误不 fallback | `GunLogic.cpp::dispatchHeat`；错误 warn once，保留错误前已提交的 NBT；加热 hook 错误停止该 cycle 弹丸生成（弹药已扣），不回滚 |
| 射速 | `resource/pojo/data/gun/GunData.java:302–312`；`api/item/nbt/GunItemDataAccessor.java:415–421`：基础 cache RPM clamp 1..1200，然后乘 lerp(amount/max,min_rpm_mod,max_rpm_mod)，转 int 后 60000/rpm | `GunStats.h::shootIntervalMs` 增可选 heat 参数；`ShootRules.h`、`ShooterCooldowns.h`、客户端节奏、动画 interval、Lua getShootInterval 全部传当前热量。heat 乘完不再 clamp 1200；BURST 扳机间隔仍用 min_interval，burst 内间隔不变 |
| 散布 | `ModernKineticGunScriptAPI.java:118–130`：shootOnce 准备时以当时热量乘 lerp；一个 burst 保留此值；后续独立 shootOnce 重新计算 | `Shooter.cpp::scriptApi.prepareRound` 传热量给 `ShooterInaccuracy.h::authInputInaccuracy`，后者乘 heatInaccuracyMod；捕获后不随 burst 内加热改写 |
| 物品持久化 | `api/item/nbt/GunItemDataAccessor.java:36–37,389–411`：`HeatAmount` Float、`OverHeated` boolean；setHeatAmount 只限制下界0，不限制上界 max | `GunItemState::heat`，`GunItem.cpp` 读 FloatTag/ByteTag，复用原生平衡单槽写回；Lua 可以写 >max；NaN/inf 归零避免非法同步 |
| 新枪与旧枪 | `api/item/builder/GunItemBuilder.java:84`：有 heat 数据时初始化 HeatAmount=0 | `PackItems.cpp::itemUserData` + `PackItem.cpp` FloatTag 桥；`freshGun` 初始化；旧无热量标签的枪读0，首发或 Lua setter 写标签，不批量迁移 |
| 切枪 | `ShooterDataHolder.java:110–127`；`LivingEntityDrawGun.java:28–37`：initialData 重置时间戳-1，draw 设置当前墙钟；物品热量/锁不清空 | 继续使用 selectionGeneration/slot/GunId 身份；切枪只换冷却时间戳，不清物品。未持有的枪不冷却；切回重新等待延迟 |
| 换弹/拉栓 | 没有热量清零调用；`LivingEntityMixin.java:223–240` reload、bolt 后 tickHeat | 换弹/拉栓不清热；写弹药时保留最新热量，避免脚本写热后旧 ammo 快照覆盖 |
| 重进/维度/重生 | `TravelToDimensionEvent`、`ServerPlayerMixin.restoreFrom` 调 initialData；物品 NBT 随存档保存，holder 不保存 | world stop/disconnect/disable 清原有 holder/VM/tasks，客户端 world generation 清队列/store/投影；持久 NBT 保留，重新 draw 建时间戳。已有维度/生命观察点重建热时间戳；不离线冷却、不清档 |
| Java 同步 | `LivingEntityMixin.java:233–240` 八个 shooter keys **不含** heat；heat 随 ItemStack NBT 原生同步，HUD/动画读物品 | NBT仍持久并随原单槽写回；按任务要求在现有 SyncedShooterData 追加 amount/lock/持枪标识，tick 发布 dirty/full 给 owner+tracking，不新增包 |
| 动画 | `client/animation/statemachine/GunAnimationStateContext.java:88–94`：isOverHeat读锁，getHeatProgress clamp(amount/max,0,1) | `AnimationContext` 两值、VM真实 getter；`GunAnimation::refresh` 填同步值；旧枪收枪阶段读其拥有的旧物品快照 |
| HUD | `HeatBarOverlay.java:52–103`、`GunHudOverlay.java:79–86,158`：百分比/热条、过热红黄闪、弹药红和空仓图；`0.0%` | `GunHud.cpp` 现有 AfterUIRenderEvent 中绘制，复用 heat_base.png；`model/HeatHud.h` 颜色/标签/scale纯逻辑；按 GUI 屏幕坐标缩放，无新 hook |

## Lua API

提供 `hasHeatData`、`getHeatAmount`、`setHeatAmount`、`getHeatMax`、`getHeatPerShot`、`getHeatMinRpm`、`getHeatMaxRpm`、`getHeatMinInaccuracy`、`getHeatMaxInaccuracy`、`isOverheatLocked`、`setOverheatLocked`、`getOverheatTime`、`getCoolingDelay`、`calcHeatReduction`、`handleShootHeat`。既有 `adjustShootInterval` 保留；`getShootInterval` 使用当前热量且保留减5ms/下限0。无 heat 数据的参数 getter 返回0，状态 getter仍读物品。

Lua setter 每次调用即提交，错误前修改保留。延迟 API 的 item/heat 状态由原有 owning context 持有，切枪后的旧 API 只改 detached 原状态，不能写新槽或切回后的新 generation；本轮不改变旧 timing/cache共享语义。

## 同步与生命周期

既有 `SyncedShooterDataPacket` 保持 S2C、`Side=Client`、required。codec revision 与 LL PacketVersion 同升为2，旧客户端/服务端应由握手拒绝，必须两端一起替换。新增键按旧八键之后追加：`HeatAmount:float`、`IsOverheatLocked:bool`、`HeatIdentity:int64`。最后一项为 GunId+slot 的稳定值标识，防止切枪到另一槽/枪时沿用旧热投影；不保存原生指针。标识不用于服务器授权，服务端仅读自己选中物品。

客户端 packet thread 只入队，frame 根据 world token/entity存在性应用；渲染/UI 获取 stateLockMutex 下的纯值快照。退出、join开始、原生leave、disable 已有路径清 store、inbox、投影与动画，不新增原生 hook；NBT不是悬挂引用。相同 GunId 在同槽被外部命令瞬间替换的身份限制沿用原有 hold identity（非原生 stack network id），下一次 tick 同步纠正。

保留已接受的 Bedrock 时相差异：每 server tick 一次 tasks/heat，既有 ServerLevelTickEvent 在 native subTick 前；不新增 Java entity tick RETURN hook。Java 冷却每实体 tick一次；累计时间公式意味着卡顿/TPS变化会改变冷却速度，不能擅自换为每秒固定冷却。

非法配置保护：max<=0 时比例返回0；RPM倍率非有限或产生RPM<1时按1计算，避免Java的除零/转换在C++变为UB。正常正值枪包完全按原公式；Lua正常大于max的热值用于原始倍率外插，只有动画/HUD进度clamp。Mutable property overrides（如MAX_HEAT）仍随配件/属性系统后续实现。

HUD保留Java百分比/颜色/scale推进公式及贴图；闪烁用现有HUD单调时间50ms tick等价相位，缩放在world释放归位（Java静态值跨world保留），native字体测量替代Forge font。外观需实测，未声称像素级验收。

## 验证与产物

纯逻辑 synthetic 测试涵盖 max 饱和、per-shot/非消耗/连发、cooling_delay 与 over_heat_time 前后/等号边界、累计时间非delta、冷却到零才解锁、零热锁early-return、切回时间戳、RPM截断/不二次1200 clamp、散布倍率、零/坏参数保护、Lua覆盖/错误前写入/不回退、detached context、同步编解码/dirty零值/世界退役，以及真实动画getter与HUD标签/颜色。

最终结果：server Release → client Release 均链接成功，symbol_missing 两端均为0；tacz-tests **506 用例 / 1,330,302 断言全通过，0失败/0跳过，退出码0**（基线493用例）。最终配置client Release。既有u8path弃用、hook计数器和flying签名cast警告未改；测试预期错误场景的sol2异常输出不代表失败。新增heat_base素材导致嵌入素材计数26→27，逐字节对照Java原素材通过。改动文本为UTF-8无BOM、CRLF，git diff --check通过。

DLL SHA256：

| 端 | SHA256 |
| --- | --- |
| server | `45EF6EB38C765FE49B6DDE1A80E6907E79EF043D6FDB89E8BD19F638A591D6E0` |
| client | `925B936555AEF8ACE69BC2FE52E96E8BD5C4BBA35B53C0EF0A034BF81739BB15` |

产物 staging：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/mech-heat-artifacts`，client/server DLL、PDB、manifest、BP/RP与SHA256SUMS；不部署、不启停游戏/BDS、不push、不合并dev。

## 实机验收（用户）

- [ ] 合并背包供弹任务后以 Minigun 生存持足 .308 连射：热量上涨、到上限后无新伤害/扣弹/本地射击效果；停火等待过热时间，再冷却到零恢复。
- [ ] 普通停火仅过 cooling_delay 开始加速冷却；过热锁未冷到零不得提前恢复；按住扳机跨解锁后继续AUTO。
- [ ] Minigun 冷/热状态射速与散布变化，旋转与过热动画进入/退出、红黄HUD/百分比/空仓图；ADS/隐藏HUD/普通deferred/RTX。
- [ ] `sfms:c8msw`、`sfms:cms901` 自定义热脚本，AUTO/SEMI、额外shootOnce、换弹期间冷却，不再报告缺少heat API。
- [ ] `sfms:s10exodus`/red 需蓄力任务合并后验证自定义热量与cache流程；本轮不把缺蓄力能力记为热量验收通过。
- [ ] 同GunId两槽切换不串热；热枪→无热枪→热枪、掉落/捡回/容器转移/重进保留各枪热量，切回重新等待冷却；换维度、死亡/重生、菜单和重复进出世界无旧热条/旧回调。
- [ ] BDS与单人分别确认权威拒绝、重连全量同步；非热枪AK47、M16A4 BURST、Kar98/M870拉栓换弹及物品拾取/平衡无回归。

## 合并冲突定位

公共文件只局部插入：`Shooter.cpp` 的 include、scriptApi初值/refresh/commit/prepareRound、observeSelection热时间戳、fireRound扣弹后、handleShoot门禁/冷却、reload/bolt cooldown与写回保热、tickHeat、publishShooterData。`ClientShooter.cpp` 的heldGun热投影、shoot门禁/间隔、applyServerData之后刷新、syncedHeat getter、animationTiming；`.h`只加getter与类型include。`ScriptApi.h` 增状态/方法并给getShootInterval传热；`GunLogic.cpp/.h`增加绑定与独立heat dispatch。`SyncedShooterData.h` 尾追加键/默认/getter和revision；`AnimationStateMachine.cpp/.h`替换两个占位值；`GunAnimation.cpp::refresh`四行热输入。`GunStats.h`、`ShootRules.h`、`ShooterCooldowns.h`、`ShooterInaccuracy.h` 函数尾增默认heat参数，旧调用保持兼容。其余为NBT、HUD、版本、测试和文档。

不需要新 hook、RVA、占位类型按值ABI或 LL 新符号申请。使用现有 FloatTag/ByteTag、平衡slot setter与已有UI绘制API。

主要合并锚点（本提交行号）：`src-server/server/Shooter.cpp:202` API初值、`:242` refresh、`:259` commit、`:272` spread、`:314/:323` 生命周期时间戳、`:375` round heat、`:402/:418` cadence/lock、`:473/:558/:577/:593` reload/bolt、`:630` tick、`:716` publication；`src-client/client/gameplay/ClientShooter.cpp:202/:296/:460/:626/:641`；`src/lua/ScriptApi.h:28/:68/:71`；`src/lua/GunLogic.cpp:259/:383/:449`；`src/gun/SyncedShooterData.h:22/:26/:83`；`src/lua/AnimationStateMachine.cpp:311`；`src-client/client/animation/GunAnimation.cpp:140`；`src-client/client/ui/GunHud.cpp:572/:592`。并行任务合并后以函数锚点为准。
