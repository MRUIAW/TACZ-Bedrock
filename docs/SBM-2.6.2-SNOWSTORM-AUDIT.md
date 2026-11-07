# SimpleBedrockModel 2.6.2 SnowStorm 与枪口烟尘只读审计

审计日期：2026-11-07。**结论：TACZ 1.2.0 的 renew 枪口效果使用 SBM 自己在 Java 中实现的 SnowStorm 运行时；它借用 Bedrock 粒子 JSON 与 MoLang，不能等同于完整的 Bedrock 原生粒子实现。两份默认定义的标准组件、纹理内容与大部分数学表达式有复用价值，但都含 `sbm:fp_emitter_local_space`，火光还使用 Java `energy_swirl` 材质，不能原样复制后宣称兼容。**【源码：S/data/ParticleComponentRegistry.java:28–92；S/data/ParticleEffectDeserializer.java:52–72；P/assets/tacz/particle_definitions/muzzle_flash.particle.json:7–31；同目录 muzzle_flash_smoke.particle.json:7–48】

**维持用户决定：粒子相关等粒子 API 完善后再做。** 本文只调查，不安排工期，不批准实现、hook、运行时注册、后端实验或部署。现有 campfire 标量传参已经存在；“全部变量传参能力未知”是不准确的。完整枪口参数、定位矩阵、第一人称局部通道、三后端效果仍需分别取证。【本项目：src-client/client/render/CampfireTrail.cpp:29–32、65–72、120–143；docs/ROADMAP.md 第四节】

## 1. 固定基线、路径与证据等级

| 对象 | 本次固定输入 |
|---|---|
| Bedrock 审计基线 | `dev@5b7e035`；独立分支 `audit-sbm-2.6.2` |
| worktree | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/audit-sbm-2.6.2` |
| SBM 新版 | `_reference/SimpleBedrockModel-2.6.2`，Forge tag `2.6.2-forge-mc1.20.1`，HEAD `a02b9d5c4a3724b2b055d368b23f954dddb1e8de` |
| SBM 旧版 | `_reference/TACZ-1.1.8/libs/simplebedrockmodel-2.2.2-forge+mc1.20.1-sources.jar`，SHA-256 `4b886dc17e72b780517b74bca2741008ddaca634d242b756f3e698cae57606c9` |
| TACZ | `_reference/TACZ-1.2.0`，HEAD `618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`；`build.gradle:191` 声明 jarJar SBM 2.6.2 |
| 参考根目录 | `F:/MyProject/Minecraft/TaCZ-Bedrock`；均只读，不扫描用户实际 gunpacks |

路径缩写：`S/` = SBM `src/main/java/com/github/mcmodderanchor/simplebedrockmodel/v1/particle/`；`B/` = SBM 同 Java 包根目录；`J/` = TACZ `src/main/java/com/tacz/guns/`；`P/` = TACZ `src/main/resources/assets/tacz/custom/tacz_default_gun/`。行号以表中提交为准，区间两端均包含。SBM 路径可在其官方仓库固定提交下复查，仓库为 `MCModderAnchor/SimpleBedrockModel`。

证据分为【源码】、【统计】、【官方文档 Dn】、【既有实测记录】和【推断】。Java 源码证明 Java 的实现，官方文档证明声明的格式，均不替代本项目目标 Bedrock 版本的加载、GPU 或生命周期实测。表中“有对应”只表示字段对应，不表示完整兼容。

本轮只提交本报告、统计脚本、统计元数据及 ROADMAP 一行追加链接；没有将第三方 Java 源码复制进提交。旧 jar 通过 Python `zipfile` 直接读取，无解压。SBM `LICENSE:1–16` 为 LGPL-3.0；这里只记录许可证及审计边界，不作资源再分发许可结论。没有改功能、版本、hook，没有构建模组、push、部署、启停游戏/BDS 或操作 hi3、存档、主树未提交内容。

## 2. 相对 2.2.2 与 2.6.x 的变化

### 2.1 不是只有模型加载库升级

| 范围 | 旧 jar → 2.6.2 的实质变化 | 对 Bedrock 的含义与证据 |
|---|---|---|
| 粒子主体 | 旧 jar 本库 Java 79 文件，其中 `/particle/` 为 0；新版 `v1/particle/` 有 72 文件，旧 jar 无这些同路径实现 | 新增一套解析、组件、MoLang 环境、发射器、渲染与世界桥接；不能把旧库审计外推到新版。【统计：inventory.old_java_count、old_particle_files、particle_files】 |
| 动画 | 新增 `particle_effects`、`timeline` clip 通道；骨骼关键帧可编译 MoLang，需传入 engine | 动画资源契约更丰富，消费者是否执行仍须检查；三参数旧重载传 null，不自动获得全部表达式能力。【源码 diff：B/v1/common/animation/BedrockAnimation.java:26–27、43–95、129–158、193–224】 |
| 动画反序列化 | 字符串/混合数组与 pre/post 表达式进入新增 MoLang keyframe 数据 | 不能只比较 JSON 是否能解析；需比较插值、执行环境和调用入口。【源码 diff：B/v1/common/resource/serialize/AnimationKeyframesSerializer.java:19–47、78–135】 |
| 模型 | 新增 mesh/poly_mesh 与 locator 数据，cube/triangle 分 pass；新增 locator 查询及变换 | 数据可借鉴；Java 的 RenderType、Sodium/加速渲染不是可直接移植的 Bedrock API。【源码 diff：B/v1/common/model/BedrockModel.java:140–145、155–185、255–263、326–373、435–482；BedrockBone.java:35、51、81–129】 |
| 第一人称 | 全局粒子系统、主副手归属、FOV 缓存、物品/视角清理，动画实例新增 `occupiesView()` | 要复现的是渲染和生命周期契约，不是把 72 类翻译成 C++。【源码：B/v1/client/handler/FirstPersonRenderHandler.java:34–35、106–107、130、284、309–316、396、435–437；B/v1/client/animation/IFPAnimationInstance.java:53–66】 |
| 资源 | reload 注册粒子定义加载器 | Java gunpack 能提供资源；不证明 Bedrock 动态导入同样可用。【源码：B/v1/resource/ReloadListenersRegister.java:46–50；S/resource/ParticleDefinitionLoader.java:34、57–98】 |
| v2 | 新增 tree/baked 模型、static/world mesh、缓存和 GPU 属性等实现 | 属 Java 模型/渲染优化，不是新的 Bedrock 粒子 JSON 格式。【统计：inventory.changes 中 v2 条目；源码：B/v2/client/mesh/、B/v2/common/model/】 |

72 文件分布为 data 56、runtime 5、render 4、world 3、debug 2、firstperson 1、resource 1。**完整 72 个相对路径及所有筛选差异见 [机器附录](audit-sbm-2.6.2-inventory.json) 的 `particle_files`、`changes`，不以类数代替功能覆盖率。** `changes` 仅筛选名称含 particle/model/animation/molang/firstperson/render 的本库 Java 路径；不是全部仓库差异、不是 API 兼容证明。新增 MoLang 引擎源码还在 `v1/molang/`，不计入上述 72 文件。【统计：脚本第 2 节输入及输出字段】

### 2.2 Forge 2.6.x 的实际补丁范围

| 比较 | tag / commit | 已核实的变更 |
|---|---|---|
| 2.5.7 → 2.6.0 | `2.6.0-forge-mc1.20.1` / `c92ad1d` | 粒子目录 12 文件，181 增/29 删；包含 `e2919ad` 粒子修正，涉及出生位置/FOV 映射、世界加速度及当前 FOV 尺寸补偿 |
| 2.6.0 → 2.6.1 | `2.6.1-forge-mc1.20.1` / `3c4eb6e` | 粒子目录无差异；GPU `MeshIntegerAttributes` 和版本信息变更 |
| 2.6.1 → 2.6.2 | `2.6.2-forge-mc1.20.1` / `a02b9d5` | 粒子目录无差异；静态 mesh cache/attributes、access transformer 和版本信息变更 |

【Git 证据：对应 tag 间 `git log`、`git diff --stat`；inventory.tags 保存提交与粒子差异。】因此不能把 2.6.1/2.6.2 版本号理解为“新增完整 SnowStorm 组件支持”。早期相关记录还有 `1565971` 粒子 API 扩展、`1242fce` 两种备选 type、`9ecab41` 双手粒子；`74bb4dd` 的提交描述本身带疑问措辞，不能当已验证状态隔离修复。补丁名称只用于导航，结论以固定提交源码为准。

## 3. 格式与运行时逐项对照

### 3.1 顶层、材质、路径与 MoLang

| 项目 | SBM 2.6.2 实际行为 | 对原生 Bedrock 资源的判断 |
|---|---|---|
| `format_version` | parse 只取 `particle_effect`，未验证版本；读取 description/components/curves/events | 能被 SBM 解析不能证明符合该版本 schema。【源码：S/data/ParticleEffectDeserializer.java:28–49；D1】 |
| identifier / 加载目录 | 扫描 `assets/<namespace>/particle_definitions/**/*.json`；文件名去 `.json` 形成 cache key，另建 description identifier 索引，查询优先文件 key | Bedrock RP 使用其粒子目录与 identifier 契约；需整理路径和命名冲突，不能照搬 Java 目录。【源码：S/resource/ParticleDefinitionLoader.java:57–98；D1、D2】 |
| 未知组件 | 注册表查不到返回 null，解析器静默跳过 | 成功加载可能已丢行为；标准同名也须核执行语义。【源码：S/data/ParticleComponentRegistry.java:102–105；ParticleEffectDeserializer.java:78–86】 |
| 材质 | 识别 opaque/alpha/add/energy_swirl/emissive，其余回落 blend；局部 alpha 与 blend 均选 Java entityTranslucent | `energy_swirl` 是此 Java 映射，原生等价材质未核实；相同名称不保证混合/深度一致。【源码：S/data/ParticleEffectDeserializer.java:52–72；S/render/ParticleRenderer.java:92–100】 |
| 纹理 | `namespace:path` 自动转换成 `namespace:textures/path.png`，无 namespace 用 minecraft | 默认 `tacz:particle/*_strip` 需转换为 RP 实际纹理路径；图像内容可作为复用候选，路径不可原样假定。【源码：S/data/ParticleJsonUtils.java:134–154；D2】 |
| 单位 | 世界桥接把 blocks/s 除 20，寿命秒乘 20；旋转转弧度用于 Java 绘制 | 与官方 blocks/秒/度的资源约定接近，但离散 tick 与超短寿命可产生差异。【源码：S/world/SnowStormParticle.java:92–105、185–215；D2】 |
| 基础变量 | 绑定 emitter 与 particle 各 age/lifetime/random_1…4，共 12；emitter random 使用 `nextInt()`，particle random 使用 `nextFloat()` | 不能笼统称标准随机数语义全部一致；默认两定义只用 particle random。【源码：S/runtime/ParticleMolangEnvironment.java:27–67；ParticleEmitterInstance.java:46–49、170–181；统计：inventory.resources】 |
| query | 基础 MolangContext 注册 `query.anim_time`；粒子环境用无实体的基础 context | 动画存在实体 query 类型不表示粒子已绑定实体。默认定义 query 使用为 0；第三方 query 全覆盖未找到。【源码：B/v1/molang/runtime/MolangContext.java:58–60；S/runtime/ParticleMolangEnvironment.java:20–24】 |
| 自定义变量 | `setVariable` 保存 override，在 bindEmitterContext 写共享 storage | 原生无需复制 Java 引擎；应传入同名参数并确认作用域。当前 campfire 已有标量 map 路线，完整枪口参数集未测。【源码：S/runtime/ParticleEmitterInstance.java:154–165、413–415；本项目 CampfireTrail.cpp:65–72、138–142】 |

### 3.2 全部 29 个注册项

下表 ID 除注明外省略 `minecraft:`；组件文件路径相对 `S/data/component/`。官方名称/字段以 D1 和各专页为参照；源码列是 SBM 支持范围的直接证据。默认使用列的“火/烟”分别指两份默认定义。**注册数量 29 = 28 个 minecraft 名称 + 1 个 sbm 扩展；其中 kill-plane 名称与官方不一致，不能说有 28 个完整标准实现。**

| # / 注册行 | 组件 | SBM 已读字段/执行范围及缺口 | 默认使用 / 依据 |
|---|---|---|---|
| 1 / 30 | emitter_rate_instant | num_particles 表达式，每周期一次，强转 int 后发射 | 火、烟；rate/EmitterRateInstant.java:26–52 |
| 2 / 31 | emitter_rate_steady | spawn_rate、max_particles 表达式，按时间累积 | 无；rate/EmitterRateSteady.java:26–64 |
| 3 / 32 | emitter_rate_manual | max_particles；需调用 emitManual，非自动发射 | 无；rate/EmitterRateManual.java:16–23；S/runtime/ParticleEmitterInstance.java:213–225 |
| 4 / 35 | emitter_lifetime_looping | active_time、sleep_time 表达式，周期状态 | 无；lifetime/EmitterLifetimeLooping.java:34–94 |
| 5 / 36 | emitter_lifetime_once | active_time 表达式，到期停止发射器 | 火、烟；lifetime/EmitterLifetimeOnce.java:26–63 |
| 6 / 37 | emitter_lifetime_expression | activation_expression、expiration_expression | 无；lifetime/EmitterLifetimeExpression.java:35–80 |
| 7 / 40 | emitter_initialization | creation_expression、per_update_expression；实例构造阶段执行 creation | 无；EmitterInitialization.java:25–52；S/runtime/ParticleEmitterInstance.java:90–102、130–143 |
| 8 / 44 | emitter_local_space | position/rotation/velocity 布尔值，设置局部标志 | 无；EmitterLocalSpace.java:17–29；S/runtime/ParticleEmitterInstance.java:258–324 |
| 9 / 46 | **sbm:fp_emitter_local_space** | position/rotation/velocity/to_world；rotation 受 position 门控；Java 第一人称分流扩展 | **火、烟**；FPEmitterLocalSpace.java:8–26；无官方同名组件【D1】 |
| 10 / 50 | emitter_shape_point | offset 与方向；零方向回落随机方向 | 火；shape/EmitterShape.java:37–64、106–113；EmitterShapePoint.java:10–16 |
| 11 / 51 | emitter_shape_sphere | offset/radius/surface_only/方向 | 烟；shape/EmitterShape.java:114–116；EmitterShapeSphere.java:13–24 |
| 12 / 52 | emitter_shape_box | offset/half_dimensions/surface_only/方向 | 无；shape/EmitterShape.java:117–119；EmitterShapeBox.java:14–36 |
| 13 / 53 | emitter_shape_disc | radius、法线枚举、surface_only；数组法线只标 CUSTOM，不保存向量，采样回落 Y | 无；shape/EmitterShape.java:93–104、120–123；EmitterShapeDisc.java:13–28；官方数组法线见 D1 |
| 14 / 54 | emitter_shape_entity_aabb | **固定 1×1×1 采样**；未读取实体 AABB，surfaceOnly 未参与采样 | 无；shape/EmitterShapeEntityAABB.java:13–19；官方实体包围盒含义见 D1 |
| 15 / 57 | emitter_lifetime_events | creation/expiration/timeline/travel_distance/looping travel；依赖 EventContext | 无；EmitterLifetimeEvents.java:81–168；第一人称缺上下文见 3.4 |
| 16 / 61 | particle_appearance_billboard | size、11 种 facing 枚举、UV/flipbook；**未解析 direction 对象，部分枚举未完整执行** | 火、烟；ParticleAppearanceBillboard.java:79–177；S/world/SnowStormParticle.java:403–475；D3 |
| 17 / 63 | particle_appearance_tinting | RGB(A) 表达式数组、hex、gradient/interpolant，额外接受 r/g/b/a 对象 | 火、烟；tinting/ParticleTintingFactory.java:24–113；颜色顺序见 3.3 / D4 |
| 18 / 64 | particle_appearance_lighting | marker：存在时用环境光，缺省全亮 | 烟；ParticleAppearanceLighting.java:6–15；S/render/ParticleRenderer.java:71–73；D5 |
| 19 / 68 | particle_motion_dynamic | 线加速度/阻力、自旋加速度/阻力；组件 update 使用固定 1/20 秒 | 烟；motion/ParticleMotionDynamic.java:32–68；可变 dt 偏差需单独验证 |
| 20 / 69 | particle_motion_parametric | relative_position、direction、rotation 均解析；**direction 未用于 applyLegacy** | 无；motion/ParticleMotionParametric.java:32–56；世界位置还被 SnowStormParticle.java:192–213 保存/恢复，原生语义等价未证 |
| 21 / 70 | particle_motion_collision | enabled 表达式，其余 drag/restitution/radius/expire/events；events 只接受数组；enabled=false 被通用 MoLang 解析回落为1，未按 false 关闭；实际碰撞在世界 Java 包围盒桥接 | 无；motion/ParticleMotionCollision.java:35–57；S/data/ParticleJsonUtils.java:25–40；S/world/SnowStormParticle.java:117–138、254–306；D6 |
| 22 / 73 | particle_lifetime_expression | max_lifetime 初始求值、expiration_expression 更新 | 火、烟；ParticleLifetimeExpression.java:28–46 |
| 23 / 75 | **particle_lifetime_kill_plane** | 4 常数平面参数，出生记录侧别，跨侧死亡；**官方 ID 是 particle_kill_plane** | 无；ParticleLifetimeKillPlane.java:21–42；D7；未知官方名称在此注册表会被跳过 |
| 24 / 77 | particle_lifetime_events | creation/expiration/timeline，依赖发射器 EventContext；传入发射器位置上下文 | 无；ParticleLifetimeEvents.java:51–89；不是完整逐粒子位置继承证明 |
| 25 / 81 | particle_expire_if_in_blocks | 方块 ID 数组，世界包装层读取所在方块 | 无；ParticleExpireIfInBlocks.java:25–38；S/world/SnowStormParticle.java:143–145、222–225 |
| 26 / 83 | particle_expire_if_not_in_blocks | 方块 ID 数组，世界包装层读取所在方块 | 无；ParticleExpireIfNotInBlocks.java:25–38；同上 |
| 27 / 87 | particle_initial_speed | **仅标量表达式**，由 shape 计算方向；未找到官方三轴数组实现 | 烟；ParticleInitialSpeed.java:23–35；D8 |
| 28 / 89 | particle_initial_spin | rotation、rotation_rate 表达式，角度制 | 火、烟；ParticleInitialSpin.java:20–31 |
| 29 / 91 | particle_initialization | per_render_expression 和 per_update_expression 均解析，但**两者都在 update 执行** | 无；ParticleInitialization.java:28–46；不是逐 render 时序实现 |

此外，官方列出的 `minecraft:emitter_shape_custom` 在此注册表**未找到**；不能因 point 支持表达式就称该 ID 已支持。【源码：S/data/ParticleComponentRegistry.java:28–92；官方 D1】

### 3.3 billboard、色彩、曲线的隐藏差别

billboard 的枚举数不等于实现数。局部 `BillboardHelper` 把 rotate_xyz/lookat_xyz 合并，emitter_transform 三类落到 default；世界 `applyFacingMode` 的 direction_x/y/z 是固定轴，emitter_transform 也回落相机旋转。官方 direction 子对象的 custom_direction、min_speed_threshold 未在 SBM billboard 解析器找到消费。默认两定义只使用 rotate_xyz，因此不能拿默认效果证明这些分支。【源码：S/render/BillboardHelper.java:142–213；S/world/SnowStormParticle.java:403–475；S/data/component/ParticleAppearanceBillboard.java:98–116；D3】

普通 UV 表达式还受更新门控：`requireUpdate()` 只看 flipbook 或动态 size，size 为常量时仅 UV 使用 age 的定义不一定持续更新。默认火光的 size 含变量，所以未落入这个特定条件。【源码：S/data/component/ParticleAppearanceBillboard.java:28–30、43–76、99–101；P/assets/tacz/particle_definitions/muzzle_flash.particle.json:19–25；推断：第三方动态 UV 兼容风险】

**颜色不能误判为确定不兼容。** SBM 明确按 `#AARRGGBB` 解码；官方旧 Tinting 专页也这样写，但官方新版 examples 总表及 Tinting 页写 `#RRGGBBAA`，存在文档冲突。默认烟第一节点 `#808C8C8C` 在 SBM 下是 alpha=128/255、RGB=140/255。保留此证据，不仅凭总表换色；如以后需消除歧义，可评估改成明确 RGBA 数组，再由目标引擎读回与外观核验。本轮未改资源。【源码：S/data/ParticleJsonUtils.java:95–120；P/assets/tacz/particle_definitions/muzzle_flash_smoke.particle.json:48；官方 D1、D4、D4b；推断】

曲线支持四种名称 linear/bezier/catmull_rom/bezier_chain；input 与 horizontal_range 编译 MoLang，nodes/value/slope 却按 Float 解析，不能声称节点支持任意 MoLang。官方节点的 left_value/right_value/left_slope/right_slope 未在解析器找到；SBM bezier 使用任意数量控制点的算法，官方描述为四节点，超出四点的行为不能视为相同。求值器对 input/range clamp 到 0…1；曲线主要在 bindEmitterContext 求值，`updateSingleParticle` 只绑粒子状态，未逐粒子重算全部 curves。官方要求逐粒子逐渲染帧求值，SBM 的粒子 age 输入和曲线变量键的 `variable.` 前缀处理仍需专项验证，不能列为完整兼容。默认两定义无 curves，gradient 不计作 curves。【源码：S/data/curve/ParticleCurve.java:44–111；S/runtime/CurveEvaluator.java:19–59；S/runtime/ParticleEmitterInstance.java:154–165、242–249；官方 D9；推断】

### 3.4 事件与共享环境边界

| 范围 | 已核实实现 | 缺口及结论 |
|---|---|---|
| 节点解析 | particle_effect、sound_effect、sequence、randomize、log、expression | 有解析器不等于每个入口都有上下文。【源码：S/data/ParticleEffectDeserializer.java:128–160】 |
| 子粒子 type | type 被保存；执行时始终调用 WorldEmitterManager.addEmitter | emitter_bound / particle / particle_with_velocity 的不同语义未执行，手动单粒、绑定、速度继承不可认定支持。【源码：同上；S/runtime/EventExecutor.java:96–115；D10】 |
| pre_effect_expression | 在父 ctx.molang 求值，再创建独立子发射器 | 官方要求在目标事件发射器执行且无触发方 MoLang 数据；此实现执行环境不同，没看到赋值向子环境传递。【源码：S/runtime/EventExecutor.java:99–115；S/world/WorldEmitterManager.java:59–64；D10；推断】 |
| randomize | 一条分支的多个 action 被拆成多个同权 WeightedEntry | 官方分支含多个 action 时可能变为择一执行；不是完整分支原子语义。【源码：S/data/ParticleEffectDeserializer.java:182–193；EventExecutor.java:74–93；D10；推断】 |
| 第一人称 | addEmitter 建实例并设置世界分流 callback | 未设置 EventContext；事件组件直接检查 ctx==null 返回，不能称第一人称完整支持事件。【源码：S/firstperson/FirstPersonParticleSystem.java:67–79；S/data/component/EmitterLifetimeEvents.java:81–83；ParticleLifetimeEvents.java:77–82】 |
| 世界 | 每发射器独立 MoLang，设置 EventContext，20Hz tick 更新位置 | 有世界上下文和 Java 粒子引擎，不代表原生 Bedrock 事件行为/寿命完全相同。【源码：S/world/WorldEmitterManager.java:53–87、111–138】 |
| 变量隔离 | 第一人称共享环境；override 在 bindEmitterContext 写回 | 活跃 tick 会绑定，但 removed/sleeping 分支直接 updateParticles，世界粒子更新入口也只 bindParticle；不能照注释声称任何阶段均完全隔离。【源码：S/runtime/ParticleEmitterInstance.java:110–127、154–165、242–249；S/world/SnowStormParticle.java:187–194；推断】 |

碰撞不是 Bedrock native 的替代证明：SBM 世界粒子调用 Java `Entity.collideBoundingBox`、反弹与接触删除；局部系统没有同一世界碰撞路径。现有 Bedrock campfire 添加 collision 后定义未 append、移除后恢复的实测只定位到“碰撞相关”，尚未证明根因或 API 永久不支持。默认 TACZ 枪烟不含 collision，也不能用它解决 campfire 碰撞问题。【源码：S/world/SnowStormParticle.java:117–138、254–306；既有实测记录：CAMPFIRE-NAMED-0.4.22c.md:28–48、58–80；CAMPFIRE-TRAIL-0.4.22.md；统计：两默认资源】

SBM Wiki 固定树 `671d614d1360b347c9fd3719d2aa2aee9bc52116` 的 [docs/particle/definition.md](https://github.com/MCModderAnchor/SimpleBedrockModel-Wiki/blob/671d614d1360b347c9fd3719d2aa2aee9bc52116/docs/particle/definition.md) 使用 `minecraft:emitter_first_person_local_space`，源码实际注册 `sbm:fp_emitter_local_space`；Wiki 的 entity AABB 描述也比实际固定盒采样更完整。**Wiki 只能作入口，冲突时记录源码行为。**【文档：SBM Wiki 上述文件；源码：S/data/ParticleComponentRegistry.java:44–47；S/data/component/shape/EmitterShapeEntityAABB.java:13–19】

## 4. TACZ Java 数据流：加载、开火、定位、参数与回收

### 4.1 资源进入与配置选择

`GunPackLoader` 把游戏目录 `tacz` 下的包作为 PathPackResources 聚合，默认包可从模组导出；`CommonRegistry` 将其加入 repository。SBM 的 resource reload 再从 ResourceManager 全 namespace 扫描 particle_definitions，建立文件与 identifier 双索引。display 则由 `ClientAssetsManager` 注册 `display/guns` 加载器，并注册动画粒子 serializer。这解释枪包自带定义的 Java 可达路径，**不是 Bedrock 在运行时注册任意 JSON 的证据**。【源码：J/resource/GunPackLoader.java:65–96、108–133；J/init/CommonRegistry.java:48；J/client/resource/ClientAssetsManager.java:59–70、98–112；S/resource/ParticleDefinitionLoader.java:57–98】

`GunDisplay.muzzle_flash` → `GunDisplayInstance` 保存配置；旧 default 且 texture=null 才清空，renew 不要求旧 texture。`resolveShot` 在无 display/无 muzzle/非 renew 时返回 null。故旧 Bedrock loader“只取 texture”不足以实现 renew，即使枪包仍留了旧 texture 也会呈现旧效果。【源码：J/client/resource/pojo/display/gun/GunDisplay.java:98；J/client/resource/GunDisplayInstance.java:674–678、875–876；J/client/particle/MuzzleParticleManager.java:77–85；本项目 src/pack/MuzzleAssets.cpp:5–12、GunPackParser.cpp:458–462】

| display 字段 | 默认 / 实际作用 | 源码 |
|---|---|---|
| type / texture | default 是旧 quad，renew 是新粒子；旧 texture 默认 null | J/client/resource/pojo/display/gun/MuzzleFlash.java:11–34 |
| scale | 1；枪焰倍率与烟雾门控参数参与解析，实际烟大小另用 smoke_size | 同上:36–37；MuzzleParticleManager.java:88–110、420–440 |
| first_person_flash / smoke | 分别 tacz:muzzle_flash / tacz:muzzle_flash_smoke；显式 null 不创建对应层 | MuzzleFlash.java:18–55；MuzzleParticleManager.java:270–280 |
| third_person_flash / smoke | 同上默认，但可分别覆盖/null | MuzzleFlash.java:23–25、57–69；ThirdPersonMuzzleParticleManager.java:99–109、124–127 |
| flash_light_level | 15，getter clamp 0…15；只提亮第一人称枪模型 | MuzzleFlash.java:39–41、138–140；MuzzleParticleManager.java:202–215 |
| initial_speed_scale | 1，非有限回落 1；与配件 smoke_speed_scale 相乘 | MuzzleFlash.java:75–76、174–176；MuzzleParticleManager.java:106–108 |
| smoke_particle_count | 0 哨兵：JSON 默认 15；非有限回落 0 | MuzzleFlash.java:82–83、181–182；MuzzleParticleManager.java:142–171 |
| smoke_scale | 0 哨兵：JSON 默认 1；正有限值才使用，与火光 scale 解耦 | MuzzleFlash.java:89–90、188–189；MuzzleParticleManager.java:96–108 |
| smoke_direction / smoke_spread | legacy 向量（最多四路），单位方向加随机扰动；缺省 spread .35 | MuzzleFlash.java:100–120；J/resource/pojo/data/SmokeDirectionData.java:20–27、111–137 |
| smoke_directions / smoke_spread_angle | 新角度格式优先于 legacy；默认圆锥半角 20° | MuzzleFlash.java:104–112、209–211；SmokeDirectionData.java:36–43、68–94 |

配件处理：装配枪口优先，否则内置枪口；枪械专属 AttachmentData 优先，否则公共配件。`flash_hider`、`smoke_hider`、`smoke_speed_scale`、`smoke_count_scale` 为倍率，方向是覆盖。计数/烟大小的 0 哨兵在倍率不为 1 时先替换为 15/1 再乘，避免配件倍率被哨兵吞掉。带 silence 但没明确 flash_hider 的配件隐藏火焰，保留烟；方向优先配件，配件无合法方向才用枪。参数写入之前把配置方向 XY 翻转，抵消 Java 模型渲染的 Z 轴 180° 变换；Bedrock 不应不查自身坐标链就照搬此翻转。【源码：J/client/particle/MuzzleParticleManager.java:86–138、167–171、498–544；J/resource/pojo/data/attachment/AttachmentData.java:27–91、105–156；推断】

### 4.2 事件与两个视角

| 步骤 | 实际路径与时序 | 证据 |
|---|---|---|
| 本机开火 | LocalPlayerShoot 发 CLIENT GunFireEvent | J/client/gameplay/LocalPlayerShoot.java:321 |
| 服务端通知 | 周期任务中 post SERVER GunFireEvent，未取消后、扣弹前向 tracking entity 广播 ServerMessageGunFire；不是逐个粒子状态同步 | J/item/ModernKineticGunScriptAPI.java:171–177；J/network/NetworkHandler.java:183–185 |
| 远端接收 | 包读取实体/物品并 post 客户端事件 | J/network/message/event/ServerMessageGunFire.java:46–53 |
| 客户端分派 | 所有射手进入第三人称管理器；本机继续进入第一人称及旧火光入口 | J/client/event/FirstPersonRenderGunEvent.java:95–119 |
| 第一人称入队 | 仅第一人称视角，将 renew 参数排入主手 pending | J/client/particle/MuzzleParticleManager.java:177–198 |
| 第一人称消费 | 渲染时去掉 pending，骨骼完整祖先链求 muzzleBone，设置 emitter 局部与世界矩阵，再 tick(0) 触发 instant | 同上:250–335；J/client/renderer/item/GunItemRendererWrapper.java:186–195、252 |
| 第一人称绘制 | 在模板/模型窗口内渲染局部粒子；base pose 在模型入口捕获；手与世界 FOV 分别处理 | GunItemRendererWrapper.java:214–237、257、312–313；MuzzleParticleManager.java:344–383 |
| 第三人称排队 | 本机第一人称时不排自己的第三人称请求；其他射手排队；WeakHashMap 每实体保存最后请求，短时间多发可能覆盖 | J/client/particle/ThirdPersonMuzzleParticleManager.java:26–39、59–70；最后一项为源码推断 |
| 第三人称消费 | 枪口世界完整矩阵；烟一次消费，火光在 150ms 管理窗口创建/更新 followAnchor emitter | 同上:82–128、135–153；150ms **不是粒子寿命** |

枪口局部光持续窗口是 50ms，实际只调整当前第一人称枪模型的 packed block light：保留 sky light，环境≥12不改，否则不超过 min(12,环境+10)，还受配置亮度限制。**没有创建世界动态光源，不证明能照亮场景。**【源码：J/client/particle/MuzzleParticleManager.java:52、194–215；J/client/renderer/item/GunItemRendererWrapper.java:257】

### 4.3 坐标空间、参数写入与寿命

火光定义 `to_world=false`，留在第一人称局部系统；烟 `to_world=true`，经世界分流投给 Java ParticleEngine，附加相机世界位置，velocity=true 时叠加相机速度。两者都 `position=true,rotation=false`，不能简单解释成“全部跟随枪口朝向”。TACZ 提供相对 base 的局部矩阵与经过 FOV 横向补偿的世界矩阵，SBM 再处理出生形状、速度、缩放及脱离/跟随逻辑。【源码：P 两定义:12；J/client/particle/MuzzleParticleManager.java:292–331、344–383；S/firstperson/FirstPersonParticleSystem.java:67–112；S/runtime/ParticleEmitterInstance.java:258–324】

| 注入变量 | 写入端 | 默认定义实际读取 |
|---|---|---|
| muzzle_scale | createFlashEmitter | 是，用于 billboard size |
| muzzle_speed | createFlashEmitter 和第三人称火光 | **否**；不能因注释存在就声称默认火光速度会变 |
| smoke_size / smoke_vel / smoke_count | createSmokeEmitter、第三人称 spawnEffect | 是，分别尺寸、速度与数量 |
| smoke_dir_n / smoke_spread / smoke_angle_mode | writeSmokeDirectionVariables | 是，选择 legacy/角度模式及圆锥散布 |
| smoke_dir0…3_x/y/z | 同上，每次四路全部写；未用槽位为 0 | 是，四路主方向 |
| smoke_u0…3_x/y/z、smoke_v0…3_x/y/z | 同上，构造每路正交基；未用槽位为 0 | 是，角度模式的锥面采样 |

【源码：J/client/particle/MuzzleParticleManager.java:395–440、455–495；ThirdPersonMuzzleParticleManager.java:105–106、149–153；统计：inventory.resources.variables。】默认资源共读取 49 个不同变量：6 个粒子标准状态 +43 个自定义；43 = muzzle_scale 1 + smoke 控制 6 +四路 dir/u/v 三轴 36。`muzzle_speed` 是额外写入但默认未用的第 44 个自定义名称；MuzzleFlash.java 注释中的 `muzzle_particle_count` **未找到实际赋值**，不能计入注入集。

角度转换为 `(cos(out)cos(plane), cos(out)sin(plane), -sin(out))`，平面角范围 ±180°、外倾角 ±90°、圆锥半角 0…180°；多于四路截断，非法回落。数学公式可重写复现，但参数、发射器朝向与平台坐标变换必须一起核验。【源码：J/resource/pojo/data/SmokeDirectionData.java:36–94、111–137；推断：复用条件】

局部与世界的 tick 并不统一：第一人称 handler 用纳秒差计算 dt，世界 manager 固定 1/20 秒；部分运动组件自己固定 1/20 秒。停止发射器允许已有粒子自然死亡，discard 丢局部持有的粒子；已投世界粒子不随切视角的局部 discard 撤销。世界 manager 在世界失效/登出时清理发射器，不能据其列表数推断 ParticleEngine 的全部存活粒子数。【源码：B/v1/client/handler/FirstPersonRenderHandler.java:309–316；S/world/WorldEmitterManager.java:101–138；S/firstperson/FirstPersonParticleSystem.java:212–246、250–260；S/data/component/motion/ParticleMotionDynamic.java:32–35】

### 4.4 动画粒子：字段被解析不代表定位器已接通

TACZ 自己的 serializer 读取 effect、locator、pre_effect_script；动画通道按播放区间收集关键帧，renderer drain 后交给 `spawnAndBind`。但该方法只用 effect/locator 创建 emitter，之后所有 BoundEmitter 的矩阵都来自同一个 `getMuzzleFlashPosPath()`，没有读取所保存 locator 对应的其它骨骼；pre_effect_script 也未在这条消费链执行。缺 muzzle path 时该入口直接返回。**任意 locator、预脚本、actor 绑定的完整语义未实现于这条枪械消费链。**【源码：J/client/resource/serialize/ParticleEffectKeyframesSerializer.java:37–53；J/api/client/animation/ObjectAnimationParticleChannel.java:28–61；J/client/renderer/item/GunItemRendererWrapper.java:186–195；J/client/particle/MuzzleParticleManager.java:257–260、283–326；官方 D11】

SBM 自身新增的 locator 查询 API 与 TACZ 枪械的 muzzlePath 消费链是两层；不能用库里有 `getLocatorTransform` 证明 TACZ 已使用它。默认包未找到 particle_effects 动画通道，所以这个缺口不在默认两定义的覆盖范围。【源码：B/v1/common/model/BedrockModel.java:435–482；上述 TACZ 消费链；统计：inventory.default_pack_muzzle.animation_particle_channels 为空】

### 4.5 命中表面烟尘、近战、弹道与抛壳须分开

方块命中网络处理验证后调用 HitSurfaceParticleSpawner，同时处理弹孔；其烟尘是 Java 原生 ParticleOptions + `ParticleEngine.createParticle`，**不是查 SnowStorm definition**。基础碎屑使用方块状态或燃烧弹 LAVA；额外列表优先 gun display，否则 ammo display，可覆盖寿命/颜色/scale，并按命中法线/随机散布生成。配置含总开关、额外开关、默认距离 64；不能把原生粒子名字直接当 Bedrock 同名 ID。【源码：J/entity/EntityKineticBullet.java:504、521；J/client/particle/HitBlockEffectHandler.java:28–36；J/client/particle/HitSurfaceParticleSpawner.java:51–99、115–143、165–203、227–237；J/config/client/RenderConfig.java:58–65】

近战搜索找到正式命中 `ParticleTypes.DAMAGE_INDICATOR` 与 debug 可视化 `ParticleTypes.FLAME`；**未找到近战专属 SBM 粒子定义或独立近战 SnowStorm 生成链**。这不否认第三方包通过动画请求粒子，但不能把动画功能直接称近战粒子系统。【源码：J/item/ModernKineticGunItem.java:589；J/debug/GunMeleeDebug.java:34；统计：assets 全局 particle_effect 定义扫描；检索 J/ 的 particle_effects/粒子调用】

现有 Bedrock `AmmoVisualAssets` 处理弹药 display 的 Java 粒子选择，`ShellAssets` 处理模型弹壳；与 renew 枪口定义注册是独立资产契约。SBM SnowStorm 的存在不自动补齐弹道原生粒子映射或模型弹壳物理。【本项目：src/pack/AmmoVisualAssets.cpp:6–32；ShellAssets.cpp:6–13；MuzzleAssets.cpp:5–12；docs/AMMO-0.4.19.md、SHELL-0.4.16.md】

## 5. 默认资源与配置的可重跑统计

### 5.1 扫描范围与结果

粒子定义扫描覆盖 TACZ `src/main/resources/assets/tacz/**/*.json` 中含 `"particle_effect":` 的所有候选，不以目录名限制，以 JSON 顶层 particle_effect 对象计数。候选 2、严格解析成功 2、失败 0，均在默认包内；不包含用户包、jar 运行后资源覆盖或动态生成定义。【统计：inventory.particle_candidate_count、parse_failures、resources】

| 项目 | muzzle_flash.particle.json | muzzle_flash_smoke.particle.json |
|---|---|---|
| 路径 | P/assets/tacz/particle_definitions/ 同名文件 | 同左 |
| identifier | tacz:muzzle_flash | tacz:muzzle_flash_smoke |
| 材质 / 纹理 | energy_swirl / tacz:particle/flash_strip | particles_add / tacz:particle/smoke_strip |
| 组件数 / 引用变量数 | 8 / 4 | 11 / 48 |
| 发射 | instant 1；emitter active .2 秒 | instant `(count==0?15:count)*random(.25,1)`；active .06 秒 |
| 粒子寿命 | .02 秒 | random(.12,.25) 秒 |
| 形状 / 运动 | point；随机初始转角 ±60° | sphere offset Z=.12、radius=.12；speed 为 vel==0?6:vel*6；drag 1.5；随机自旋 |
| UV | 1152×64；14 个随机候选格，从 U=256 起，每格64 | 384×64，6格64×64；stretch_to_lifetime=true，不能只按 fps=6 推算持续时间 |
| 光 / 淡出 | 无 lighting，全亮；末段 alpha 到0 | 有 lighting，受环境光；尺寸随年龄增长，分段灰色/alpha 淡出 |
| 空间扩展 | sbm FP：position=true、rotation=false、velocity=false、to_world=false | position=true、rotation=false、velocity=true、to_world=true |
| curves / events / collision | 0 / 0 / 0 | 0 / 0 / 0 |

【源码资源：火光:7–31；烟:7–48；统计：inventory.resources、component_counts。】两者并集为 12 种组件，含 11 个 minecraft 名称与 1 个 sbm 名称；变量并集 49（重叠 particle_age/lifetime/random_1）；数学函数共 6 个 `math.acos/cos/floor/lerp/random/sin`，query 0。函数/变量计数是名称去重及“含该名称的定义数”，不是表达式调用次数。随机数取整由 SBM instant 组件强转 int；实际逐发粒子数不是固定 15。【统计：inventory.function_query_counts、variable_counts；源码：S/data/component/rate/EmitterRateInstant.java:45–52】

纹理无需猜测帧序：火光随机索引公式是 `floor(particle_random_1*14)*64+256`；烟的 max_frame=6 且按寿命拉伸。复用 PNG 内容前仍需检查目标路径、采样/alpha/发光结果及资源许可，本轮不复制 PNG。【源码资源：火光:21–25；烟:32–48；S/data/component/ParticleAppearanceBillboard.java:49–70；推断：目标验收条件】

### 5.2 默认 gun/display 与配件使用

补充扫描解析 display/guns、display/attachments、data/attachments、data/guns，以及含 particle_effects 的 JSON；仅为统计容忍注释/尾逗号，保留字符串内容；不是复刻 Gson 或本项目生产解析器。处理过宽松语法的路径共157，最终失败0，完整路径保存在机器附录。粒子定义本身仍用严格 JSON，两个统计的失败数分开记录。【统计：inventory.default_pack_muzzle】

| 统计项 | 数量 / 结果 |
|---|---|
| gun display 解析总数 | 70；M320、RPG7 两份无 muzzle_flash 对象，其余68份有对象 |
| 含 muzzle_flash 对象的 gun display | 68；全部 type=renew |
| scale / initial_speed_scale / smoke_scale | 各68 |
| 仍保留 texture | 67；这不表示运行 renew 时使用旧 quad 纹理 |
| smoke_particle_count | 39 |
| smoke_directions / smoke_spread_angle | 21 / 19；其余角度配置走默认半角 |
| 四个 first/third_person ID、flash_light_level、legacy smoke_direction | 这些68对象中未找到显式配置，使用类默认值 |
| 配件 display 的 muzzle_flash_offset / show_muzzle | 20 / 2 |
| 公共配件/枪械数据递归对象中命中的特效配置 | 16对象；flash_hider 10，smoke_directions 16，smoke_spread_angle 16 |
| smoke_hider / smoke_speed_scale / smoke_count_scale | 上述数据扫描中未找到；代码支持不代表默认包在用 |
| 动画 particle_effects 通道 | 未找到（0） |

【统计：inventory.default_pack_muzzle.field_counts、types、displays、attachment_field_counts、attachment_data_field_counts、animation_particle_channels；字段默认见 J/client/resource/pojo/display/gun/MuzzleFlash.java。】21 份方向配置的 gun display 文件名及行号、16 份配件数据的对象路径全部保存在附录，避免只给总数。示例 AK12 `ak12_display.json:26`、AK74M `ak74m_display.json:26`；配件 `muzzle_brake_cyclone_d2_data.json` 提供四路角度及15°散布。此处对象计数不是“装配后实际使用的配件数量”，也不涵盖动态脚本/用户包。

## 6. Bedrock 复用分档

“可直接复用”限定为素材内容或数学/数据语义；**完整定义原样注册为 0 个已证明样本**。分类是本次证据判断，不是未来工作授权。

| 对象 | 分类 | 可复用程度、条件与证据 |
|---|---|---|
| strip PNG 像素、UV格布局 | 可直接复用 | 内容可作为原生资源输入候选；需改 Java 路径并另核许可/采样，不包括 Java 材质。【P 两定义:8、21–25/32–42；D2】 |
| instant/once/寿命、shape point/sphere、spin、drag、size、flipbook、RGBA 渐变语义 | 可直接复用 | 标准字段与大部分表达式可保留，须移除扩展、补参数；默认效果涉及的11种标准组件有官方对应。【第3节组件表；D1、D3–D5、D8】 |
| 默认两份完整 particle JSON | 需改写 | sbm 组件、Java 纹理路径与火光 energy_swirl 均需适配；不能称“两份直接可注册”。【P 两定义:7–12；S/data/ParticleJsonUtils.java:134–154】 |
| 枪口配件倍率、零哨兵、四路角度采样 | 需改写 | 数据和数学可复现，需接本项目枪口配件索引与本地坐标；不要重复 Java XY 翻转。【J/client/particle/MuzzleParticleManager.java:86–171、455–544】 |
| 骨骼定位、已有呈现事件、资源 owner/generation | 可直接复用 | 本项目已有枪口姿态和生命周期基础可作为输入；不代表已接 native emitter。【src-client/client/render/GunRenderer.cpp:195–199、486–487；docs/MUZZLE-0.4.17.md:70–102】 |
| spawn 时标量参数 | 可直接复用 | campfire 已通过 MolangVariableMap 提交速度、寿命等，API/实测路线可借用；完整44个自定义名称、变量隔离与一发多 emitter 仍未验证。【CampfireTrail.cpp:29–32、65–72、120–143；CAMPFIRE-TRAIL-0.4.22.md】 |
| 枪口完整方向矩阵与动画 locator | 未核实 | 现有 named API 签名只有 effect/位置/map，未证明带完整锚点旋转、跟随/解绑；官方 actor locator 存在不等于当前自绘枪接入成功。【CampfireTrail.cpp:29；D11；J 链见4.4】 |
| 第一人称局部粒子、按手 pass 与 world 分流/FOV补偿 | 未核实 | SBM 有自定义管线；当前 Bedrock native 第一人称通道、裁剪、模型FOV衔接未取得等价实测。不能把普通 world spawn 当替代证明。【S/firstperson/FirstPersonParticleSystem.java:67–112、195–205；J MuzzleParticleManager.java:344–383】 |
| Java `energy_swirl`、RenderType、ParticleEngine、AABB碰撞代码 | 受平台限制 | 依赖 Java/Forge 渲染和世界对象，需要原生等价契约；不直接复用实现。【S/render/ParticleRenderer.java:92–100；S/world/SnowStormParticle.java:254–306】 |
| 普通/deferred/RTX 的 blend、深度、光照与发光 | 未核实 | 当前旧 quad 普通/deferred 与 RTX cutout 的验收不能外推 native renew；加法/半透明与动态场景光须分别验收。【docs/MUZZLE-0.4.17.md:104–117；ROADMAP阶段5】 |
| 目标版本 collision | 未核实 | campfire 有定义丢弃证据，但根因未定位；默认枪烟无碰撞，不能证明修复或永久不支持。【CAMPFIRE-NAMED-0.4.22c.md:28–48、58–80；第5节】 |
| 任意枪包定义的运行时注册/重载 | 未核实 | Java ResourceManager 已可达；本项目 ResourcePackManager.load 只证明读到字节，void spawn 也不保证定义进入 registry。【J GunPackLoader.java:95–133；CampfireTrail.cpp:75–115；CAMPFIRE-NAMED-0.4.22c.md:9–26】 |
| 第三人称/多人触发和管理窗口 | 需改写 | 需对接本项目同步与渲染使用方；不传每个粒子状态。未实现阶段7/8功能不能因文档提前视为完成。【J ThirdPersonMuzzleParticleManager.java:59–153；J/network/NetworkHandler.java:183–185；ROADMAP阶段7/8】 |
| 命中表面、弹道原生粒子名与近战原生粒子 | 需改写 | 是 Java ParticleOptions/registry 映射问题，不是 SBM JSON 转换；名字/参数/方块状态要单独建对应。【J HitSurfaceParticleSpawner.java:165–203；第4.5节】 |
| 场景动态光源 | 未核实 | Java renew 的枪模型 blockLight 不是场景灯；不得借此宣称 Bedrock deferred/RTX 已具备枪口场景光。【J MuzzleParticleManager.java:202–215；docs/LIGHT-0.4.18.md】 |

**判断：优先有复用价值的是资源数据与参数契约，主要未知是注册、第一人称通道和目标后端行为。** 这是源码与既有实测边界的推断；没有必要为复用标准资源而照搬 Java 的 MoLang 引擎、组件调度器和 ParticleEngine 桥接，也没有证据证明仅调用当前位置 named API 就能完整复现 renew。

## 7. 待决定事项与未核实清单

当前决定只有“继续暂缓”。后续若用户恢复粒子工作，再选择适用范围：默认两定义的资源适配，还是任意第三方 SnowStorm 格式兼容；先世界烟还是包含第一人称火光；是否保留当前 RTX cutout；是否纳入阶段7/8配件与多人。本文不估工期，不自动增加 hook 或实施范围。【用户既有决定；推断：恢复时需要的产品边界】

未核实项：

1. 目标 Bedrock 26.60.x 对改写后的默认两定义的 native registry、MoLang 编译与实际 append；本轮未提交定义、未启动游戏。
2. 完整44个自定义注入名的作用域、跨 emitter/世界/资源重载隔离；campfire 仅证明已有标量通路，不覆盖完整枪口集合。
3. 原生第一人称按手局部通道、完整枪口矩阵/锚点朝向、camera velocity、脱离到世界及 FOV/遮挡的一致实现。
4. 默认材质在普通/deferred/RTX 的等价混合、深度、环境光及自发光；粒子自发光与照亮场景是不同要求。
5. collision 定义丢弃根因、目标引擎事件/曲线实际表现、原生回收与负载上限；既有探针 lease/API 耗时不等于 native live/GPU 时间。
6. Java 自身曲线逐粒子求值与前缀、共享变量恢复、事件 type/随机分支、参数化方向、任意 locator 等缺口的运行影响；本轮未运行 Java 客户端。
7. 第三方包动态生成或运行后覆盖资源、跨 namespace 冲突、近战动画自定义粒子使用情况；未扫描用户包。

这些均不应被表述为“平台必定不支持”；“未找到”是固定输入和检索范围内的结果。现有 campfire、旧枪口 quad、弹道与弹壳保持原状。

## 8. 附录：统计脚本、复查方法与来源

脚本：[scripts/audit-sbm-snowstorm.py](../scripts/audit-sbm-snowstorm.py)。结果：[audit-sbm-2.6.2-inventory.json](audit-sbm-2.6.2-inventory.json)。只依赖 Python 标准库和 git；只读传入参考目录及 jar，唯一写入为指定 output。输出不包含 Java 源码，只包含路径、状态、字段元数据、资源散列、tag日志和统计。运行时请固定到本报告的 HEAD，不把别的提交结果当同一次审计。

```powershell
python scripts/audit-sbm-snowstorm.py `
  --sbm 'F:\MyProject\Minecraft\TaCZ-Bedrock\_reference\SimpleBedrockModel-2.6.2' `
  --old-sources 'F:\MyProject\Minecraft\TaCZ-Bedrock\_reference\TACZ-1.1.8\libs\simplebedrockmodel-2.2.2-forge+mc1.20.1-sources.jar' `
  --tacz 'F:\MyProject\Minecraft\TaCZ-Bedrock\_reference\TACZ-1.2.0' `
  --output docs/audit-sbm-2.6.2-inventory.json
```

预期概要：old particle=0、new particle=72、registered_components=29、definitions=2、variables=49、components_used=12、particle parse_failures=0。`default_pack_muzzle` 另保存68份配置、字段频数、157份宽松解析路径及失败列表。变量/函数用正则提取名称，不执行 MoLang、不验证控制流或引擎能力；配件递归对象统计不是实际装配次数。

版本复查使用 `git -C <sbm> diff --stat <oldtag> <newtag> -- src/main/java/com/github/mcmodderanchor/simplebedrockmodel/v1/particle`；补丁全范围用相同 tag 的不带路径 diff。脚本只匹配 `2.6.*-forge-*`，避免把 NeoForge tag 混入 Forge 时间线。旧 jar 只读 zip 内容对比；未将来源不明的解压文件当旧基准。

官方资料核对日期均为2026-11-07；stable 页面是滚动文档，不等于目标客户端精确构建的验收。以下为来源定位，正文 Dn 标记可直接对照；完整语义冲突以正文所列源码行为和“未核实”边界为准。

| 编号 | 官方文档 |
|---|---|
| D1 | [Particle document / 组件总表](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/examples/particlecomponents/particle_document?view=minecraft-bedrock-stable) |
| D2 | [Introduction to Particles / 单位与资源描述](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlesintroduction?view=minecraft-bedrock-stable) |
| D3 | [Particle Appearance Billboard](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_appearance_billboard?view=minecraft-bedrock-stable) |
| D4 | [Particle Appearance Tinting 专页：AARRGGBB](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_appearance_tinting?view=minecraft-bedrock-stable) |
| D4b | [Tinting examples 页：RRGGBBAA，存在文档冲突](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/examples/particlecomponents/particle_appearance_tinting?view=minecraft-bedrock-stable) |
| D5 | [Particle Appearance Lighting](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_appearance_lighting?view=minecraft-bedrock-stable) |
| D6 | [Particle Motion Collision](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_motion_collision?view=minecraft-bedrock-stable) |
| D7 | [Particle Lifetime Kill-Plane：实际键 particle_kill_plane](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_lifetime_kill-plane?view=minecraft-bedrock-stable) |
| D8 | [Particle Initial Speed：标量与三轴写法](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_initial_speed?view=minecraft-bedrock-stable) |
| D9 | [Curves in Particle Effects](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecurves?view=minecraft-bedrock-stable) |
| D10 | [Particle Effect Events](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particleeffectevents?view=minecraft-bedrock-stable) |
| D11 | [Actor Animation：particle_effects / locator / pre_effect_script](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/visualreference/actor_animation.v1.8.0?view=minecraft-bedrock-stable) |

本项目相关记录：[TACZ 1.2.0 审计第8节](TACZ-1.2.0-AUDIT.md)、[旧枪口实现](MUZZLE-0.4.17.md)、[campfire 正式尾迹](CAMPFIRE-TRAIL-0.4.22.md)、[named/collision 隔离记录](CAMPFIRE-NAMED-0.4.22c.md)、[粒子接入调查](PARTICLE-INTEGRATION-PLAN.md)。本报告补充 SBM 内部实现证据，不将既有局部探针或旧效果验收升级为完整 SnowStorm 验收。

交付检查：统计脚本重复运行的输出逐字节相同；检查了注释/尾逗号处理不会破坏 URL、转义引号及字符串内注释符；核对统计值、29行组件表、88处完整来源路径及起始行号、文内本地链接与上述官方链接；ROADMAP 相对基线只有“粒子后续（暂缓）”一行追加；四个提交文件均为 CRLF、UTF-8 无 BOM，`git diff --check` 通过。没有进行模组构建或 Java/Bedrock 游戏验证。
