# 0.4.34 — TACZ 1.2.0 兼容第二批：蓄力打断逐发换弹

基线：`dev c657cbbcf9752e3afe8907538df8598c6a4529f6`；独立分支 `compat-120-b`。
LL 26.60.3 / Minecraft Bedrock 1.26.60；日期：2026-11-07。
从 0.4.32 升为 0.4.34，0.4.33 留给并行的 `compat-120-a`，本提交不包含第一批。
本批离线验证通过，**逐发换弹打断仍待用户实机验收**；不撤销既有蓄力验收。

## 问题与最小修复

旧 `ClientShooter.cpp:572–578` 在蓄力枪没有 ready、scope 不符、sequence 已消费时提前返回；HOLD 按住更早返回。
取消换弹包和动画在其后，因而 Taurus 943 这类逐发枪在换弹期间不能用开火输入通知脚本停止换弹。
服务端 `tickCharge` 正确地在换弹时令 `canCharge=false`，不会发 grant；两者形成无法靠按住开火打断的闭环。

把现有客户端决策提取到 `gun::clientChargeActions`，再将“取消换弹”与“尝试射击”解耦：

1. 仍先经过原来的世界、游戏界面、旁观者与持枪检查。
2. Java 的 `isCharge = triggerDown && (continuous || !lastShotSucceeded)` 成立且正在换弹时，即使没有 grant，也可请求取消。
3. 保留 `reloadCancelTickGate`：同一客户端 tick 至多发一次 CancelReloadPacket / `anim::cancelReload()`，松开再按不重置该 tick。
4. 无授权、scope 不匹配、sequence 已消费时，不调用 `shoot()`，不会发送 ShootPacket 或播放射击表现。
5. 普通枪行为不变；有 grant 后仍走原有 `shoot()` 的冷却、pending lock、reload/draw/bolt/melee、弹药、冲刺等检查。

没有修改服务端、ChargeState 状态机、同步键、网络版本或数据包格式；客户端不会生成 ready、sequence 或进度。

## Java 对照

Java 行号均相对 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`。
已实际执行源码对比：`git diff b482eff8 618c927f -- src/main/java/com/tacz/guns/mixin/client/LocalPlayerMixin.java src/main/java/com/tacz/guns/client/gameplay/LocalPlayerShoot.java`，并阅读 1.1.8 对应源码。

| Java 文件:行 | 1.2.0 行为 / 与 1.1.8 的关系 | Bedrock 对应及取舍 |
| --- | --- | --- |
| `mixin/client/LocalPlayerMixin.java:162–174` | 先检查专用限时锁；isCharge 时清自动换弹抑制；chargeShoot 拒绝且 isCharge 时仍 cancelReload；这是本次关键变化 | `src/gun/ChargeRules.h:11–33` 与 `src-client/client/gameplay/ClientShooter.cpp:571–584`：拒绝授权时仍取消，shoot 授权门保留 |
| `client/input/ShootKey.java:58–76` | `shouldCharge` 要求按住且连续模式或上次未成功；松开清成功锁；该算法未变 | helper 的 shouldCharge 同式；不让已成功 SEMI 的持续按住新增取消请求；现有输入成功锁不改 |
| `client/gameplay/LocalPlayerDataHolder.java:124–132` | `isTimedStateLocked` 仅针对 TIMED_LOCKED_CONDITION，不是普通 clientStateLock | `src/gun/ClientStateLock.h:9–48` 无该枚举/机制；普通锁换弹期间保持，不能拿 `stateLocked()` 代替，否则再次堵死取消；不新增限时锁 |
| `mixin/client/LocalPlayerMixin.java:166–168` | 清 `autoReloadSuppressed`，该字段配合 Java 新卸弹/自动换弹 | 搜索 `src`、`src-client`、`src-server` 无等价抑制字段/自动换弹机制；不新增占位字段，也无重置操作 |
| `client/gameplay/LocalPlayerShoot.java:54–79` | 新增每次入口 `isCharging=false`；无 index/display、无 ChargeData 时清 progress | 本项目不是客户端推进：切枪/菜单等走 `clearChargeView`，服务器无数据或非法配置走 `ChargeState::clear`；未额外在帧循环清同步进度。没有 display 时服务器仍可推进，是既存差异 |
| 同文件 `82–83`；1.1.8 `75–76` | chargeDuringCooldown 或本地 cooldown<50ms；preCheck 成功才可蓄力。**这两项并非 1.2.0 新改动** | `Shooter.cpp:696–703`、`ChargeRules.h:63–85`：沿用服务端 cooldown==0 的较保守权威规则；不改为客户端 <50ms 预排 |
| 同文件 `196–211` | reload/draw/bolt/melee 阻止 canCharge，reload 返回 IS_RELOADING；1.1.8 同样检查 | `Shooter.cpp:696–699` 保留 reload/draw/bolt；melee 尚未实现，不加虚假门禁；heat locked 已检查 |
| 同文件 `213–242` | inventory/普通弹药、heat、手动拉栓检查 | `Shooter.cpp:697–699` 目前 tickCharge 用枪内可用弹数，未支持 inventory-fed 蓄力组合；handleShoot 有 inventory 扣弹。建议日后另批补 tickCharge 的库存可用门，不能本批放宽授权；默认三把蓄力左轮不依赖该组合 |
| 同文件 `87–115` | AUTO/DELAY 被阻止时衰减；HOLD 在 cooldown 允许且达到阈值时先 return true，不衰减，最终 shoot.preCheck 仍拒绝换弹射击 | `ChargeRules.h:63–85` 同样保留 HOLD 阈值量，但最终 `request && canCharge && cooldownReady` 不给 grant，安全性更严格。本批不改 |

### 换弹期间的状态细节及同 tick 评估

- 开始换弹成功时 `Shooter.cpp:547` 调 `charge.clear()`，已归零，保留单调 sequence。
- 换弹期间不在 tickCharge 中强制 clear，而调用 `ChargeState::tick(..., canCharge=false, ...)`。
- AUTO/DELAY 按 decreasePerTick 衰减至 0；HOLD 未到 threshold 也衰减。HOLD 到 threshold 且 cooldown 允许会保留原量，不发授权。
- Java 1.2.0 的入口重置使被阻止的 HOLD 此时 `isCharging=false`；我们的既存 HOLD 残量分支可能保留先前 `charging=true`。这是同步动画标志差异，不是权限漏洞；建议单列 HOLD 动画回归后处理，避免本批改变已验收状态机。
- `handleCancelReload` (`Shooter.cpp:573–585`) 只调用 Lua interrupt_reload，不立即设 idle；逐发脚本可先结束当前一发/收尾，弹匣脚本可忽略取消。不要强制 stopReload 或清弹药。
- 原服务端 tick 顺序为 `tickReload` → `tickBolt` → `tickHeat` → `tickCharge` → publish (`Shooter.cpp:836–843`)。脚本报告不再换弹的**同一服务端 tick**就能自然恢复充能，满足量和所有条件才发 grant；不需要在包处理线程额外 tick 或即时发授权。
- `handleShoot:439–455` 仍验证 charge sequence、draw/cooldown/network/reload 等；客户端未就绪的取消不消费服务端授权。

## 可复现测试与结果

先把旧客户端决策逐项提取为被生产代码调用的 helper，不改行为，再写：
`Charge reload interruption responds before a server grant without shooting`。
AUTO/HOLD/DELAY 输入均为按住、首次 SEMI、正在逐发装填、没有 ready grant；期望取消且不能射击。
旧逻辑运行结果：**1 用例失败，6 断言中 3 失败（全为 cancelReload=false）**，见产物 `evidence/repro-test.log`。
然后增加 `shouldCharge` 取消路径，原用例及新增回归通过。

新增共 5 用例 / 116 断言，覆盖：

- 三模式无授权取消，非换弹无授权无取消/射击；普通枪的 held/continuous/succeeded 全组合。
- SEMI 成功按住不新增取消、连续模式可取消、无授权松开不取消。
- 同 tick 多帧、松开再按仍只一次；新 tick / reset 恢复。
- ready、scope、sequence 组合与 HOLD 松开/DELAY 松开授权行为。
- synthetic 服务端 ChargeState 在 reload canCharge=false 时不给 grant；脚本结束换弹后按服务端 tick 累积，到满才授权，消费一次后旧授权不可重用。
- AUTO/DELAY 衰减、HOLD 阈值保留/阈值下衰减；全部不授予换弹期间授权。

这是生产决策函数与状态机的 synthetic 验证，不是引擎/网络时序或 Lua 逐发动画实机证明。

Release server → client 均构建成功，symbol_missing 为 **0 / 0**（41 / 64 个 plainObjects）。
完整 `tacz-tests.exe`：**537 用例 / 1,331,353 断言，0 失败、0 跳过**，比基线 532 / 1,331,237 不减少。
最终配置 client Release。两端产物、packs、日志与 SHA256SUMS 暂存于
`/home/ue1853b0b/AppData/Local/Temp/opencode/compat-120-b-artifacts`（工具显示的等价 Windows 路径为
`C:/Users/MRUIAW/AppData/Local/Temp/opencode/compat-120-b-artifacts`），不部署。
DLL/PDB/manifest 分别在 `client/tacz`、`server/tacz`；完成 server → client 初次验证后，
按 client 暂存 → server 暂存 → client 最终配置的顺序再次构建，避免 bin 覆盖混端。

| DLL | SHA256 |
| --- | --- |
| `client/tacz/tacz.dll` | `FAC5CA8C3B23D4640904433AC92E0EB7D97C7D22F3D93521B8D405426706B7D7` |
| `server/tacz/tacz.dll` | `7DA2952D34F0757328682D0B12802C2FBC2ED5B71CB138B7E0BEDF6882F72A4A` |

## 实机验收清单（同版 client + server / 单人与 BDS）

1. **Taurus 943**：部分弹药与空仓分别逐发装填，装填中按住开火，应通知停止后续装填（允许当前发/收尾完成），随后按既有约 150ms + 网络往返充能射击；取消时不抢先扣弹/发 ShootPacket/放射击表现。
2. 装填中短按：能提出取消，但不足蓄力不射击；松开后无迟到 AUTO 击发；再次按住正常。高帧率按住不重复堆积取消表现。
3. Taurus 943 收尾阶段继续按住：恢复后仅一枪，SEMI 保持按住不连射；松开再按可射。ADS/松 ADS 和冲刺恢复不改变。
4. **Rhino 357**：短按不足 3 ticks 不发，满蓄一枪，半自动按住不连射；Taurus 500 约 5 ticks 回归。检视、charge_in/charge_out、声音后坐力均无重复。
5. 充能时 R、冷却中按住、切枪（同 ID 不同槽）、背包/聊天/菜单、死亡重生、换维度、重进世界：旧 scope/grant 不带入新枪/新世界。
6. M870 普通逐发枪取消回归；AK47/Glock 弹匣换弹仍由原脚本决定能否中断。普通 SEMI/AUTO/BURST 射速不改变。
7. 若已有临时 HOLD/DELAY 测试包，测按住/松开/阈值残量与换弹；默认左轮均 AUTO，不能据它们宣称 HOLD/DELAY 实机通过。

## 合并边界与安全范围

- `ClientShooter.cpp` 仅新增 ChargeRules include，并替换原 frame 尾部约 571–585 行的分支。
- `ChargeRules.h` 仅在 ChargeState 前增加输入决策结构/函数，ChargeState 原代码未动。
- `ChargeRulesTests.cpp` 顶部增加测试；`ItemTooltipTests.cpp` 只替换版本字符串/数组。
- 其它现有文件：xmake/tooth、两个 pack manifests、README 当前版本句、CHANGELOG 顶部、ROADMAP 横幅与版本表行；新文档仅本文件。
- 不修改 `Shooter.cpp`、Lua/pack/model/sound/AmmoItem 实现；不重排和重构，方便与第一批合并。
- **无新 hook、LL 符号、RVA 或网络包**；没有部署、启停游戏/BDS、push、合并 dev、修改主树或用户存档。
