# 0.4.32 背包直接供弹

日期：2026-11-07。基线 `dev@aa92235`，独立分支 `mech-inventory`。实现待实机验收；不含并行的爆炸、过热或蓄力。审计表中的 inventory 枪为 `tacz:minigun`（open_bolt）与 `sfms:tb23`（manual_action）。

## Java 语义与接入对照

以下路径均相对 `_reference/TACZ/src/main/java/com/tacz/guns/`，读取的是主树本地参考源码。

| 行为 | Java 依据 | Bedrock 接入 |
| --- | --- | --- |
| `reload.type=inventory` 决定直读，拒绝换弹，不退弹匣弹 | `api/item/gun/AbstractGunItem.java:134–159,170–173,399–444`；`entity/shooter/LivingEntityReload.java:41`；`client/gameplay/LocalPlayerReload.java:66` | 保留服务端 `canReload/handleReload`、客户端 `reload` 的现有拒绝；弹匣 NBT 不作为直读射击的弹源，不因现存初始 30 发而允许无备弹射击 |
| capability 槽位从 0 开始顺序查找匹配弹药，不优先选中槽或大堆；取到需要数量即停，不足返回实际数量 | `AbstractGunItem.java:238–264` | `InventoryAmmoRules.h` 的纯逻辑 count/extract，`AmmoItem.cpp` 读取原生 Inventory 槽序；每发通常需要 1，不按弹丸数扣除 |
| Java 必须为 IAmmo 或 IAmmoBox，且 AmmoId 匹配枪 data；普通弹按物品数量，盒子按内部 AmmoCount；盒子耗空重置 EMPTY AmmoId | `AbstractGunItem.java:243–261`；`api/item/IAmmo.java`；`item/AmmoItem.java:isAmmoOfGun` | 本项目注册的实体弹药为 `tacz:ammo`，沿用现有 `readAmmoId` 对历史带 AmmoId 栈的兼容读取；**保留与 Java 的这个已有差异**，未收窄从而破坏旧栈。尚无 IAmmoBox 等价物品/盒子 schema，不能把普通带 AmmoCount 的物品假当盒子；本次不实现弹药盒 |
| DummyAmmo 必须是 int；存在即替代真实备弹，即使值为 0；读取非负，抽取 min(虚拟数,需要数)，扣后受 MaxDummyAmmo 上限约束 | `api/item/nbt/GunItemDataAccessor.java:40–86`；`AbstractGunItem.java:273–277,428–429` | `GunItemState` 可选 dummy/max 字段；`InventoryAmmo.h` 优先虚拟弹；写回复用 `writeSelectedGun` 的平衡 setter+目标槽包，完整保留其它 NBT；没有新增 `/tacz dummy` 命令 |
| 创造模式 needCheckAmmo=false；直读无需实体/虚拟备弹，consumeAmmoFromPlayer 返回所需数且不改变备弹；shootOnce(false) 跳过每发减少 | `entity/shooter/LivingEntityAmmoCheck.java:14–25`；`LivingEntityShoot.java:268–281`；`item/ModernKineticGunScriptAPI.java:165–168,541–551` | 每次权威读取玩家模式；直读创造数视图 9999，弹源不变，膛弹仍按枪栓规则；普通枪保留现有创造射击策略 |
| 直读 noAmmo=(没有备弹且没有有效膛弹)，不是检查 AmmoCount；open_bolt 不承认 raw HasBulletInBarrel | `LivingEntityShoot.java:109–143`；`client/gameplay/LocalPlayerShoot.java:205–237` | 服务端 handleShoot、客户端 shoot/bolt 统一读 reserve；无弹客户端原有 dry_fire 单次提示、服务端返回 NO_AMMO；没有额外拒绝包/聊天提示 |
| closed_bolt 空膛先取 1 入膛；每发优先再取备弹保持膛弹，备弹耗尽再打最后膛弹；manual_action 每发只清膛，bolt 阶段取备弹；open_bolt 每发取备弹 | `LivingEntityShoot.java:130–143`；`ModernKineticGunScriptAPI.java:233–292`；`item/ModernKineticGunItem.java:340–359` | `prepareInventoryShot/reduceInventoryAmmoOnce` 纯规则；`fireRound` 每个 burst/异步回调重新核对存活、原持枪、弹源；手动枪已有 defaultTickBolt 的 consume 路径接入虚拟备弹；不凭弹匣虚拟数量额外开火 |
| 服务端每发检查并消耗，客户端先检查本地背包、预测声效/动画，不负责权威扣弹 | 同上，以及 `ModernKineticGunScriptAPI.java:105–181` | 现有客户端 burst 只预测呈现；每帧检查同步本地库存；服务端每发重新读库存，即使客户端视图过期也不会凭旧数量扣出负数。存在网络延迟导致的短暂声效预测差异，沿用项目既有方式 |
| HUD 每约 50ms 统计物品栏；实体弹求和、盒内数求和、创造盒=9999，DummyAmmo 优先，创造玩家=9999；直读当前数为备弹+有效膛弹，上限9999，隐藏右侧备弹，黄色/虚拟青色 | `client/gui/overlay/GunHudOverlay.java:74–118,179–218` | 复用原 GunHud 50ms 缓存与 GunHudLayout；补同 GunId 不同槽、dummy数量、创造模式切换的缓存身份；当前数/颜色/百分比/空弹图标保持原规则。Tooltip 已显示“背包模式” |
| Java HUD 会把缓存备弹写进客户端 AmmoCount 供动画读取 | `GunHudOverlay.java:197–199`；`GunAnimationStateContext.java:148–149,168–191` | 不修改客户端物品/产生库存事务；GunAnimation 的 context.ammo 直接给同一 reserve 视图，hasAmmoToConsume 也支持 DummyAmmo。服务端弹匣字段保持原值，是视图实现差异 |
| 拾取、丢弃、移动、跨容器变化后客户端重新扫描本地库存 | HUD 同上，Forge/vanilla 原生库存复制 | `InventorySync.cpp` 不变；外部扣弹沿用 `setItemWithForceBalance(...,true)`、`sendTrackedInventorySlot`、仅该槽 baseline；原生拾取/容器/丢弃复制继续负责对应变化，HUD 最迟下一 50ms 扫描可见。未加 pickup 补包或新 hook |

闭膛直读仅余 1 备弹且空膛时，入口将它上膛，随后每发消耗最后膛弹；这是参考 Java 的两个阶段，不能简化成所有枪都统一每次直接扣背包。`reload.infinite` 只控制普通换弹；不会让生存直读免消耗。

## Lua 与兼容边界

原有 Java logic API `useInventoryAmmo`、`consumeAmmoFromPlayer`、`hasAmmoToConsume`、`shootOnce`、`hasAmmoInBarrel`、`setAmmoInBarrel` 已与真实/虚拟弹源接通；补注册 Java 的 `reduceAmmoOnce`。参考 `ModernKineticGunScriptAPI` **没有直接的** `getDummyAmmoAmount` 方法，它是 `IGun`/`GunItemDataAccessor` API（`getItemStack` 获取物品后经 Java API 访问）。本移植没有 Java 对象桥，为枪包另提供扁平的只读 `useDummyAmmo/getDummyAmmoAmount`，明确这是便利兼容入口，不伪称 Java logic API 的原直接方法。没有添加虚拟弹药设置接口。

现有 GunItemState 增加字段置于末尾以保留现有聚合初始化；NBT 写回从当前选中物品 clone，保留其它标签。Lua consume 立即保存虚拟备弹，随后 reload/bolt 提交改用该 API 持有的最新上下文，避免旧 item 快照把 DummyAmmo 恢复。开膛实体供弹不再为了未改变的枪 NBT 每发重复发枪槽包。

不改 `SyncedShooterData.h`、`AnimationStateMachine.cpp`、`InventorySync.cpp`、`StackLimitProbe.cpp`。不新增 hook、RVA、占位类型按值调用、网络包或 LL 符号申请；19 个现有包的 Side 编译期契约仍参与双端构建。过热接口完全独立，Minigun 的热量/冷却须由并行任务合并后验证。

## 离线与实机验证

纯逻辑用例覆盖空库存/不足、多堆连续抽取、不同 AmmoId 排除、槽序、负需求、总数溢出饱和、DummyAmmo=0 阻止真实弹回退、MaxDummyAmmo、创造模式不消耗、三类枪栓、最后膛弹、直读 HUD；synthetic Lua 脚本经生产 VM 检查 API 注册和直读 reduce，调度用例检查 burst 中途丢弃备弹后停止、不产生假发射。本次新增 8 用例，合计 **501 用例 / 1,330,152 断言**通过，0 失败/跳过，构建与运行真实退出码均为 0。预期负例会输出 sol2 异常诊断，最终 doctest 为 SUCCESS。

实机清单（尚未执行）：

1. 生存 Minigun：没有匹配弹时即使旧 AmmoCount=30 也不射击，触发 dry_fire；放入正确弹后即能射击；R 不换弹。混入不同 AmmoId 不消耗它们。
2. 将匹配弹分在前后多个槽，持续射击跨堆，逐槽核对消耗顺序、HUD 与物品数量；最后一发后停止，无负数/额外一发。
3. 满背包站在地面同类弹药上持续射击，检查补弹后的物品数与 HUD；边射击边拾取/丢弃、移动/拆堆/合堆、箱子 Shift 双向，确认无复制/丢失；回归已验收 stack-probe 上限及普通 AK47 换弹后拾取。
4. 由已有测试夹具/NBT 方式准备 DummyAmmo=3/0 的枪（本版本不提供设置命令）：有大量真实弹时仍只消费虚拟数，0 时不得回退；检查青色 HUD、丢出捡回/重进持久化，以及 MaxDummyAmmo。
5. 创造 Minigun 空背包/DummyAmmo=0 可开火、HUD 9999、不扣备弹；切回生存立即按实际弹源拒绝/显示。普通枪创造换弹与射击回归。
6. `sfms:tb23` 有箭无膛时先 bolt 取 1，射击仅清膛，后续再 bolt；没箭时不凭初始弹匣数继续；闭膛直读 synthetic 枪补测空膛 1 发、2 发、最后膛弹路径。
7. 同 GunId 两把不同 DummyAmmo 快速切换，切普通枪、跨维度、死亡重生、退出重进；HUD 不串数。单人及远程 BDS 各测，以验证原生库存复制时序与权威拒绝。
8. 合并过热/蓄力任务后再测 Minigun 连射/停止/热锁与 tb23 脚本，检查没有 Lua API 错误；本次离线不代表这些并行机制已经完成。

## 构建与产物

server → client Release 构建/链接均退出 0；symbol_missing 分别 40 / 63 个直接对象，缺失 **0 / 0**。最终配置为 client Release，SDK 26.60.3，MC 1.26.60。产物只 stage 到 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/mech-inventory-artifacts`，没有部署、启停游戏/BDS、push 或合并 dev。

| DLL | SHA256 |
| --- | --- |
| server | `2C642088C0617E7B29D300FFA98C1C943C03D7C5006C39840E17C5C8E6C53B0F` |
| client | `4CBCF42F0E17EC7BDA2CD09E6858AB5E4162C4F0225678CDC212618D5FCE6A7D` |

外部产物含 `server/tacz`、`client/tacz` 下 DLL/PDB/0.4.32 platform manifest，`packs` 为 tracked BP/RP 原样副本（header/modules/dependency 均 0.4.32），`evidence` 保留双端 build/test 日志与 symbol_missing JSON/TXT，根目录 `SHA256SUMS` 覆盖全部文件。源码均 CRLF 工作区行尾，Git 按仓库属性归一化。

## 合并关注位置

| 现有文件 | 局部改动 |
| --- | --- |
| `src-server/server/Shooter.cpp` | include；scriptApi 的 reserve callbacks/dummy view refresh；fireRound 的直读分支及按变化写枪 NBT；handleShoot 的准备分支；canReload 的 DummyAmmo；tickReload/commitBoltAmmo 保留新上下文。与过热/蓄力任务可能同段冲突，三套逻辑需合并保留 |
| `src-client/client/gameplay/ClientShooter.cpp` | include；bolt/reload/shoot 的 reserve 检查；inspect 的直读空弹判断。保持原 dry_fire、节奏、锁与网络请求 |
| `src-client/client/animation/GunAnimation.cpp` | include；refresh 的 c.ammo/c.ammoToConsume。无需改动画 VM 注册 |
| `src-client/client/ui/GunHud.cpp` | include；draw 的 DummyAmmo 视图与缓存身份，无排版/绘制重构 |
| `src/lua/ScriptApi.h`、`src/lua/GunLogic.cpp` | dummy 只读字段/getter、reduceAmmoOnce 及注册；consume 非正数保护。过热/蓄力注册改动须共同保留 |
| `src/nbt/GunItem.h/.cpp` | 末尾增加 dummy/max optional，读取 int 标签，写回 dummy 数；与热量字段合并保留，不能相互覆盖 |
| `src/nbt/AmmoItem.cpp` | count/extract 套用纯规则，原 setItemWithForceBalance/slot packet 体保持，无堆叠路径改变 |
| 版本/文档/测试 | xmake、tooth、BP/RP、README、ItemTooltipTests、CHANGELOG、ROADMAP、VALIDATION；ShootScriptTests 新增两个用例 |

新增独立文件：`src/gun/InventoryAmmoRules.h`、`src/nbt/InventoryAmmo.h`、`tests/InventoryAmmoTests.cpp` 及本文。`SyncedShooterData.h` / `AnimationStateMachine.cpp` 无差异。ROADMAP 将供弹与过热拆开，仅前者标 🟡 待验收；0.4.29–0.4.31 并行版本内容由主代理整合，未在此伪造完成记录。
