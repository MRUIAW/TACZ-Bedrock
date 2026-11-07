# 技术验证记录

当前兼容分支实现版本 **0.4.33**（2026-11-07）：TACZ 1.2.0 第一批 Lua/声音对象/constraint 兼容，双端 Release 与 541 用例 / 1,374,952 断言通过，实机待验；见 [COMPAT-120-A-0.4.33](COMPAT-120-A-0.4.33.md)。基线已含爆炸 0.4.29、过热 0.4.30、蓄力 0.4.31、背包直接供弹 0.4.32；本批次不修改其验收状态，阶段记录以 ROADMAP 为准，原清单见 [EXPLOSION-0.4.29](EXPLOSION-0.4.29.md)、[HEAT-0.4.30](HEAT-0.4.30.md)、[CHARGE-0.4.31](CHARGE-0.4.31.md)、[INVENTORY-AMMO-0.4.32](INVENTORY-AMMO-0.4.32.md)。合并后的构建与测试结果须以合并提交重新验证为准。以下保留 0.4.28 与更早版本的验证记录，不能当作上述兼容修复的验收。

当前版本 0.4.28，目标 LeviLamina 26.60.3 / Minecraft 1.26.60（2026-11-06）。用户已部署 `925dcf1` 并通过玩家命中验收；LL 26.51.9/26.60.3 getEntities 实现相同、dev 也有候选遗漏，不将旧“命中实体”记录当玩家射击验证。server 靶方块 ID 临时方案保持，待 LL 修复导出后恢复 vftable。用户 hi2 cursor-diag-v1（23:36–23:38）证实 selected=[-1] 阻断 cursor 解析；0.4.28 改为 controller source 与 renderer/group 的 id+aux 和完整 identity 严格匹配，修复版未部署、待实机验收，见 [CURSOR-26.60-DIAG](CURSOR-26.60-DIAG.md) 与 [PORT-26.60](PORT-26.60.md)。下表是原 LeviLamina 26.51.9 / 客户端 1.26.51.01 单人世界的历史实测，不回写为新 SDK 验收；旧记录中的 26.51.7 亦保留当时环境。

| # | 项目 | 结果 | 实现位置 |
|---|------|------|----------|
| 1 | 自定义包双向收发 | 通过（单人） | `src/net/DebugPackets.h`、`ll::network::PacketBase` / `PacketHandlerBase` |
| 2 | 物品 NBT 读写、同步到客户端、退出重进后保留 | 通过 | `src-server/server/ServerProbe.cpp`：`ItemStack::mUserData` + `setUserData` + `Player::setSelectedItem` + `sendInventory` |
| 3 | 手持枪时拦截原版左键 | 通过（单击和按住都不会挖方块或攻击） | `src-client/client/ClientProbe.cpp`：`MouseInputEvent::cancel()` |
| 4 | 自解析 geo 模型替换第一人称手持物渲染 | 通过（静止姿态，带贴图，跟随视角不抖动，单面无缺面） | `src-client/client/render/GunRenderer.cpp`：hook `ItemInHandRenderer::renderFirstPerson`，Tessellator 建网格，stb 解码 PNG 后 `TextureGroup::uploadTexture` |
| 5 | 播放枪包目录里的 ogg | 通过（枪声、切换模式声，连点无卡顿） | `src-client/client/sound/GunSound.cpp`：读取 `tacz_sounds/<path>.ogg`，`SoundEngine::playFromMemory`（非定位） |
| 6 | C++ 驱动 `tacz:bullet` 实体 | 通过（正常速度可见，命中方块即消失无残留；234 发中 173 命中方块、60 寿命到期） | `src-server/server/BulletSystem.cpp` + `packs/behavior_packs/tacz_bp`：`CommandUtils::spawnEntityAt` 生成，`ServerLevelTickEvent` 每 tick 推进，`BlockSource::clip` 判定方块 |
| - | 客户端 HUD 文字绘制 | 通过 | `AfterUIRenderEvent` + `MinecraftUIRenderContext::drawText`，只画 `.hud_screen` 视图 |
| - | 服务端命令注册（单人） | 通过 | 监听 `ServerCommandRegisterEvent`，每次进世界重新注册 |
| - | 游戏内加载默认枪包（54 把枪） | 通过 | `/tacz packs`、`/tacz setgun` 校验枪 ID；回复改用 `Player::sendMessage` 后聊天栏可见 |

## 方块原版弹射物回调（2026-11-06，阻塞）

独立调查确认 TargetBlock 读取 ProjectileComponent 的 mHitResult.mPos，缺少组件时仅接受 FireworksRocket 类型；当前 tacz:bullet 实体定义和生成代码不满足。真实 26.60.3 server SDK 的组件哈希/布局静态断言编译通过，未部署或做运行时实体检查。遵照用户“有检查导致不触发就停止”的要求，未接入虚调用、未改子弹组件/类型、未升版本；详见 [PROJECTILE-BLOCK-26.60](PROJECTILE-BLOCK-26.60.md)。原 holeTarget ID 临时判断只影响弹孔，不是红石回调。

## 注意事项

- 客户端和服务端在同一进程时共享一张包处理器表，所以 C2S 和 S2C 必须用不同的包类型。
- 命令参数结构体不能放在匿名命名空间里（boost::pfr 反射要求外部链接）。
- 单人世界里，自定义命令的 `CommandOutput::success` 文本不会显示在聊天栏（加了前缀也不显示），但命令确实执行了，日志里有输出。原因未查，暂不影响；需要给玩家看的反馈改用 `Player::sendMessage`。
- 单人模式测不到网络延迟，也测不到"服务端装了 mod、客户端没装"的情况，这两项留到有 BDS 时再测。
- 只取消 `MouseInputEvent` 就足以挡住按住左键的连续挖掘和攻击，暂时不需要 hook `InputHandler`。
- **向 LeviLamina 申请符号（mcapi-requests）前必须逐条核对，不得凭记忆或推导填写**（2026-11-05 用户要求）：
  1. 每个符号都必须来自链接器对真实探针的原始错误输出（`LNK2019` 里括号内的 `__imp_?...`），不得手写、拼接或套用旧版本 SDK 的名字；提交前用脚本把申请稿里的每一条与原始 `link-errors.txt` 逐条比对，写明请求数、重复数和"不在链接输出里"的数量，后者必须为 0。
  2. 每个符号都要标明是**客户端符号**还是**双端符号**，并与 Platform 栏一致。判断依据是 26.60 参考源码里该类头文件的位置：只在 `src-client` 的是客户端；在 `src` 的是双端共用，其中带 `LL_PLAT_C` / `LL_PLAT_S` 的成员分别只属于客户端 / 服务端；`src-server` 里只有空壳（如 `class ParticleSystemEngine {};`）说明该类服务端没有内容。客户端和服务端 mod 要分别申请，不能把只存在于一端的符号填到另一端的 Platform 下。
  3. 确认符号在目标游戏版本里真实存在，而不只是"链接器报了名字"：对照该版本 `Minecraft.Windows.exe` 的只读静态分析，或同版本的已加载实测；证据等级（确凿 / 强 / 弱 / 未验证）写在申请稿的本地审阅部分，不确定的明确标注，不写成确定。
  4. 先查 26.60 头文件里该函数是 `MCAPI`（已开放，不必申请）还是 `MCNAPI`（未开放，才需要申请）；已开放的不重复申请。
  5. 模板类（带 `<>`）不在 mcapi-requests 申请，须在 LeviLamina 主仓库提 feature request 请求人工还原；非模板类的缺失成员布局放 Classes 栏，函数逐个放 Symbols 栏。
  6. 申请文本只写需求，不写论证；Justification 一句话。

### 第一人称渲染（0.2.1–0.2.3）

- 材质：`MovingBlockActorRenderer::mBlockMaterials[RenderlayerAlphatest]` 能画出贴图，配合 `ActorShaderManager::setupShaderParameters(screen, blockSource, 全亮 BrightnessPair, ...)`（Lamium 画贴图方块的做法）。`entity_alphatest` 画不出东西；`ItemInHandRenderer::mStaticMaterial` 在第一人称渲染器上未初始化；`debug` 纯色材质可用作排查。
- 摆放：第一人称渲染时世界矩阵栈顶就是相机的反向旋转，把 TACZ 的 `firstPersonIdleTransform` 乘在它上面即可得到正确的视图空间位置。**不能替换视图矩阵**：push 一个单位视图矩阵后渲染器内部空指针崩溃（`+0x30`）。
- UV 和法线：设置 `Tessellator::mNextUV[0]` / `mNextNormal` 后再 `vertex()` 能正确写入（日志 uv0、normals 数量与顶点数一致）。
- 网格只在首次手持时构建一次并缓存（AK47：605 个骨骼，7608 个顶点）。
- 已知缺口：光照固定为全亮；没有手臂和动画；第三人称仍是原物品。

### 音效（0.2.5）

- `SoundEngine::playFromMemory(name, data, size, is3D, ...)` 直接播放 ogg 字节，无需资源包。字节缓冲在进程内一直保留，因为引擎可能在调用返回后继续读取。
- display 的 `sounds` 里有些键在枪包中没有对应文件（如 AK47 的 `reload_tactical`、`inspect`）；这些声音实际写在动画关键帧的 `sound_effects` 里，要随动画系统一起播放。
- 空音效 ID（`""`）在 TACZ 里表示不播放，必须跳过而不是报错，否则 fn_fal、hk_mk23、spas_12 的 display 会整体加载失败。
- 尚未验证：3D 定位播放（其他玩家开枪的声音）、服务端广播。

### 子弹实体与 mod 自带包（0.2.6）

- LeviLamina 会自动加载 `<mod 目录>/resource_packs/*` 和 `<mod 目录>/behavior_packs/*`：资源包在客户端启动时加入全局栈，行为包在每次进世界时加入该世界的栈（单人和 BDS 都一样，见 LL `src-*/ll/core/main_win.cpp`）。不需要在世界设置里勾选。日志里能看到 `Pack Stack - [00] TACZ Bedrock ... @ ./mods/tacz/behavior_packs/tacz_bp`。
- 包只在游戏启动时读取，改了包要重启游戏。包的 UUID 必须固定。
- `Actor::moveTo` 和 `Actor::teleport` 两种同步方式在客户端看起来差别不大，默认用 `moveTo`。
- 250 m/s（每 tick 12.5 格）的子弹在正常速度下肉眼可见。
- 行为包里的 `minecraft:timer` 15 秒保底消失，防止 mod 不再驱动时子弹残留。
- 尚未做：水中阻力、曳光渲染。

## 实现阶段

### 命中实体与伤害（0.3.1，通过）

- 游戏内确认：护甲有减伤，爆头伤害高于身体。日志：无甲村民身体 20→11（9 点），僵尸爆头 20→7（13.5 取整）。
- 穿甲部分运行时选中的伤害原因是 Magic（14），确认不受护甲减免。死亡信息可能显示为魔法致死，后续需要处理。
- 基岩版僵尸自带护甲，身体命中掉 7–8 点而不是 9 点，属于原版行为。
- 致命一击时第二段（穿甲）伤害返回未生效，因为第一段已经打死目标，正常。
- 已知问题：爆头判定区间依赖 `getHeadPos()`。基岩版僵尸报告的眼高是 1.62，Java 是 1.74，导致打中头顶（离脚 1.9 格以上）被算作身体。TACZ 自身支持按实体配置爆头 AABB（`HeadShotAABB`），后续照此实现。
- 尚未做：玩家对玩家的延迟回溯、散布、爆炸。
### 射击（0.3.2–0.3.3，通过）

- 游戏内确认：全自动节奏均匀，G 键切换全自动/单发，子弹穿过栅栏和树叶。
- 0.3.3 日志：帧 hook 94 Hz；全自动间隔平均 100.2 ms（中位 100，95% 在 95–106 ms），即 600 RPM。
- 教训：LeviLamina 的 `ClientThreadExecutor` 每个客户端 tick（50 ms）才执行一次，`executeAfter` 也按 tick 取整，不能用来做射速计时。按帧执行的逻辑放在 `MinecraftGame::update` hook 里（Lamium 同样做法）。
- 连射时开火时间戳取"上一发 + 射击间隔"而不是当前时间，帧间抖动不会累积；停顿超过两个间隔后重新计时。
- 命中判定与 TACZ 一致：子弹是逐 tick 的线段，不用子弹实体自身的碰撞箱；实体碰撞箱 0.0625 只用于客户端显示。

- 待办（已与用户确认）：伤害保持 TACZ 的两段结构（`tacz:bullet` + `tacz:bullet_ignore_armor`，各清一次无敌时间）。基岩版不能注册自定义伤害类型，穿甲段只能用 Magic，所以死亡信息另外 hook 替换为 TACZ 的 `death.attack.tacz.bullet`（"%1$s 被 %2$s 击倒了" / 带枪名的 `.item` 变体），文本取自枪包 lang。
