# 靶方块 vftable 判定恢复（0.4.89）

日期：2026-11-14。基线 `dev / 3b6a781`，独立分支 `feat-target-vftable`；版本由 0.4.87 升至 0.4.89，0.4.88 为并行分支预留。LL 26.60.7 / MC 1.26.60。本轮不部署、不启停游戏/BDS、不使用 IDA。

## 现状与变更边界

| 项目 | 0.4.87 现状 | 0.4.89 结果 | 证据与确定性 |
| --- | --- | --- | --- |
| server 靶方块资格 | `holeTarget()` 精确比较 `block.getTypeName()=="minecraft:target"`；为规避旧 server MCAPI 链接缺失 | 正常路径比较实际 BlockType 主 vfptr 与 `TargetBlock::$vftable()`；旧表达式保留为 `holeTargetLegacyName` | 源码确定：`src/native/BulletHole.h:16`、`src/native/TargetBlockIdentity.cpp:74` |
| client 靶方块资格 | `memcpy` 读取 BlockType 的 vfptr，比较 TargetBlock MCAPI 虚表 | 保持原 client 路径 | 源码确定：`src/native/BulletHole.h:26` |
| 命中下游 | `AmmoHitBlockEvent` 取消先返回；爆炸路径先返回；靶方块只排除弹孔 | 顺序、包和资格公式不变；正常靶方块命中预期无弹孔 | 源码确定：`src-server/server/BulletSystem.cpp:471`、`:490`；`tests/TargetBlockTests.cpp:53`，实机外观待验 |
| 红石与钟回调 | 没有调用原生 `onProjectileHit`；当前 tacz:bullet 缺 ProjectileComponent，历史任务已搁置 | 继续搁置；恢复 vftable 不会绕开组件门禁 | 源码确定：`docs/PROJECTILE-BLOCK-26.60.md:7`、`:13`；实机应与旧版对照，不能宣称本版新增红石能力 |
| 钩子、符号与网络 | 已有命中事件、弹孔包 | 无新增 hook、RVA、手写修饰名、MCNAPI 调用、网络包；仅恢复一个 MCAPI 引用并增加 Win32 可读性检查 | 源码确定；完整双端链接与扫描验收见下表 |

## 类型布局与 LL SDK 对应

SDK 服务端根目录：`C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/e2a66964fc4e46b2828b57f414450eb6/include`，只读。

| 证据 | 判定 |
| --- | --- |
| `mc/world/level/block/TargetBlock.h:19`：`class TargetBlock : public ::BlockType`；`:72`：`MCAPI static void** $vftable();` | 单一非虚 BlockType 基类；本次比较对象必须是 `block.getBlockType()`，不能读 Block 实例的 vfptr |
| `mc/world/level/block/BlockType.h:79`：`class BlockType` | BlockType 本身没有多继承或模板化基类。本次只依赖当前 SDK 的主虚表身份；不添加任意基类偏移或 RTTI 解析 |
| 旧 client `src/native/BulletHole.h:26` 与新 server `src/native/TargetBlockIdentity.cpp:81`；SDK `mc/world/level/block/Block.h:60` 内联返回 mBlockType | 采用仓库既有 LL SDK 类型路径和相同 `memcpy` 主 vfptr 读取方式，避免指针别名访问；没有发现需要多继承修正的 SDK 结构，也不声称使用了未确认的 LL 内部辅助 API |
| 非标准替换类/TargetBlock 派生类 | 精确 vftable 比较不等价于 `dynamic_cast`。健康虚表下即便名称是 minecraft:target，也不会以名称覆盖不匹配结果；原版实例行为待实机，第三方替换类不在本轮等价承诺范围 |

## 启动自检与退路矩阵

`server::bullet::enable()` 在注册 tick 监听前调用初始化（`src-server/server/BulletSystem.cpp:704`）。函数静态值每进程只检查一次；禁用/重新启用不会重复警告或自动重试。检查和日志实现：`src/native/TargetBlockIdentity.cpp:25`、`:58`。

| 启动自检 | 后续资格来源 | 日志与诊断 | 确定性 |
| --- | --- | --- | --- |
| 工厂返回非空；首个指针大小区域 MEM_COMMIT 且可读，拒绝 GUARD/NOACCESS；真实读取成功 | TargetBlock MCAPI 虚表精确比较 | 一次 info：`source=TargetBlock::$vftable selfcheck=ready` | 源码确定，当前游戏地址与实例虚表身份待实机 |
| 工厂返回空 | 原 `getTypeName()=="minecraft:target"` | 一次 warn：`source=legacy-name selfcheck=null` | 分支与纯规则测试确定，真实启动触发待实机 |
| VirtualQuery 失败、不可读、范围不足或地址溢出 | 同上 | 一次 warn，`selfcheck=unreadable` | 分支源码确定，真实页面故障未注入 |
| 工厂调用或首槽读取发生 AV/in-page error | 同上 | 一次 warn，`selfcheck=access-fault`；SEH 只包 POD leaf | 分支源码确定，真实访问异常未注入 |
| 健康虚表与实例主 vfptr 不同 | `false`，不回退名称 | 逐命中 `/taczhole diag` 的 target=false | 纯规则测试确定，普通方块对照待实机 |
| 健康虚表与实例主 vfptr 相同 | `true`，排除弹孔 | 逐命中 target=true、recipients=0 | 纯规则与资格组合测试确定，靶方块待实机 |

只读 `/taczhole target` 输出 `source / selfcheck / table / fallback`，逐命中结果沿用 `/taczhole diag <1..64>`（20 秒有界窗口）。该命令不切换来源、不改方块、不增加网络包。虚表属于已加载模块的静态存储，本轮仅启动检查并缓存；可读性不证明类型正确，也不能修复缺失导出导致的 DLL 加载失败。运行前提仍是本版完整 DLL 链接成功、运行环境含匹配数据。

## 链接实验与完整验收

临时根目录 `T = C:/Users/MRUIAW/AppData/Local/Temp/opencode`。探针只能证明链接，不能替代游戏运行。

| 项目 | 证据/结果 | 确定性 |
| --- | --- | --- |
| 旧 server 数据 | `T/d0-link-probe-server`：TargetBlock 唯一引用 LNK2019，missing=1；历史详见 `docs/SCOPE-LENS-D0-SURVEY-0.4.84.md:181` | 历史实验 |
| 用户更换 bedrock_runtime_data 后 | `T/d0-link-probe2-server/results.json:2`：target_vftable，expression=&TargetBlock::$vftable，status=positive-DLL-link-0 | 已读取实验结果 |
| 完整 server 的附带阻塞 | 第三轮唯一 LNK2019 为既有 4 个 NBT 文件引用的 `ItemStack()`；改为复制 `ItemStack::EMPTY_ITEM()`，两者由 SDK `mc/world/item/ItemStack.h:64`、`:112` 标为 MCAPI，保留空栈语义与后续 reinit/赋值流程 | 附带修复后完整双端链接成功；空栈与库存实机回归待验 |
| client / server 完整 Release | `T/feat-target-vftable-build.log:125`、`:597`：BUILD EXIT 0；`:603` 恢复 client 配置 EXIT 0；产物在 `T/feat-target-vftable-artifacts` | 已构建通过，未部署 |
| 缺失与 weak 符号 | `artifacts/client/symbol_missing.json`：missing=0 / weak=0；`artifacts/server/symbol_missing.json`：missing=0 / weak=0 | 完整对象/依赖扫描通过；server 对象包含真实 TargetBlock MCAPI 工厂引用，链接已解析 |
| 单测 | `tests/TargetBlockTests.cpp:9` 起新增 6 个用例；第四轮强制重建后 **920/920 用例、16,964,549/16,964,549 断言，0 failed、0 skipped**；日志 `T/feat-target-vftable-build.log:477` | 完整测试通过 |
| 处理器检查 | `python scripts/check-packet-handlers.py`：25 包、0 缺失、0 错误 | 已执行通过 |
| 文件编码与构建时间 | 6 个新文件均为 CRLF / UTF-8 无 BOM；最后源码 `src/nbt/StackLimitProbe.cpp`：2026-11-14 **14:28:37.097646 UTC**；测试 EXE：**14:30:08.006766 UTC**，较源码新；`git diff --check` 通过 | 字节与时间戳检查通过，机器记录见 `artifacts/validation.json` |

用例数口径：旧性能文档的 906 是历史构建结果；当前 `3b6a781` 源码有 905 条 TEST_CASE/TEST_CASE_TEMPLATE 声明，其中 `tests/InputHandoffTests.cpp:42` 起 9 个模板各实例化 LeftButton/RightButton 两类，即 914 个运行用例；本任务新增 6 个，完整实跑 920 个。附带 ItemStack 修复后第四轮强制重建与重跑全部通过。

| 产物 | SHA256 | 文件时间（UTC，2026-11-14） |
| --- | --- | --- |
| `artifacts/client/tacz/tacz.dll` | `2740BEC43DD58C3A4135494BA907F21653E43C8DB9C58FAC6EECD7C08F9DA1F4` | 14:29:41.991694 |
| `artifacts/server/tacz/tacz.dll` | `63F68BBE7EAFA137C0EDE6F8D2C6924FC30BE2D357262F6129F78F70D85FF0E7` | 14:35:07.176457 |

本节 `artifacts/` 均指 `T/feat-target-vftable-artifacts/`。源码验收提交为 `1d29c31`；最终文档提交只补验收记录，不改变构建源码。完整工作树位置：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-target-vftable`。前两轮仅测试编译失败（doctest 条件表达式括号及 ostream 头）；第三轮测试全过但 server 缺既有 ItemStack 默认构造；证据保存在独立 attempt1/2/3 日志/目录，第四轮为最终产物。

## 实机步骤（均待用户执行）

| 步骤 | 操作与记录 | 预期/界限 |
| --- | --- | --- |
| 1 | 用户在匹配新 runtime data 的 BDS 加载 0.4.89；保存启动 `[target-block]` 行；执行 `/taczhole target` | source=TargetBlock::$vftable、selfcheck=ready、fallback=false。若名称退路被触发，保存具体原因，不将其视为完成类型恢复 |
| 2 | `/taczhole diag 16`，普通非爆炸枪弹射击原版靶方块中央/边缘，再射击石头；记录日志与弹孔 | 靶方块 target=true、recipients=0；石头 target=false、可见玩家可收弹孔。与 0.4.87 对照 |
| 3 | 靶方块接红石粉/灯，记录中央/边缘信号与命中提示，并与旧版相同枪械、距离对照 | 下游保持旧行为；原生回调仍未接入，不能把无红石输出当作 vftable 链接失败。实体命中提示与方块命中效果分别记录 |
| 4 | 对照爆炸弹、取消 AmmoHitBlockEvent 的已有插件场景与多人观察 | 取消/爆炸顺序、既有红石与命中提示不得回归；本轮未安装或修改插件 |
| 5 | 如正常启动，重复 `/taczhole target` 并切换世界，检查日志次数与来源 | 来源稳定，初始化日志每进程一次；命中采样受既有预算限制 |
| 6 | 隔离测试环境后续可通过调试器验证失败来源；本轮不修改 SDK/游戏内存以强制造故障 | 单测验证退路选择；真实 null/unreadable/SEH 注入仍待实机，旧缺导出环境不等于可测的运行时 null |

本轮独立构建配置复制自 merge-build，只在 feat-target-vftable 构建；`_reference` 为指向主树参考资源的只读 junction。merge-build 与并行 tooltip 分支未被修改。

## 改动文件

| 文件 | 用途 |
| --- | --- |
| `src/native/TargetBlockIdentity.cpp`、`src/native/TargetBlockIdentity.h` | 服务端一次性自检、缓存、主 vfptr 比较与诊断文本 |
| `src/native/BulletHole.h` | 服务端转入新判定；保留原名称表达式为失败退路；client 路径沿用 |
| `src/model/TargetBlockRules.h`、`tests/TargetBlockTests.cpp` | 无游戏依赖的来源选择与判定、6 个用例 |
| `src-server/server/BulletSystem.cpp` | 启动初始化和只读 `/taczhole target`；命中分支不变 |
| `src/nbt/AmmoItem.cpp:166`、`src/nbt/AttachmentItem.cpp:57`、`src/nbt/PackItem.cpp:53`、`src/nbt/StackLimitProbe.cpp:108` | 完整 server 验收发现既有 ItemStack() 缺失，空栈统一复制原生 EMPTY_ITEM；无新增 hook/RVA/MCNAPI |
| `xmake.lua`、`tooth.json`、`packs/behavior_packs/tacz_bp/manifest.json`、`packs/resource_packs/tacz_rp/manifest.json`、`tests/ItemTooltipTests.cpp`、`README.md` | 0.4.89 版本同步，LL 26.60.7 断言保留 |
| `CHANGELOG.md`、`docs/ROADMAP.md` | 记录恢复导出与类型判定；保留原状态符号及回调搁置 |
| `docs/TARGET-BLOCK-VFTABLE-0.4.89-PLAN.md`、本文 | 首步计划提交与中文证据、退路矩阵、验收和实机步骤 |
