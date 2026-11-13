# 交接：恢复 Java 飞行粒子的全计数与淘汰语义

状态：**交给 UtilityRenderDistanceExpansion 项目处理**，TACZ-Bedrock 本身不再做这一项。
ROADMAP 阶段 5「恢复 Java 飞行粒子全计数与淘汰语义」据此标为 →（已移交）。
本文只说明 TACZ-Bedrock 当前的行为、与 Java 的差异、已确认的事实和已知证据来源，
不规定对方的实现方式。

## 1. 要解决的问题

Java TACZ 的弹丸尾迹粒子（`smoke`、`mycelium`、`campfire_signal_smoke`）由客户端
`ParticleEngine` 管理，没有按发射器设上限；每个 render type 共用一个容量 16,384 的
`EvictingQueue`，满了就先淘汰最旧的粒子。因此一发子弹按配置能生成完整数量的粒子。

Bedrock 的原生粒子系统按**发射器**设上限，满了就直接拒绝新粒子，不淘汰旧粒子。
所以同样的枪包数据，在 Bedrock 上的尾迹只有 Java 的一部分。

## 2. 当前 TACZ-Bedrock 的做法和差异

| 项目 | Java 1.20.1 / TACZ 1.2.0 | TACZ-Bedrock 当前 |
| --- | --- | --- |
| 每发粒子数 | 按枪包 `count` 全部生成 | 受原生发射器上限约束，超出直接丢弃 |
| 上限 | 每个 render type 共用 16,384 | tall campfire 200，basic smoke 50，mycelium dust 50（每个原生发射器） |
| 满额时 | 先淘汰最旧粒子（Guava `EvictingQueue`） | 不生成新粒子，旧粒子继续存在 |
| 生成距离门 | 无 32 格门 | 原生 `Level::addParticle` 有距离门，`isGlobal=false` 时半径约 32 格 |
| 受影响程度 | 完整 | 约为 Java 可用粒子数的五分之一（按可用数量估算，不是空间长度保证） |

TACZ-Bedrock 的刻意保留项（来自 `AMMO-0.4.19.md`）：

- 不修改 `setMaxNumParticles`；
- 不 hook 或覆盖 `getNumberOfManualParticlesAllowed`；
- 不新增 reset 或手动发射 hook；
- 唯一的粒子 hook 是 `ParticleEmitterActual::_emitNewParticle` 的类型化成员签名，
  先调用原函数，只修改新追加的第一个向量条目。

campfire 轨迹使用具名粒子 `tacz:trail_campfire_signal_smoke`，本地软限制是 6000
（`CAMPFIRE-TRAIL-0.4.22.md`），这只放宽 TACZ 自己的请求容量，不改变原生发射器或可见范围。

## 3. 已确认的事实（可直接引用）

| 事实 | 出处 |
| --- | --- |
| Java 三种尾迹粒子不使用 `ParticleGroup` 限额 | `PARTICLE-INTEGRATION-PLAN.md` 第 1 节「数量分组与淘汰」 |
| Java 容量是每个 render type 共用 16,384，不是每枪或每弹丸 | 同上，`ParticleEngine:756–848,1418–1422` |
| campfire 使用一个队列，smoke 与 mycelium 共享另一个 | 同上 |
| 满队列时先移除最旧再添加，且不逐个调用被淘汰粒子的 remove 回调 | 同上，Guava 31.1 `EvictingQueue.add` |
| tall campfire 的手动发射允许量为 200（粒子定义里），被引擎钳制到 2000 | `AMMO-0.4.19.md`「RPG smoke investigation」 |
| 手动发射允许量方法在 Windows hi2 镜像的 `0x1462a4d10` | 同上 |
| 初始化函数 `0x14215a440` 检查已存储上限，追加 0 或 1 个 216 字节粒子，然后返回 | 同上 |
| 距离门在 `Level::addParticle`（`0x14117dec0`），半径 `32 + (clamp(8*viewChunks,40,64)-32)*particleViewDistance`，`isGlobal=true` 时乘 5 | 同上 |
| RPG 烟迹约 20 格被截断，实测归因于距离门，不是容量 | ROADMAP 阶段 5「RPG 烟迹约 20 格截断归因」 |
| 远距离长尾迹已能通过本项目的 `UtilityRenderDistanceExpansion 0.1.6` 扩展实体追踪距离获得 | `CAMPFIRE-TRAIL-0.4.22.md`「精简实测」 |

## 4. 需要对方注意的约束

1. **原生发射器上限与距离门是两件事。** 烟迹被截断的主因是距离门，其次才是容量。
   只提高容量而不处理距离，远处仍然没有粒子。
2. **粒子是否真的追加成功，不能用 API 返回值判断。** TACZ-Bedrock 通过
   `_emitNewParticle` 的前后观察来确认 append，API 调用返回不代表粒子进入了发射器。
3. **原生发射器是跨弹丸、跨来源共享的。** 同类型的原版烟也占用同一个发射器的名额，
   所以即使一发子弹没触顶，前面的粒子也可能已经占去部分名额。
4. **淘汰语义与 Java 不同。** Java 是最旧先淘汰，且不触发被淘汰粒子的回调；
   如果要对齐，需要明确是否也要对齐「被淘汰粒子不会产生副作用」这一点。
5. **要避免与 TACZ-Bedrock 自己的预约计数冲突。** TACZ-Bedrock 内部有一个 10,000 的
   TACZ 预约上限（只记账，不持有原生指针），以及 campfire 的 6000 软限制。
   如果对方改变了原生容量，这两个数值需要一起重新评估，否则 TACZ 一侧会先自行拒绝。
6. **多人场景尚未验证。** 当前所有粒子实测都是单玩家；其他玩家发射的粒子是否经过
   同样的 `_emitNewParticle` 路径、在远端客户端是否一致，没有证据。

## 5. 代码入口（TACZ-Bedrock 一侧）

| 位置 | 作用 |
| --- | --- |
| `src-client/client/render/AmmoEffects.cpp` | 弹药视觉、`AmmoInitialize` hook、粒子发射与预约 |
| `src-client/client/render/CampfireTrail.h/.cpp` | campfire 具名粒子的提交与回收估算 |
| `src-client/client/render/ParticleTickObserver.cpp` | 粒子引擎 tick 边界观察（`ParticleEngineTickBoundary`） |
| `src/model/AmmoVisual.h` | 伴随消息、`Reservations` 预约计数 |
| `packs/resource_packs/tacz_rp/particles/tacz/` | 具名粒子定义 |

## 6. 相关文档

- [AMMO-0.4.19](AMMO-0.4.19.md)：保留的原生上限、hook 边界、RPG 烟迹调查
- [PARTICLE-INTEGRATION-PLAN](PARTICLE-INTEGRATION-PLAN.md)：Java 契约、数量分组与淘汰、named emitter 回收
- [CAMPFIRE-TRAIL-0.4.22](CAMPFIRE-TRAIL-0.4.22.md)：具名 campfire 尾迹与 6000 软限制
- [FIRST-SEGMENT-0.4.23](FIRST-SEGMENT-0.4.23.md)：首段规则与远距容量
- [PARTICLE-WINDOWS-SAMPLING-0.4.20](PARTICLE-WINDOWS-SAMPLING-0.4.20.md)：Windows 回收采样边界

## 7. 不在本交接范围内

- AWP 粒子首段缺失（TACZ-Bedrock 自己的未修问题，见 AMMO-0.4.19）；
- smoke / mycelium 的具名粒子化（TACZ-Bedrock 仍走原路线）；
- 粒子碰撞（含碰撞组件的粒子定义会被引擎丢弃，原因未定位）。
