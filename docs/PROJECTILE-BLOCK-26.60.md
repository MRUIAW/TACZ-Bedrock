# 方块弹射物回调：资格检查阻塞

日期：2026-11-06。LL 26.60.3 server / BDS 1.26.60.6 静态调查。**依用户要求停止接入**：当前 `tacz:bullet` 不能通过 TargetBlock 原版回调的弹射物资格检查。没有修改 BulletSystem、实体 JSON、版本或 DLL，没有绕过原版门禁；0.4.28 尚未发布。

## 已确认的调用入口与顺序

SDK `Block.h:60` 提供内联 `Block::getBlockType()`；`BlockType.h:483` 声明 `virtual void onProjectileHit(BlockSource&, BlockPos const&, Actor const&) const`。将来可以通过 `struck.getBlockType().onProjectileHit(region, blockPos, *actor)` 虚调用，无需 `$onProjectileHit`、TargetBlock vftable 导出、新 hook 或实现 RVA。该入口本身不是缺 API 阻塞，本轮没有申请符号。

本地 Java `EntityKineticBullet.java:478–514` 为 `AmmoHitBlockEvent` → 未取消后 `super.onHitBlock(result)` → 爆炸 → 弹孔/点燃 → discard。当前 server `BulletSystem.cpp:397–435` 在事件未取消后直接处理弹孔并 discard，缺少原版回调。其爆炸弹药仅有 `b.explosive` 标记抑制弹孔，尚无实际爆炸调用，不能宣称已具备 Java 的爆炸行为。

由于下面的资格检查失败，本轮没有插入回调；取消路径、holeTarget 和弹孔规则保持原样。

## TargetBlock 的门禁与位置来源

只读分析了复制到当前 worktree build 目录的 `bedrock_server.exe.bak`，没有运行游戏/BDS。二进制版本 `1.26.60.6`，SHA256：

`D7B26D6C5E8F3E910F66E8CBF7E1DFDE06E570032349BF7ABDD070DEB6E9D884`

以方块注册中的 target 名称定位构造/虚表，再按 SDK BlockType 的顶层虚函数声明定位 `onProjectileHit`（slot 15）。以下地址仅用于说明静态证据，未写入生产实现。

1. 回调 `0x14753C320` 先排除客户端，再查询 ECS 类型哈希 `0x94488499`。
2. 查询成功时，读取组件 `+0x70` 的 HitResult 副本，传其 `+0x2c` 的命中坐标给信号处理函数 `0x14753C5B0`。
3. 查询失败时，经 `0x140378860` 检查 ActorType 是否精确等于 `0x48`；不等则返回。该 helper 从哈希 `0x4F6BA419` 的组件读取类型，低字节非零时精确比较，低字节为零时作类型位判断。
4. `0x48` 是 SDK `ActorType::FireworksRocket`；仅这个 fallback 读取 actor 的 BuiltInActorComponents/StateVector 位置。

使用本机 server 构建的真实 SDK 头文件编译 `typed-probe.cpp`，所有静态断言通过（编译退出 0）：

- `entt::type_hash<ProjectileComponent>::value() == 0x94488499`；
- `entt::type_hash<ActorTypeComponent>::value() == 0x4F6BA419`；
- `sizeof(ProjectileComponent) == 0x300`，`offsetof(ProjectileComponent, mHitResult) == 0x70`；
- `offsetof(HitResult, mPos) == 0x2c`；
- `ActorType::FireworksRocket == 0x48`，`offsetof(Actor, mBuiltInComponents) == 0x240`。

当前 BP 的 `entities/bullet.json` 没有 `minecraft:projectile` 或 fireworks 的 runtime_identifier；server `fire()` 只生成 `tacz:bullet`、设置位置/owner，没有添加 ProjectileComponent。按当前实体定义和生成路径，该实体既无所需组件，也无烟花类型来源。此结论是静态代码与实体定义证据，未读运行中实体。**单纯 moveTo(end) 不能解决门禁；即使将来添加组件，也必须正确写入其 mHitResult，移动 actor 不会替代该字段。**

## 信号强度、持续时间与 owner

命中坐标减去方块中心 `(x+0.5, y+0.5, z+0.5)`。原生代码以绝对偏移的最大轴确定命中面，浮点比较容差为 `FLT_EPSILON`，用剩余两个面内坐标的欧氏距离 `d` 计算：

```text
R = float(0.7071067690849304)  // 原生初始化位型 0x3F3504F3，约 sqrt(0.5)
signal = clamp(trunc(16 * (R - d) / R), 1, 15)
```

所以中心为 15，面上偏移 `(0.5, 0)` 时约为 4，角落为 1。不能把 Bedrock 算法写成 Java 常见的面内最大偏移/ceil 算法，也不能声称每个命中点的强度一致。本轮没有为尚未实现的业务代码加入镜像 synthetic 测试。

原生处理选择 AbstractArrow 类型位（`0x800000`）时 20 ticks，其它为 8 ticks 的计划更新延迟。信号写入后才通过 Actor 虚函数 `getSourceUniqueID`（SDK slot `0x298/8`）查来源实体；来源是玩家时进入玩家相关事件路径。owner/玩家不存在不是写红石信号的前置条件。SDK 的 `mOwnerId` 存在不代表设置 owner 能代替 ProjectileComponent 门禁。

## 其它方块与 Java 对齐范围

26.60.3 SDK 声明以下派生类重写同一入口；这证明虚调用可以分派到它们，**不证明当前 tacz:bullet 能通过各自实现的检查**。本轮在 TargetBlock 阻塞后停止接入，未继续逐项反编译或实机验收，不能列成“已生效”。

| 方块 | SDK 派生类 | 后续需核对的原版行为与 Java 差异 |
| --- | --- | --- |
| 标靶 | TargetBlock | 红石；组件门禁已确认失败，信号算法不能宣称逐点等同 Java |
| 钟 | BellBlock | 响铃及命中区域/方向检查；Java 也从 onProjectileHit 进入，效果资格尚未核验 |
| 紫颂花 | ChorusFlowerBlock | 破坏/掉落及权限判断；不能仅凭 override 宣称枪弹必然触发 |
| 滴水石锥 | SpeleothemBlock | 破坏及弹射物类型/速度限制；SDK 名称不是 PointedDripstoneBlock |
| 饰纹陶罐 | DecoratedPotBlock | 碎裂/掉落及实体资格；本地 Java TACZ 的调用顺序不能证明其对应版本有相同方块实现 |
| 大型垂滴叶 | BigDripleafBlock | 倾斜及复位条件，需核对具体门禁 |
| 紫水晶块/簇/母岩 | AmethystBlock / AmethystClusterBlock / BuddingAmethystBlock | 命中声音及其它效果，需核对具体实现 |
| 避雷针 | LightningRodBlock | 特殊弹射物/引雷条件；通用子弹不能据此宣称可引雷 |

Java 参考只证明事件→原版回调→后续效果的顺序。Bedrock 各块仍遵守各自资格、权限和命中数据要求，不能保证两版全部行为相同。

## 可选方案（搁置，尚未实施）

1. 为 tacz:bullet 配置并管理真正的 ProjectileComponent，核对原生 tick/碰撞与现有 C++ 推进、伤害、discard 是否冲突；回调前使用完整 SDK 类型填写 mHitResult 命中点等字段，并维持 owner 生命周期。不能只添加 JSON 就宣称可用，须重新核验所有方块门禁、取消和顺序。
2. 调整为适合的原版弹射物 runtime identity 并保留自定义显示/推进；须先评估类型带来的原生行为、网络同步及枪弹语义变化。将子弹伪装成烟花仅为绕过门禁不作为当前修复。
3. 若决定不依赖原生弹射物组件，另行设计显式方块行为适配；需要逐块对齐资格、信号/声音/掉落与事件顺序，不能冒充通用 onProjectileHit 虚调用，也不在本任务内直调内部 helper、增加 hook 或使用 RVA。

这些是后续设计选择，均未实施。0.4.28 只修复 cursor 图标，不恢复本项工作。

## 保存、验证与后续范围

- 独立调查提交只包含本报告、PORT/CHANGELOG/VALIDATION 更新及小型静态证据；没有生产改动、版本 bump 或新 DLL。需要先决定是否授权改动子弹实体/ProjectileComponent 生命周期和命中数据，再另行实现与验收。
- `docs/port-26.60/26.60.3-projectile-hit/` 保存 typed probe 源码/成功编译输出、核心反汇编和来源说明。外部 `port-2660-artifacts/evidence/26.60.3-projectile-hit/` 保存同一证据及必要 SDK/源码快照；不 stage 游戏 exe 或 IDA 数据库。
- 本轮仅创建并使用 `tacz-projectile-hit-2660` headless IDA 会话，已保存并关闭；没有操作其他会话。原生函数的字节反汇编由本地 Capstone 辅助记录。
- 前一独立 cursor 诊断提交 `8cc1a5db3b86058240d52a0baa525d72d2801289` 已完成 server→client Release、缺失符号 0/0，全套 489 用例 / 1,330,066 断言通过。当前仅文档/证据改动，不重新构建或冒充新的功能测试；最终配置仍为 client Release。
- 原 0.4.27 release 和独立 cursor-v1 DLL 保留，各自哈希不变；外部根 SHA256SUMS 重新生成并验证。标靶/钟等实机验收须等后续资格方案与实现完成；目前不要求用户部署一个已知不会通过门禁的候选版。

未部署、启停游戏/BDS、push、合 dev、新 hook、实现 RVA 或符号申请；未访问 hi3 或用户存档，未修改主树。
