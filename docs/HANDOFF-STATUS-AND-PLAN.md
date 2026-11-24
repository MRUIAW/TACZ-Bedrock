# TaCZ-Bedrock 当前进度与后续开发计划（交接文档）

> 当前基线：`dev`（**TaCZ 0.4.154**，2026-11-24，已实机验收）
> 目标环境：Minecraft Bedrock `1.26.60.05` / LeviLamina `26.60.9`
> 行为契约：以 `_reference/TACZ-1.2.0`（Forge 1.20.1）为主行为标准，保持对 1.1.8 旧枪包向后兼容
> 配套规范：先阅读 [开发规范与工程约束](HANDOFF-DEV-RULES.md)、[实机部署与启停测试手册](HANDOFF-DEPLOY-AND-TEST.md) 与 [路线图](ROADMAP.md)

---

## 一、当前已验收基线（0.4.154）

- **构建与单测**：Client / Server 双端 Release 构建通过，**1,223 / 1,223** C++ 单元测试通过（`16,988,589` 断言），**57 / 57** Python 单元测试通过，双端缺失符号 `missing=0, weak=0`，27 个网络包契约校验通过。
- **阶段 0–3（✅ 已完成）**：双端框架、多枪包加载（兼容 1.1.8/1.2.0 枪包）、真实物品/NBT/图标/名称/描述/堆叠/语言切换。
- **阶段 4（🟡 核心完成）**：拉栓、爆炸、过热、蓄力、背包供弹、主动卸弹、原生爬行、V 键近战均已实机通过；仅 C 键主动爬行（用户决定暂缓）与近战附件来源 M5（并入阶段 7）待续。
- **阶段 5（🟡 大部完成）**：
  - 已验收：第一人称真实弹壳、持枪距离/ADS 预设、曳光弹（0.4.144 统一纯加法 `entity_beam_additive` + `tracer_size` + 1-tick 落点保持 + 2.5px 最小宽度，普通/Arke/RTX/灵动视效均通过）、Campfire 尾迹基础路径；
  - 已知待完善：弹孔三后端颜色与 emissive、RTX 枪口火焰半透明（暂缓）、粒子后续扩展（暂缓）。
- **阶段 6（✅ 经典皮肤完成）**：手臂动画与经典宽/细皮肤绑定已于 `0.4.91–0.4.94` 通过受保护原始像素自有上传实机验收（多次开关更衣室、换皮肤、切维度稳定保持，430–650 FPS）；右手袖层末端细线复查已完成（2026-11-24 确认 ✅），Persona / 3D 皮肤用户确认暂时不做。
- **阶段 7（🟡 本轮核心成果，已大部通过）**：
  - ✅ 配件与改装系统（NBT/规则/3D 改装视角/原生九宫格提示框/Shift 16 列武器图标/槽位适配器与增高导轨/第一与第三人称激光束及 HSV 实时变色）；
  - ✅ 第一人称与第三人称全物品 3D 外观：枪械、独立配件、3D 弹药盒、无 3D 模型弹药 2D 挤出立体网格（`src/model/ItemCardMesh.h`）、掉落物 3D 与捡起动画、展示框 3D 与右键放枪；
  - ✅ 纯 C++ 第三人称双臂持枪姿势（`default`/`hold`/`minigun`，含第一人称实时阴影双臂姿态，`ActorSkeletalAnimationPlayer::$applyToPose` Hook，见 `docs/THIRD-PERSON-POSE-0.4.131.md`）；
  - ✅ 副手与挂背全链路：物品启用 `minecraft:allow_off_hand: true`，第三人称副手 `offhand_show` 与快捷栏 `hotbar_show` 挂背，第一人称副手隐藏枪械、左手摆放配件/弹药（`ItemInHandRenderer::renderObject` Hook，见 `docs/FP-OFFHAND-HOOK-0.4.146.md`），主手持枪时第一/第三人称均隐藏副手配件与弹药；
  - ✅ 下沉 GUI 图标 Hook（4 个 `ItemRenderer`/`SharedMeshBatch` `MCAPI` Hook，见 `docs/GUI-ICON-HOOKS-0.4.135.md`），兼容 Lamium 潜影盒/收纳袋预览、修复屏幕动画渐隐与快捷栏闪烁；补齐 `/tacz give`/`setgun`/`ammo` 的 `output.success`；
  - ✅ Arke 光影兼容与运行时 LabPBR（`*_n.png` / `*_s.png`）→ Bedrock Normal/MERS 转码（`src/model/LabPbrConverter.h`，含 `(0,0)` 无效法线归平，Arke 开发者与实机双重确认通过）；
  - 🟡 运行时枪口烟雾与第三人称枪口火焰（`src/pack/ParticleTranslation.*`、`src-client/client/render/RuntimeParticles.cpp`）：0.4.148 第三人称火光通过、0.4.150 第一/第三人称枪口烟雾（定向分路 + 裸枪原生 `outwards` + FOV 速度缩放 + 枪管前移 + Java 原始 `64/255` 透明度）暂时通过。

---

## 二、关键技术不变量与已踩过的坑（务必先读）

1. **运行时 Snowstorm 粒子发射**：
   - 必须通过 `ParticleSystemInterface::addParticleEffect(name, pos, variables)` 发射，**严禁**直接调用 `ParticleSystemEngine::createParticleEmitter`（其返回 `slot_map_handle` 的 SDK 布局与原生不匹配）。
   - `MolangVariableMap::setMolangVariable` 的 key **必须带 `"variable."` 前缀**（如 `"variable.smoke_count"`、`"variable.muzzle_scale"`），且必须走 `MCAPI` 的 `MolangScriptArg` 重载（float 重载是 `MCNAPI`）；去掉 `"variable."` 或传空 map 会导致基岩 `1.10.0` Molang 里 `v.smoke_count == 0` 求值为 `false` 从而生成 0 颗粒子。
   - 基岩 `1.10.0` Molang 不兼容 Java SBM 原生表达式里的 `math.acos` / `v.particle_random_3..4`，因此 `ParticleTranslation.cpp` 将其转译为基岩原生 `"direction": "outwards"`（裸枪）+ `_directed` 3 变量分路（`v.sdx/v.sdy/v.sdz/v.ssp`）。
   - 数值型 `max_lifetime < 0.06`（如 `muzzle_flash.particle.json` 的 `0.02s`）须抬至 `0.06s`，否则在基岩 50ms tick 周期下可能未渲染即过期。
2. **第一人称副手渲染**：
   - 基岩 `ItemInHandRenderer::renderFirstPerson` 在主手空手或持原版物品时，副手**不走** `ItemInHandRenderer::renderItem`，而是走 `renderItemNew` → `ItemInHandRenderer::renderObject`；且 `getRenderCallAtFrame` 返回的地址与 `renderObject` 参数指针不一致。
   - 当前 `FirstPersonObjectHook` 在 `inNativeFirstPersonRender` 期间通过记录进入原版 `renderFirstPerson` 前的 `nativeFirstPersonBase` / `nativeFirstPersonBaseInv`，按 `selected.isNull() || localX < 0` 识别副手，并在 `nativeFirstPersonBase` 上用镜像左手变换绘制配件/弹药。
3. **激光与曳光弹材质**：
   - 第一/第三人称激光束与曳光弹均使用 `entity_beam_additive`（RTX 回退方块材质），不可拆分为暗芯 + 放大白壳。
4. **Lamium Target Info**：
   - Lamium 生物手持物品预览因上游未传递物品 NBT，无法从 TaCZ 侧识别具体枪械 ID（属 Lamium 上游限制）。

---

## 三、待办与后续开发计划（按推荐优先级排序）

### P1：高优先级（不依赖新 LL 接口，按用户确认顺序推进）

1. **Arke 枪口火焰、Java 1:1 曳光弹、纸娃娃 3D 持枪与命令规范化（`0.4.154` 已实机验收）**
   - 枪口火焰发光层（`charged_creeper`）：对齐 Java `rendertype_energy_swirl` `alpha < 0.1` 阈值，上传 `alpha < 26` 清零并预乘的独立 `energyTexture` 消除 Arke 发光方框；
   - 曳光弹：切换为 Java 1:1 单 Pass `entity/basic_bullet.png` + `charged_creeper`（`UV_ANIM=(15,15,1,1)`、纯 Java 染色、4 层凸盒从后向前排序、全自发光 `MERS G=254`）；
   - 纸娃娃（PaperDoll）：放行 `UIPass` 第三人称 3D 持枪/配件/弹药渲染并保留 UI 缩放（后续再补背部/腰间挂枪显示）；
   - 命令注册与清理：服务端事件提前至 `TaczMod::load()`，移除 15 条客户端/33 条服务端调试命令并消除 `/tacz` 与 `/taczhole` 同名冲突，恢复 `/time` 提示与 `/cliversion` 正常解析，补全 `/tacz guns` 玩家侧 `output.success`。
2. **改装图表与瞄准镜火光修复（`0.4.153` 已实机验收）**
   - 改装界面属性图表启动默认收起（对齐 Java `GunRefitScreen.HIDE_GUN_PROPERTY_DIAGRAMS = true`）；
   - 光学瞄准镜镜片窗口内屏蔽第一人称枪口火光（保持世界粒子透镜可见）。
3. **配件与改装 UX 修复（`0.4.152` 已实机验收）**
   - `attachment_adapter` 连接件节点渲染（如 AKM 安装 `tacz:stock_tactical_ar` 显示 `ar_stock_adapter`）；
   - 改装界面对齐 Java `GunRefitScreen`：打开默认不选中任何配件槽，再次点击已选槽位或点击禁用槽位取消选中回总览视角。
4. **配件与战斗细节收尾（`0.4.151` 已实机验收）**
   - 消音器音效切换（`silence` / `silence_3p` 高频并发分类，首发射击与点射同步生效）；
   - 近战附件来源（M5：读取枪口刺刀与枪托附件近战数据，接入 `bayonet_muzzle` 动画、`melee_bayonet` 音效与服务端命中状态 `effects`）；
   - 自己的第三人称抛壳效果（世界空间锚定独立 3P 队列，F5 切视角自动清理）；
   - 改装卸下/激光滑条松手音频实机确认。
5. **光学瞄准镜基础补全（`scope_view` 对中 + 多档倍率切换）**
   - 现状：已有 `0.4.83` 首档倍率与 `0.4.85` ACOG CPU 窗口基础（设计见 `docs/SCOPE-LENS-DESIGN-0.4.84.md`、`docs/SCOPE-LENS-V1V2-0.4.85.md`）；保持 CPU 镜片路线推进（GPU 模板 `mcapi-requests` 由用户自行跟进上游）。
   - 下一步：补齐多档 `zoom` / `views` 切换按键与平滑插值、按 `scope_view`（含 `idle_scope_height_adjust`）精确对中、检查其余光学/红点瞄具的渲染兼容性。
6. **核心命令、原版创造栏武器分类与枪械工作台（阶段 7 剩余里程碑）**
   - 将 TaCZ 武器按自身分类挂入原版创造模式装备/武器栏（`weapon` category）方便拿取（独立创造页签等 LL modAPI 开放、由用户通知后再做）；
   - `/tacz attachment_lock <目标> <布尔>`（补齐配件锁定 NBT 字段并在改装/命令链路生效）；
   - `/tacz reload`（双端重新加载枪包并安全刷新客户端模型/贴图/粒子/声音缓存）；
   - 枪械工作台（原生方块交互 + 服务端配方解析校验 + 沿用改装界面的自绘 UI 路线）。

### P2：等待上游 LeviLamina 接口（阻塞项）

1. **光学瞄准镜完整 GPU 模板与实验镜片后处理（畸变/色差/暗角/夜视/热成像）**
   - 状态：已于 `2026-11-23` 针对 LL `26.60.9` 运行真实链接探针并生成校验通过（0 缺失、0 重复）的 **`mcapi-requests` 申请稿**：
     - 申请稿位置：`C:\Users\MRUIAW\AppData\Local\Temp\opencode\scope-mcapi-probe-26609\MCAPI-REQUEST-DRAFT.md`
     - 申请 1 个符号：`__imp_??0RenderMaterialGroup@mce@@QEAA@XZ`
     - 申请 11 个空壳非模板类/枚举：`mce::StencilFaceDescription`、`dragon::rendering::StencilFaceDescription`、`mce::StencilOp`、`mce::StencilMask`、`mce::FrameBufferObject`、`mce::RenderTargetState`、`mce::ShaderGroup`、`dragon::materials::Material`、`dragon::materials::MaterialResourceManager`、`rendergraph::RenderPass`、`dragon::res::CopyTextureTransaction`。
   - 进展：`26.60.9` 已开放 `mce::RenderMaterial::$ctor` / `$dtor` 与解析器；待上述 Stencil/RenderPass/CopyTexture 接口落地后再推进 GPU 模板与后处理。

### P3：阶段 8（多人联机与 BDS 专项）及阶段 9（Arcana）

1. **阶段 8（按用户决定放在阶段 0–7 之后）**：BDS + 多客户端完整联调、枪包一致性校验、仅装服务端时的提示、其他玩家听见 `shoot_3p`、其他玩家抛壳/枪口火焰、玩家进入视野补发射手同步状态（Java `StartTracking`）。
2. **阶段 9**：Arcana 扩展字段、Lua 接口与兼容（用户确认等原版移植完后再考虑）。

### P4：明确搁置项（未经用户新指示不得擅自重启）

- C 键主动爬行（2026-11-13 暂缓）
- 原生手臂 D2 路线（分支 `native-arm-d1`）与 Persona/3D 皮肤（2026-11-24 用户确认暂时不做）
- 子弹命中方块原版 `onProjectileHit` / 标靶红石（缺 `ProjectileComponent`）
- 粒子后续扩展（爆炸远距、campfire 尾迹碰撞等，见 `docs/ROADMAP.md` 第四节）

---

## 四、关键代码索引

| 模块 | 关键文件 |
| --- | --- |
| 1P/3P 枪械、副手、挂背、展示框、掉落物、激光、PBR 渲染 | `src-client/client/render/GunRenderer.cpp` |
| 运行时 Snowstorm 粒子转译与发射 | `src/pack/ParticleTranslation.h` / `.cpp`、`src-client/client/render/RuntimeParticles.cpp` |
| 第三人称纯 C++ 双臂姿势 | `src/model/ThirdPersonPose.h`、`src-client/client/render/ThirdPersonPose.cpp` |
| 曳光弹渲染与数据 | `src-client/client/render/AmmoEffects.cpp`、`src/model/AmmoVisual.h` |
| GUI 图标与下沉 Hook（含 Lamium 兼容） | `src-client/client/ui/GunHud.cpp`、`docs/GUI-ICON-HOOKS-0.4.135.md` |
| 2D 弹药挤出网格 / LabPBR 转换 | `src/model/ItemCardMesh.h`、`src/model/LabPbrConverter.h` |
| 3P/副手/掉落物/1P 独立物品变换 | `src/model/ThirdPersonTransform.h`、`src/model/PackItemTransforms.h` |
| 物品行为包定义（含 `allow_off_hand`） | `packs/behavior_packs/tacz_bp/items/{modern_kinetic_gun,attachment,ammo}.json` |
| Hook 清单与验证规范 | `docs/FP-OFFHAND-HOOK-0.4.146.md`、`docs/GUI-ICON-HOOKS-0.4.135.md`、`docs/THIRD-PERSON-POSE-0.4.131.md`、`docs/VALIDATION.md` |
