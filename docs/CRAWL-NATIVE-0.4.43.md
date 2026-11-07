# 0.4.43 — 原生 crawl 姿态消费

状态：**🟨 已实现待实机验收**。基线 `dev@8413047`（0.4.40），目标 LeviLamina 26.60.3 / Minecraft Bedrock 1.26.60。0.4.41/0.4.42 由并行主动卸弹分支占用，合并时按版本顺序；本分支只有一个功能及版本提交，不包含主动卸弹。

## Java 对照（只读 TACZ-1.2.0）

路径前缀 `src/main/java/com/tacz/guns/`：

| 源码 | 本版消费 |
| --- | --- |
| `client/animation/statemachine/GunAnimationStateContext.java:309–310` | Java 读本地 gun operator 的 crawl；Bedrock 无 TACZ 主动 crawl 状态，用引擎 `isCrawling && !isSwimming` 近似，不宣称完全同义 |
| `client/event/TickAnimationEvent.java:35–41` | 先排慢速，再 run/walk；本版同时接帧 context 与 tick 捕获，crawl 移动输入为 idle，不播放普通行走/跑动 |
| `resource/pojo/data/gun/InaccuracyType.java:47–84` | 默认关闭的腾空腰射策略不新增开关；fully ADS → LIE → SNEAK → MOVE（>.05）→ STAND |
| `resource/index/CommonGunIndex.java:68–75` | null/空 map 和缺状态都补默认；既有 Bedrock validateGun 已填 LIE=2.5，纯散布函数也保留 Lie 缺值回退，不新增数据字段 |
| `client/event/CameraSetupEvent.java:181–217` | 每次本地开火生成新曲线时乘 `crawl_recoil_multiplier`（默认 .5；Taurus 943 .75），旧曲线尾段不重新缩放 |

与设计第 4 节无源码冲突。设计完整验收还列 pitch、recoil push 和 C 键，那是后续范围，**不由本版验收**；Java 动画 operator 状态与原生姿态的近似差异明确保留。

## 规则与四处接入

1. `src/gun/NativeCrawl.h` 是无游戏依赖的纯规则。只有 crawling=true 且 swimming=false 才是枪械 crawl；两 flag 共存时 **swimming 优先，crawl=false**。sneak、ground、`can_crawl` 不影响原生姿态适配。
2. 动画：`GunAnimation.cpp::refresh` 在现有本地玩家/持枪校验中读 flag，记录 world/client/player 身份；`AnimationContext.crawling` 为值快照，Lua `isCrawl` 读它。`movingSlowly=crouching||crawling`；`captureMovementTick` 同样采样并在 world 再校验后入队。`movementInput` 先排慢速/crawl；`shouldSlide` 仍仅 `crouching && canSlide`。
3. 散布：`Shooter.cpp::prepareRound` 使用本端真实玩家原生 flag，经纯适配后传 `authInputInaccuracy`。原有 authInputRing 两包完整 xyz 位移（不退回原生速度）、fully ADS 优先和 heat 倍率保持。RoundInaccuracy 按值捕获，后续 burst callback 不重新选姿态；下一次 shootOnce 才重采样。
4. 镜头：`ClientRecoil.cpp::shot` 在 aim/world/gun 校验后，取匹配 world/client/player/gun 的动画姿态值和当前枪本体倍率，交给既有 `cameraRecoilModifier` 生成同一发的 pitch/yaw 曲线。配置字段继续由原 parser 读取；没有旧曲线 update 中的姿态读取/缩放，无 ClientShooter 输入或协议变化。

### 眼高与时序复核

`BulletSystem.cpp::fire` 和 `HitDiagnostic.cpp` 都用服务端 Player 的 `isSneaking/isSwimming/isGliding/isCrawling` 调 `javaEyeHeight`；无客户端 crawl 声明。枪械分类和眼高因此读同一端原生 Actor 状态，不再把稳态 native crawl 当 STAND。眼高原规则：swimming、gliding、crawling 任一为真均 .4，蹲 1.27，其余 1.62。共存帧眼高仍 .4，但枪械不选 LIE，这是游泳优先而不是伪造站立。

**不同采样时点有意保留**：散布在 prepareRound 固定；眼高/弹道在实际 fireRound/bullet::fire 时读取。延迟 cycle 在两者之间换姿态时可以不同，不为追求瞬时一致而改变用户已选的准备期语义。HitDiagnostic 也是诊断发生时的真实姿态，不能据其后读数推断准备时的散布。客户端动画/镜头读本地预测姿态，服务端读服务端姿态，跨端不保证同帧；没有新增同步包。

`can_crawl=false` 首先是未来 TACZ 主动进入门禁，本版不改引擎被迫趴下的碰撞/眼高，不写 flag，不伪造站立。不新增 hook、RVA、LL 符号或包；不实现 C 键、pitch 限制、recoil push。

## 离线测试与构建

新增 synthetic 用例：crawl/swim/sneak/ground 的 16 组合、共存帧、ADS>LIE>SNEAK/MOVE、严格 .05 门槛、Lie map/key 缺失与 validateGun 回退、heat 与准备期快照、旧包 .5/Taurus .75、ADS 叠乘、新曲线生成后退出不缩放尾段、Lua 真/假分支与值快照、crawl 不启用 slide；既有默认 `not isCrawl()` 断言保留。

最终离线结果：**593 用例 / 13,662,853 断言全部通过**（基线 589 / 13,662,750；新增 4 用例 / 103 断言）。显式 `xmake build -y tacz-tests` 后直接运行 `build/windows/x64/release/tacz-tests.exe`；最后源码修改 UTC `2026-11-07T17:51:07.5392190Z`，EXE UTC `2026-11-07T17:52:45.7066746Z`，严格晚于源码。首轮新增测试误把自然三次样条过冲当作恒值，已修正为比较姿态变化前后同一尾段读数，最终全量重跑通过。

双端 Windows x64 Release 编译链接通过，client/server `symbol_missing.summary.missing` 均 **0**；最终回到 client 配置。工件先 client 后 server 分别复制到 `feat-crawl-artifacts/{client,server}/tacz`，含 DLL/PDB/生成 manifest 与本项目 packs；没有官方枪包。DLL SHA256：

- client：`5167749FFDB081DA12C3355172585428DFFE4FDD7376298541F701D2F07727CE`
- server：`38892321A92C07664A6DDBC8E0382B92F894482C002A7C9CFE6290797B1F3389`

原始构建/测试日志、符号报告和时间戳保存在 artifact `evidence`，全部工件校验在 `SHA256SUMS`。离线通过不代表实机或 BDS 验收。

## 风险与未核实

- 实机 crawling/swimming 共存帧的持续时间、原生姿态进入/退出延迟未测；纯规则已覆盖但不声称引擎帧序已验。
- 客户端预测与服务端姿态的时序差、低顶/水边切换、延迟 burst 的准备/击发差待测。
- 不是所有枪包有可见 crawl 动画；`isCrawl` 真不保证作者提供专用动画。准星/模型三后端待验。
- 无主动 C 键、pitch 夹角、物理反冲；不能把原生消费标为 Java 完整趴下完成。
- 不部署、不启停游戏/BDS、不访问用户存档、不 push、不合并 dev；官方参考资源不进提交或 artifacts。

## 用户验收步骤（待执行）

1. 确认测试环境加载 0.4.43 与 TACZ 1.2.0 枪包。在 **1 格高洞/通道中由原生机制趴着穿过**，持枪进出；观察专用趴下动画（包支持时）、腰射准星/枪体，不应跑普通 walk/run。C 键不会由本模组主动趴下。
2. 同枪同距离对墙腰射，站立/蹲伏/趴下各多发对比；crawl 选 LIE，默认缺值为 2.5。完全 ADS 后仍用 AIM，不因 crawl 退回腰射散布。移动/热量条件尽量相同；随机弹孔需多发统计，不能只比单发。
3. 对比同枪站立与趴下的镜头上跳；默认倍率 .5。Taurus 943 是 .75（按其各自站立基线比较，不能直接把两枪不同 recoil 曲线幅度当倍率）。反冲尚未结束时离开洞，旧尾段不能突然二次缩放；下一发按新姿态生成。
4. 水中真正游泳及水边进出低顶时不得误触发 crawl 动画/LIE/趴下倍率；游泳仍保持原生低眼高。蹲伏 slide 仍只受 can_slide，站立/蹲伏移动与 ADS、换弹、开火回归不变。
5. 额外回归：跳跃/滑翔/骑乘、快速进出低顶、burst 中换姿态、切枪/死亡复活/换维度/重进；can_crawl=false 的测试数据不应让低顶碰撞/眼高伪站立。普通/deferred/RTX 各补一个模型/准星样例；跨端时序与远端延迟留阶段 8，未测不标通过。
