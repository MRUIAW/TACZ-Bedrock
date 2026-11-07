# TACZ 1.2.0 对 1.1.8 源码审计与 Bedrock 跟进建议

审计日期：2026-11-07。结论：**建议分批跟进 1.2.0 的兼容契约和修复；当前不宜直接替换整个默认枪包，更不能把可加载写成完整可玩。** 先补 Lua API、时钟/错误隔离和数据消费，再验收阶段 4；新瞄具、配件和方块分别留给其前置阶段。本文不批准实施功能，也不改变既有粒子、皮肤、原生手臂、标靶回调的搁置决定。

## 1. 范围与证据

| 项目 | 固定基线 |
|---|---|
| Bedrock | `dev` 提交 `955b5a48bf9a69f2c691957b874211a496ed610b`，0.4.32；本报告不跟随主树后续变化 |
| Java 旧版 | `1.1.8-hotfix2`，`b482eff8c94a733ac8d0910193fca3893954027c` |
| Java 新版 | `1.2.0-forge-mc1.20.1`，`618c927fe4b1a41ddbbfd11dfcb8af638ac570f0` |
| 官方来源 | `MCModderAnchor/TACZ`；先读 `changelogs/changlog-1.2.0_en.md`、`docs/ads-presets.md`，再核对源码与默认包 |
| 参考目录 | `F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.1.8`、`.../TACZ-1.2.0`，只读 |
| 审计 worktree | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/audit-tacz-1.2.0`，分支 `audit-tacz-1.2.0` |

下文 Java 路径省略 `src/main/java/com/tacz/guns/`；`P/` 表示参考树的 `src/main/resources/assets/tacz/custom/tacz_default_gun/`。Bedrock 路径均相对本 worktree。证据标记含义：

- **更新日志**：官方声明，未自动视为实现或实测结论。逐条归类见 [日志覆盖表](audit-tacz-1.2.0/changelog-coverage.md)。
- **源码 diff**：已对比固定提交并阅读对应实现；默认包计数、字段使用为脚本扫描。离线生产解析结果另标“离线扫描”。
- **推断**：由调用顺序或缺少消费入口得出的移植影响，尚无实机验证。

NeoForge 1.21.1 的 Java 21、data components、版本 overlay、Iris、Player Animator 2.x 和 universal 转换器列在同一日志前半部，**不属于本次 Forge 基线要求**。不能因此要求 Bedrock 迁移 `minecraft:custom_data` 或读取 1.21.1 overlay。

本轮只新增文档与离线审计脚本，ROADMAP 仅加一个链接；未改功能、hook、版本号，未构建模组、部署、启停游戏/BDS、push、读取用户 gunpacks 或操作存档。第三方包仅引用现有 [GUNS-0.3.19](GUNS-0.3.19.md)。

## 2. 可重跑统计与加载边界

完整机器结果见 [summary.json](audit-tacz-1.2.0/summary.json)、[changed-files.tsv](audit-tacz-1.2.0/changed-files.tsv)。Git 差异按 `--no-renames`：2,135 个路径，其中 Java 364 个；这是固定源码提交的路径统计，不是功能数。

| 默认包 | 1.1.8 | 1.2.0 | 新增 / 删除 |
|---|---:|---:|---:|
| 文件 | 3,322 | 4,194 | +884 / -12；另修改 726 |
| gun index | 54 | 70 | +16 / 0 |
| attachment index | 99 | 128 | +29 / 0 |
| ammo index | 24 | 25 | +1 / 0（`300blk`） |
| slot adapter index | 0 | 6 | +6 / 0；不能混入配件 29 个计数 |
| 包内 recipes JSON | 172 | 199 | +34 / -7；不代表全模组原版合成配方总数 |
| 生产宽松 JSON 解析成功 | 1,142 | 1,454 | 失败均为 0 |
| geo model 解析成功 | 264 | 327 | 错误均为 0；未编译渲染网格或验证外观 |
| animation 文件解析成功 | 55 | 71 | 错误/解析警告均为 0；不代表所有通道都被消费 |
| registry 枪械 / display | 54 / 54 | 70 / 70 | 注册/显示定义解析成功，未运行 Lua |
| 有资产诊断的枪 | 33 | 38 | 含可选声音、默认回退声音和资源 ID；不等于 38 把枪不可用 |

依据：[parser-old.json](audit-tacz-1.2.0/parser-old.json)、[parser-new.json](audit-tacz-1.2.0/parser-new.json)。审计程序直接编译本基线 `src/pack/*.cpp`、`src/model/*.cpp`，内置资源由本 worktree 的 `resources/tacz` 生成；只向 registry 传入指定的**一个默认包**，不扫描其父目录，不执行包 Lua。没有使用主树已有的未知来源二进制。每份结果保存生产输入 SHA-256 和编译器版本。

原先 strict JSON 扫描会把官方 JSON 中的注释当错误；本结果改用生产 `parseJsonText`，扫描跳过为 0。未知字段通常被保留或忽略，因此“零解析错误”不能证明 1.2.0 schema 已完整实现。对象声音在本默认包 gun/display 中未使用，故本次成功也不能证明其兼容。

新增 16 枪的实际 ID：`ak12`、`ak74m`、`hcar`、`hk_mp7a1`、`hm50b`、`m1866`、`m1897`、`mcx_spear_lt`、`mk18`、`mrad`、`pkm`、`qr_24`、`scar_mk20`、`svd`、`tec_9`、`urgi`。均为 `tacz:` namespace。

配件新增包括 11 个新光学瞄具、握把、NGAL、SOCOM RC1、枪托、原厂机瞄/护木/刺刀/炮管及超压弹壳等；精确 ID 清单见 summary。6 个 adapter 为 `riser_pistol_low/mid/high`、`riser_rail_mid/high/unity`。旧 attachment index 没有删除；recipes 删除的是 4 个旧高座手枪瞄具及 3 个 OEM 枪托配方。日志只提到其中 4 个，并非统计冲突。

## 3. 当前最需要处理的兼容缺口

| 项目 | 已核对的 Java / 默认包变化 | Bedrock 现状与判断 |
|---|---|---|
| 公共换弹脚本 | `P/data/tacz/scripts/xmag_reload_logic.lua:finishReload` 新用 `api:getBoltByInt()`，区分开膛枪，映射手动=1、闭膛=2、开膛=3、其它=0；Java `item/ModernKineticGunScriptAPI.java` | `src/lua/GunLogic.cpp` 未注册此 API。静态递归 require 扫描定位 **28 个 data 文件**引用该模块；到达空仓换弹结算分支会调用缺失方法是源码推断，尚未执行 VM。不能直接替换脚本 |
| 卸弹脚本 | `m870_unload_gun_logic.lua`、`taurus943_gun_logic.lua` 调用 `unloadAmmo` | bridge 无该方法，另外 **3 个 data 文件**引用（M870、M1897、Taurus 943）。与上行共 31 个候选，**不等于 31 把必现失败**；M870/M1897 的分支还由可选参数控制 |
| 新数据静默忽略 | `inventory_cooling_per_tick`、强制退出 ADS、ADS preset、recoil push 等开始被默认包使用 | `GunPackParser.cpp`/`GunData.h`/`GunDisplay.h` 缺少相应结构化消费。能注册仍会偏离玩法/表现 |
| 新声音形式 | `SoundData` 同时接受字符串和对象 | `GunPackParser.cpp:parseGunDisplay` 对非字符串直接失败；新包本次未触发，第三方 1.2 格式包可能使整个 display 被跳过 |
| 动画系数 | `constraint` 旋转和平移先绝对值再 max 混合，兼容 Blockbench 5 | `src/model/Animation.cpp:compose` 仍将负旋转转正角、平移不取绝对值；解析成功仍可能呈现错误 |

静态 API 明细及引用枪路径见 [lua-api.json](audit-tacz-1.2.0/lua-api.json)。只扫描 `api/data/context/ctx:method` 和静态 require，动态调用、运行分支、返回值/枚举语义不在扫描保证内。动画 receiver 的字面方法名本轮未发现新增缺口，但不构成状态机运行验收。

## 4. 机制逐项比较

以下以源码 diff 为证据，移植次序为推断；对应差异见 [mechanics.diff](audit-tacz-1.2.0/mechanics.diff)。未发现结构变化的旧机制也保留，避免误认它们是 1.2.0 新增。

| 机制 | 1.2.0 相对 1.1.8 | Bedrock 对应与影响 |
|---|---|---|
| 开火、模式、射速 | 核心射击仍分可取消前置事件、实际击发；新增成功后的 post 事件与追踪通知；非法 fire mode 路径增加保护，计时改 GunTime | `src/gun/ShootRules.h`、`src-server/server/Shooter.cpp`、`src-client/client/gameplay/ClientShooter.cpp`；现有可空枚举处理不是 Java 异常路径的直接复制。需要生命周期及事件边界回归 |
| 膛弹/弹匣/换弹 | 原有开膛/闭膛/手动拉栓规则继续；公共 xmag 脚本新增 bolt 判别；默认和脚本完成换弹统一在状态更新后发完成事件 | `src/gun/Reload.h`、`src/lua/GunLogic.cpp`、`src/lua/ScriptApi.h`、`Shooter.cpp`；优先补 API，保持空仓/战术分支和供弹守恒 |
| 手动拉栓 | 新增 `force_aim_exit_on_bolt`；M1866 专用脚本按 ADS 选择动作时长；原 `bolt_action_time` 机制继续 | `src/gun/BoltRules.h`、`GunLogic.cpp`、`ClientShooter.cpp`；既有已验收拉栓需重验 M1866 的脚本时序，不重做全部拉栓 |
| ADS、冲刺、斜握 | 新可配置 ADS 路径/FOV；换弹或拉栓强退 ADS；部分枪调整 `can_slide`。v2 移动动画叠加变化不等于允许所有动作中射击 | `src/model/Aiming.cpp`、`src-client/client/gameplay/ClientAim.cpp`、`src-client/client/animation/GunAnimation.cpp`；双端行为门禁与客户端曲线分开实现；不只改动画 |
| 背包直接供弹 | `client/gameplay/ClientAmmoCount.java` 逻辑 `get` 实时读取，`getCached` 50ms 只给显示；9999 上限、Dummy 优先、creative box 分支，避免为计数改枪 NBT | `src/nbt/InventoryAmmo.h`、`ClientShooter.cpp`、`Shooter.cpp` 已按库存视图与服务端扣弹实现 0.4.32；优先验收 Minigun 连发、背包变化、Dummy/创造、闭膛+1，而非把缓存再用于击发 |
| 过热 | `resource/pojo/data/gun/GunHeatData.java` 增库存每 tick 冷却；`ModernKineticGunItem.inventoryTick` 仅服务端 Player、非主手执行；冷却值有限且>0，热量≤0解锁 | `src/gun/HeatRules.h`、`Shooter.cpp:tickHeat` 只处理选中枪；需新增库存冷却消费设计。Minigun 配 `3.25`，默认其它枪为 0。不是离线冷却、容器冷却或全时间补算 |
| 蓄力 | `ChargeData`/`ChargeType` schema 无新增；修复在 charge 拒绝射击时仍尝试取消逐发换弹；ShootKey 每 tick 重算充能意图，松开清理 | Java `mixin/client/LocalPlayerMixin.java:chargeShoot`；Bedrock `ClientShooter.cpp:576` 先 ready 门再取消 reload，`Shooter.cpp:tickCharge` 又拒绝 reload，存在相同循环阻断的源码风险，待实机/定向用例确认；保留现有服务端权威充能与序号，不能照搬信任客户端 chargeProgress |
| 卸弹 | 新 `LocalPlayerUnload`、`LivingEntityUnload`、`GunAmmoUnloadHelper` 与脚本 API，详细语义见下 | `src/nbt/PackItem.cpp`、库存返还路径、`Shooter.cpp`、Lua bridge 及输入都需接入；不是单纯把 AmmoCount 置 0 |
| recoil push | `GunRecoilPushData` + `RecoilPushModifier`，成功击发时给服务端玩家沿瞄向反方向加速度，乘员不推，发送运动同步 | `Shooter.cpp`/`BulletSystem.cpp` 无对应消费；与 `src/model/CameraRecoil.cpp` 的镜头后坐力不同。M107/M95 使用；应归阶段 4，运动同步需联调 |
| 伤害、爆头、穿透 | 新可选队友穿透：友伤关闭时在选择最近候选前过滤，不消耗穿透次数；`IgnoreTeamFriendlyFire=false`。实体忽略表开关默认false，预置painting/item_frame/glow_item_frame | Java `entity/EntityKineticBullet.java`、`config/common/AmmoConfig.java`；Bedrock `src-server/server/BulletSystem.cpp` 需要队伍/实体类型策略，不能命中后仅把伤害设 0 |
| 腾空散布 | `config/sync/SyncConfig.java` 中 `UseHipFireInaccuracyWhileAirborne=false`；启用时腾空先取MOVE/STAND腰射散布，覆盖ADS分支 | Java `resource/pojo/data/gun/InaccuracyType.java:getInaccuracyType`；Bedrock `src/gun/ShootRules.h` 与 `Shooter.cpp` 需显式传入onGround及策略，不能只改HUD准星 |
| 爆炸 | 新有限正半径保护和实体忽略表；原自定义遮挡/范围伤害算法未整体重写，15 点采样仍在 | `src-server/server/AmmoExplosion.cpp` 已拒绝非有限中心/半径/伤害，正半径才扫描实体；`src/gun/Explosion.h:attenuation` 已有有限正半径防护。0.4.29 算法保留，需重验零/负半径的原生效果调用与 Java 直接返回的边界，补齐普通子弹/爆炸的实体忽略策略 |
| 方块穿透/破坏 | `DestroyBlocks` 支持 ID/tag，默认玻璃及玻璃板；硬度阈值默认 1，负硬度不可破；旧 `DestroyGlass` 开关名保留 | `BulletSystem.cpp` 当前方块处理待单列对齐；Forge tag 不能原样用于 Bedrock。标靶 onProjectileHit 已搁置，本审计不恢复该工作 |
| 近战 | POJO 旧伤害/距离结构未见新增；GunTime 与充能门禁、近战粒子变化 | `GunData.h` 保留原始数据不代表机制实现，阶段 4 仍未开始；与粒子表现拆分，不能把 tick_heat 验收视作近战完成 |
| 趴下 | 不持枪也可趴下，pitch 限制与 hold 输入修复；不只是枪包动画 | Bedrock 动画 context `isCrawl` 当前固定 false，原生姿态和输入尚未对齐。影响 recoil_push crawl 分支，不能用蹲下代替 |
| 枪声仇恨 | `event/GunSoundAngerEvent.java` 恢复服务端 AI 行为：真玩家、生存/冒险，跳 FakePlayer/创造/旁观；中立24、敌对32，fire_multiplier 缩放且封顶64；有 SilenceModifier 抑制 | Bedrock 暂无等价 AI 接口接入；是否需 hook、队伍/驯服/铁傀儡语义均未核实。它订阅 `GunFireEvent`，不应误写成已迁移到 post 事件 |
| 复活/切枪/重进 | 日志表述是“尝试修复”；本地 reset、draw 时确保 carried slot 先送达、GunTime epoch 拒绝陈旧异步任务，脚本绑定当前枪 | `ClientShooter.cpp`、`Shooter.cpp`、`src/gun/SyncedShooterData.h` 已有部分身份/会话清理；不能因此宣称所有复活拒射问题已不存在 |

### 卸弹必须保留的约束

源码：`resource/index/CommonGunIndex.java:canUnloadAmmo`、`entity/shooter/LivingEntityUnload.java`、`client/gameplay/LocalPlayerUnload.java`、`util/GunAmmoUnloadHelper.java`、`item/ModernKineticGunScriptAPI.java:unloadAmmo`。

- 入口排除 inventory、fuel、infinite；无脚本枪可走默认卸弹，有脚本需 `allow_ammo_unload` 或 `unload_ammo` 回调；同步 index 加 `has_unload_ammo_script`，避免远端缺 Lua 时错误判断。
- API `unloadAmmo(int barrel, int amount)`：barrel 0/1，amount=-1 清弹匣、0 保留弹匣、正数定量；barrel 与弹匣量独立，开膛枪忽略假膛弹。调用必须在服务端。
- 返还顺序是适配弹药盒→库存→溢出掉落；Dummy 退回虚拟备弹；无需消耗弹药的创造/无限/燃料分支不生成实体弹药。普通 ammo index 无效时先拒绝，防清空后无法返还。
- 本地拒绝 pending burst、蓄力、ADS、冲刺、换弹、拉栓等；限时锁 250ms、抑制自动换弹。服务端再次校验选中槽、枪 ID、状态和当前 stack 身份；只有实际减少弹药后才通知卸弹声。
- 脚本错误/切枪/断连不能留下取消不了的锁或把旧枪返还写到新枪。满包、盒容量、不同 NBT 弹药和多次请求要验证总量守恒。

## 5. JSON 契约、默认值与兼容策略

[schema-fields.md](audit-tacz-1.2.0/schema-fields.md) 是注解声明差异；[schema-extra.json](audit-tacz-1.2.0/schema-extra.json) 补实例声明和手写 JSON key 的静态线索；[json-shapes.json](audit-tacz-1.2.0/json-shapes.json) 是默认包实际字段及值类型变化。**三者均不是完整 schema**：反射无注解字段、枚举别名、继承、getter 回退与 custom serializer 需人工核对，以下已补关键语义。

| 层 / 字段 | 默认与语义（源码 diff） | Bedrock 对应 / 兼容处理 |
|---|---|---|
| gun `allow_ammo_unload` | false；不等于所有 false 枪都禁止，需结合有无脚本和回调 | `GunData.h`/parser 缺字段；默认包69个 data 显式 true（最终资格仍看 feed 类型） |
| gun `force_aim_exit_on_reload`、`force_aim_exit_on_bolt` | 均 false；开始动作退出，并在动作期间禁止再次 ADS | `ClientAim.cpp`、`Shooter.cpp` 缺消费；默认包8个 data 开 reload 强退；bolt 开关本包未显式启用 |
| gun `recoil_push` | null；ground/air=0，sneak/crawl=null 回退 ground；per_projectile=false、projectile_multiplier=1；最终强度 clamp 0..4 | 需结构化字段与服务端运动应用；不能映射镜头 recoil |
| heat `inventory_cooling_per_tick` | 0；上文服务端非主手每 tick 线性减热 | `GunData.h`/parser/库存 tick 缺消费，不能直接套选中枪的时间冷却公式 |
| gun `builtin_attachments` | 从 slot→ID 扩为 slot→BuiltInAttachment，仍兼容旧字符串；支持数组及对象 | `GunData.h` 保存 raw，`src/gun/AttachmentRules.h:getAttachment` 只查已安装 NBT/allow-list，无原厂候选/虚拟配件决策；留阶段7 |
| BuiltInAttachment 对象 | `attachments` 字符串或数组；`default_attached` 优先于别名 `default`，缺候选会补入；`display_attachment` 可独立；`show_icon` 默认 true。旧字符串只设展示配件、候选包含它、showIcon=false；数组不自动等价“安装首个” | 必须区分候选、默认安装、无配件时展示，避免把旧 AUG 展示默认误写成实际持有物品；`BuiltInAttachmentSerializer.java` 为准，不能按内部 Java 字段名猜 JSON |
| attachment index / variant | 新 `builtin_attachment=false`；variant index 的 data/display/name/tooltip/sort/targets/target_tags | 当前 registry 不加载完整配件库；variant 与 virtual OEM 是独立契约，实际 ID/目标验证留阶段7 |
| adapter index | name/tooltip/sort/slot/data/display/allowed_attachments；allowed list 默认空；`SlotAdapterData` 目前空类 | `SlotAdapterHelper` 按 `#...:adapter/...` 标签递归找候选、有环防护；NBT `SlotAdapters`，有效 adapter 改允许配件集合；Bedrock 尚无此系统 |
| attachment display | `mount_offset=null`、`idle_scope_height_adjust=0`、`mode="replace"`；muzzle_flash_offset=0；新增 scope_lens | 需配件模型挂接/大瞄具高度调整及 variants，raw 留存不能视为实现 |
| gun display `ads_preset` | 未给或丢失回退 `tacz:legacy`；资源为 `assets/<ns>/ads_presets/<id>.json`；单枪 `ads_path`/`ads_fov` **整组覆盖**，不深合并 | `GunDisplay.h`、`ClientAim.cpp` 当前无 preset；67/70 显式 renew，M320/RPG7/Minigun 走 legacy |
| ADS 无注解子字段 | AdsCurve start=0/end=1/ease=linear/clamp=true；有效窗口0≤start<end≤1；AdsPath x/y/z/rotation 各有曲线；AdsFov model/world 可空，channel.smooth=true；含26种 easing及 camelCase 别名 | 必须看 `AdsCurve.java`、`AdsPath.java`、`AdsFov.java`，注解提取不覆盖；路径用平滑进度，FOV 用原始进度后独立平滑，不能共用单一曲线 |
| `model_fov` / `zoom_model_fov` | 新 model_fov=70；zoom 旧“大于70回70”改为“≤0回70”，高FOV不再按旧上限处理 | `GunDisplay.h`/parser/渲染投影需联合核对；最终倍率与模型观察节点不由 preset 改写 |
| `sounds.<key>` | 旧字符串或 `{id,volume,pitch,volume_random_range,pitch_random_range}`；id必需；volume/pitch未给沿用调用 fallback，给出则覆盖；随机范围默认0且非负，volume≥0、pitch>0；最终响度≥0，音调≥0.0001 | parser 仅字符串，对象硬失败。`src-client/client/sound/GunSound.cpp` 还需映射 Minecraft sound event；Java tacz_sounds 缺失才尝试 sound event，不能把任意 `minecraft:` ID 当 Bedrock 已存在声音 |
| muzzle flash | type 默认 DEFAULT（旧四边形），RENEW走SnowStorm；first/third_person_flash 默认`tacz:muzzle_flash`，first/third_person_smoke默认`tacz:muzzle_flash_smoke`，显式null禁止对应粒子；flash_light_level=15且clamp0..15、initial_speed_scale=1、smoke_particle_count/scale=0表示用粒子定义默认，方向/角度可空 | `src/pack/MuzzleAssets.cpp`、`src-client/client/render` 仍旧表现；SnowStorm 定义/配件 modifier 的实际消费是阶段5/7工作，不能只复制 JSON |
| attachment muzzle modifiers | flash_hider、smoke_hider、smoke_count_scale、smoke_speed_scale及smoke方向/角度可空；有效倍率必须有限且非负，未给/非法getter回1；速度/数量与枪display相乘，方向由配件接管；未填flash_hider保留旧消音器隐藏整组效果行为 | 注解表与 schema-extra 联查；`smoke_scale`属枪display，并非本配件data字段；完整modifier/粒子应用链仍需后续核对，不承诺仅靠字段透传达到效果 |
| scope_lens | distortion=.05、aberration=.007、edge_width=.35、vignette_strength=1/width=.35、tint=#70AEE8/strength=.2、vision_mode=NORMAL、vision_gain=3/noise=.025；init对有限性及范围保护 | `ScopeLensConfig.java`与注解表为准；例如gain范围1..12、noise0...2，不能把字段可读当作Bedrock镜片效果可用 |
| hit display | ammo `enable_bullet_hole=true`，gun override 可空；hit_surface_particles 列表；hit_block_particle_count 可空；gun级优先 ammo级 | `src/pack/AmmoVisualAssets.cpp`、`src/pack/HoleAssets.cpp` 尚缺完整新策略；行为数据与纯视觉按客户端资源处理 |
| HitSurfaceParticle | name、count=1、life_time=20、surface_offset=.03/random_offset=0、normal_speed=.08/random_speed=.02、spread_angle=30；count_min/max/range、color/alpha/scale可选；count上限32、life1..200、offset≤1、speed≤2、angle≤89 | 非任意无界粒子指令；Java生成/材质选项需映射，Bedrock粒子后续仍搁置；字段声明初值不代替 getter clamp |
| animation `particle_effects` | 新关键帧通道，当前只支持枪口，locator不支持；空 sound/particle keyframe 忽略 | `Animation.cpp` 忽略粒子通道；`AnimationSounds.cpp` 对空声音已能安全跳过，但形式支持范围仍不同 |
| shell display | 抛壳新增模型/纹理覆盖字段 `model`、`texture` | `src/pack/ShellAssets.cpp`只读取ammo display的shell模型/贴图，未消费gun display新覆盖；`src/model/ShellEjection.cpp`保留运动计算，后续应补覆盖优先级 |
| pack info | `client/resource/pojo/PackInfo.java` 新 `logo`，用于创造过滤栏图标 | `GunPackLoader.cpp` 只取 name 等既有元数据；不应把此 UI 增量升级成 pack meta 全格式破坏 |

`ChargeData`、旧 `ExplosionData`、旧近战结构未见 1.2.0 新 schema；实际数值可变。逐枪旧 data 的顶层键变化见 [gun-data-changes.md](audit-tacz-1.2.0/gun-data-changes.md)：例如 M107 的 bolt/rpm 改动、Taurus943 的 charging/script 改动都属于数据行为变化，不能只复制模型/贴图后仍宣称原平衡。

## 6. Lua、状态机、计时与事件

**状态机（源码 diff）**：`P/assets/tacz/scripts/default_state_machine.lua` 两基线无 diff，保持冻结的第三方兜底。新 `default_state_machine_v2.lua` 通过 display 的 `state_machine` 或脚本 require 显式选择，**不按枪包版本自动切换**。默认包18个 display 直接引用 v2，42个 Lua 文件直接 require v2；另一个包含版本名称的文件就是 v2 自身注释，因此全文子串计数43不能当 require数。v2 的 `allow_run_overlay`/`updateRunOverlay` 让 draw/reload/bolt 与 run 叠加；inspect/melee 含 root 旋转仍降为 walk。Bedrock `src/lua/AnimationStateMachine.cpp` 支持资源模块预载和大部分同名 API；本轮仅静态对照，未初始化/运行新状态机。

**时钟（源码 diff）**：新增 `util/time/GunTime.java`，基于动画时钟的单调毫秒/纳秒、epoch，单人暂停停止推进，专服继续；离世/时钟回退切 epoch。射击定时任务检查 epoch、当前 player、状态锁和 shouldTick；复活/离开世界重置。Lua `getCurrentTimestamp()` 改为游戏枪械时钟，新增 `getRealSystemTimestamp()` 才给真实系统时间。它是可观察的 API 语义变化。

Bedrock `src/lua/ScriptApi.h:getCurrentTimestamp` 仍以 wallClock/nowMs 供值，动画 context 也有独立 timestamp，客户端 pendingShots 为 steady clock，服务端有 serverNowMs/boltNowMs。**推断**：若只替换 Lua 或只暂停动画，可能出现暂停后跳弹、冷却提前结束、heat/bolt时间基准不一致。后续需列清哪些时钟随单人暂停、哪些网络租期/身份校验不暂停，并以 epoch 作废旧任务；专服不可跟着某一客户端暂停。新增 real-system API 本轮默认脚本静态扫描未调用，但对第三方 API 契约应记录。

**脚本错误隔离（源码 diff）**：`entity/shooter/GunScriptGuard.java` 把操作绑定 `currentGunId` 与主手枪，捕获 LuaError 后 cancel 脚本状态并设失败标记，直到下次 draw 才恢复；不清射击冷却来绕过射速。脚本部分写入在异常前可能已发生，因此不是事务回滚。M870 类脚本新增 cache=nil 防护，避免新枪 tick 上一把枪状态。

Bedrock `GunLogic.cpp` 已有 protected_function、指令预算、异步寿命/同手检查和 warnOnce，这些继续保留；目前错误处理多为按 hook 返回/停止，尚非“整枪暂停直到 draw”，`startReload` 还刻意保存错误后的开始状态。不能照抄异常吞掉而忽略取消状态、延迟任务与冷却。建议作为兼容修复独立审查。

**事件（源码 diff）**：

| 事件 | 新调用边界 | Bedrock 提示 |
|---|---|---|
| GunFirePost | `ModernKineticGunScriptAPI` 成功发射后 SERVER 事件+tracking 包；本地预测也区别可取消 Fire 与成功 Post | 后续表现与扩展接口应消费成功事件，避免拒射也闪光/返弹；现有服务端权威结算继续 |
| GunFinishReload | 默认/脚本路径在 reload state 更新后统一发，self+tracking；不是只看动画结束 | 后续阶段7/8可据已完成动作通知，不用客户端动画代替服务端结算 |
| GunDraw | `LivingEntityDrawGun` 在替换 currentGunItem 前取 old/new 发事件与 tracking；本地 draw 先 ensureHasSentCarriedItem 再发包及客户端事件 | 包含 old/new，即使涉及空手转换也不能只看新枪；不应误认是等待抬枪动画结束的 post事件 |

## 7. 网络同步：可借鉴机制，不照搬 Forge 包

证据：[network.diff](audit-tacz-1.2.0/network.diff)、Java `network/NetworkHandler.java`、`network/message/ServerMessageSyncGunPack.java`、`resource/network/GunPackSync.java`、`resource/network/CommonNetworkCache.java`。

- Java channel VERSION 从 `1.0.5` 到 `1.0.14`，使用严格匹配；消息注册顺序也变，不能混用旧新端。
- 枪包同步先序列化公共 data/index，再 GZIP 压缩、256KiB 分片；压缩前后均限64MiB；分片含UUID、index、压前/后总长度，校验大小/顺序，完整快照收齐后解压、解析并重建索引；断连清理未完成传输。
- 它传 gameplay JSON/index（新增 variant/adapter 相关类别），**不传模型、贴图、音频或 Lua**；因此服务端声明新 API 或脚本并不会自动赋予客户端完整资源。`has_unload_ammo_script` 是资格提示字段，不是脚本传输。
- 两提交 `entity/sync` 的 diff 为空，Java仍9个同步键（8个枪械通用键加 throwable 的 self-only键）。**热量/蓄力不是 1.2.0 新加的 Java shooter sync键**。
- Bedrock `src/gun/SyncedShooterData.h` 当前 `ProtocolRevision=3`、16键（8原枪械键+3热量+5蓄力），是本移植权威状态设计；`src/net` 与 `src-client/client/gameplay/ClientShooter.cpp` 的会话/快照规则不能换成 Forge协议号。阶段8可借鉴压缩分片、上限、完整快照原子替换、失败清理；超大/畸形、重排/重复、断连和重进均需验证，不能据静态检查声称已抗压。

新增注册消息11个：

| 方向 | 类名 | 用途 / 前置 |
|---|---|---|
| S→C | `ServerMessageBulletHitBlock` | 方块命中粒子/表面效果；阶段5/8 |
| C→S | `ClientMessageInstallVirtualAttachment` | 虚拟原厂配件；阶段7 |
| C→S | `ClientMessageSetAttachmentVariant` | 配件变体；阶段7 |
| C→S | `ClientMessageSetSlotAdapter` | adapter选择与合法性；阶段7 |
| C→S | `ClientMessageAmmoStorageInteract`、`ClientMessageAmmoStorageClick` | 弹药库交互/虚拟条目；方块与容器前置 |
| S→C | `ServerMessageAmmoStorageContents` | 打开菜单者收到库存快照；不是全区块库存广播 |
| S→C | `ServerMessageGunFinishReload`、`ServerMessageGunFirePost` | 完成换弹、成功击发事件 |
| C→S / S→C | `ClientMessagePlayerUnloadGun` / `ServerMessageGunUnload` | 卸弹请求/成功声音与身份信息 |

## 8. 新子系统与平台边界

分类只表示后续可行性，**不估工期、不表示本轮获准实现**。Bedrock未有对应系统时列最接近的现有路径。

| 子系统 | Java 对应 | Bedrock 接点与分类 |
|---|---|---|
| 16枪/.300BLK/平衡与资源更新 | `P/data/tacz/index`、`P/data/tacz/data`、`P/assets/tacz` | `src/pack/GunPackLoader.cpp`、`packs/`：**依赖前置阶段**；先补31处脚本引用相关缺口、新数据消费，复核倍率/供弹，再决定默认包分发切换 |
| 可选原厂配件/变体/adapter | `BuiltInAttachmentSerializer`、`VirtualOemAttachment`、`SlotAdapterHelper`、index/variant/adapter POJO、改装GUI与网络 | `GunData.h`、`AttachmentRules.h`、`src/nbt/PackItem.cpp`：**依赖前置阶段7** 的配件索引、属性缓存、NBT、UI、服务端校验；仍遵循既有自带配件移交决定 |
| 瞄具测距/弹药数字 | `RangefinderManager`、`TextShow`、`client/model/papi/RangefinderPapi` | `FunctionalBones.cpp`、`GunRenderer.cpp`、`GunHud.cpp`：**依赖前置阶段7**；需文字材质、瞄具定位、射线和有效枪/配件数据 |
| 火控落点预测 | `RangefinderManager.calculateDrop`、`RangefinderImpactPredictionRender`；仅有效实体测距且ADS≥.9时显示，使用速度/重力/阻力及FOV | `src/gun/BulletPhysics.h`、`GunRenderer.cpp`：**依赖前置阶段**；不能简单 distance/speed，须与本移植实际弹道及配件倍率一致，非服务端命中保证 |
| 镜片畸变/夜视/热成像 | `ScopeLensRenderer`、`ScopeThermalRenderer`、`ScopeLensContour`、`ScopeLensConfig`：屏幕/模板/颜色捕获与专用shader | `src-client/client/render/GunRenderer.cpp`：**受平台限制**；Java OpenGL/FBO/stencil 与 Bedrock normal/deferred/RTX无直接对应，未核实可用捕获/后处理入口；只解析字段不算实现 |
| SnowStorm枪口/烟/关键帧/近战粒子 | muzzle POJO、`client/particle`、动画 particle 通道、配件 modifier | `src/pack/MuzzleAssets.cpp`、`AmmoVisualAssets.cpp`、客户端粒子/枪口渲染：**受平台限制**；定义注册、碰撞和回收契约仍未解决，继续搁置；不因新包自带粒子而擅自恢复 |
| 开火照亮手臂 | muzzle flash `flash_light_level` 与第一人称渲染 | `GunRenderer.cpp`：**受平台限制**；仅手部局部亮度与照亮场景不同，不能据日志推导RTX场景灯可用；既有手臂光照问题另验 |
| 挂板/发光挂板 | `block/GunPegboardBlock`、`GunPegboardSlotHelper`、block entity、renderer；连接/拐角/染色/双面槽位与放置预览 | `src-server` 方块注册、`src/nbt/PackItem.cpp`、客户端世界枪模型：**依赖前置阶段7** 的第三人称/世界渲染及自定义方块持久化；发光版本Java方块亮度10，不等于模型emissive |
| 枪展示柜 | `GunDisplayCaseBlock`（locked/四向连接、成组锁定）、block entity 与 renderer | **依赖前置阶段7**；锁定权限/联动、取放与存档契约另设计，当前无等价方块系统 |
| 铁/金/钻石弹药库 | `AmmoStorageBlockEntity`、`AmmoStorageInventory/Menu`、helper与升级recipe；最多27种条目，sample+long计数，revision，按同item同tag分组 | `src/nbt/InventoryAmmo.h`、物品/容器桥：**依赖前置阶段**；不是把原生ItemStack count扩大；虚拟库存/便携NBT/升级守恒、服务端菜单和快照都需实现，原阶段3堆叠上限不能复用为大容量表示 |
| 新创造筛选、分类与tooltip | `PackInfo.logo`、creative tab、marksman_rifle、index.sort、client tooltip | `src/pack/PackItems.cpp`、`ItemTooltip.cpp`：数据/tooltip修补**可直接做**；创造栏UI本体**依赖阶段7**，未知枪类别不能使可加载枪消失 |
| 工作台/JEI/进度树 | Java `compat/jei`、工作台menu及 `P/data/tacz/advancements` | `src/pack/PackItems.cpp` 与未来工作台：**依赖阶段7**；JEI/Forge advancement本体**受平台限制**，Bedrock是否需等价查询/成就由用户定，非强制一比一移植 |
| VBO/LOD/PBR/第三人称优化 | Java模型渲染、LOD资产、PBR贴图 | `src/model/RigidGunModel.cpp`、`GunRenderer.cpp` 已有一次建网格/骨矩阵；**受平台限制**（Java VBO/PBR不能直搬），LOD选择与世界枪模型**依赖阶段7**；没做性能测量，不承诺新资源更快 |
| 小范围健壮性修复 | 空keyframe、constraint、非法mode/null资源ID检查 | `Animation.cpp`、`GunPackParser.cpp`、`BulletSystem.cpp`：**可直接做**，逐项保留旧包回归边界 |

## 9. 已完成阶段的回改清单

本表记录后续必须复核的已完成内容，**没有将原验收整体撤销，也没有把待验0.4.29–0.4.32升级为已验收**。

| 阶段 | 回改或重验范围 | 验收样例 |
|---|---|---|
| 0 网络/基础 | 当前Bedrock独立协议、会话清理保留；GunTime设计需统一客户端/集成服暂停语义；新包同步仍阶段8 | 单人暂停/继续、断连重进、同槽同ID换枪、死亡复活后不得补播旧连发 |
| 1 基本枪械/换弹 | getBoltByInt、卸弹API依赖、强退ADS、ADS预设/模型FOV、constraint、声音对象 | AK47/M4A1空仓和战术换弹；M249/AA12开膛0无假膛弹；M107新bolt；ADS中拉栓/换弹；新旧constraint负关键帧 |
| 1 Lua/状态机 | 冻结旧fallback，显式v2；脚本失败隔离、计时契约；脚本缓存与切枪身份 | 旧第三方仍走旧default；v2 draw/reload/bolt叠run，inspect/melee不叠；异常不崩/不重复扣弹/不绕冷却，重新draw后恢复 |
| 1 音效/HUD | SoundData对象、vanilla event映射、第一人称相对位置/并发；旁观HUD已有门禁 | 老字符串听感不变；对象volume/pitch覆盖且随机有界；移动时声音位置；旁观不显示；其它玩家音效仍阶段8 |
| 2 多枪包 | 新schema与静态API补齐后重新跑默认70；不擅改既有同路径覆盖顺序；不要把容忍未知字段当支持 | 数据/index/display/声音优先级回归；默认新模块存在；未指定state_machine仍旧fallback |
| 3 物品 | .300BLK、精确stack_size/name/sort/marksman类别，卸弹返还守恒；新adapter不能误当消耗物品 | 满库存返弹/掉落、不同NBT弹药不合栈、旧超限栈不自动截断、未知分类仍可枚举 |
| 4 已验拉栓及待验机制 | M1866脚本，Minigun库存冷却/实时供弹，蓄力取消逐发换弹，爆炸过滤与正半径，recoil push | Minigun收起再切回；HOLD松手/DELAY松手续充；充能枪逐发换弹按开火；爆炸0/负/非有限半径；push地面/空中/乘员 |
| 5 已做效果 | 空关键帧/粒子通道边界、enable_bullet_hole、shell覆盖、新资产；新粒子仍搁置 | 旧抛壳/弹孔/枪口三后端回归，忽略的新粒子要有明确能力边界；不动已完成campfire轨迹 |
| 6 皮肤 | 本次无皮肤契约证据可解除阻塞 | 保留默认手臂与现有owner/发布门禁，不引入新hook |
| 7/8/9 未完成阶段 | 配件与世界模型、同步与第三人称事件、Arcana各按原阶段推进 | 新功能前置不能因Java“已实现”而跳过；Arcana未知字段/API仍不是TACZ标准 |

第三方风险只沿用 `GUNS-0.3.19.md` 的旧审计：Cyber Armorer35、ClassicRCCRP164、TWX14、MS-Mobius58、默认54共325枪。旧表的依赖/API结论对应当时基线，不代表本轮重新加载；其 extras/gunsmithlib/apotheosis/Arcana字段不会因为1.2更新自动变成标准。旧包默认状态机和覆盖顺序是优先回归对象，本轮没有读取那些包。

## 10. 推荐顺序、收益/风险与待决定项

建议后续按以下依赖推进；每项实现仍需另行任务授权：

1. 先锁定“继续支持旧包、增加1.2契约”的兼容目标，补 getBoltByInt、SoundData、关键字段、constraint、时钟/错误隔离设计；保留旧状态机fallback。
2. 在阶段4验收中加入库存冷却、蓄力取消换弹、强退ADS、卸弹守恒与新拉栓脚本；爆炸保留已有防护，复核原生效果边界并补实体过滤。先验证旧默认包，再验证新70枪对应代表样例。
3. 再决定默认包切换；同步更新数据、脚本、显示和资源，明确尚不支持的配件/特效，不能只换PNG或只换Lua。当前生产目录不在本轮操作范围。
4. 阶段7处理自带/虚拟配件、adapter、变体、光学功能和世界模型；新方块/工作台需要持久化/容器设计。阶段8再完成枪包快照同步与远端事件，顺序遵循既有用户决定。

五项主要收益/风险：

| # | 收益 | 对应风险 |
|---|---|---|
| 1 | 16新枪、.300BLK及资产修复可扩内容 | 70/70解析成功掩盖31处脚本引用缺口；空仓换弹可能出错 |
| 2 | 实时供弹、库存冷却和充能中断能改善Minigun/逐发枪体验 | 现有阶段4尚待实机，换基线会叠加未验变量；服务端权威不能被Java客户端算法削弱 |
| 3 | ADS曲线、constraint与v2动作改善表现 | 改错默认回退会破坏第三方旧包；未知字段静默忽略导致“看似支持” |
| 4 | 卸弹与虚拟配件提供玩法闭环 | 返弹/虚拟物品/旧任务身份若不统一，会造成丢弹、重复返还或旧枪写新枪 |
| 5 | 压缩分片和成功事件改善大包/多人基础 | Java只同步公共JSON；Bedrock协议、素材、Lua、三后端渲染和生命周期仍需独立设计 |

用户待决定（本轮不阻塞文档提交）：

- 默认包何时切换：先兼容修复并完成阶段4验收后整体更新，还是继续以1.1.8内容为默认、1.2作可选验证目标？建议前者满足门槛后切换。
- 卸弹/recoil push/趴下与仇恨是否纳入阶段4目标；仇恨、友军穿透/忽略表等新配置采用Java默认还是另定产品策略？目前不新增hook。
- 新瞄具先提供普通视觉与数字功能、热成像延后是否可接受；不得把降级显示标为完整热成像。
- 挂板/展示柜/弹药库、JEI等价查询/进度树是否排入阶段7扩展，或保持可选。本文不估工期。
- 1.2内容切换后的回归范围，是否同意以上代表样例及旧第三方fallback作为门槛；实际用户包扫描需另获授权。

## 11. 未核实项与结论边界

- 未运行Java/Bedrock游戏、BDS或新Lua VM；未验70枪射击/换弹/切枪、v2动作、暂停与网络联调。静态脚本引用只是候选集合。
- 未实测渲染效果/性能、PBR/LOD、热成像/夜视、SnowStorm粒子、手臂照明、第三人称与掉落物；日志中HK416/Vector/RPG等修复未逐资产视觉复现。
- Forge外部依赖的动画时钟/SimpleBedrockModel内部实现、JEI/Player Animator兼容未做完整运行验证；“暂停停止”以TACZ调用契约和官方声明为证据。
- Bedrock AI目标/队伍、原生容器/新方块持久化、镜片捕获与后处理入口是否需要新hook尚未核实；无可用入口结论也不能反推平台永远做不到。
- 字段提取不是全Gson schema；serializer错误恢复、所有范围/无穷值行为、动态Lua调用和每个配件modifier还需实施时补核。本文只对明确读过的契约给确定结论。
- 只比较固定的两个提交；不声明本地参考就是未来/当前全部补丁的最新版本。主树未提交内容和第三方枪包本轮均未重新审计。

## 12. 复跑方式与产物

在本 worktree 运行（依赖目录可替换成自己的已安装头文件；不触发依赖安装）：

```powershell
python scripts/audit-tacz-parser.py --old F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.1.8 --new F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.2.0 --clang E:/Programs/LLVM/bin/clang++.exe --json-include C:/Users/MRUIAW/AppData/Local/.xmake/packages/n/nlohmann_json/v3.12.0/ab8414047c424750bdc9d7a0ff7afdde/include --glm-include C:/Users/MRUIAW/AppData/Local/.xmake/packages/g/glm/1.0.1/18615f0387cd4e2ab2e9ea9965afc784/include
python scripts/audit-tacz-1.2.0.py --old F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.1.8 --new F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.2.0 --normalized-dir build/audit-tacz-1.2.0
```

前一步编译**离线审计程序**（非模组），所有header/exe/obj/规范化JSON在 `build/audit-tacz-1.2.0`，不提交；后一步生成 `docs/audit-tacz-1.2.0`，检查参考HEAD及生产输入hash，输出UTF-8无BOM/CRLF。后一步不传 normalized-dir 可做strict扫描，但注释造成的跳过不能当枪包错误，且不产生本报告等价的生产兼容证据。

机器附录：summary、完整文件状态、注解差异/补充线索、默认包字段形状、逐旧枪data变化、Lua API引用、两份生产解析结果、mechanics/network/schema/animation-sound四组diff。数字由脚本生成，正文机制结论由实际Java类/Bedrock代码阅读得出。重新生成不复制模型、贴图、音频或包Lua到提交中。
