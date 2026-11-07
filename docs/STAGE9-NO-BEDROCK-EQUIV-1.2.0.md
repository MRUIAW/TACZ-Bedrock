# TACZ 1.2.0：基岩版无对应与第三方 mod 依赖清单

**结论（2026-11-07）：阶段 9 收录 A 类 20 项、B 类 14 项核对记录，统一暂不实现。** 这是按平台边界拆分的清单，不是 34 个新增功能：A06 属于 NeoForge 日志边界，A17 多语言已有对应；B09 仅有 OptiFine 探测，B13/B14 未找到 Embeddium/Create 专用联动。A05/B12 是同一事件机制的提供方/使用方两个视角，不重复安排实现。所有状态仅表达以后如何处理，不改变已验收功能或既有搁置决定。

**以后最值得做**：B01/B02 的枪械—配件—弹药查询与工作台配方定位、A07 枪包筛选及图标、A15 生存制作的原生等价方案；随后可评估 A01–A03 独立挑战系统和 B04 的原生手柄映射。A08–A10 镜片效果、A12 材质与 A18 粒子等目标接口和前置条件成熟后再说，不能把字段解析或普通夜视药水效果当作完整支持。

**建议永不实现的范围是 Java 基础设施的复刻**：Forge/NeoForge 加载器、Forge 事件总线二进制/Java API、Cloth Config/KubeJS/JEI Java API、OpenGL/Oculus/OptiFine/Accelerated Rendering/Sodium 接口，以及为 Bedrock 制作 Java 1.21.1 overlay 转换器。玩法需求可另用 Bedrock 原生机制或独立扩展满足；这不等于永远放弃查询、挑战、光学效果或第三人称动画。

## 1. 范围、基线与读法

| 对象 | 固定输入与证据 |
| --- | --- |
| 本项目 | 从 `dev@517a773` 建分支 `doc-stage9-120`；0.4.36，仅修改本文与 ROADMAP 阶段 9 |
| Java 1.1.8 | `_reference/TACZ-1.1.8`，`1.1.8-hotfix2`，`b482eff8c94a733ac8d0910193fca3893954027c` |
| Java 1.2.0 | `_reference/TACZ-1.2.0`，`1.2.0-forge-mc1.20.1`，`618c927fe4b1a41ddbbfd11dfcb8af638ac570f0` |
| 对照文档 | [1.2.0 审计第 3/6/8 节](TACZ-1.2.0-AUDIT.md)、[SBM 2.6.2 审计](SBM-2.6.2-SNOWSTORM-AUDIT.md)、[ROADMAP](ROADMAP.md) |
| 参考目录 | `F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/` 下两棵源码，只读；没有扫描用户 gunpacks、实例或存档 |

下文 `J/` = 1.2.0 的 `src/main/java/com/tacz/guns/`，`R/` = `src/main/resources/`，`P/` = `R/assets/tacz/custom/tacz_default_gun/`，`C` = `changelogs/changlog-1.2.0.md`；行号均对应固定提交。同一单元格后续裸文件名沿用最近的完整 Java 目录（例如 `ScopeVisionMode.java` 位于 `J/client/renderer/scope/`）。每行含实现依据，更新日志只导航。相对 1.1.8 的“沿用”表示本来就有，不能冒称 1.2.0 新增；“调整”包括实现、配置或依赖变化。

A 指 Java 平台/数据/渲染契约没有可直接照搬的 Bedrock 对应；B 指第三方 mod 存在时才有意义的联动及已核对的候选。交叉项以链接说明，不再新增另一套任务。Bedrock 有自身标签、配方、战利品与语言机制；不能简写成“Bedrock 完全没有这些功能”。目标 LL API 能否接通，若无实测或契约证据则记未核实。

## 2. A 类：平台边界与原生替代（20 项）

| ID / 项目 | 相对 1.1.8 / Java 实现及依据 | 功能 | Bedrock 边界 / 现状或等价物 | 与现有条目的关系 / 建议处理 |
| --- | --- | --- | --- | --- |
| A01 进度路线树 | **新增**；`P/data/tacz/advancements/` 共 23 个 JSON；`root.json:1–22`、`range_time.json:1–32`；C:86 | 制造、收藏、改装、射击的父子进度、toast 与聊天公告 | 未找到本项目可注册 Java advancement 树/判据/奖励的对应系统；平台账号成就不等同于可加载枪包进度树 | [原审计第 8 节](TACZ-1.2.0-AUDIT.md#8-新子系统与平台边界)；**独立扩展**，可设计模组自己的挑战 UI/持久化，不接管平台成就 |
| A02 标靶命中挑战及距离触发器 | **新增**；`J/advancement/TargetHitTrigger.java:10–42`；`J/block/TargetBlock.java:135`、`J/entity/TargetMinecart.java:72`；`P/data/tacz/advancements/target_hit.json:17–24` | `tacz:target_hit` 对命中距离作范围判定，默认挑战要求至少 128 格 | 无 Java CriteriaTriggers；TACZ 自有标靶/矿车与 Bedrock 原版标靶不是同一类型，挑战计数亦未实现 | 依赖 A01；第四节 [原版 onProjectileHit 搁置项](ROADMAP.md#四搁置中的工作)只覆盖红石/钟回调，**不重复开工**；以后可独立事件计数 |
| A03 改装进度触发器 | **新增**；`J/advancement/GunRefitTrigger.java:13–34`；`J/network/message/ClientMessageRefitGun.java:66`、`ClientMessageInstallVirtualAttachment.java:70`、`ClientMessageSetAttachmentVariant.java:85`、`ClientMessageSetSlotAdapter.java:98`、`ClientMessageUnloadAttachment.java:55` | 改装前后 ItemStack 不相同才触发 `tacz:gun_refit` | 缺进度框架；虚拟配件、adapter、变体等操作也有阶段 7 前置 | [阶段 7 配件与改装](ROADMAP.md#阶段-7后续里程碑-)完成后，作为 A01 的**独立扩展**，不把改装本体移交阶段 9 |
| A04 Forge 配置注册、分端与同步契约 | **沿用并加配置**；`J/GunMod.java:33–35`；`J/config/CommonConfig.java:9–16`；`J/config/common/AmmoConfig.java:29–74` | COMMON/SERVER/CLIENT 配置与 ForgeConfigSpec 持久化；GUI 另见 B03 | Bedrock/LL 不消费 Forge TOML/spec 生命周期；本项目尚无 Java 对应整套配置系统，不能把三个射击校验开关原样照搬 | [阶段 7 `/tacz config`](ROADMAP.md#阶段-7后续里程碑-)已覆盖相应命令；**用本项目配置机制替代**，其余可选设置等需求明确 |
| A05 Forge 事件总线及跨 mod Java API | **调整，新增 FirePost**；`J/api/event/common/GunFireEvent.java:12–26`、`GunFirePostEvent.java:11–21`；`J/item/ModernKineticGunScriptAPI.java:212`；API 消费方见 B12 | 暴露可取消前置及成功后事件、物品/资源查询等给扩展 | `MinecraftForge.EVENT_BUS`、Java Event/ItemStack/LogicalSide ABI 无对应；本体内部结算并不要求别的 mod 存在 | [原审计第 6 节](TACZ-1.2.0-AUDIT.md#6-lua状态机计时与事件)、阶段 7/8 动作通知；**不实现 Forge API 兼容层**，有需求另定义 LL/C++ 扩展 API |
| A06 版本 overlay 与 `/tacz convert universal`（不适用） | **Forge 未找到**；C:1–18 明确属于 NeoForge 1.21.1；Forge `J/command/sub/ConvertCommand.java:15–23` 无 universal 子命令，`J/resource/PackConvertor.java:25,318–350` 仅旧包转换 | NeoForge 日志声明同包保留 1.20.1 主资源与 1.21.1 覆盖层并导出转换报告 | Java 版本资源/数据适配工具，无 Bedrock 玩法等价需求；没有以 Forge 源码验证 NeoForge 实现 | → [阶段 7 `/tacz convert` 不需要](ROADMAP.md#阶段-7后续里程碑-)；**不实现**，也不要求现有 loader 支持 NeoForge overlay |
| A07 创造筛选侧栏与 pack logo | **新增**；`J/client/resource/pojo/PackInfo.java:32–33,63–69`；`J/client/gui/components/CreativePackFilters.java:52–68,99–125,179–190` | 按 namespace 过滤当前页并使用枪包图标，缺图时回落物品图标 | 不是第三方 mod 功能；Bedrock 有创造目录，但 Java Screen/widget 注入无直接对应；本项目尚未实现页签 | → [阶段 7 创造模式物品分组/页签](ROADMAP.md#阶段-7后续里程碑-)；**原生目录或独立物品目录替代**，不重复立项 |
| A08 镜片畸变、色差、染色、暗角 | **新增**；`J/client/renderer/scope/ScopeLensRenderer.java:73–119,161–213,224–270`、`ScopeLensContour.java:35–41,65–94` | 镜片窗口边缘屏幕采样及轮廓后处理 | Java OpenGL FBO/stencil/ShaderInstance 不能移植到 Bedrock normal/deferred/RTX；可用场景捕获及镜片 mask 入口**未核实** | [原审计第 8 节镜片行](TACZ-1.2.0-AUDIT.md#8-新子系统与平台边界)已有风险入口，阶段 7 瞄具为前置；**等条件成熟** |
| A09 镜片夜视模式 | **新增**；`J/client/renderer/scope/ScopeVisionMode.java:4–10`；`ScopeLensRenderer.java:257–263` | 在镜片区域选择绿色/白色夜视并应用 gain/noise | 依赖 A08 的局部屏幕 shader；原生全屏夜视效果不是镜片限定的等价实现；当前无 | 同 A08 / 原审计第 8 节；**等条件成熟**，普通镜片回退需明确降级 |
| A10 白热、黑热、铁红热成像 | **新增**；`J/client/renderer/scope/ScopeThermalRenderer.java:77–115,118–206`；`ScopeVisionMode.java:8–13`；`J/util/ThermalImagingHelper.java:13–15` | 记录可见实体绘制构造热源 mask，再与场景深度和镜片合成 | 需要实体绘制数据、场景 depth、目标选择/tag 与后处理；本项目没有已验证捕获链，不能以描边或透视替代原遮挡语义 | 同 A08 / [原审计第 8 节](TACZ-1.2.0-AUDIT.md#8-新子系统与平台边界)；**等条件成熟**，不宣称 Bedrock 永远做不到 |
| A11 Java VBO / 静态与世界网格优化 | **新增/扩展**；`J/client/renderer/item/ExternalGunItemVboRenderer.java:30–84` 调 SBM `StaticMeshRenderer`；C:90；SBM 必需运行库见第 3.2 节 | 对第三人称、掉落物、展示枪走缓存/批量网格路径 | Java/GL/SBM mesh API 无法直搬；本项目已一次建网格+骨矩阵，不能用 Java 性能声明作为 Bedrock 收益证据；B07 是另一条可选加速联动 | → [阶段 1 渲染重做](ROADMAP.md#阶段-1里程碑-1ak47-单枪可玩)与[阶段 7 世界外观](ROADMAP.md#阶段-7后续里程碑-)；**原生优化替代**，不复制 Java VBO 接口 |
| A12 Java PBR 贴图与光影材质路径 | **资源补充**；C:95；`P/assets/tacz/textures/gun/uv/ak12_s.png`、`P/assets/tacz/textures/attachment/uv/scope_xm157_s.png`；Oculus 接点见 B08 | 提供 Java `_n/_s` 等材质资源供光影生态消费 | 找到素材不等于 TACZ 有独立 PBR 渲染器（专用解析器**未找到**）；Bedrock MERS/材质注册与三个后端不同，通道语义不能按文件名直接套用 | → [阶段 5 每弹孔/枪口 PBR self-emission](ROADMAP.md#阶段-5效果-)仅覆盖该局部需求；枪身材质另**等条件成熟**，见[原审计第 8 节](TACZ-1.2.0-AUDIT.md#8-新子系统与平台边界) |
| A13 Java LOD 模型选择与渲染 | **已有 LOD、补资源/加载优化**；`J/client/resource/GunDisplayInstance.java:172–190,489–511,739–773`；`J/client/renderer/block/DisplayGunMeshGroup.java:179`；C:96 | 加载低细节资产并由外部/世界显示路径选择 | LOD 概念有原生替代可能，Java 模型缓存、SBM renderer 与选择时机不能直接复用；当前未证明已消费这些低细节资源 | → [阶段 7 第三人称与世界外观](ROADMAP.md#阶段-7后续里程碑-)；**原生等价物替代**，测量后再决定是否需要 |
| A14 Java/Forge registry tags 与 `#forge:*` | **调整方块列表等**；`J/config/common/AmmoConfig.java:10,44–54`；`J/config/util/AmmoBlockConfigRead.java:37–69`；`J/entity/EntityKineticBullet.java:91–93`、`J/init/ModDamageTypes.java:20` | 方块破坏/穿透、伤害分类、交互与热源白黑名单依赖可重载 registry tag | Bedrock **有标签**，但没有经验证可直接读入 Java `data/*/tags`、Forge namespace 合并及任意 registry 判定的等价桥；D1 核对了 Bedrock 自身格式 | [原审计第 4 节方块破坏](TACZ-1.2.0-AUDIT.md#4-机制逐项比较)；**显式 ID/本项目规则或原生标签替代**；`tacz_tags/attachments` 是 TACZ 自有 JSON 管理器（`J/resource/manager/AttachmentsTagManager.java:25–44,48–87`），其 adapter/配件用途仍属阶段 7，勿一并搁置 |
| A15 Java/Forge recipes 与自定义 serializer | **沿用并扩展**；`J/init/ModRecipe.java:18–24`、`J/crafting/GunSmithTableRecipe.java:60–61`；C:139–140；包内 `P/data/tacz/recipes/` | 读取枪械工作台配方及挂板染色/弹药库升级等特殊配方 | Bedrock 有配方与配方书（D2），但 Forge registry、Ingredient、NBT 枪 ID 产物和特殊 serializer 不是原生 JSON 等价；本项目尚无工作台 | → [阶段 7 枪械工作台](ROADMAP.md#阶段-7后续里程碑-)；**原生配方/自定义工作台替代**，不另排一个“Forge 配方移植”任务；进度与 tag 分别见 A01/A14 |
| A16 loot table 与 Forge 全局掉落注入 | **注入链及该奖励箱定义沿用**（两基线同路径无 diff）；`J/loot/LootTableInjectorModifier.java:19–50`、`J/init/ModLootModifiers.java:13–16`；`P/data/tacz/tacz_loot_injectors/spawn_bonus_chest_taurus943.json:2–15,25–36`；`R/data/tacz/loot_tables/blocks/` | 向指定原版表追加 Taurus 943 与弹药，并支持自定义方块掉落 | Bedrock 有 BP loot_tables（D3），却不消费 Forge IGlobalLootModifier/ForgeHooks 与 Java `set_nbt` 格式；指定 GunId/AmmoId 的物品生成仍需本项目桥接 | 自定义方块掉落衔接阶段 7；全局奖励箱注入尚无既有条目，**等条件成熟或独立扩展**，不覆盖用户世界资源 |
| A17 多语言与 Crowdin 工作流（非平台缺口） | **文本更新，工作流沿用**；`crowdin.yml:1–5`；C:155 | Crowdin 同步模组/默认包的 locale JSON | Crowdin 是翻译协作服务，**不需要玩家装 mod**；Bedrock 有语言资源且本项目语言切换已验收，Java locale 文件需按现有 loader 适配 | → [阶段 3 按语言显示名称](ROADMAP.md#阶段-3物品系统-)；**沿用本项目语言机制**，不新建所谓 Crowdin 运行时兼容 |
| A18 SBM SnowStorm 扩展与 Java 原生粒子 | **renew/关键帧/命中效果新增**；`J/client/particle/MuzzleParticleManager.java:250–335,395–440`、`HitSurfaceParticleSpawner.java:165–203`；`P/assets/tacz/particle_definitions/muzzle_flash.particle.json:7–31` | 枪口局部/世界分流、烟尘与动画粒子；定义含 `sbm:fp_emitter_local_space` | Bedrock 自身 SnowStorm/MoLang 可作部分等价；SBM 扩展、Java energy_swirl/ParticleOptions 名称与任意动态定义注册无直接对应；SBM 已 jarJar，不需玩家另装 | → [第四节粒子后续暂缓](ROADMAP.md#四搁置中的工作)、[SBM 审计第 3/4/6 节](SBM-2.6.2-SNOWSTORM-AUDIT.md)；**等粒子 API 成熟**，不重复立项或解禁 |
| A19 Java scoreboard team / 禁友伤队友穿透 | **新增可选过滤**；`J/config/common/AmmoConfig.java:62–63`；`J/util/EntityUtil.java:82–93` | 最近命中选择前跳过同队且禁用友伤的实体，不消耗穿透次数 | Java Team 联盟和 friendlyFire 标记没有本项目已接入的 Bedrock 等价；不能只在伤害阶段置零，也不能把实体 tag 直接等同队伍 | [原审计第 4 节伤害行](TACZ-1.2.0-AUDIT.md#4-机制逐项比较)已提示；**独立队伍提供方/扩展接口或本项目规则替代**，阶段 8 多人联调为前置 |
| A20 枪声仇恨与 Java 生物 AI 分类 | **恢复并调整**；`J/event/GunSoundAngerEvent.java:27–58,76–104` | 未消音枪声令中立生物记仇、敌对生物设攻击目标，排除特定盟友/驯服/玩家造铁傀儡 | Bedrock 有原生 AI；Java NeutralMob/Enemy/FakePlayer/setTarget 与关系规则无一比一 C++ 接口证明，本项目无已接入等价链 | [原审计第 4 节枪声仇恨行](TACZ-1.2.0-AUDIT.md#4-机制逐项比较)；**等 API 与阶段 7 消音器条件成熟**，以后适配原生 AI，不照搬 Java 类别 |

NeoForge 1.21.1 的 Java 21 / data components / `minecraft:custom_data`：**不适用本次 Forge 1.20.1 基线**，仅见 C:6–9 的跨版本说明，不另计 A 项或安排 Bedrock 数据迁移。

## 3. B 类：第三方 mod 联动与候选（14 项）

### 3.1 逐项功能与安装门槛

`J/compat/` 的全部直接子目录为 **`ar`、`carryon`、`cloth`、`controllable`、`jei`、`kubejs`、`oculus`、`optifine`、`playeranimator`、`shouldersurfing`**，共 10 个，逐一覆盖如下。JEI 查询与转移按功能拆两项；另列事件使用方和 Embeddium/Create 候选。下表的“未找到”不算已解锁功能。

| ID / mod（目录） | 相对 1.1.8 / Java 实现及依据 | 安装后解锁或保护的功能 | Bedrock 边界 / 现状或等价物 | 与现有阶段关系 / 建议处理 |
| --- | --- | --- | --- | --- |
| B01 JEI 查询（`jei`） | **扩展**；`J/compat/jei/GunModPlugin.java:38–58,62–98,153–160`；`category/`、`entry/`；C:84,92 | 工作台配方展示、枪→配件/弹药及反向适配查询、NBT 子类型识别；需 JEI API 与运行 mod | Bedrock 无 JEI Java 插件环境；原生配方书能覆盖部分制作查询，配件适配/NBT 枪目录尚无等价 | [阶段 7 工作台/配件/创造目录](ROADMAP.md#阶段-7后续里程碑-)是前置；**独立物品目录/原生 UI 替代**，JEI Java API 不实现 |
| B02 JEI 配方转移（`jei/transfer`） | **新增**；`J/compat/jei/GunModPlugin.java:145–149`；`transfer/GunSmithTableTransferHandler.java:43–52`；C:85 | 在已打开的对应工作台验证可选配方并请求选择；工作台直接用玩家库存制作，**不是搬运材料到格子** | 无 JEI transfer handler；本项目工作台尚未实现，原生配方书不能自动证明具备这种选择请求 | → [阶段 7 枪械工作台](ROADMAP.md#阶段-7后续里程碑-)；未来工作台内**原生等价定位/选择**，不重复建转移系统 |
| B03 Cloth Config（`cloth`） | **沿用并加设置**；`J/init/CompatRegistry.java:17–35`；`J/compat/cloth/MenuIntegration.java:20–54`；`J/client/gui/compat/ClothConfigScreen.java:29–33` | 安装后提供配置 GUI；未装时注册提示页，本体配置仍由 Forge 处理 | 无 ClothConfig/Forge ConfigScreenFactory；本项目没有完整配置 UI，Bedrock 可另设计设置界面 | A04 与[阶段 7 config 命令](ROADMAP.md#阶段-7后续里程碑-)共用需求；**原生设置 UI 替代**，不移植 Cloth 库 |
| B04 Controllable + Framework（`controllable`） | **输入接口调整**；`J/compat/controllable/ControllableCompat.java:10–19`；`ControllableInner.java:39–61,64–127`；`build.gradle:229–231` | 枪械手柄绑定、瞄准/开火/趴下等输入与按枪/模式震动 | Bedrock 有原生手柄；本项目完整枪械绑定和震动等价**未核实**，不需要 Java Controllable/Framework | 基本输入可复用阶段 1，后续**原生输入替代**，可作为独立可选支持，不推迟已验键鼠功能 |
| B05 Shoulder Surfing（`shouldersurfing`） | **沿用**；`J/compat/shouldersurfing/ShoulderSurfingCompat.java:9–17`、`ShoulderSurfingCompatInner.java:7–9`、`ShoulderSurfingPlugin.java:7–11` | 越肩视角下准星显示/自适应持枪物品；仅装该 mod 时有意义 | 原生第三人称相机不是该 Java mod 的自由视角/瞄准 API；当前无专用越肩等价物 | [阶段 7 第三人称](ROADMAP.md#阶段-7后续里程碑-)只覆盖基本持枪；越肩相机**作为独立扩展** |
| B06 Carry On（`carryon`） | **沿用**；`J/compat/carryon/BlackList.java:10–12`；`J/init/CompatRegistry.java:30` | 向 Carry On 发送黑名单，禁止其搬运所有 `tacz` namespace 方块；**不是解锁搬运 TACZ 方块** | 无对应 Java IMC 或 Carry On；本项目无此搬运集成 | 方块本体仍阶段 7；**不实现**，以后若有 LL 搬运扩展再由其适配 |
| B07 Accelerated Rendering（`ar`） | **调整**；`J/compat/ar/ARCompat.java:10–24,75–90`、`ARCompatImpl.java:16–24,67–96`；`J/mixin/client/ar/ARCompatMixinPlugin.java:16,30` | 检测加速管线并适配网格/光照/激光绘制、临时切回 vanilla 管线 | Java VertexConsumerExtension/CoreFeature 无对应；不是 A11 本体 VBO 的强制外挂前置 | → A11 与[阶段 7 世界外观](ROADMAP.md#阶段-7后续里程碑-)；**原生渲染优化替代**，不移植其 API |
| B08 Oculus / Iris 光影层（`oculus`） | **调整 Forge Oculus**；`J/compat/oculus/OculusCompat.java:16–44,49–66` 分 1.7.0 前后；`J/mixin/client/oculus/OculusMixinPlugin.java:20,33`；C:16 是 NeoForge Iris | 判断 shader pack/阴影 pass、手部 buffer 与正确 flush，供瞄具/手部等绘制衔接 | Forge 实际检测 mod ID `oculus`，虽调用 IrisApi，**不证明本基线直接支持单装 Iris**；Bedrock deferred/RTX 是不同管线 | A08–A12 与[阶段 5 三后端](ROADMAP.md#阶段-5效果-)共用边界；**不移植 Java 光影 API**，本地后端效果等接口成熟 |
| B09 OptiFine（`optifine`；仅探测） | **沿用**；`J/compat/optifine/OptifineCompat.java:3–16` 仅 `Class.forName("net.optifine.Config")`；`J/mixin/client/GameRendererMixin.java:107` 仅注释提及 | 专用启用功能**未找到**：探测类的调用者未找到；渲染注释不能证明完整光影/PBR兼容 | 无 OptiFine Java 类环境；本项目无对应物，也没有必要搬探测器 | 与 B08 区分；**不实现探测/API 兼容**，实际兼容程度列入未核实项 |
| B10 Player Animator（`playeranimator`） | **调整 Forge 1.x**；`J/compat/playeranimator/PlayerAnimatorCompat.java:26–47,56–60,81–99`；`animation/`；`gradle.properties:8` | 安装后加载枪包玩家动画、注册分层播放与 reload listener，改善其他模型显示兼容 | Forge 依赖 `1.0.2-rc1+1.20`；2.x 仅 C:17 的 NeoForge 说明；Bedrock 原生玩家动画系统可作方向但未验证外部动画逐一等价 | → [阶段 7 第三人称](ROADMAP.md#阶段-7后续里程碑-)与阶段 8 远端状态；**原生动画替代**，不实现 Player Animator ABI |
| B11 KubeJS / Rhino / Architectury（`kubejs`） | **桥接事件调整**；`J/GunMod.java:54–55`；`J/compat/kubejs/TimelessKubeJSPlugin.java:32–69,76–80`；`events/TimelessCommonEvents.java:34–58` | KubeJS 自定义枪物品、配方 schema、NBT 工厂/绑定与 gunFirePost 等脚本事件；Rhino/Architectury 是其开发依赖 | 没有 KubeJS Java/Rhino/Forge registry；本项目枪包 Lua 运行时是另一种接口，不等于 KubeJS | A05、[原审计第 6 节](TACZ-1.2.0-AUDIT.md#6-lua状态机计时与事件)；**独立 LL 脚本扩展**，不为 Lua 枪包加载强制引入 KubeJS；NeoForge 日志还明确暂无专用接口（C:18） |
| B12 其他 mod 订阅公共 API/事件 | **事件边界调整**；`J/api/event/common/GunFireEvent.java:12–26`、`GunFirePostEvent.java:11–21`、`KubeJSGunEventPoster.java:9–26`；`J/client/gameplay/LocalPlayerShoot.java:337` | 外部 mod 订阅前置/后置事件实现自定义行为；不是某一个必装 mod，本体自己也消费事件 | 无第三方消费者时“联动行为”没有对象；LL/C++ 不能订阅 Forge Event 对象，现有 Lua API 不是跨 mod 总线 | 同 A05；阶段 7/8 动作通知仍按原阶段；**独立扩展 API**，不在阶段 9 重做本体开火/换弹 |
| B13 Embeddium / Sodium / Rubidium Extra（候选） | `build.gradle:238–243`、`gradle.properties:6`；**Embeddium 改为 implementation**，Rubidium Extra 新 compileOnly；`J/compat`、Java imports/mod 检测及 mixin 内专用入口**未找到** | 已确认开发依赖存在；TACZ 专属“安装后解锁功能”**未找到**；Sodium 不在 Gradle 依赖声明中 | 不可把通用性能 mod 或 SBM 内部兼容推导成 TACZ 直接联动；Bedrock 没有该 Java renderer API | → A11/B07；**不实现 Java 性能 mod 兼容层**，嵌套 SBM 的完整适配另见未核实项 |
| B14 Create（候选） | **新增开发 runtimeOnly**；`build.gradle:262–263`；全 `src/main/java`、资源与 compat 目录未找到 `com.simibubi`、`create:` 或专用联动类 | Create 专用配方、动力装置或枪械联动**未找到**；不能据依赖声明编造 | 本项目无 Create 等价物；普通并存不等于需要它才能使用某项 TACZ 功能 | 无既有功能条目；**不实现**，未来如有明确产品需求再作为独立扩展 |

公共 API 补充依据：`J/api/TimelessAPI.java:35–155,173–208` 提供枪械/配件/变体/adapter 索引查询与第三人称动画注册；`J/config/ServerConfig.java:12–16` 把 `SyncConfig` 放入服务器配置。这些是 A04/A05/B12 的 Java 契约，不是对 Bedrock 暴露了等价 API 的证明。

### 3.2 `mods.toml` 与 Gradle 依赖的准确含义

**发布加载声明只有 2 个必需项、1 个可选项**：`R/META-INF/mods.toml:16–35` 声明 Forge `[46,)`、Minecraft `[1.20,1.20.2)` 必需且 BOTH；Shoulder Surfing `[1.20.1-4.0.0,)` 可选且 CLIENT。`loaderVersion="[46,)"` 在第 2 行。不能把 `implementation` / `runtimeOnly` 自动解释为玩家必须另装；它们主要描述开发 classpath，只有 `jarJar` 明确表示这里要嵌入的依赖。未检查发布 Jar 的实际嵌套内容或外部发布平台依赖元数据。

| 依赖 / 配置依据 | 类别与实际作用 | 安装门槛 / Bedrock 对应 |
| --- | --- | --- |
| Forge `1.20.1-47.3.19` / Minecraft；`build.gradle:189`、`gradle.properties:3` | Java 开发基线及必需加载平台 | Java 侧必须；本项目用 Bedrock + LeviLamina，**不移植加载器** |
| SimpleBedrockModel `2.6.2-forge-mc1.20.1`；`build.gradle:191–193` | `jarJar(implementation)`，模型、动画、SnowStorm/网格运行库 | 是代码运行依赖但已声明嵌入，**不是玩家另装的可选联动**；见 A11/A18 与 SBM 审计 |
| MAE `1.1.4`；`build.gradle:194–198` | `compileOnly` 动画引擎编译 API；未据此推导独立可选玩法 | MAE 具体运行时由何嵌套依赖提供未检查发布 Jar；本项目沿用自身动画系统 |
| Commons Math `3.6.1`；`build.gradle:200–203` | `minecraftLibrary(jarJar)`，插值数学库 | 已声明嵌入的运行库，非玩家可选 mod；原生数学实现替代 |
| FiguraMC LuaJ core/jse `3.0.8-figura` + BCEL `6.6.1`；`build.gradle:205–217` | `minecraftLibrary(jarJar)`，Lua 及字节码相关运行库 | 非外装 Lua 联动；本项目已有 Lua bridge，不能列为需要玩家装 LuaJ mod |
| JEI API `15.0.0.12` / 运行 `15.20.0.112`；`build.gradle:219–223`、`gradle.properties:4` | 两 API `compileOnly`，完整 Forge JEI 为开发 `runtimeOnly` | 功能上可选；B01/B02，原生配方书/独立目录候选 |
| Cloth Config `11.1.106`；`build.gradle:236`、`gradle.properties:5` | 开发 `implementation`，源码有未装回退页 | 功能上可选配置 GUI；B03，无直接 Java 等价 |
| Framework（Curse 文件 7573740）/ Controllable（7943200）；`build.gradle:229–231` | Framework `implementation`；Controllable `compileOnly`，源码按 `controllable` 检测 | B04；需要整套第三方 mod 才有 Java 手柄桥，不意味着 Bedrock 也需要它 |
| Shoulder Surfing（5455954）；`build.gradle:233–234` | 开发 `implementation`；唯一在 mods.toml 显式列出的可选外部 mod | B05；无现成越肩集成 |
| Embeddium（5681725）/ Oculus legacy 1.6.13、新版文件 6020952 / Rubidium Extra（6101745）；`build.gradle:238–243` | Embeddium `implementation`；两 Oculus API 与 Rubidium Extra `compileOnly`；1.7.0 implementation 那行被注释，**不是启用依赖** | B08/B13；Oculus 有明确 mod 检测和实现，其他专用联动未找到；不能冒称支持 Fabric Sodium/Iris |
| Carry On（4882500）；`build.gradle:245`、`gradle.properties:7` | 开发 `runtimeOnly`；源码按 mod 检测后发送 IMC | B06，方块搬运黑名单；Bedrock 无 |
| Player animation lib `1.0.2-rc1+1.20`；`build.gradle:247`、`gradle.properties:8` | 开发 `implementation`；源码按 `playeranimator` 检测 | B10，功能上可选的第三人称动画桥；不是 2.x |
| KubeJS `2001.6.5-build.14` / Rhino `2001.2.3-build.6` / Architectury `9.2.14`；`build.gradle:254–257`、`gradle.properties:12–14` | 三者 `compileOnly`，KubeJS 存在时注册专用插件 | B11；无 Bedrock KubeJS 等价，本体 Lua 不依赖它 |
| Accelerated Rendering（7342975）；`build.gradle:259–260` | 开发 `implementation`；mod/mixin 均有检测门 | B07，独立于已嵌入 SBM 的本体 VBO |
| Create（7178761）；`build.gradle:262–263` | 开发 `runtimeOnly` | B14 专用功能未找到；`gradle.properties:9–11` 的 create/flywheel/registrate 变量**未用于这里的依赖表达式** |
| spark（4738952）；`build.gradle:224–225` | 开发 `runtimeOnly` 性能分析工具 | TACZ 专属集成未找到；不列成要移植的玩法，Bedrock 等价性能工具未核实 |
| Selene（5478857）+ MmmMmmMmmMmm 假人（5319203）；`build.gradle:226–228` | 开发 `runtimeOnly`，注释明确测试近战伤害 | 没有 TACZ 专用假人 compat；不能把开发测试目标写成玩家必装；Bedrock 等价无 |
| SlashBlade Resharped（8090912）；`build.gradle:249–250` | 新增开发 `runtimeOnly` | TACZ 专用联动未找到；没有据此新增拔刀剑功能；Bedrock 等价无 |
| Sound Physics Remastered（7032235）；`build.gradle:252` | 开发 `runtimeOnly` | TACZ 专用桥接未找到；音效通用并存效果未运行验证，Bedrock 等价无已接入者 |
| MixinExtras `0.3.6` / Mixin processor `0.8.5`；`build.gradle:265–271` | 前者 compileOnly 注解处理及 Forge `implementation(jarJar)`，后者 annotationProcessor | 基础设施/构建工具，非需要玩家装的玩法 mod；本项目不做 Java Mixin 兼容层 |
| ForgeGradle `5.1.+`、Parchment librarian `1.+`、MixinGradle `0.7-SNAPSHOT`；`build.gradle:20–24` | 构建脚本依赖；不是 `dependencies.tacz` | 不影响玩家可选功能，不迁移到 Bedrock 功能清单 |
| OptiFine / Catalogue | OptiFine 无 Gradle/mods.toml 依赖，仅 B09 探测；`R/META-INF/mods.toml:37–38` 只有 `catalogueItemIcon` 元数据 | 不足以证明专用功能集成，也不意味着必需安装；Catalogue 图标与枪包 logo 是不同元数据 |

## 4. 与现有阶段的关系

| 现有入口 | 本次清单的处理 |
| --- | --- |
| [阶段 1 渲染/输入](ROADMAP.md#阶段-1里程碑-1ak47-单枪可玩)、[阶段 3 语言](ROADMAP.md#阶段-3物品系统-) | A11 的原生网格基础、A17 的多语言已有对应；不撤销原验收，B04 完整手柄能力另核 |
| [阶段 4 机制](ROADMAP.md#阶段-4机制补齐-) | 不把卸弹、过热、蓄力、Lua 新 API、普通方块伤害等可实现机制搬到“无对应”；A14/A19/A20 只列其平台接口边界，Arcana 仍是第三方包扩展 |
| [阶段 5 效果](ROADMAP.md#阶段-5效果-) | A12 与已有局部 PBR 灯光条目交叉，但整枪 PBR 并未因此实现；A11 的 Java 优化与 B07 性能 mod 不替代现有原生渲染 |
| [阶段 7 后续里程碑](ROADMAP.md#阶段-7后续里程碑-) | A03/A07/A13/A15、B02/B10 对应改装、创造目录、工作台与第三人称；表中用 `→ 已被其它条目覆盖` 作为统一索引，仍按原条目推进；B01 查询是附加需求，不能据此默认承诺完整 JEI |
| [阶段 8 服务端](ROADMAP.md#阶段-8服务端-) | 公共动作通知、第三人称/多人状态与枪包同步仍在原阶段；A05/B12 是外部 API 契约，A19 需要队伍策略，不能直接套 Forge 包 |
| [阶段 9 Arcana](ROADMAP.md#阶段-9arcana-扩展-) | 原有两行保持不动；新增本清单不把 TACZ 标准功能归成 Arcana，不修改版本或其他阶段状态 |
| [第四节搁置中的工作](ROADMAP.md#四搁置中的工作) | A18 粒子继续等 API；A02 不解除原版 onProjectileHit 搁置；经典皮肤/原生手臂等原决定均不因 Java 动画或光影兼容而改变 |
| [1.2.0 审计第 8 节](TACZ-1.2.0-AUDIT.md#8-新子系统与平台边界) | 镜片、VBO/PBR/LOD、JEI/进度等已识别平台边界，本清单细化拆项；挂板、展示柜、弹药库等“依赖前置阶段”的本体不因缺当前实现而全部列为无对应 |

官方 Bedrock 对应资料（2026-11-07 只读核对，用于限制“没有”等绝对判断，不证明 LL 接通或目标客户端实测通过）：

- D1：Microsoft Learn《1.26.20 Update Notes》“Tags Definition Change”，定义 `minecraft:tags` 的 namespace 数组；`https://learn.microsoft.com/en-us/minecraft/creator/documents/update1.26.20?view=minecraft-bedrock-stable`。
- D2：Microsoft Learn《Introduction to Recipes》“Recipe Types / Recipe Unlocking”，说明 BP 配方和解锁；`https://learn.microsoft.com/en-us/minecraft/creator/documents/recipeintroduction?view=minecraft-bedrock-stable`。
- D3：Microsoft Learn《Introduction to Loot and Trade Tables》“Loot tables”，说明 BP 根目录 `loot_tables` 与 pools/entries/conditions；`https://learn.microsoft.com/en-us/minecraft/creator/documents/introductiontoloottables?view=minecraft-bedrock-stable`。

## 5. 未核实项与“未找到”的范围

1. **Curios、Jade、Waila 专用集成未找到**：检查 `J/compat/` 全 10 目录、全部 Java 与资源文本中的 mod 名、imports/ID、`build.gradle`、mods.toml 和 mixin 配置；不凭第三方生态常见组合编造功能。Create/Embeddium/Rubidium Extra 见 B13/B14；OptiFine 探测调用者未找到。未分析外部 mod 或 SBM 全部渲染兼容实现，不能将这些负结果扩大为生态永不兼容。
2. **NeoForge-only 候选没有用 Forge 源码验证**：data components、版本 overlay、`convert universal`、直接 Iris 对接和 Player Animator 2.x 仅记录日志分区声明；没有切分支、拉取或执行另一版源码。Forge 普通 `/tacz convert` 已核实是旧格式转换。
3. **运行安装/打包未核实**：未构建或检查发布 Jar 的 jar-in-jar 清单与传递依赖、未验证 MAE 实际运行时来源、发布平台依赖元数据及各种 mod 版本组合；Gradle 配置与源码门禁不等于可运行安装矩阵。
4. **Bedrock 能力未实测**：镜片 scene/depth/mask 捕获、后处理、热源遮挡、PBR 通道映射、LOD 收益、手柄震动、队伍/AI、原生配方对 NBT 枪变体的表达、loot 注入持久化、模组挑战存档/UI 均未验证；“未找到现成对应”不等于引擎永远不支持。
5. **数据和视觉边界**：未执行 23 个 advancement 的全部触发条件/奖励、未验证 Java 光影/热成像外观或性能；没有将 `_n/_s` 的存在当作独立 TACZ PBR 解析器证明。SnowStorm 任意定位器、扩展组件、动态注册等未知继续引用既有 SBM 审计，不重新宣称完整兼容。
6. **本轮操作边界**：只读源码和已有文档，只写两份 Markdown；没有功能代码、hook、版本变更、模组构建、部署、游戏/BDS 启停、push、hi3/用户存档操作，也没有改动主树未提交内容。不复制官方模型、纹理、声音、脚本或源码到提交。
