# 0.4.46 — 默认关闭的库存变化监听取证

本版仅为主动卸弹最后一道“服务端同槽同 ID 换枪”门槛提供链接探针与只读日志。
不接 Alt+R、不生成卸弹 scope、不改变游戏物品/NBT/网络/返弹行为。基线 dev
`51ac607c993bbcc6bd11c343d554631b564c1f07`，MC 1.26.60 / LL 26.60.3。

## 命令与范围

- `/tacz rdebug invwatch 1`：观察当前所有在线服务端玩家的 Inventory，随后新玩家自动加入。
- `/tacz rdebug invwatch 0`：退订全部绑定并移除本诊断的 LL 事件监听；不持久化开关。
- `/tacz rdebug invwatch dump`：开启期间记录所有在线玩家所有 Inventory 槽位摘要；也受日志限速。

沿用 `ServerProbe.cpp` 的服务端 GameDirectors 命令注册。BDS 看服务端控制台/日志；
单人世界看客户端进程中集成服务器的日志。`xmake.lua` 将 `src-server/**.cpp`
编入两个目标，所以同一个派生 listener、注册/移除、removed connector 调用在两端都链接。
连接远程 BDS 时以 BDS 的诊断开关和日志为准；没有新增诊断包。

关闭时不注册 content listener/removed subscription/本诊断 LL 事件，不扫描库存、不哈希、
不输出诊断。既有写回处保留轻量 thread-local 栈标签及空 observer 指针检查，
既有选中观察处保留关闭检查；“零开销”指无观察工作，不声称新增机器指令为零。
本轮只监听 Inventory，hand/armor SimpleContainer 后续单独验证；offhand 热量写回有
标签但不会产生本 watcher 的槽回调，不能拿它判断 offhand 覆盖通过。

## 输出及解释

每条日志一行，以 `[invwatch]` 开头。全局每自然秒最多 64 行（63条记录，预留1条
suppressed 汇总）。回调先写最多256条的有界队列，ServerLevelTickEvent 刷出；不在
回调里直接调用 logger。超限/队列满计数会在下一秒汇总 `evidenceIncomplete=1`。
关闭时尾部汇总可能因本秒额度耗尽而延至下次开启；命令关闭不是完整导出边界。
出现任何 suppressed 的操作必须降频/减少在线玩家后重测，不得把缺日志当漏通知。

```text
[invwatch] player=<服务端 uniqueID> binding=7 event=callback slot=0 selected=0 thread=server threadId=... tick=120 holdGeneration=3 slotRevision=8 modWrite=heat writeSlot=0 writeDepth=1 writeContainerMatch=1 phase=callback-current itemId=tacz:modern_kinetic_gun gunId=tacz:ak47 count=1 hasUserData=1 userDataHash=...
```

| 字段/事件 | 含义 |
|---|---|
| player / binding | 玩家服务端 uniqueID；每次稳定绑定的新代际。不输出完整 NBT 或玩家姓名 |
| slot / selected | 原生回调槽号 / 回调当时选中槽。负数/越界槽也提高 unknown revision，跳过取物 |
| thread / threadId | 当前 Windows 线程ID是否与 ServerLevelTickEvent 线程一致；首次 tick 前用服务端命令线程初始化。other 时不跨线程读取 Player/Inventory |
| tick | 本次 DLL 内开启期间收到的服务器 tick 计数，仅用于顺序辅助，不是客户端 tick |
| holdGeneration | Shooter 已观察的 selectionGeneration，只读镜像，未新建枪身份；同槽同 ID 替换可能保持不变 |
| slotRevision | 每绑定每槽的影子递增计数，不过滤 hash/ID/数量相等的通知；u64 饱和不回绕 |
| itemId / gunId / count | 回调时该槽当前基础物品 ID / 可读 TACZ GunId / 数量 |
| hasUserData / userDataHash | 有无 user data / 最小 SNBT UTF-8 字节的固定 FNV-1a 64位哈希；无 tag 为0 |
| modWrite / writeSlot / writeDepth | thread-local RAII 当前最内层原因、调用方槽号、嵌套深度；none 为没有标签 |
| writeContainerMatch | 标签中的容器是否就是回调绑定 Inventory；give-gun 槽号-1表示 native add 自选槽 |
| write-enter / write-exit | 实际 setter 外围取当前槽摘要；与 callback-current 比较赋值前后哈希 |
| register / detach | 注册与退订；detach reason 含 die/respawn-before/disconnect/removed/binding-destroy |
| unsafeReadSkipped | 线程不符、槽未知或容器不活时只记录通知，不读取 native 物品 |
| dump | 当前稳定快照；不是原生 oldItem 参数，也不能捕获同 tick A→B→A |

SDK CompoundTag 使用有序 `std::map`，最小 SNBT 保留 tag 类型和 list 顺序，compound
键插入顺序不影响序列化；纯逻辑固定字节哈希不使用 `std::hash`，可离线复算。
哈希碰撞仍可能，hash 相同不证明同一个物理实例，也不证明等值操作是真 no-op。

判断 pre/post：在不会被其它写回刷屏的单一 setter 样本，比较 write-enter 的旧 hash、
callback-current 的 hash、write-exit 的新 hash。回调匹配新值才支持“该样本赋值后通知”；
匹配旧值支持“赋值前”。前后相同的等值样本不能判定阶段。外部 UI/命令使用操作前后
dump 作旁证，但 dump 不提供原生事务起止时间。

**RAII 只证明回调处在本模组调用栈中**，其它 listener 可在此调用栈内重入替换；
本诊断不会自动排除这种重入，不用 modWrite 免除 revision，也不据此批准卸弹。
同步通知结束后标签立即恢复；延迟通知会显示 none，不保留“下一次忽略”票据。

## 生命周期与销毁边界

`Registry<int64_t, Binding>` 独占 `unique_ptr<Binding>`，堆地址稳定；Binding 自身派生
ContainerContentChangeListener，原生容器只持裸指针。注册先取得 removed connector
并直接初始化 Subscription（避免 MCNAPI move assignment），再普通虚调用
addContentChangeListener；没有 connector 时拒绝注册。

| 时点 | 操作 |
|---|---|
| 开启/进服 | 对活玩家去重注册；死玩家等稳定 tick |
| PlayerDieEvent / PlayerRespawnEvent | 在 LL origin 前退订旧 Inventory、移除绑定；活状态稳定 tick 后重新解析并注册 |
| PlayerDisconnectEvent | 在退出 origin 前退订并销毁绑定 |
| removed connector | 在publisher移除通知中只将 lifetime 标为dead、容器指针置空并记录；不在publisher分发期间修改listener集合；保留 Binding 至后续 tick，避免回调中自毁 |
| removed publisher 销毁 | SubscriptionContext 析构将共享 lifetime 标为 dead；后续绑定析构不再解引用旧 Inventory |
| tick 检测玩家/容器/维度变化 | 建新 binding；只在旧 lifetime 仍 live 时对旧对象退订；不靠裸地址轮询断言旧对象活着 |
| 世界停止/命令关闭/模组 disable | 全部退订、销毁 Binding/Subscription，再移除本诊断事件监听 |

本模组卸载路径通过 ServerProbe::disable 清理。关闭之前 listener 的 DLL 代码仍有效；
不泄漏 listener 跨 DLL 卸载。SubscriptionContext 不保存 Player/Container，publisher
销毁时置 dead 不调用容器。removed回调仅失活，不在容器销毁分发期间退订；其它明确
有效生命周期事件/disable负责主动退订。

**证据边界：** LL 参考26.60.0的 die/respawn/disconnect 在 origin 前发布；安装26.60.3
头文件证明接口，不证明所有 native 销毁路径、removed 是否总在容器有效期内触发、
native content-listener 分发期间 remove 的重入语义。不能把链接通过写成已证明运行安全。
维度事件没有现成 typed LL 接口；用 removed/publisher lifetime 防旧指针读取并在 tick
换 binding，维度切换前通知完整性仍待实机。异常跨线程销毁/其它模组破坏原生容器
生命周期不在本探针已证范围；thread=other 或生命周期日志异常即停止本轮取证。
主动卸弹和热卸载安全验收仍受此门槛约束。

## 全部现有模组写回点

扫描 `src/`、`src-server/`、`src-client/` 的 setItem/setSelectedItem/setOffhandSlot、
writeServerInventorySlot/writeInventoryGunHeat/writeSelectedGun、add/remove/clear/swap。
下列是活玩家库存写回，不把临时 ItemStack::setUserData/reinit/remove 当活槽替换。

| 位置 | 实际写入/来源标签 |
|---|---|
| GunItem.cpp::writeInventoryGunHeat | writeServerInventorySlot → Inventory::setItemWithForceBalance；heat |
| GunItem.cpp::writeSelectedGun | 同上，selected slot；selected-commit（射击、冷却、换弹、模式切换等共享提交） |
| AmmoItem.cpp::insertAmmo | setItemWithForceBalance；give-ammo |
| AmmoItem.cpp::extractAmmo | setItemWithForceBalance；ammo-extract |
| PackItem.cpp::giveGun | inventory.add；give-gun/new-instance，slot=-1；插入新实例不作身份豁免 |
| Shooter.cpp::tickInventoryHeat 的 offhand 分支 | Player::setOffhandSlot；offhand-heat，未监听该容器 |
| model/InventorySlotSync.h | 仅模板下沉 setItemWithForceBalance，两个 GunItem 调用方已有标签，不重复嵌套 |
| InventorySync.cpp::sendTrackedInventorySlot / recordSentInventorySlot | 发槽包与 InventoryMenu::mLastSlots baseline 副本赋值，不写活 Inventory；没有新增来源标签/网络动作 |

Shooter 的所有 writeSelectedGun 调用均由底层统一覆盖：dummy reserve 初始化、Lua
HeldContext commit、fireRound、fire-select、reload 完成；tickHeat 经脚本 commit；
背包热量循环调用 writeInventoryGunHeat。本次不重构这些调用，不改变任何 write 条件。
标签包围 setter 调用本身（offhand 分支内至该分支结束），前后取证不读改待写入副本。

## 用户实机操作矩阵

只在隔离的新世界/BDS。记录 MC/LL/DLL版本和hash、操作序号及完整原始日志；
先单人集成服，再远端BDS分别测。用现有 `/tacz give gun tacz:ak47` 准备两把同ID枪，
不同NBT组可用弹量/热量/自定义名称区分；完全相同NBT组不能改名标记。先让热量归零。
每个路径至少10次，再测快速 A→B→A；每项前后 dump，避免冷却刷屏导致 suppressed。

| 操作 | 该看什么 / 如何判断 |
|---|---|
| 1. 创造栏覆盖手持槽：不同NBT与完全相同NBT各一次 | 同 Inventory/binding/slot callback，slotRevision 必须增长；gunId 相同不能过滤；等值且无回调又无法确认 no-op 则失败 |
| 2. 容器两把同ID枪互换（拖拽/shift分别；基岩版没有数字键互换） | 玩家 Inventory 目标槽回调，比较前后dump；只看到箱子/UI/发包日志不算覆盖 |
| 3. 丢弃再拾取，快速 A→空→B / A→B→A | 每次相关槽变化提高revision；最终hash相同也保留中间通知证据 |
| 4. `/replaceitem entity @s slot.hotbar 0 tacz:modern_kinetic_gun 1 0`、`/give @s tacz:modern_kinetic_gun` | 先核对本版命令帮助；原生命令通常不带GunId，不伪称同ID NBT替换组；外部命令回调预期none；/tacz give预期give-gun/new-instance，不豁免 |
| 5. 持枪开火/换弹/切模式、Minigun过热、背包冷却 | selected-commit、ammo-extract、heat与write-enter/callback/write-exit相关；callback读值和前后hash判断pre/post；热量在背包非主手槽也有revision；offhand本轮未覆盖 |
| 6. 死亡重生（keepInventory两种）、换维度、断线重连、世界停止 | detach在旧绑定消失前；新register有新binding；不能复用旧revision；确认关闭/停止后无callback；崩溃、dead callback、other线程即失败 |
| 7. 快捷栏切换、开关物品栏/箱子UI | selected/holdGeneration随Shooter观察更新；纯切槽不承诺content回调，不能把缺callback当漏替换；UI关闭不等于容器销毁 |
| 8. 重复 invwatch 1 / 0 | 不堆叠注册；0后不再回调；已确认安全后才做模组热disable验证，不直接在正式世界尝试 |

外部替换回调的 modWrite 通常应为none；本模组 setter 同步回调应在相应标签内。
若异步回调显示none，记录为时序事实，不改标签去吞掉未来通知。

## 如何决定后续主动卸弹方案

| 实机/调用链证据 | 后续决策（本版不执行） |
|---|---|
| 所有支持路径及时通知，等值替换也覆盖，线程/销毁安全成立，自身写回重入可约束 | listener + 服务端槽位revision + 世界/生命/维度scope；优先不写实例NBT |
| 部分不同NBT/独立生成实例需要额外关联，但listener主门槛已成立 | 可另议 listener+实例ID；必须另批NBT/协议/迁移策略；复制NBT会复制ID，不能当普遍身份保证 |
| 等值替换漏通知、通知晚于授权动作、无法区分no-op、重入/生命周期/线程有硬缺口 | 保持Alt+R关闭；另批hook或LL事件研究，不能靠实例ID掩盖复制漏洞 |
| 日志限速丢失/unknown slot/未测路径 | 本轮无结论，补测；不能写“listener足够” |

## 构建探针与离线验证

**探针结论：派生与注册/退订链接通过。** client/server 两目标均真实编译链接；
removed connector、Subscription直接初始化/析构、SubscriptionContext派生亦通过。
没有新增native hook、RVA、LL符号或网络包；无LNK2019/LNK2001，不生成符号申请。
证据存放在 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-invwatch-artifacts\evidence`：
`client-build-final.txt`、`server-build-final.txt`、各端 `*-symbol_missing.json/txt`。
`symbol_missing.summary.missing=0`。客户端SDK目录 `e3a0a9d742d44b83830e98abef0229d6`，
服务端由xmake选择 `82fcbbb50d8d4c1db9747f6043bc696b`，都是26.60.3。
链接结论只覆盖 ABI 可用性，不证明通知/销毁语义。

纯逻辑 `src/debug/InventoryWatch.h` 不含SDK：固定hash、限速、每槽revision、嵌套与
线程隔离RAII、稳定注册表；fake container测试注册去重/主动清空/析构退订。
显式 `xmake build -y tacz-tests` 后直接执行
`build\windows\x64\release\tacz-tests.exe`：**626用例 / 13,663,707断言全过**；
相对619 / 13,663,603基线增加7用例、104断言。最新源码
`tests/InventoryWatchTests.cpp` UTC `2026-11-08T02:32:05.4049079Z`，
EXE UTC `2026-11-08T02:33:21.8449239Z`，EXE严格较新；机器记录列出所有源码中
最后修改项及比较结果。
包处理器检查：22包，0缺失必需接收处理器，0错误。原始输出为
`tests-build-final.txt`、`tests-run.txt`、`test-timestamps.json`、`packet-handlers.txt`。

两端最终DLL SHA256：

```text
client A6FB6310A593D6A3C22498CD72E095981E1428D7F6FC16E2E550ED32F0883C46
server 5F7015B9AEAD9DFF14311123487823102447415D4FA372028ED4BA8012D41CB8
```

client/server的tacz目录（DLL/PDB/manifest、项目BP/RP）、SHA256SUMS及evidence已stage到
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-invwatch-artifacts`。
先保存client，再构建保存server，最后恢复client配置。没有部署、运行游戏/BDS、
访问用户世界、push或合并dev，也没有复制官方参考资源到提交或stage。
