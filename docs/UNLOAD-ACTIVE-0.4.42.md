# 0.4.42 — 主动卸弹前置协议/纯逻辑，入口因身份门槛停止

**本版不是可操作的 Alt+R 主动卸弹功能。** 按用户明确的安全退路，只提交已能
安全完成的协议与纯逻辑；同槽同 ID 替换失效未能证明，停止接入输入、服务端执行、
结果 inbox、声音、语言提示和 250ms 动作锁，不将缺失功能标成已实现待验收。
基线为本分支 0.4.41 `a6c9865`；不新增 hook、RVA 或 LL 符号。

## 1. 同槽同 ID 门槛结论：不能证明，等待决策

已读 `Shooter.cpp::observeSelection/sameHold`、`DrawRules.h::HandSelection`、
`AmmoItem.cpp`、`InventorySync.cpp`、已安装 LL 26.60.3 的事件目录及这些 SDK 声明：

| 观察能力 | 已知事实 | 为什么不足 |
|---|---|---|
| `observeSelection` | 比较 selected slot + gunId，变化才递增 selectionGeneration | 同槽换成同 ID 另一把枪时相等；相同 NBT 亦不能证明实例相同 |
| `sameHold` | generation + slot + gunId | 沿用上述盲点，不能作为卸弹授权 scope |
| `InventorySync.cpp` | 现有 sendNetworkPacket hook 扩展弹药网络 count | 是发送观察，不是全部服务端替换事务观察，也不覆盖未发包替换 |
| LL `event/player` | 没有通用库存 slot replacement 事件 | pick-up/use/die 等事件无法覆盖命令、UI、其它模组替换 |
| `ContainerContentChangeListener` | typed `containerContentChanged(int slot)` 与虚 add/remove listener | 只有声明；没有证明所有 Inventory set/force-balance/清空/恢复事务都调用，尤其等值替换 |
| `PlayerInventoryItemChangeEvent` | 原生事件有 previous/new/slot/quantity-only 字段 | 只是结构声明，没有现成 LL 总线适配及完整覆盖证据 |

新增 synthetic 反例确认 HandSelection(old)==HandSelection(replacement)，并不伪称离线
测试已覆盖原生事务。**槽对象地址、客户端 generation、NBT 哈希/相同内容均未作为修复。**

候选（只列出，未安装/调用新观察路径）：

1. 首选批准进一步只读取证：复用 typed `ContainerContentChangeListener`，证明所有正常
   库存替换事务（含同槽同 ID 等值替换）都触发、回调线程/顺序及销毁退订正确；若成立可
   无新 hook 作废卸弹 scope。必须区分自己的 NBT 写回与真正替换，不能盲目作废每次返物。
2. 核实原生 `PlayerInventoryItemChangeEvent` 是否有可订阅的现成分发路径、是否忽略等值
   替换；仅结构声明不批准新 hook。
3. 若以上不足，单独申请库存 setter/事务只读 hook 或 LL 统一 slot-change 事件支持；
   候选 `Inventory::setItemWithForceBalance`、`Container::setItem`/事务提交族。须先查真实
   双端调用链，单点 setter 不自动覆盖所有写入；本版不添加 hook、不猜 RVA/mangling、
   不把 MCNAPI 头文件声明当链接证据。没有可提交的符号申请。

在决策前不生成/下发卸弹 scope，不注册卸弹 handler，因此外部请求无法到达新结算。

## 2. 已完成的安全前置

`UnloadProtocol.h` 是游戏无关的小端定宽 codec；包 wrapper 分别为
`UnloadRequestPacket`（C→S）、`UnloadResultPacket`（S→C），均由 `PacketBase` **自动注册**，
但无处理器或主动发送入口。此前“均未注册”描述错误，导致 0.4.42/0.4.43 的必需包握手拒绝；
0.4.44 将两包设为可选，见 [修复与排查](UNLOAD-PACKET-OPTIONAL-0.4.44.md)。

| 方向 | 字段/宽度 |
|---|---|
| C→S | revision u32=1、server scope u64、sequence u64、slot u8 0..8、gunId u16字节长度+UTF-8 |
| S→C | revision u32=1、scope u64、sequence u64、status u8、gunId、displayId（各 u16长度） |

scope/sequence 必须非0；ID 为 canonical `namespace:path`，每项最多256字节，拒绝
非法字符/NUL/非限定 ID；成功必须有 displayId，拒绝状态可空。request 最多279字节，
result 最多537字节；拒绝错版本、截断、尾随、非法 status/slot、长度溢出，失败无部分对象。
不含客户端弹量或返还量；沿用 shooter revision 4，不再改其它 key。

`Ledger`：仅供将来的同线程动作 adapter 调用，scope+slot+gunId 检验、严格递增新请求、
缓存重复请求结果；回调前缓存 Error，异常后不重跑，最多256项且不淘汰可重放项，满后
拒绝新请求不执行。将来需新的权威 scope 续期；不能凭本类宣称实例身份已解决。
`ResultCursor`：world generation + scope/seq/gunId 匹配，只消费一次；实际 inbox 未接。

`UnloadActions.h` 对照 `LocalPlayerUnload.java:26–88` 的本地/同步拒绝门与
`LivingEntityUnload.java:24–41` 服务端门；本地还要求游戏 UI、焦点、持枪；服务端额外
保护 charging/ready grant/pending cycle 明确是 Bedrock 建议，不声称 Java 已查。
只是纯逻辑，未调用于帧动作，未修改其它射击/拉栓/换弹/蓄力行为。

## 3. 未接功能的设计交接

- G/R/H 在 `ClientShooter.cpp:763` 当前硬编码，并不存在可改键配置表；现有落盘
  机制是 `ClientAim.cpp::enable` 的 `mods/tacz/config/aim.json`（保留未知字段）。
  将来应在同 KeyInputEvent/帧动作派发和配置读写机制内扩展，不新增平行按键系统。
  需用户确认如何统一迁移 G/R/H 与卸弹键；默认左右 Alt+R、精确修饰匹配，禁止同时 R。
  本版没有改键配置，也没有改变原 R 行为（Alt+R 仍可能被原 R 当普通换弹）。
- 250ms 锁须新增 Timed/Unload 语义并实际拦 charge 转发/pending cycle，不能用 None；
  本版未改 ClientStateLock，避免未接入口却改变现有动作门禁。
- 接受后清 chargeProgress、记录自动换弹抑制、停枪声、inspect break-out；当前
  `GunAnimation::inspect()` 仅 trigger("inspect")，未找到独立 inspect break-out
  动作 API，恢复入口时需复核状态机通用 trigger 是否可用，否则明确注明平台差异。
- carried item 先发：需在现有客户端选槽同步/Draw 流程证明 Bedrock 等价路径，当前未证。
- 只有权威有效弹量减少才给操作者成功结果并播放 display unload 声，缺失回退 Java 默认。
  本版不接声音，不增加素材、不发送伪成功；音频回退资产可用性仍待验。
- 自动换弹抑制清理（draw/reset/显式换弹/射击）、语言 no_ammo/unsupported/cannot、
  世界代际 inbox、换枪/死亡/维度/离世 invalidation 都必须在恢复入口时接通并再测。

## 4. 验证与验收

纯规则/codec 测试包括往返、全部截断、异常长度/ID/status/slot、重复/乱序、缓存容量、
回调部分副作用后抛错不重跑、scope invalidation、旧世界/旧结果/重复结果丢弃、
逐项本地/服务端门禁，以及同槽同 ID 反例。0.4.41 的资格/返还守恒用例继续全量运行。
显式 `xmake build -y tacz-tests` 后直接执行：**615 用例 / 13,663,500 断言全过**
（基线589 / 13,662,750，0.4.41 为601 / 13,663,000）。时间戳核对：
最新源码 `tests/UnloadActiveTests.cpp` UTC `2026-11-07T18:02:30.4008590Z`，
EXE UTC `2026-11-07T18:02:54.1541687Z`，严格晚于源码。
client/server Release 编译链接均通过、symbol_missing 均0，原始输出与报告保存在 evidence。
两端 DLL SHA256：

```text
client 9ADD23BFA8A44E5722B60355F9EB6017BA99878EAFF2EC1046D9184D82346835
server 2E37A439882A2490A4119EAC5279E447D53B8151885AA80649EC56DE9BAC6221
```

最终双端 DLL/PDB/manifest、BP/RP、SHA256SUMS 与 evidence stage 到
`/home/ue1853b0b/AppData/Local/Temp/opencode/feat-unload-artifacts`，不部署。
构建只带项目 packs，不复制 `_reference` 官方资源。未运行游戏/BDS。

声音源码补核：`ServerMessageGunUnload.java:14,33–46` 只在操作者客户端主线程播放；
`SoundPlayManager.java:222–226` 解析 display 的 unload，display 解析缺失回退
DEFAULT_UNLOAD_SOUND，volume/pitch fallback 均1。实际 Bedrock 播放路径未接、未测。

### 当前版本可验收项

1. 仅检查旧枪射击/换弹/供弹、Taurus 换弹脚本内部卸弹无回归；不要把 Alt+R 当新功能。
2. 确认配置中没有虚假的 unload 绑定，未收到新卸弹成功声。
3. 离线按文档命令显式重建/运行 tacz-tests，检查 codec/门禁与旧用例全过。

### 身份门槛解除并补齐入口后的用户验收计划（本版不可执行）

用 TACZ 1.2.0 测试包（不随提交复制资源），`/tacz give gun tacz:ak47` 与
`/tacz give gun tacz:m870` 的实际命令格式以 `/tacz` 帮助为准；另准备 Taurus 943。

1. 生存 AK47 与 M870 装弹后释放 ADS/冲刺并等动作冷却，Alt+R：枪内减少且背包对应
   弹药增加；满包时溢出掉落，枪内+背包+新掉落总量守恒。open bolt 不返假膛弹。
2. 创造卸弹不返还实体弹药；Dummy 临界/满备弹按 Java 截断，不做余弹留枪。
3. M870/M1897 默认不配 unload_time 仍主动全卸；Taurus943 主动 unsupported，但
   原有逐发换弹的 .8 秒卸8逻辑仍正常。AK47 空枪提示 no_ammo。
4. ADS及退出进度、冲刺恢复、charging、ready/pending burst、reload/bolt、draw/shoot/
   melee cooldown、死亡/旁观、UI/聊天/失焦逐项拒绝，无返弹/成功声。
5. 左/右 Alt+R 都只卸弹，不同时普通换弹；R 单按仍换弹；长按不重复、松键/失焦清 latch。
   修改获批的绑定并重载/重启后新键生效，旧键不触发；测试系统 overlay/RTX/AltGr 冲突。
6. 请求重复/乱序、同槽同 ID 换枪、死亡复活、维度变化、重进与迟到结果不得返到新枪、
   重复返弹或播旧声。卸弹后不立即自动装回；显式换弹/射击、draw/reset 清抑制。
