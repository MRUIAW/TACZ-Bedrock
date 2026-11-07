# 0.4.40 — TACZ 1.2.0 库存冷却

实现日期：2026-11-08。状态：已实现，synthetic 与双端构建结果见下；实机待用户验收。

## Java 源码对照

只读参考根目录为 `_reference/TACZ-1.2.0`，Java 路径前缀为
`src/main/java/com/tacz/guns/`。

| 源码 | 核对结论 |
| --- | --- |
| `resource/pojo/data/gun/GunHeatData.java:22-24,42-44` | `inventory_cooling_per_tick` 是 float，默认 0；getter 原样返回，负数/NaN/Infinity 不在 POJO 阶段归一化。 |
| `item/ModernKineticGunItem.java:69-91` | 仅服务端、实体为 Player、stack 与 `getMainHandItem()` 不是同一对象才执行；不使用传入的 `selected` 布尔值，也不按 GunId 比较。 |
| 同上 `79-90` | 冷却值有限且 >0 才继续。热量 >0 时执行 `Math.max(0, heat - cooling)`；随后只要热量 <=0 且锁定就解锁，包括进入 tick 时已经为零的锁定枪。没有冷却延迟、上次射击时间或 tick 时间差。 |
| `api/item/nbt/GunItemDataAccessor.java:37-38,399-423` | 热量在 `HeatAmount` float，锁在 `OverHeated` boolean（Bedrock ByteTag）。没有热量字段时读取 0。库存路径直接写 ItemStack NBT，没有显式调用自定义同步包。 |
| `item/ModernKineticGunItem.java:259-312` | 主手仍经原 tickHeat/脚本路径；不得把主手的累计 elapsed 冷却公式用于库存。 |

与任务描述一致；补充边界：零热锁定状态在库存有效冷却配置下会解锁，而原主手
`coolHeat` 的 early return 会保留零热锁定。Java 不对死亡/旁观添加库存方法内的
门禁；本移植在玩家存活且存在于当前服务端 Level 的 tick 中工作，死亡期间不冷却。
旁观玩家仍按 Java 方法的配置条件处理。副手不是主手，按库存规则处理。

默认 1.2.0 包 data 下仅 `data/tacz/data/guns/minigun_data.json:27-50` 配置此字段：
`max=500`、`inventory_cooling_per_tick=3.25`；其它枪缺字段即 0。1.1.8 默认包
Minigun 没有该字段，解析后保留 0，库存状态不会改变。未复制/修改官方枪包资源。

## 设计与同步

- 数据层：`GunHeatData::inventoryCoolingPerTick` 默认 0；parser 复用 Java 风格数值读取，
  保留负值/非有限值，冷却逻辑拒绝它们。缺字段/null 都保留默认 0。
- 纯逻辑：`coolInventoryHeat` 每次最多减一次并报告是否改变；无计时器。
  `forEachInventoryCoolingSlot` 排除当前主手槽；同 GunId/NBT 的其它枪仍独立冷却。
- 运行入口：现有 `ServerLevelTickEvent → Shooter::tick(Level&)`，在主手 `tickHeat`
  后执行 `tickInventoryHeat`。仅遍历 `player.getInventory()` 与该玩家装备组件的副手。
  不访问当前打开的箱子、物品游标、掉落物、嵌套容器或离线库存。
- 普通库存：克隆当前 ItemStack/NBT，仅改热量两标签；与现有主手热量共用
  `writeHeatTags`，通过 `setItemWithForceBalance(slot,item,true)` 原生平衡写回，发送已有
  `InventorySlotPacket` 并提交同槽 baseline，适用于背包菜单已打开或未打开的情况。
- 副手：通过 SDK `ActorEquipmentComponent::mHand` 的 offhand 槽读取，克隆后使用
  `player.setOffhandSlot` 原生虚函数写回，由 ServerPlayer 的原生 setter 负责同步。
  不新增导入符号、RVA 或 hook；仅使用已有 SDK 类型、组件模板及虚函数调用。
- HUD/动画：库存物品随原生物品 NBT 同步；切回主手时现有
  `publishShooterData` 读取已冷却的 NBT，沿用 `HeatAmount/IsOverheatLocked/HeatIdentity`
  状态同步。没有新网络包、协议键或客户端 tick 冷却，不会双端减热。
- 服务器与单人：`src-server` 本来就编入两个变体，只从服务端 Level tick 执行，
  并检查 `isClientSide()`。两端共用相同运行代码。
- 生命周期：不新增 ShooterState 字段、物品引用缓存或槽位计时器；每 tick 读取当前库存和
  选中槽。切枪后只冷却当前非主手；丢枪后旧物品不再被遍历；死亡/断线/无 Level 时不
  执行；换维度/重进后没有累计时间补算；主菜单无玩家 Level，不残留可继续运行的任务。

不需要新增 hook，因此无需候选 hook 清单。

## 数值时间线与 synthetic 测试

正常有限非负热量：`H(n)=max(0,H(n-1)-C)`，锁保持到 `H(n)<=0`。
满热 Minigun 的 3.25 可用二进制 float 精确表示，逐点与 Java 方法翻译对照：

| 库存 tick | Java 与 Bedrock 热量 | 锁定 |
| --- | --- | --- |
| 0 | 500 | 是 |
| 1 | 496.75 | 是 |
| 20 | 435 | 是 |
| 100 | 175 | 是 |
| 153 | 2.75 | 是 |
| 154 | 0 | 否 |
| 160 | 0 | 否，无多余写回 |

`ceil(500/3.25)=154 tick`，20 TPS 为 7.7 秒；卡服按实际 tick 数变慢，不用墙钟补算。

`tests/InventoryCoolingTests.cpp` 覆盖：线性减热、不等待主手延迟/锁定延迟、下限 0、
零热锁定解锁、每点 Java 参考对照、0/负/NaN/正负 Infinity 配置、JSON 缺字段/null/
数值溢出/特殊数值字符串、36 槽排除主手、同枪 ID 不误跳过、副手、切枪/替换/丢出旧
枪后无引用延续、缺席 tick 后不补算。既有主手冷却测试保留，默认值 0 的旧语义不变。

完整测试：589 用例 / 13,662,750 断言全部通过（基线 582 / 13,661,749；新增 7 用例 /
1,001 断言）。显式 `xmake build -y tacz-tests` 后直接运行 Release EXE。
最后源码修改 UTC `2026-11-07T16:03:04.4517119Z`，测试 EXE UTC
`2026-11-07T16:04:24.4573720Z`，已检查 EXE 晚于全部源码（本机 +08:00 为 11-08）。
构建日志、测试日志、时间戳和符号检查在 staged artifacts 的 `evidence/`。

Release 双端构建通过，client/server 的 `symbol_missing.summary.missing` 均为 0。
构建顺序为 client → 复制 client 产物 → server → 复制 server 产物 → 恢复 client 配置。
产物根目录：`C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-inv-cooling-artifacts`，
包括两端 `tacz/` DLL/PDB/manifest、各自的项目 BP/RP `packs/`、证据与 `SHA256SUMS`。

| DLL | SHA256 |
| --- | --- |
| client/tacz/tacz.dll | `c593b0f1507985789110fbcb8bda97f5d9943f6ceb3d1ab8f9569ec5031e5660` |
| server/tacz/tacz.dll | `a2cc117547532fcfb1a89872bc2ec0fe392c89990ba757bd2be7f2371d527fce` |

## 风险与未核实项

- 未启动、部署或操作游戏/BDS/存档，单人和专服实机同步、菜单交易、副手与死亡边界待验收。
- Java 方法本身只改 NBT；自动物品 NBT 同步由游戏库存层承担。Bedrock 普通库存复用已验
  平衡写回和单槽包路径，副手沿用原生 setter；副手的实际交易/同步效果需实机核验。
- 更新仅在热量/锁真的改变时写回。最多每玩家每 tick 为 35 个普通非主手槽 +1 副手写包，
  只有有效配置且有热量/锁的枪触发；多个热枪的网络负载尚未在游戏测量。
- 不支持容器冷却、离线冷却、游标暂存枪冷却或全时间补算；死亡期间跳过冷却。
- 热量非法 NBT 继续沿用既有 `storedHeat` 有限非负归一化；这是原 0.4.30 的处理，
  本次没有更改。Java accessor 对正 Infinity/NaN 的原始 NBT 边界与该既有策略不同。
- 自定义 `tick_heat` 脚本只参与主手；库存有限正值冷却直接执行，与 Java 一致。

## 用户验收

使用安装了 TACZ 1.2.0 默认包的测试环境，先确认加载版本 0.4.40。命令：

```mcfunction
/tacz give gun tacz:minigun
/tacz give ammo "tacz:308" 64
```

弹药 ID 的双引号必需；64 发不足以从零打满 500 热量，重复给弹药（共至少 250 发，
实际因主手散热需更多，建议 8 组 64）。Minigun 使用背包直接供弹。

1. 持 Minigun 持续打到过热锁定，切到别的槽位。约 2 秒后切回应已降热且仍锁定；
   从满热留在非主手累计约 7.7 秒后切回应归零解锁。切回期间主手仍按原公式冷却。
2. 把热枪分别放在非选中快捷栏、背包，开/关背包菜单后等待，切回均应下降；
   同一把主手枪不能同时再减 3.25。两把同 ID Minigun 只排除当前主手那把。
3. 若测试工具允许把枪放入副手，确认副手等待后也降热；双手交换后新主手只走主手冷却。
   不为验收修改资源包的副手放置规则。
4. 过热后丢地上/放箱子，等待后拿回应没有库存后台冷却；主手切回后的正常冷却仍会继续。
   打开箱子时留在玩家身上的热枪仍应冷却，箱内热枪保持原值。
5. 快速切枪、热枪拖槽/丢弃后拾取、死亡/重生、退出重进、换世界/维度，确认没有旧枪热量
   写到新枪、物品回滚/复制或迟到 HUD。离线/主菜单时间不应被补算。
6. 分别在单人集成服和专服联机验收；用 1.1.8 默认包回归（没有该字段，库存冷却禁用），
   主手过热/HUD/动画与原版本一致。
