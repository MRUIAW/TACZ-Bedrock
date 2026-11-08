# 0.4.50 — 接通 TACZ 1.2.0 主动卸弹

基线 `dev@e59a4b9`（0.4.49），LL 26.60.3 / MC 1.26.60。用户提供的
2026-11-08 本地存档与 BDS invwatch 实机证据已满足身份设计 D.1 的前置门槛：
同槽同 ID（含完全相同 NBT）互换及时通知，服务端主线程、赋值后、生命周期先退订。
本版接入口；功能本身的实机验收仍待用户执行。没有新增 native hook、RVA 或 LL 符号。

## 授权模型与保守规则

每个服务端玩家 Inventory 绑定一个稳定堆地址 listener，注册一次；与 invwatch 日志
共享绑定。每次新绑定取得 DLL 运行期间不复用的 u64 代际，每槽 replacement revision
初值为1。外部回调立即提高该槽 revision；同 tick A→B→A 也会提高两次，不依赖最终
NBT/ID/hash。revision 到上限则撤销整个绑定，稳定动作/tick 重建；绑定/授权 scope
计数耗尽后停止签发，不 wrap。scope 只由服务器产生，绑定玩家、容器生命、维度、
selected slot、GunId、replacement revision 和现有 selectionGeneration。
scope 不写物品 NBT，也不以槽对象地址或网络 ID 代替枪身份。

自写凭据是实际 setter 外围的 thread-local RAII 栈，附容器、槽和通知计数。
只有以下所有条件同时满足，才计 selfWrites 而不增加 replacement revision：

1. 回调在已建立的服务端线程，容器与槽精确匹配。
2. 凭据深度为1，且是该凭据内的第一次通知。
3. 原因是 `selected-commit`、`heat`、`give-ammo`、`ammo-extract` 或
   `unload-gun-commit` 中的一个，均来自本模组实际 setter。

`none`、未知原因、槽不符、容器不符、嵌套深度、第二次及以后的通知、新实例
`give-gun/new-instance` 一律不豁免。未知槽或异线程通知撤销整个绑定。
其他槽通知只影响该槽；标签无延迟票据。卸弹返物外层另标 `unload-return`，内层精确
give-ammo 为 depth=2，因此宁可提高弹药槽 revision，也不作宽泛豁免。主手槽正常不被
返物写入。重入同槽替换如果先于原 setter 通知，后续第二个通知仍撤销原 scope；
如果原通知先到，则重入通知本身撤销。此模型沿用已通过的同步通知前提；第三方绕过
Container 通知直接改原生字段，或破坏线程/生命周期契约，不在可保证范围内。

进入 handler、脚本/默认分派之前、每次返物（每栈/槽和掉落之前）、每个脚本 API
refresh、脚本提取备弹的每个槽、枪 NBT commit 之前均再验同一 scope/活槽 revision。
执行中的失败为粘性状态，后续快照恢复匹配也不能复活本请求。scope 无效立即停止；
不重跑脚本、不默认补卸、不回滚已发生的原生副作用。失败结果为 Cannot/Error，
错误记录已观察到的减少量；原生异常导致最终量无法观察时不伪称已完整统计。
现有脚本 API 保持单独可调用，正常换弹脚本内部卸弹不受主动资格限制。

死亡、重生前、退出、世界停止、disable 均先退订；新稳定 tick 才重新解析绑定。
维度/Player/Inventory 改变也重建。removed publisher 路径只标 dead、置空容器指针，
不在分发期间修改 listener 集合；SubscriptionContext 析构也标 dead。世界停止保留
LL 生命周期监听，用于下一个集成世界重新注册；disable 才移除它们。

## 常驻成本与诊断

诊断关闭时，content callback 只取线程 ID、复制轻量凭据、取得绑定的小 mutex，
更新定长数组/计数/撤销位并返回。不读取 ItemStack/NBT、不哈希、不分配、不日志，
不获取 shooter mutex、不调用 Lua/返物/网络。槽数在绑定时缓存；每槽 revision 定长
256×8字节，另外保留既有诊断 revision 数组约2KiB。每次选枪观察/tick 复用绑定；
只在新玩家/生命周期/撤销时分配 listener。没有逐回调遍历所有玩家。

`/tacz rdebug invwatch 1|0` 仅开关额外日志，0不会关闭授权观察或退订。
dump 仍要求诊断开启，限速64行/秒与有界队列保持。诊断关闭的百万次纯通知测试
确认 selfWrites 计数与 revision 不变，源码检查覆盖热路径不含字符串构造/日志/NBT。
这证明固定成本和代码路径；游戏中持续开火的帧率/服务器耗时仍需实测，不能用纯规则
benchmark 宣称原生端到端耗时为零。

## 按键、改键与动作锁

默认左右 Alt+R，精确比较 Alt/Ctrl/Shift 三类修饰（左右同类等效）。先处理卸弹
绑定再分派 R；Alt+R 即使卸弹被拒绝，也不会同时普通换弹。改键后仍禁止 Alt+R
误触发普通 R。主键按下边沿一次，OS重复不重复请求，主键松开与失焦清 latch。
快速按下/松开跨两帧仍保留一次输入意图，不能把松键当作取消已发生的边沿。
聊天焦点、容器/UI、失焦、死亡/旁观不得发卸弹请求。

沿用 `mods/tacz/config/aim.json`，新增 `"unloadKey": "Alt+R"`，其它字段保留。
支持 A–Z、0–9、F1–F12、Space 主键，修饰名 `Alt`/`Ctrl`/`Shift`，区分大小写；
例如 `Ctrl+Shift+U`，规范化次序 Ctrl→Alt→Shift。空值、重复修饰、未知键回退
Alt+R 并写回规范文本。重启或重新 enable 生效，不新增第二套配置系统。

复用0.4.42纯门禁并接真实状态：本地/同步 reload、bolt、shoot/draw/melee cooldown、
charge/ready、pending burst、锁、ADS/进度、原生 sprint 意图/恢复全部拒绝。
近战尚未实现，无独立 meleePrep 状态，使用现有同步 melee cooldown；后续近战接入
必须补实际 prep。服务端另外检查 charging、ready grant、pending cycle，明确是
Bedrock 额外保护。客户端也保守要求扳机已释放，避免同时射击与卸弹。

新增真正的 `LockCondition::Unload`，条件永不因同步满足而提前解除，持续250ms，
真实 client tick 释放；不能绕过仍在进行的同步冷却。卸弹先于本帧 charge 转发和
pending cycle 处理，Timed 锁实际屏蔽这两条路径以及射击。接受后清 chargeProgress、
记录 autoReloadSuppressed 意图，draw/reset、显式换弹/射击清理。当前没有自动换弹
生产者，故该字段只是明确保留的意图，不宣称已有自动换弹消费器。停止追踪枪声，
通过既有状态机发送 `inspect_break_out`，没有另建动画系统。

Bedrock 携带物保证：读取现有 `LocalPlayer::mSentSelectedSlot`，只有它与当前槽一致
且已收到该槽/枪的服务端 scope 才发送。若原生尚未发送，保守 Cannot，待稳定后再按。
现有 Draw 通知继续先发送；不把空 DrawPacket 伪装成原生装备同步，不手造原版包。
该字段和scope联合门禁的实际包序仍需验收，尤其同 tick 快速切槽。

## scope 下发、客户端作废与网络

沿用 `SyncedShooterDataPacket` 的 full/dirty 与世界代际 inbox，原revision4的19个key
顺序/类型不变，末尾追加 int64 `UnloadScope`（0为无授权），schema升为5。
原 `UnloadIdentity` 仍是 slot/GunId 配对校验；它本身不授权枪实例。
两端都需要schema5，旧端会由必需持枪同步包拒绝，不支持0.4.49与0.4.50混用。

卸弹两包 `Optional=true` 保持：新增功能包不应单独使缺该功能的兼容端不能连接；
同时不能以Optional冒称整个版本与旧端兼容。必需schema5承载scope语义并明确拒旧端。
PacketBase自动注册事实、双端真实handler、PacketVersion/Side/Optional的static_assert
一起保留；不是空处理器绕握手。检查脚本要求0缺失。

卸弹codec revision 1→2：结果新增 u64 removed；旧revision一律原子拒绝。

| 方向 | 字段 |
| --- | --- |
| C→S | u32 revision=2、u64 scope、u64 sequence、u8 slot(0..8)、u16字节长度+gunId |
| S→C | u32 revision=2、u64 scope、u64 sequence、u8 status、gunId、displayId、u64 removed |

ID为规范namespace:path，最多256字节；request最多279字节，result最多545字节。
scope/sequence非0，Success必须displayId有效且removed>0；removed上限INT_MAX+1。
不信任客户端弹量；每scope严格递增请求、重复返回缓存，最多256项，不淘汰可重放项；
下一次publication重新签发scope续期。脚本进入前先缓存Error，异常不得重试结算。

客户端handler只入 `{world,result}` 有界256项inbox，主线程匹配scope/sequence/GunId，
只消费一次；结果不写NBT。世界变化、生命/维度、选槽、UI/失焦，以及既有
InventoryTransactionManager::addAction 的本地库存动作入口立即提高本地失效计数；
既有装备包发送观察覆盖快速A→B→A。收到新服务端scope先撤pending再消费结果。
原生槽/内容/事务包接收用共享thread-local RAII标记，区分同步应用与本地UI意图；不能因为卸弹自己的
NBT同步就取消成功声。声音消费前再验本地失效计数。

Success且removed>0才给操作者播放一次result display的unload声，缺键/display时按
Java回退 `tacz:attachments/attachment_general_uninstall`，volume/pitch默认1；声音对象
随机参数沿用现有解析。资产仍从用户枪包读取，缺资产按现有路径跳过，不复制官方声音。
NoAmmo/Unsupported/Cannot沿用语言表并补中英文。

## 结算与Java差异

0.4.41资格/回调分派保持：实际unload_ammo优先，缺函数才默认unloadAmmo(true,-1)，
报错不再默认卸一次、不递归。M870/M1897默认无unload_time且无主动回调，allow=true，
走默认全卸；Taurus943无allow/回调，主动Unsupported，原换弹脚本内部卸弹照常。

生存沿用AmmoItem的平衡setter、真实弹药上限拆栈、兼容NBT合栈、溢出掉落及实际accepted。
返物中逐槽/栈/drop再验scope，普通失败余量留枪。创造needCheckAmmo=false不返还。
Dummy满备弹按Java截断、枪仍卸空，不改成余量留枪，也不宣称该分支守恒。
Bedrock没有弹药盒，明确跳过Java先填盒子。原生重入/异常发生在返物后而commit前时，
可能留有已返物但未减枪的部分副作用；记录失败，不伪称跨原生调用事务回滚。

## 离线验证与风险

新增UnloadEntryTests覆盖revision单调、同tick A→B→A、generation/life/dimension/world、
溢出撤销、自写/保守反例、四校验点逐点失效、幂等不重跑、250ms锁、改键与R互斥、
正removed成功约束和无分配/日志热路径。保留既有codec畸形/乱序、脚本错误不重跑、
物理返还/溢出/创造/Dummy/缺ammo index/部分失败守恒、默认包只读回归。
构建/测试与时间戳的最终实测结果在同名产物目录evidence及交接报告。

未核实：AltGr/系统overlay/RTX/原版自定义绑定冲突；客户端UI事务覆盖和原生装备包顺序；
卸弹声真实资源可用；满包掉落原生失败及第三方重入；BDS延迟乱序与死亡维度窗口；
持续连发下真实性能。离线通过不代替上述实机验收。官方资源只读，不进入提交或stage。

## 本轮最终离线结果

- 基线 `e59a4b9fa940735527e64d94badeb4aae900cc88`，独立分支 `feat-unload-entry`。
- 显式构建 `tacz-tests` 后完整运行：665/665 用例、13686971 断言全部通过。
  开始 `2026-11-08T06:52:16.528805+00:00`，结束 `2026-11-08T06:54:28.906252+00:00`；退出码0。
- 测试EXE `2026-11-08T06:52:16.260315+00:00`，最新源码 `2026-11-08T06:52:08.205971+00:00`，EXE较新；
  最新源码 `tests\UnloadEntryTests.cpp`。时间均为UTC。
- client/server Release 均链接成功，分别保存各自 `symbol_missing` 报告，missing=0；
  client先保存、再保存server，最后恢复client配置。
- 包检查：22 packets，0 missing required receiving handlers，0 errors；
  native hook基线/本轮均57个，新增0；`git diff --check`通过。
- 修改/新增文本与交付文本统一UTF-8无BOM、CRLF；官方参考目录未进入提交或暂存产物。
- client DLL SHA256：`6b183a4714d49011dfc14d5bae90da377bca76e6628c55324dbe7a17da73bf35`。
- server DLL SHA256：`1d22bc5fd9f4b7e03910fb06f84e25c32a097f6238d746c88953cf06d29b7ba9`。
- 交付目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-unload-entry-artifacts`；
  `client/tacz`、`server/tacz`含DLL/PDB/manifest与项目BP/RP；`evidence`含构建、测试、包检查、
  时间戳与符号报告；根目录`SHA256SUMS.txt`校验全部交付文件。
- 仅离线验证；实机验收仍按下列步骤由用户执行。

构建器会输出既有SDK hook宏的`_AutoHookCount`未使用及旧测试`u8path`弃用警告；
未作为编译错误或新增缺失符号。前一次完整测试进程在汇总前以`0xFFFFFFFF`退出，
没有得到可用的全测结论；最终运行单独执行并关闭外层命令超时，以上述退出码0的日志为准。

## 用户验收步骤

1. 在隔离测试世界/BDS准备双端0.4.50、LL26.60.3/MC1.26.60与TACZ1.2.0枪包，
   核对DLL SHA256。生存AK47装满后释放ADS/冲刺/扳机、等冷却，按左右Alt+R：
   弹匣/有效膛弹清空、背包弹药增加、只操作者一次卸弹声。单按R仍正常换弹。
2. 背包塞满后卸弹，统计枪内+背包+新掉落总量守恒；普通部分插入/掉落失败余弹留枪。
   创造卸弹不得生成弹药；Dummy临界/满额依Java截断，不套普通守恒要求。
3. 空枪提示no_ammo；ADS及退出进度、冲刺及恢复、换弹/拉栓、射击冷却、charge与
   pending burst逐项拒绝，无返物/成功声。按住键不重放，快速重按、松键、失焦不残留。
4. 确认Alt+R不同时普通换弹；将aim.json的unloadKey改为Ctrl+U，重启或re-enable，
   新键生效，旧Alt+R既不卸弹也不普通换弹；非法键回退并规范化写回，其它配置保留。
5. M870（以及M1897）默认参数主动全卸；Taurus943提示不支持，原逐发换弹仍正常。
6. 同槽竞态：先Alt+R立即打开UI从另一格拖入同ID不同NBT枪，再测完全相同NBT的两把；
   新枪不得被旧请求扣弹，不得播旧scope成功声。快速A→B→A、选槽往返也必须作废。
7. 死亡/重生、换维度、退服重进和世界切换后无遗留锁/声音/旧结果；再按新请求可用。
   invwatch日志开关重复切换不堆叠绑定，关诊断仍可卸弹。
8. 连续开火、换弹与热量冷却保持正常，不应因自写一直作废scope；对比0.4.49确认
   开火连发无可见性能下降。诊断关闭测生产成本，开诊断日志限速不当作漏通知。

本轮不部署、不启停游戏/BDS、不push、不合并dev，不操作用户存档或hi3。

## 0.4.53 提示位置

`no_ammo` / `unsupported` / `cannot` 继续通过现有枪包本地化取得文本，改在物品栏上方的
action bar 显示，不进入聊天记录。公共入口 `client::ui::showActionBar` 仅在客户端帧线程使用：
取得 `ll::service::getClientInstance()`、核对当前玩家，再调用 `getGuiData()` 和
`GuiData::setActionBarMessage(text, std::nullopt)`。客户端缺失、当前玩家已失效或 GUI
非拥有指针失效时，回退到传入玩家的原 `displayClientMessage` 聊天路径。调用方仍负责
保证传入玩家引用有效，卸弹路径已有 worldSession 与 joinedClient 门禁。

26.60.3 SDK 中 `setActionBarMessage` 标为 MCAPI（客户端头文件，无成员 LL_PLAT 标记）；
`getGuiData()` 是客户端虚接口，无需新增 hook、网络包或 LL 导出申请。
`actionBarChannel` 的离线测试覆盖全部 8 种客户端/当前玩家/GUI 可用性组合；原生 UI
显示与时序无法由离线测试证明。

只读对照 TACZ 1.2.0 `LocalPlayerUnload.java:48,53,74` 与 en_us/zh_cn 的三个语言键，
项目现有自有文案语义一致，保持原文；最长英文 43 个字符，中文 11 个字符，均无换行。
常规 HUD 单行长度可接受，极小窗口、GUI 缩放与其它 action bar 提示覆盖仍待实机检查。
官方参考资源不纳入本次提交。

验收（生存模式、双端 0.4.53、LL 26.60.3 / MC 1.26.60）：

1. 空枪按 Alt+R，确认 no_ammo 在物品栏上方显示，打开聊天记录确认没有新增该提示。
2. Taurus 943 按 Alt+R，确认 unsupported 同样显示于 action bar 且不进聊天记录。
3. 持枪 ADS 中按 Alt+R，确认 cannot 同样显示于 action bar 且不进聊天记录。
4. 中英文、常用 GUI 缩放各复测一次；退出重进后无旧提示，正常诊断 `[TACZ] ...` 仍在聊天。

0.4.53 离线验证：client/server Release 均链接成功，分别保存 `symbol_missing` 报告，
missing 均为 0；客户端 DLL 导入表含 `GuiData::setActionBarMessage`，无 LNK2019/LNK2001。
显式构建并直接运行测试 EXE：666/666 用例、13,686,979 断言通过，退出码 0。
最新源码 `tests/ActionBarTests.cpp` 为 `2026-11-08T07:22:11.8520677Z`，测试 EXE 为
`2026-11-08T07:26:05.3175335Z`，EXE 较新；22 个包处理器检查零缺失/零错误。
产物在 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-unload-actionbar-artifacts`，
包含两端 DLL/PDB/manifest、项目 BP/RP、SHA256 清单及 evidence。最后恢复 client 配置。
这些结果不代表原生 UI 已实机验收；本轮未部署。
