# 0.4.52：近战 M2 射击脚本 calcSpread

基线为本分支 M1 `71ce12d`（dev@f5d8ae9 后的 0.4.51）。日期 2026-11-08，用户当地 2026-11-07（America/Los_Angeles）。本版本完成 B 路径的逐弹丸脚本散布兼容，六个已安装近战物品仍待实机验收。A 路径 V 键附带打击仍未接入；M1 数据与规则见 [MELEE-RULES-0.4.51](MELEE-RULES-0.4.51.md)。

## 分派与状态

刀、警棍、三叉戟继续使用 modern_kinetic、既有 ShootPacket、shoot、tick_heat、safeAsyncTask 和子弹伤害。没有新增物品类、Lua melee 回调、原生 hook、RVA、LL 符号申请或网络包。shootOnce(false) 仍只控制实际 cycle 不扣弹，最外层有弹门禁保留；刀不会改用 MeleeCoolDown 或 V 键的 ADS 禁止条件。既有动画 INPUT_SHOOT、作者关键帧和声音入口保留，未因物品名称删改 display。

`src-server/server/Shooter.cpp::fireRound` 在存活/持枪检查、可选扣弹、handle_shoot_heat 和 recoil push 之后，为每个实际 cycle 创建 SpreadBudget。每个 pellet 从 0 开始调用 `GunLogic::calcSpread(api,index,inaccuracy)`；burst、延迟异步及 mantis 的 tick_heat 最终发弹都经过同一入口，不在请求准备时提前计算。inaccuracy 保留准备期解析结果；实际 cycle 的 pitch/yaw 与 origin 使用同一份 roundAim/AuthInput snapshot，供全部 pellet 共用。

Lua 同步运行于服务端原有 GunLogic VM，保留同一 shooter 的脚本 cache 和写入顺序。BulletSystem 只接收可选数值 offset 列表，没有跨线程传 Lua 闭包、ScriptApi 或 actor 指针。API 视图沿用原有 refresh/commit、生命/维度/持枪 generation 检查；同槽同 ID 等值替换识别仍是既有局限，未借本改动宣称解决库存身份问题。

返回值契约：

| 返回/失败 | 结果 |
|---|---|
| 无脚本、无 calcSpread、nil、非 table | 原有随机散布，包括普通霰弹；不重新抽样脚本 |
| table 的 1、2 项均可转有限 double | 使用局部向量偏移；数值字符串按 Lua tonumber 转换，其余多余项忽略 |
| 函数错型、table 缺项/错型、异常、NaN/Inf、预算耗尽 | 当前 pellet 失败，停止剩余 pellet 和该 shot task 后续 cycle；已扣弹/热量/recoil push/脚本写入不回滚，已成功算出的 pellet 仍发出；不默认重试 |
| calcSpread 内调用 shootOnce 或 safeAsyncTask | 受保护异常，阻止递归发弹/新增异步任务 |

模块属性查找、返回 table 的元方法和数字转换都在 protected dispatch 与 instruction hook 内，错误按 GunId/calcSpread 一次诊断。每 pellet 最多 100,000 条 Lua 指令，每 cycle 合计 1,000,000 条、最多 1,024 次调用；hook 每 1,000 条检查，调用至少计费 1,000。调用结束恢复原 hook，并将消耗扣除外层 shoot/tick_heat/async 剩余预算（下限 0）；失败也恢复，可继续处理后续合法脚本调用。限额是 Bedrock 健壮性增强，不是 Java 原生数值。

## Java 对照、单位和差异

J 表示 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；J118 为 1.1.8 对应位置。依据 `ModernKineticGunItem.java:359–387`、`ModernKineticGunScriptAPI.java:161–216`、`EntityKineticBullet.java:362–381`；两版均使用同一局部向量和旋转顺序。设计文档早先称“角偏移”的表述在此澄清：返回值不是度、也不直接加到 pitch/yaw。

给定 offset=(x,y)，先构造 v=(x,y,8)，rotateX(pitch × float DEG_TO_RAD)，再 rotateY(−yaw × float DEG_TO_RAD)，最后 normalize × processedSpeed。实现常量为 Java float `0.017453292F` 转 double。例：pitch=yaw=0、offset=(8,0) 时方向为 (√.5,0,√.5)，等效 45°，而不是 8°。正 y 在未旋转局部坐标向上；pitch 正值使前向向下，yaw 采用 Java 负号。`ScriptSpread.h` 先按最大分量缩放并归一化再旋转，避免有限极大 offset 平方溢出；数学等价，浮点舍入可微异。

BulletSystem 乘既有 bulletSpeedPerTick（包中格/秒转换为格/tick，保留 fire-mode 处理与诊断倍率），继续普通 BulletMotion、寿命、遮挡、伤害分摊、护甲、爆头和穿甲流程。没有将每枚 pellet 都当完整 data.damage。

明确保留以下移植差异：

- Java shootFromRotation 继承射手水平速度，离地时还加 Y。当前项目经批准的 `pendingShooterInheritance()` 恒为零；本版本保持该行为，未增加原生运动采样。静止方向比较不代表移动继承已对齐。
- Java 每枚构造→calcSpread→addFreshEntity。Bedrock 先同步求本 cycle 所有合法 offset，再生成此前成功的 pellet。因此脚本 cache 的逐次顺序一致，原生实体生成副作用与脚本调用交错顺序不同；生成失败时后续已计算 offset 的脚本副作用可能已发生。
- Java GunScriptGuard 的全脚本失败暂停/重置范围与本项目不同；本版停止当前 shot task，保留现有其它任务生命周期，不宣称完整移植 Java guard。额外独立 async 回调仍按既有调度器处理。
- 方向使用原有 Bedrock AuthInput/传送门禁与中点 origin；没有新增 Java 客户端 pitchSupplier 或网络回溯。预算、有限性校验及递归限制是明确增强。

## 只读脚本扫描

七组输入与 M1 审计相同，449 个 index 读取、0 错误；安装快照 325 个 index，其中广义真近战 6（刀刃 4）、普通枪有 default 265、melee 对象 268、default 266、stock/push 201/65。统计与分类依据见 M1，不以字段名推断刀物品。

| 快照 | 含 calcSpread 的物理 Lua 文件 | data 引用数 |
|---|---|---:|
| 默认 1.1.8 / 默认 1.2.0 | 各 data/tacz/scripts/sp_spread_logic.lua | 各 0 |
| 安装默认 / TWX | 各 data/tacz/scripts/sp_spread_logic.lua | 各 0 |
| ClassicRCCRP | 无 | 0 |
| Cyber Armorer | data/cyber_armorer/scripts/mantis_blade_logic.lua | 2 |
| MS-Mobius | data/sfms/scripts/ 下 bamboo_mk1_logic.lua、changed_c8msw_logic.lua、changed_cms901_logic.lua、jumonji_yari_mk1_logic.lua、kastham_knife_mk1_logic.lua、katana_logic.lua | 6 |

安装包合计 9 个物理脚本、8 个 data 引用；连同两版默认参考共 11 个脚本。c8msw/cms901 也有 calcSpread，故实现按脚本能力分派而不硬编码六个近战 ID。六个 blade/baton/trident ID 用于验收样本，不限定未来脚本。

只读 smoke 直接加载本机已安装包，未复制或修改作者资源；本机不存在目录时跳过该项，独立 synthetic 测试与数值 oracle 仍执行。mantis 两变体验证三连共四个实际 cycle：前四次 tick_heat 递减，第五次观察 0 才发，末段双 cycle。trident 轻击的 spread=0 合法返回 nil，默认散布；两次重击覆盖后续四个 override cycle，不能错误要求每个攻击都返回 table。

## 离线验证

`tests/ScriptSpreadTests.cpp` 的 8 个用例覆盖 0 起 pellet 与每 cycle 复位、cache 更新、准备期 inaccuracy、普通霰弹回退、table 错型/缺项/元方法/非有限、失败不重试不退弹、burst 停止、延迟任务死亡/切枪取消、指令/次数限额、递归拒绝、异常后 VM 恢复。独立 double 矩阵 oracle 比较 10,000 组固定种子角度/offset 及基轴/符号/顺序边界，速度向量逐点误差 <1e-12；另覆盖有限极大 offset 和继承速度零的现有决定。

显式 `xmake build -y tacz-tests` 后直接运行测试 EXE：670 用例 / 13,788,549 断言全部通过；M2 定向为 8 用例 / 20,409 断言。EXE 时间 2026-11-08 07:13:32 UTC，晚于最后源码 07:12:02 UTC（构建机本地分别 15:13:32、15:12:02，UTC+8）。client/server Release 均实际编译链接通过，各自 symbol_missing missing=0、weak=0；处理器审计 22 包 / 0 缺失 / 0 错误。最终配置 client。

工件位于 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-melee-m1m2-artifacts`，先 client 后 server 分别从 bin/tacz 复制 DLL/PDB/manifest，并补齐 BP/RP。client DLL SHA256 为 `d2a55d88439766481ecb9da229d54af514d558ee48332b1148a00cb13b1238c4`；server 为 `969a1e9d522890071d4de5a4df15485d90facff287fc1c65f44415929ef9ffa7`。完整文件哈希在 SHA256SUMS；evidence 保存两阶段测试、双端符号、构建、只读扫描、处理器审计和时间戳。不把离线测试当实机验收。

## 待实机验收顺序

1. 用 `/tacz guns` 核对 Cyber/MS-Mobius 实际 ID；先测 cyber_armorer:mantis_blade、mantis_blade_maxtac：三连、4 tick 递减后触发、末段双 cycle，检查补弹/不耗弹和刀弧。
2. 测 sfms:katana：300ms 延迟、auto/semi、R power 切换，期间切枪/死亡取消；核对弹量、动画、声音。
3. 测 sfms:sword_life、emergency_baton、trident_dea：左键轻击、右键 ADS 重击、完整连段与长延迟，三叉戟直刺合法默认散布；sword 的 V 键另属未接 A 路径。
4. 单人及 BDS 分别核对短寿命/消失、方向刀弧、实际命中 pellet 数、总伤害、爆头、裸甲/护甲、整墙/既有可穿方块；移动/空中时记录零继承差异。检查作者音画、HUD、枪口/抛壳是否符合 display。
5. 普通霰弹及 AK47、栓动、Taurus、Minigun 回归，含弹药/换弹/charge/heat/crawl/recoil push。记录服务器与客户端版本、GunId、模式、目标、距离和每次伤害；通过这些样本才可标六物品支持。A 路径、配件效果和新粒子不在本次验收内。

未部署、未启停游戏/BDS、未访问 hi3 或存档、未 push 或合并 dev。最终配置回到 client，server 工件独立保存；后续与主动卸弹分支合并须重新验证版本及局部 Shooter/GunLogic 上下文。
