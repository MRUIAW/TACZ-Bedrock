# Campfire 生产弹药尾迹 — 0.4.22

> 当前补充（0.4.23d，同版本迭代）：c首发已由用户hi2/RTX确认不卡、枪口第3格起有烟；
> 安装用户自己的UtilityRenderDistanceExpansion 0.1.6后暴露200本地软限截断，现改6000待复测。
> 以下b/c未验描述保留为0.4.22历史，不代表当前状态；碰撞仍关闭。

> 最新b实测已不崩，但70次named请求/0观察append；可见烟是原生回退。
> c新增八阶段单命令实验、结构预检与去重effect名，生产仅去collision作未证实隔离。
> **根因仍未确认，0.4.22未验收**。下一轮按[0.4.22c说明](CAMPFIRE-NAMED-0.4.22c.md)。
> 下文碰撞方案为初版历史；c当前无terrain collision。

> 首发崩溃已由b修复并经用户确认不再崩溃：资源预检复用非空输出触发原生empty断言。
> 真实栈与证据见[崩溃修复](CAMPFIRE-CRASH-0.4.22b.md)；不代表named生成已修复。

默认将 Java kind `campfire_signal_smoke`（接受 `minecraft:` 前缀）接到
`tacz:trail_campfire_signal_smoke`；不按枪、ammo ID 或命名空间特判。
`smoke`、`mycelium`、未知 kind 保持原路线/行为。生产轨迹尚待用户实测。

## 定义与 Java 对照

资源：`packs/resource_packs/tacz_rp/particles/tacz/trail_campfire_signal_smoke.particle.json`。
沿已验材质 `particles_blend`、原生 `textures/particle/campfire_smoke` 12 行纹理、
once `.05s` + instant `1`；每请求一个世界空间粒子，不附着弹丸。

| 参数 | Java 1.20.1 | 本次实现 |
| --- | --- | --- |
| 初速度 | 通用采样的 blocks/tick；vy 再加 `[0,.002)` | `variable.tacz_trail_v{x,y,z}` 为采样速度 ×20 blocks/s；vy 加 `[0,.04)` |
| 寿命 | TACZ 覆盖 provider 的 lifetime | `variable.tacz_trail_life = life_time × .05` 秒；不作 probe clamp |
| 大小 | SingleQuadParticle `.1*(.5+.5*u)*2`，campfire 再 ×3 | billboard size 输入 `.3+.3*u`，随机量出生后固定，不增大八倍 |
| 重力 | campfire 每 tick `vy -= 3e-6`，不调用基类 tick | y 加速度 `-.0012` blocks/s²；空中线性 drag=0 |
| 水平微扰 | 每轴独立 `±uniform[0,1)/5000` 加到速度，每 tick 一次 | dynamic 加速度每轴 `math.random(-.08,.08)` blocks/s²；20 Hz 步长下得到相同速度增量分布 |
| alpha | 初始 `.95`，最后60tick每tick减 `.015` | 初始 `.95`；末3秒按 `.3/s` 连续淡出；短寿命从出生开始淡出 |

Java 证据为本机 1.20.1 SRG jar 的 javap：`CampfireSmokeParticle` 构造/tick、
`SignalProvider`、`SingleQuadParticle`、`Particle.move`；TACZ 源码为
`_reference/TACZ/src/main/java/com/tacz/guns/client/particle/AmmoParticleSpawner.java`。

**随机游走证据等级：官方契约，不是目标 Windows 引擎动态验收。**
[Microsoft dynamic 文档](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_motion_dynamic?view=minecraft-bedrock-stable)
明确 `linear_acceleration` 接受三维 float/Molang、单位 blocks/s²、**evaluated every frame**。
因此不是只在出生抽一次，也不是固定 Java 20 Hz；每帧取独立噪声，扩散方差随
帧率/模拟步长变化。未反编译/实测目标更新函数来宣称固定逐 tick 重求值。
若实机扩散不对，替代方向是在粒子初始化/更新表达式按 `floor(particle_age*20)`
采样保持噪声，或使用可控20Hz自定义模拟；均需另核格式/时序，不在本轮假装已实现。

**初版碰撞证据：Java 字节码 + Bedrock 官方格式；c已暂时移除作隔离，原方案留在exp5。**
Java hasPhysics 默认 true，campfire AABB 为 `.25 × .25`，位置 y 是底部。
`Particle.move` 用方块碰撞形状裁剪位移；碰墙清零受阻 x/z 速度，竖向位移从
至少 `1e-5` 被压到小于 `1e-5` 时置停止移动标记；不因碰撞死亡、不反弹。
campfire 自己的 tick 不执行基类落地 `.7` 水平摩擦。
[Bedrock collision 文档](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_motion_collision?view=minecraft-bedrock-stable)
据此取 radius `.125`、collision_drag `0`、restitution `0`、expire_on_contact `false`。
Bedrock 半径碰撞并非 Java 底部锚定 AABB，也未复刻 Java stoppedByCollision 锁止；
可能沿墙滑动。连续积分、淡出端点/移除先后与 Java `age++` 有至多约一个 tick
的边界差异；纹理/尺寸输入相近不等于逐像素一致。三后端外观尚未验收。

## 门禁、预算与回退

仍使用正 count 的 uniform 插值 + 六个高斯、主人距离平方 >9，以及 count0 的
`speed*delta` 且不排除主人。只有当前 world/dimension/pack、serial/runtime/unique
匹配且未移除、仍在原生实体表的弹丸才能新建尾迹；初版不补历史首段，
0.4.23现有有界首段补发规则见[FIRST-SEGMENT](FIRST-SEGMENT-0.4.23.md)，d不改该规则。
named 请求不查询/镜像旧32格粒子半径，不改 isGlobal、原生视距或模型 render queue。
已生成的世界粒子独立结束；失去弹丸驻留只停止新请求。AWP mycelium 首段问题未改。

`src/model/CampfireTrail.h` 集中常量：当前`Maximum=6000`（0.4.23d由原200提高），整个 owning client 的该 kind
汇总，包含回退原生路线中已观察的 append；不按枪/弹丸分配6000。调整此常量后重建client。
这是**提交时刻 + 配置寿命的本地估计**，不是 native E/P 实际存活数/回收证明。
估算至少保留寿命+2个 client tick **且**寿命+100ms；未完成初始化的请求还保留到
应答或20tick且1秒超时，记录总量始终≤6000。世界/维度/资源重载不提前清掉估算。
满额丢弃剩余候选、不缩寿命/挤出旧粒子。Java render type 共用16384/最旧淘汰并未复刻。
不完全删除上限：读不到native真实占用/回收，有限本地估算是防止连发/多人请求无限堆积的保护。
6000约容纳10发各约600请求的RPG重叠，不是native容量或不卡保证，也不是每tick提交预算。
`life_time<=0` 或 `>MaximumLifeTicks=1200` 直接跳过并累计日志，不夹成别的寿命；
1–1200tick 原值换算（.05–60s），emitter active_time 始终只有 .05s。

每20tick且至少1秒一次 `[campfire-trail]` 汇总提交数、逐tick峰值、cap丢弃、非法参数、
初始化append、本地估算、`softCap=6000`与窗口`peakLive`，API及整submit累计/最大值、单tick提交峰值；
peakLive含窗口起始仍未释放的估算、named预占与native回退append，可能高于报告时当前值，非native数。
不代表帧时间/GPU测量。
没有 E/P getter、新 hook、RVA 或 emitter handle；只复用已有初始化及资源重载边界。
API签名断言、native-owned Molang map 反序列化/复制/clear/float读回沿已验 probe 路线。

回退：将同头文件 `Enabled=false` 后重编 client。依然保留寿命保护、驻留门和6000软限。
运行时资源缺失/准备失败在提交前回退同一候选；API异常（可能已排队）、无append、
应答超时只诊断一次并锁定本scope后续候选走原生 enum。**不重放已提交 token**，
避免迟到 named 与 enum 双粒；原生回退会恢复其原距离门。void 返回不当作成功。
资源检查读 active RP stack 的定义/identifier/纹理，应答确认实际初始化，不保证可见。
scope切换/重载会重试 named；16,777,215 个唯一float token耗尽则回退，重启后可恢复。

## 精简实测

远距长尾迹依赖用户自己的 **UtilityRenderDistanceExpansion 0.1.6**：服务端
`actor_interest_chunks`（本次32 chunks）、客户端`entity_range`（本次512格）。本项目不内置、
不强依赖，也不修改该项目；未安装时仍受原生actor追踪范围约80格限制，失驻留停止新烟。
Java参考`EntityKineticBullet.TYPE.clientTrackingRange(5)`为80格；80格以外是比Java更远的
视觉扩展，不称Java一致。6000只放宽请求容量，不延长原生实体追踪或粒子可见范围。

由主代理审阅/部署本次两端与BP/RP后，直接用默认包 **RPG 等配置 campfire_signal_smoke
的发射器**向开阔地远射（不是AWP），先单发，再少量连续射击。
看烟是否沿弹道连续超过原约20格截断、有没有朝奇怪方向飘/过度抖动、颜色/尺寸/淡出
是否自然；再靠近墙/地面看是否穿透或弹跳。不要用八倍探针尺寸评估本次原尺寸。
记录后端、枪名、单发/连续和截图/短视频；若异常附 `[campfire-trail]` 日志。
满额时停止一会再射应恢复；无需先做回收验证，不能把估算归零当作native已清空。

双端 Release 与全量测试结果、独立产物路径见本版 CHANGELOG；本分支不部署/启动游戏。
