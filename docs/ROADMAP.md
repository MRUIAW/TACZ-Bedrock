# TACZ-Bedrock 路线图

> 当前开发版本 **0.4.150**（2026-11-24）：配件数据加载与 give attachment（0.4.75），判定与装卸纯逻辑（0.4.76），提示对齐与 attach/detach 命令（0.4.77，待实机），曳光弹长度只读诊断（0.4.78，待实机采样），提示 Shift 修复（0.4.79，待实机），第一人称配件模型显示（0.4.80，待实机）；MC 1.26.60 / LL 26.60.7。经典皮肤绑定已回退，见 [SKIN-BIND-0.4.73](SKIN-BIND-0.4.73.md)。；0.4.86 已实现回调单对象关联、析构失效与 VirtualQuery/SEH 加固，64×32 安全回退；待实机，见 [SKIN-ARMS-0.4.86](SKIN-ARMS-0.4.86.md)；0.4.86 实机仅默认臂、无崩溃；0.4.87 已实现逐项元数据诊断、经典 JSON 限定放宽与 strict A/B，待实机，见 [SKIN-DIAG-0.4.87](SKIN-DIAG-0.4.87.md)；0.4.87 放宽实机通过，现停在 texture-no-handle；0.4.89 已补颜色句柄逐步诊断、失败缓存 500ms 限频重试，新增皮肤评估分段计时和稳态去格式化；0.4.89实机450–600FPS/CPUmean约0.22ms；0.4.90定位variant-empty/旧版invalid，改走0.4.91自有像素上传，外观待实机，见 [SKIN-HANDLE-0.4.89](SKIN-HANDLE-0.4.89.md)；0.4.91已实现受保护像素复制与自建上传、成功缓存/失败500ms限频、上传释放计数，外观与≤0.30ms目标待实机，见 [SKIN-PIXELS-0.4.91](SKIN-PIXELS-0.4.91.md)
>
> - **1.2.0 兼容修复实机验收（2026-11-07，使用 1.2.0 默认枪包）**：0.4.33（getBoltByInt、unloadAmmo API、对象声音、constraint 绝对值）空仓换弹与旧包回归正常；0.4.34/0.4.35 Taurus 943 逐发装填按开火键可打断、M1014 疾跑打断换弹的两种顺序与 Java 一致；0.4.36 AK-12 枪身侧面、PKM 弹鼓 z-fighting 已消失，回归通过，性能几乎无下降。**注意**：Taurus 943 的逐发装填脚本只存在于 1.2.0 默认包，使用 1.1.8 默认包时它仍是普通弹匣换弹、打不断。
> - **z-fighting 的真实根因未取证**：实际顶点位置格式是 half4 还是 float3 没有读数（日志无 `[gun-packed-cache]`）；用户决定修好即可，不再追查。方案与回归数据见 [ZFIGHT-FIX-0.4.36](ZFIGHT-FIX-0.4.36.md)。
> - **新发现的小问题**：用户反馈 Java 版持枪离屏幕更近，我们略远（尚未调查，见阶段 5 条目）。
>
> - **近期进展**：阶段 4 的爆炸、过热、蓄力、背包供弹（0.4.29–0.4.32）验收；剩近战。参考源码已区分为 `_reference/TACZ-1.1.8`（我们移植的版本）和 `TACZ-1.2.0`，正在做只读差异审计，尚未决定是否跟进 1.2.0。26.60 移植验收通过，含网络包握手、子弹命中玩家（0.4.27，此前 26.51 上也打不到玩家）、鼠标拿起枪/弹药的图标（0.4.28）。子弹命中方块时调用原版方块回调（标靶红石、钟）因 Bedrock 标靶要求 ProjectileComponent 而搁置，见 [PORT-26.60](PORT-26.60.md) 与第四节。原生手臂 D2 仍搁置，D1 记录保留。0.4.25 袖层细线消失仅初步验收，见 [SLEEVE-INSET](SLEEVE-INSET.md)。
> - **已知缺口**：烟遇墙无碰撞（含碰撞组件的粒子定义会被引擎丢弃，原因未定位）；经典皮肤绑定 0.4.73 实机崩溃、已搁置，手臂仍为默认；右手袖层末端细线已初步消除（0.4.25），有袖层贴图的皮肤上是否正常待复查。
> - **烟能飘多远**：未装 UtilityRenderDistanceExpansion 时，约 80 格后随原生追踪范围停止（与 Java 的 80 格一致）；装了该模组（服务端 `actor_interest_chunks`、客户端 `entity_range`）后可延伸到很远，这是扩展，不是 Java 行为。
> - **搁置项**：server 靶方块临时方案待 LL 修复导出后撤回；粒子后续工作、标靶红石仍暂缓，见第四节。经典皮肤绑定（0.4.73 实机崩溃）搁置。曳光弹（0.4.69–0.4.71）已验收。
>
> 本文件每个版本更新一次。逐版的详细改动见 [`CHANGELOG.md`](../CHANGELOG.md)，各项调查与设计见 `docs/` 下的专题文档。
> TACZ 1.2.0 跟进评估见 [1.2.0 对 1.1.8 源码审计](TACZ-1.2.0-AUDIT.md)（只读审计，不改变本路线图阶段状态）。

图例：✅ 已完成并通过实机验收　🟡 已实现，部分验收 / 有已知问题　🔧 进行中　⬜ 未开始　→ 已移交其他阶段　🔘 Java 版没有、为本移植额外加入的功能需求（与前面的状态符号叠加，如 `🔘 🟡` = 额外功能且部分验收）

---

## 一、总览

| 阶段 | 内容 | 状态 | 说明 |
| --- | --- | :---: | --- |
| 0 | 项目搭建、双端构建、技术验证 | ✅ | 0.1.0 – 0.3.0，六项验证全部通过 |
| 1 | **里程碑 1：AK47 单枪可玩（单人）** | ✅ | 0.4.0 完成；其他玩家听到开枪声移到阶段 8 |
| 2 | 多枪包兼容 | ✅ | 5 个枪包 325 把枪全部可加载，同路径覆盖顺序对齐 Java；依赖未实现机制的枪移交阶段 4 |
| 3 | 物品系统（真实物品、图标、名称、描述、堆叠） | ✅ | 拾取/容器/图标/地面补弹/飞行图标/堆叠上限/语言切换已验收；手持与掉落物外观并入阶段 7 第三人称 |
| 4 | 机制补齐（拉栓、背包供弹、过热、蓄力、爆炸、近战、自带配件） | 🟡 | 0.4.8–0.4.11 拉栓及相关接口已验收，其余机制待实现 |
| 5 | 效果（抛壳、枪口火焰、弹孔、弹药实体模型、飞行粒子） | 🟡 | 弹药模型三后端/移除/回归大体正常，方向难判、重进/换维度暂定；0.4.22c campfire轨迹连续/淡出已验，碰撞关闭；0.4.23c首段/不卡已验，d6000容量远距/连发待测；smoke/mycelium与AWP首段不改，其他后端/回收未验；曳光弹（0.4.69–0.4.71，含第一人称）已验收 |
| 6 | 皮肤（手臂显示玩家真实皮肤） | 🟡 | 0.4.72 探针证实 `SerializedSkinImpl` 布局可读；0.4.73 绑定实机崩溃（遍历 `ClientSkin` 注册表读到无效指针），代码已回退、保存在分支 `shelved-skin-bind-0.4.73`，手臂仍为默认。见 [SKIN-BIND-0.4.73](SKIN-BIND-0.4.73.md)；0.4.86 已实现回调单对象关联、析构失效与 VirtualQuery/SEH 加固，64×32 安全回退；待实机，见 [SKIN-ARMS-0.4.86](SKIN-ARMS-0.4.86.md)；0.4.86 实机仅默认臂、无崩溃；0.4.87 已实现逐项元数据诊断、经典 JSON 限定放宽与 strict A/B，待实机，见 [SKIN-DIAG-0.4.87](SKIN-DIAG-0.4.87.md)；0.4.87 放宽实机通过，现停在 texture-no-handle；0.4.89 已补颜色句柄逐步诊断、失败缓存 500ms 限频重试，新增皮肤评估分段计时和稳态去格式化；0.4.89实机450–600FPS/CPUmean约0.22ms；0.4.90定位variant-empty/旧版invalid，改走0.4.91自有像素上传，外观待实机，见 [SKIN-HANDLE-0.4.89](SKIN-HANDLE-0.4.89.md)；0.4.91已实现受保护像素复制与自建上传、成功缓存/失败500ms限频、上传释放计数，外观与≤0.30ms目标待实机，见 [SKIN-PIXELS-0.4.91](SKIN-PIXELS-0.4.91.md) |
| 7 | 后续里程碑（配件改装、枪械工作台、第三人称与手持/掉落物外观、热重载） | 🟡 | 改装系统、配件/适配器/激光束、第一/第三人称与掉落物 3D 外观已大部验收；工作台、第三人称双臂姿势、展示框、热重载等继续推进 |
| 8 | 服务端（BDS 联调、枪包数据同步、只装服务端时的提示、他人听到枪声） | ⬜ | 按用户决定放在阶段 0–7 之后 |
| 9 | Arcana 扩展（扩展字段、Lua 接口、Arcana 兼容） | ⬜ | |

---

## 二、各阶段明细

### 阶段 0：项目搭建与技术验证 ✅

| 项目 | 状态 | 版本 |
| --- | :---: | --- |
| LeviLamina 模组模板、服务端/客户端双变体、GPL-3.0 | ✅ | 0.1.0 |
| 自定义网络包双向收发 | ✅ | 0.1.1 |
| 物品 NBT 读写、持久化、同步到客户端 | ✅ | 0.1.1 |
| 手持枪时拦截原版左/右键 | ✅ | 0.1.1 |
| 用自解析模型替换第一人称手持渲染（最大风险项） | ✅ | 0.2.1 – 0.2.4 |
| 播放枪包目录里的 ogg | ✅ | 0.2.5 |
| 服务端驱动的子弹实体 | ✅ | 0.2.6 – 0.3.0 |

### 阶段 1：里程碑 1「AK47 单枪可玩」✅

| 功能 | 状态 | 版本 | 备注 |
| --- | :---: | --- | --- |
| 读取 TACZ 原格式枪包（无需转换） | ✅ | 0.2.0 | 宽松 JSON 解析与 Java Gson 一致（0.3.19） |
| 开火、射速、射击模式、散布 | ✅ | 0.3.2 – 0.3.3 | |
| 弹药、换弹（Lua 枪械逻辑） | ✅ | 0.3.4 – 0.3.32 | 用户确认无地面开火30→换弹立即30、满包地面补弹均通过；保留原生平衡枪写回 |
| 子弹命中、伤害、距离衰减、爆头、穿甲 | ✅ | 0.3.1 | |
| 第一人称模型与关键帧动画 | ✅ | 0.3.5 | |
| 转视角持枪惯性 | ✅ | 0.4.4 – 0.4.5 | TACZ root 惯性＋原生手持矩阵捕获；保留斜转残差，实机验收通过 |
| TACZ Lua 动画状态机 | ✅ | 0.3.6 | 走路/冲刺速率修正于 0.3.8 |
| 收枪动画 | ✅ | 0.3.7 – 0.3.8 | |
| 第一人称手臂 | ✅ | 0.3.11 | 皮肤见阶段 6 |
| 机瞄（ADS） | ✅ | 0.3.13 – 0.3.15 | 含 MDV 灵敏度、`constraint` 骨骼 |
| 蹲下腰射斜握 | ✅ | 0.4.21 | 2026-11-08 用户实机验收通过。补齐 `shouldSlide = crouching && can_slide`，复用枪包/default 斜握动画及 ADS/主轨道门禁；散布已接但本轮未改、蹲伏散布实机未单验；见 [CROUCH-SLIDE-0.4.21](CROUCH-SLIDE-0.4.21.md) |
| 后坐力 | ✅ | 0.3.14 – 0.3.15 | |
| `camera` 骨骼镜头动画 | ✅ | 0.3.15 – 0.3.17 | 跟随"摄像机摇晃"选项 |
| 瞄准与冲刺规则 | ✅ | 0.3.16 – 0.3.17 | |
| 渲染重做（网格建一次 + 骨骼矩阵） | ✅ | 0.3.18 | 修复抖动/闪烁、光追下枪不动，CPU 约 4.1 → 0.14 ms |
| 弹药 HUD、准星、命中提示 | ✅ | 0.3.20 – 0.3.21 | |
| 贴图问题（UV 回绕、贴花精度） | ✅ | 0.3.22 – 0.3.23 | |
| 音效 | ✅ | 0.2.5 – 0.3.34 | 本地播放；其他玩家听到开枪声移到阶段 8；与 Java 的听感差距见已知问题 |
| 退出重进后弹药数保留 | ✅ | — | 0.3.33用户验收：两把枪17+1与空仓0重进后保持 |

### 阶段 2：多枪包兼容 ✅

| 项目 | 状态 | 说明 |
| --- | :---: | --- |
| 默认枪包 54 把枪加载 | ✅ | |
| 第三方枪包加载（ClassicRCCRP、MS-Mobius、Cyber Armorer、TWX） | ✅ | 共 325 把枪全部加载（0.3.19） |
| 换弹时的额外弹匣、开膛枪显示、手枪收枪 | ✅ | 0.3.19 |
| `/tacz guns [命名空间]`、枪包素材缺失诊断 | 🔘 ✅ | 0.3.19 | Java 没有 `guns` 子命令，这是本移植为列枪与排查缺素材加的开发命令 |
| 325 把枪离线审计 | ✅ | `docs/GUNS-0.3.19.md`，脚本 `scripts/audit-gunpacks.py` |
| 多包同路径覆盖顺序 | ✅ | 0.3.34：原生枚举包序C→D→T→R→M；声音/display/index/Lua取最后包，模型/动画/贴图/gunpack_info取首包，语言按ResourceStack合并；音效、5.7x28图标、彩色名称、TWX换弹脚本实机与Java一致 |
| FN EVOLYS 换弹彩蛋 | — | 已调研：战术/空仓各有2%（`math.random(1,1000)<=20`）的`_easter`变体，动画`filp`（整个上机匣）而非`cap`，时长和音效相同；未实机验证 |
| 依赖未实现机制的枪（拉栓、爆炸、近战等） | → | 0.4.0 移交阶段 4 |

### 阶段 3：物品系统 ✅

| 项目 | 状态 | 版本 | 备注 |
| --- | :---: | --- | --- |
| 真实物品 `tacz:modern_kinetic_gun` / `tacz:ammo` / `tacz:attachment` | ✅ | 0.3.23 | 单一物品 + NBT，与 TACZ 一致 |
| `/tacz give gun|ammo` | 🔘 ✅ | 0.3.23 – 0.3.24 | 满包时溢出掉在脚边。Java 没有 `give` 子命令（Java 靠创造模式页签与原版 `/give`），这是本移植在创造页签实现前用来拿枪和弹药的开发命令 |
| 按语言显示名称 | ✅ | 0.3.24 | 0.4.0 用户验收：切换语言后多把枪名称显示正确 |
| 物品描述（tooltip）及弹药小图 | ✅ | 0.3.24 – 0.3.25 | 弹药数 31/31 规则与 Java 一致；行距保持原版 |
| 生存模式部分拾取（余量留在地上） | ✅ | 0.3.25 – 0.3.30 | 0.3.30原生路径已验收；部分拾取无声保持原版 |
| **按 AmmoId 统一堆叠上限（描述符桥接）** | ✅ | 0.3.28 – 0.3.30 | 箱子shift双向、漏斗、拖拽拆堆已验收；不包含换弹后拾取同步，旧结论已纠正 |
| 桥接生产运行时精简 | ✅ | 0.3.30 | enforce保留；周期/总计/caller统计已删，原生拾取/容器回归通过 |
| LL26.51.9 SDK升级 | ✅ | 0.3.33 | 双端Release/200项测试通过，既有hook签名断言无需修改；ItemDescriptor复制/移动构造与Item::buildDescriptor仍未补全，描述符桥不撤回；新皮肤API留待阶段6 |
| 创造模式背包满时吸取掉落物 | ✅ | 0.3.30 | 原版吸取并丢弃溢出已验收；无isCreative覆盖 |
| 物品栏/背包/箱子/漏斗图标 | ✅ | 0.3.24 – 0.3.31 | 0.3.30持续显示/重开/拖拽已验收；撤alpha实验后0.3.34快速回归通过；黑底是PNG本身 |
| 容器shift飞行图标 | ✅ | 0.3.33 | 7参数原生ABI，沿用原生位置/缩放曲线及alpha1；枪/弹药用户验收通过；玩家背包无动画属原版行为 |
| 背包消耗及随后拾取的客户端同步 | ✅ | 0.3.31 – 0.3.32 | 用户确认无地面60→30及满包地面补弹均通过；不是mLastSlots问题，不加take补包 |
| 枪械NBT立即更新及丢枪 | ✅ | 0.3.31 – 0.3.32 | 单槽实时包保留；普通setSelectedItem换为原生平衡setter，不增拾取补包；回归通过 |
| 弹药堆叠上限随枪包覆盖变化 | ✅ | 0.3.34 | 5.7x28 50、7.92x57 30、5.45x39 60，实机与Java一致；旧超限栈不截断/不迁移 |
| 手持与掉落物外观 | → | 0.4.0 | 与第三人称持枪共用世界空间渲染，并入阶段 7 |

### 阶段 4：机制补齐 🟡

包含阶段 2 审计出的依赖这些机制的枪（[`GUNS-0.3.19.md`](GUNS-0.3.19.md)；5 个包中 35 把声明了拉栓，默认包 7 把）。按优先级：

| 项目 | 状态 | 版本 | 备注 |
| --- | :---: | --- | --- |
| 手动拉栓（AWP、Kar98、M870 等栓动/泵动枪） | ✅ | 0.4.8–0.4.11 | 默认拉栓（0.4.8）、Lua 拉栓（0.4.9）、getAttachment（0.4.10）、Lua 射击（0.4.11）已按版本记录验收；见 [BOLT-0.4.8](BOLT-0.4.8.md)、[BOLT-0.4.9](BOLT-0.4.9.md)、[ATTACHMENT-0.4.10](ATTACHMENT-0.4.10.md)、[SHOOT-0.4.11](SHOOT-0.4.11.md) |
| 过热（Minigun 等 heat 数据枪） | ✅ | 0.4.30 | 服务端权威热量/冷却/锁、NBT、间隔/散布倍率、Lua、同步/动画/HUD；用户实测 Minigun 过热正常（2026-11-07）；见 [HEAT-0.4.30](HEAT-0.4.30.md) |
| 库存冷却 `inventory_cooling_per_tick` | ✅ | 0.4.40 | 2026-11-08 实机验收：背包/非选中快捷栏降热解锁，死亡重生后热量条保留并继续冷却；副手在基岩版不可用，未测。TACZ 1.2.0 非主手每 tick 线性冷却，覆盖背包、非选中快捷栏、副手；Minigun 满热 154 tick 归零解锁，旧包默认禁用；复用现有 tick/NBT/同步，见 [INVENTORY-COOLING-0.4.40](INVENTORY-COOLING-0.4.40.md) |
| 主动卸弹 | ✅ 实机通过 | 0.4.50 / 0.4.53 | 默认左右 Alt+R，可在 aim.json 改键，阻止同键普通换弹；250ms 动作锁、双端门禁、服务端槽位 revision/生命维度 scope、幂等结算与操作者成功声。invwatch 实机证据解除身份门槛，常驻观察与可选日志共享绑定；0.4.53 提示改为 action bar，实机通过；见 [UNLOAD-ENTRY-0.4.50](UNLOAD-ENTRY-0.4.50.md) |
| 背包直接供弹（Minigun、sfms:tb23） | ✅ | 0.4.32 | 服务端背包/虚拟备弹扣除、客户端检查及 HUD/动画供弹视图；用户实测 Minigun 背包供弹正常（2026-11-07）；未实现弹药盒（本项目没有该物品）；见 [INVENTORY-AMMO-0.4.32](INVENTORY-AMMO-0.4.32.md) |
| 蓄力（Rhino 357、Taurus 等） | ✅ | 0.4.31 | AUTO/HOLD/DELAY、服务端权威 tick、输入/同步、Lua/动画；用户实测蓄力正常（2026-11-07）；HOLD/DELAY 模式没有用独立配置测试；见 [CHARGE-0.4.31](CHARGE-0.4.31.md) |
| 爆炸（M320、RPG-7 等） | 🟡 | 0.4.29 | 服务端命中/空中引信、Java 自定义范围伤害/击退、单实体判定、按枪包破坏方块；用户实测伤害和方块破坏正常（2026-11-07）。**已知问题：爆炸粒子在约 32 格外不显示；RPG 与 M320 的爆炸粒子半透明**（原生爆炸表现，未查原因，随粒子后续处理）；见 [EXPLOSION-0.4.29](EXPLOSION-0.4.29.md) |
| 近战（刀类主攻击 / V 键附带打击） | ✅ | 0.4.51–0.4.60 | M1 规则完成；螳螂刀、sword_life、emergency_baton、0.4.54 击退与 katana 射程实机通过。0.4.56 两泵 trident 末击实测约 2.07s，手感接近 Java，其它延迟枪在 0.4.68 回归中实测通过（katana 蓄力、Colt Python、竹节、连发 RPM）。0.4.57 M3：V 键、本体来源、两可选包、权威 prep/cooldown/锥体/LOS/伤害击退，BDS 验收通过；M5 附件来源并入阶段 7（第四节）。0.4.60 M4：按键时本机第一人称 bayonet_stock/push 动画与 melee_stock/push 音效，BDS 实测正常；他人/第三人称动画并入第三人称阶段（第四节）。0.4.59 增加[逐目标只读诊断](MELEE-DIAG-0.4.59.md)，定位 M870 的 hit=0，判定不变。BDS 实测 AK47/M870 可近战,但须瞄准身体(Java 按目标眼位算锥角,瞄腿不中),与 Java 一致,不改。见 [M3](MELEE-STOCK-0.4.57.md)、[两泵](TASK-PUMP-0.4.56.md)、[刀类](MELEE-BLADE-0.4.52.md)、[取证](MELEE-BLADE-FIX-0.4.54.md) |
| 原生 crawl 接入 | ✅ | 0.4.43 | 2026-11-08 实机验收（0.4.44 修复连接后在 BDS 上测）：趴下动画、LIE 散布、镜头后坐力倍率、游泳不误判、站立/蹲伏/ADS/换弹回归均正常。只读 `isCrawling && !isSwimming`；Lua/慢速动画、准备期 LIE 散布、每发镜头倍率；不含 C 键、pitch 限制或 recoil push。见 [CRAWL-NATIVE-0.4.43](CRAWL-NATIVE-0.4.43.md) |
| recoil push | ✅ | 0.4.49 | 2026-11-08 BDS 实机验收通过（蓝冰单发/连发、空中、蹲伏、普通方块、趴下、乘船，A/B 开关对照均符合预期；日志 16 次 push 全部 `explicitPacket=sent`，tick 取自 `PlayerInputTick` 且与 replay tick 一致，0 次读回不一致）。单人世界同测符合预期。0.4.48 BDS 取证：21 次推力后服务端读回正确，库存阳性 17 包，所有者观察点 motion/correct/move=0，客户端速度/位移为零。0.4.49 保持强度与总速度写入，每 cycle 用引擎工厂构造原版 SetActorMotion 并定向发本人，跳过 IfNeeded；默认开启，`rdebug recoilmotionpacket 0` 回退旧路径。tick 对齐与延迟双发待实机；见 [RECOIL-MOTION-PACKET-0.4.49](RECOIL-MOTION-PACKET-0.4.49.md)。配件整对象替换留阶段 7。 |
| 持枪爬行 pitch 限制 | ✅ | 0.4.47 | 2026-11-08 实机验收：持枪爬行上/下限、空手与游泳不受限、后坐力过界后向内放行均正常。既有鼠标 turn hook 先 ADS 灵敏度再限角；上45°/下30°可配置，范围外可向内恢复；空手/游泳与程序化后坐力绕过。无新增 hook/符号/包，见 [CRAWL-PITCH-0.4.47](CRAWL-PITCH-0.4.47.md) |
| C 键主动爬行 | ⏸ 搁置 | 0.4.65 | `/taczcrawl intent` 默认关闭，B+D 意图包、服务端资格重判与每 tick 写 Crawling。**BDS 实测（2026-11-13）：包与校验正常，服务端写入 54 次，下一 tick 读回全部 false（引擎清除），碰撞箱 1.8、眼高 1.62 不变，玩家未趴下。0.4.64 开阔地 AuthInput 40 同样未采纳。** 结论：引擎每 tick 按净空重新推导姿态，写标志无效；候选路径是 hook `PlayerBoundingBoxStateUpdateSystem::tickPlayerBoundingBoxStateUpdateSystem`（26.60 头里为 MCAPI）改写 `PlayerInputRequestComponent` 的 mUnblockedToStand/Sneak/Crawl，须先加只读 hook 确认它对玩家执行（0.4.58 探针中该组件两端均 unavailable），需用户批准。另有 `/taczcrawl intent` 聊天栏无回显待查。见 [意图试验](CRAWL-INTENT-0.4.65.md)、[旧试验](CRAWL-TRIAL-0.4.64.md)、[设计](DESIGN-CRAWL-KEY.md) |
| 自带配件 `builtin_attachments`（如 AUG 默认瞄具） | → | — | 用户决定（2026-11-07）移交阶段 7，与配件系统一起做：Java 渲染、瞄准倍率、相机、鼠标灵敏度都要先查配件索引，依赖配件数据加载 |
| 命令 `/tacz give ammo` 的弹药 ID 参数 | ✅ 实机待验 | 0.4.67 | RawText 尾部纯解析支持无引号命名空间 ID、旧引号形式与可选数量 1..2304；`/tacz ammo <数量>` 不受影响，枪械命令未改。见[说明](GIVE-AMMO-ID-0.4.67.md) |
| 第三方枪包扩展字段与 Lua 接口 | 🟡 | 0.4.10–0.4.11 | 已完成上述配件查询及 Lua 射击接口，其余按审计清单逐项实现；Arcana 专属部分见阶段 9 |

### 阶段 5：效果 🟡

按抛壳 → 枪口火焰 → 弹孔（Java `BulletHoleOption` / `BulletHoleParticle`）→ 弹药实体模型/飞行粒子 → 曳光弹推进；后续研究与延期项目分别列出。

| 项目 | 状态 | 版本 | 备注 |
| --- | :---: | --- | --- |
| 本地第一人称真实弹壳模型 | ✅ | 0.4.16 | Lua popShellFrom 与已发布骨骼姿态；Java 视图帧解析运动、旋转及墙钟寿命，每窗口上限 129，切枪/换维度/退出/资源变化清理；见 [SHELL-0.4.16](SHELL-0.4.16.md) |
| 抛壳三后端与玩法回归 | ✅ | 0.4.16 | 2026-11-01 普通/deferred/RTX 验收：Kar98/霰弹枪各一壳，ADS/快转、切枪/重进及射击/命中/声音无回归；切 RTX 曾崩溃一次，栈仅 D3D12Core/game、无 tacz.dll，判为游戏 RTX 问题，见 logs/crash/trace_2026-11-01_17-47-07.log |
| 第三人称/其他玩家抛壳 | → | — | 自己的第三人称抛壳留阶段 7，其他玩家留阶段 8 |
| 第一人称持枪离屏幕的距离 | ✅ | 0.4.37 | 2026-11-08 实机验收：PKM 腰射枪体大小与 Java 一致，开镜世界放大与 Java 目测一致（0.4.39 修复后）。已应用腰射 `model_fov`（PKM 60°，原生常态 70°），复用公共投影校正，不移动模型、不改深度状态。根因见 [GUNDIST-DIAG.md](GUNDIST-DIAG.md)，实现与实机清单见 [ADS-PRESET-0.4.37](ADS-PRESET-0.4.37.md)；ADS 背景放大与 RPG FOV 时序诊断见 [ADS-ZOOM-DIAG](ADS-ZOOM-DIAG.md)；0.4.39 世界基准与灵敏度修复见 [ADS-WORLD-BASE-0.4.39](ADS-WORLD-BASE-0.4.39.md)。 |
| ADS 预设（ads_preset/ads_path/ads_fov） | ✅ | 0.4.37 | 2026-11-08 实机验收：PKM（renew）、RPG-7（legacy 回落）开镜节奏与世界放大和 Java 一致，疾跑与开镜中改 FOV 正常（0.4.39 修复后）。JSONC 资源、26 种 easing、分轴位置、独立模型/世界 FOV、legacy 内置回落；位置保持旧版 0～1 数值，FOV 改为 Java 1.2.0 曲线节奏，见 [ADS-PRESET-0.4.37](ADS-PRESET-0.4.37.md) |
| world-physics shells（可选） | 🔘 ⬜ | — | 世界空间弹壳碰撞、反弹、留在地上；不属于当前 Java 视图帧抛壳，未在 0.4.16 实现 |
| 本地第一人称枪口火焰 | 🟡 | 0.4.17 | 实际每发呈现触发，首帧捕获 muzzle_flash 姿态后固定；Java 双层全亮、随机旋转、25 ms 放大曲线、50 ms 仍显示/51 ms 消失；普通/deferred 外观已验收，RTX 按用户决定固定双层 alpha cutout（Java 0.1 遮罩），接受硬边和无加法发光；见 [MUZZLE-0.4.17](MUZZLE-0.4.17.md) |
| 只读逐帧枪口偏移 API | 🟡 | 0.4.17 | 已实现，为 0.4.22+ 曳光弹打基础，不参与游戏逻辑；消音器抑制（独立开关接口）留阶段 7，第三人称/其他玩家火焰留阶段 7/8 |
| RTX 枪口真正半透明：原版 held-item submit variant 6 | 🔘 ⬜ | — | 原版手持半透明方块走 variant 6，本模组网格走 fallback variant 2；安全提交适配与真正半透明后续再做，当前不新增 hook |
| RTX 枪口 moving-block SingleBlock world-pass（可选） | 🔘 ⬜ | 0.4.18 之后 | 后续实验，当前枪口火焰实现不变；attachable 实验见阶段 7 |
| 世界空间弹孔 | 🟡 | 0.4.18 | 每弹丸方块命中，命中点 32 格同维度接收；Java 粒子贴图来源/随机 UV 小片、尺寸/偏移、冷却/亮度、寿命/淡出及碰撞包围盒移除规则；上限 16,384、最旧先淘汰；见 [HOLE-0.4.18](HOLE-0.4.18.md)，待实机验收 |
| 弹孔三后端颜色与 emissive | 🔘 🟡 | 0.4.18 | normal/deferred/RTX 共用已探针验收的 moving-block SingleBlock 半透明路线；a0a2aa2 使用原生 UVBias，临时 UV A/B 命令已移除；独立 U/V 小片修正及颜色层/source/PBR 有界诊断已测试，hi2 三后端错色仍未确认解决；emissive 注册暂停，RTX 发光及 deferred 全黑仍未解决 |
| deferred 弹孔 analytic point lights | 🔘 ⬜ | — | 仅调研、未实现；待补全 typed light description、帧生命周期与提交时序，初始最多选择 32 个最近/最新有光弹孔，仅提交年龄 0–29 tick（30 tick / 1.5 秒冷却）的光源，不全量提交 16,384 个保留弹孔；需实测开销及无阴影漏光；见 [LIGHT-0.4.18](LIGHT-0.4.18.md) |
| RTX 弹孔照亮周围 | 🔘 ⬜ | — | 仅调研、未实现；analytic light 消费路径及 emissive 世界网格/TLAS/emitter sampling 两条路线均未证实可用；normal 当前路线不修改世界方块光照数据就不能提供此类真实光源，不安排隐形光源方块；见 [LIGHT-0.4.18](LIGHT-0.4.18.md) |
| 枪口 50 ms 场景光脉冲 | 🔘 ⬜ | — | 仅调研、未实现；复用后续弹孔光源机制及枪口世界坐标，deferred 优先，RTX 依赖上述验证；可见火焰 world-pass 另行评估，不因新增光源自动迁移；见 [LIGHT-0.4.18](LIGHT-0.4.18.md) |
| 每弹孔/枪口 PBR self-emission | 🔘 ⬜ | — | 仅调研、暂停实现；SDK 注册、更新/释放、descriptor 与逐 draw 绑定不完整，不伪造 PBR handle、不改全局 MERS；roughness 不能保证冷却后无灰色反射，发光强度与 RGB 冷却曲线需单独核对；见 [LIGHT-0.4.18](LIGHT-0.4.18.md) |
| 客户端子弹模拟与平滑 | ✅ | 0.4.15 | Java 客户端按生成速度逐 tick 推进、逐帧插值，常规速度同步关闭但保留位置纠正；固定服务端 every5 放置 + 客户端常开 drive，保留原生实体、位置纠正及年龄元数据，移除模式切换与过滤；2026-11-01 验收 0.05x F3+B 平滑、重进驱动保持且无枪口停顿、命中不变；见 [BULLET-0.4.15](BULLET-0.4.15.md) |
| 子弹模拟限制与扩展可见距离 | → | 0.4.15 | 水中 snap 0.000004 仅为实验轮结果，最终构建因编辑世界后水池消失未复测；无模组或驱动不可用客户端统一 every5，约 250 ms 枪口等待后跳动；保留原生复制/渲染范围限制，扩展可见距离按用户决定移交独立模组；标记默认关闭，可用 /taczbullet marker 1 调试 |
| 弹药实体模型与飞行粒子 | 🟡 | 0.4.19 | 已实现，依赖上述客户端模拟；三后端、移除及玩法回归用户确认大体正常，方向难判，重进/换维度暂定，不能视为全验收；见 [AMMO-0.4.19](AMMO-0.4.19.md) |
| RPG 烟迹约 20 格截断归因 | ✅ | 0.4.19 | 新实测 radius=32；age 1–3 各 append=10，age 4 起 distance=10，其他拒绝=0，live 约 20 / cap=200，已证实为距离门，不能再归因为 29 次 append 或容量不足；仅归因已确认，不代表烟迹范围已修复 |
| 原生飞行粒子范围与容量限制 | 🟡 | 0.4.19 | isGlobal 仍为 false；basic/mycelium 每发射器上限 50、tall campfire 200 不变，达到上限跳过生成；无已验证的用户粒子视距设置，原生可见距离不变 |
| AWP 粒子缺失诊断与修复 | 🟡 已诊断待修 | 0.4.20 | 2026-11-04 hi2 serial 39/40：metadata age0 已应用但 actor 未就绪，age1 首次 eligible；age1–4 每次 25 候选全被 radius32 距离门拒绝、append0；无容量拒绝证据，sample=false maximum0 不是 cap0；两发未验证“偶有短段”；首段保留/延后视觉/自定义发射器仅候选调查，actor 门禁、时序、isGlobal 与 caps 未改；见 [AMMO-0.4.19](AMMO-0.4.19.md) |
| 隔离自定义粒子探针 | 🔘 🟡 本轮隔离能力通过，未接生产 | 0.4.20 | 默认关闭 `/taczparticle` + `tacz:smoke_probe`；每窗口≤8、10秒/200ticks、双时钟lease、每进程≤64。11-04 11:26–11:27 hi2 tokens1–11：vx1/accel0/life2/fade1/spread0/count1 全append，参数/寿命读回一致，radius32/distanceSqr20；用户外观/运动/消失通过。11:31–11:32原尺寸distance多组4/4 append且四档可见，最远约49.36格。12:00–12:02另确认下落正常、8倍尺寸range四档可见和8粒连续不卡顿，详见下一行。backend未注明，默认5秒Gaussian完整曲线、三后端与回收未验收；maximum1000是instant默认capacity，非生产cap改写；initializer raw与world分列，无新位置误差判定。实现双端Release/444用例通过，AWP漏首段未修；见 [PARTICLE-PROBE-0.4.20](PARTICLE-PROBE-0.4.20.md) |
| 隔离探针更远距离与短连续开销 | 🔘 ✅ 本轮隔离样例通过 | 0.4.20 | 主代理读取hi2 latest.log 2026-11-04 12:00–12:02，dev@0ba016c。sample w1/2 tokens1/2各1/1 append，accel(0,-.2,0)/lifeNs3e9参数一致，用户下落正常。range w3/4各4/4 append、apiErrors0，sizeScale8，offset64/96/160/256；distanceSqr分别4097/9246.751/25810.97/65793.8和4097/9342.444/26052.479/66163.53，全wouldLevelReject=true/radius32，实际最远约257.2格且四档可见；不能推为原尺寸256格可辨。stream w5/6各8/8 calls/entries/completed/appends、missing/errors0，API total/mean/max为44.8/5.6/7.8及42.6/5.325/7.2μs，initializer delay mean/max为604.2875/816.8及550.6/604.9μs、同clientTick，用户不卡顿。无需重复本轮；backend未注明，API时间非GPU/frame time、lease非native live，非生产RPG/multiplayer/回收验收，未接生产；本次仅文档、不构建 |
| 自定义粒子正式接入设计 | 🟡 调查完成，待审未实现 | 0.4.20 | [接入方案](PARTICLE-INTEGRATION-PLAN.md)：Java直接createParticle无32格门、render type队列16384；旧Education静态回收链与SDK计数入口已定位，Windows安全采样/动态drain待证；推荐先campfire named、保留200汇总上限及原生弹丸驻留，smoke/mycelium原路线；取消旧粒子门、≤200分档负载另审，8/64探针预算未改；AWP出生边界与唯一age0备选详述，未修首段 |
| Campfire named 生产尾迹 | 🟡 c首发/不卡已验，d远距容量待复测 | 0.4.22c–0.4.23 | c首发第3格起烟且不卡；用户UtilityRenderDistanceExpansion0.1.6扩距后两发各200触顶、丢389/387，d改本地6000软限并加peakLive，不删保护；actor/100ms/map校验不变。远距依赖独立mod，超Java80格为扩展非一致；其他kind/AWP不改；见[首段规则](FIRST-SEGMENT-0.4.23.md) |
| Windows 回收采样边界 | 🔘 🔧 已追链，同步阻塞 | 0.4.20 | [Windows调查](PARTICLE-WINDOWS-SAMPLING-0.4.20.md)：直接getter/tick、三层caller及render effects父边界已匹配，覆盖create/clear/析构的串行/job join未证；getter含缓存写入，paused也推进timestamp。未加native读取/hook/专项命令，8/64不变；仅文档，不构建、不重测已验样例 |
| 恢复 Java 飞行粒子全计数与淘汰语义 | → | — | 按用户决定移交 UtilityRenderDistanceExpansion 项目，本项目不做；交接说明见 [HANDOFF-FLIGHT-PARTICLE-FULL-COUNT](HANDOFF-FLIGHT-PARTICLE-FULL-COUNT.md)。本项目继续保留原生容量限制，不新增 hook 或修改原生 maximum；RPG 烟距截断已确认为距离门 |
| 曳光弹 | ✅ | 0.4.71 | 第一步三后端实测可见，光追/灵动视效下看起来发光，AK47 淡红正确；第一人称（0.4.71）用户 BDS 实测全部通过：每发首次渲染锁定枪口/角度、Java 1.2.0 保 z 的 FOV 补偿、50 格汇入弹道、默认开启的 tracerfp 命令。仍有差异：光束为程序化六面长方体，无 Java 柔边双层模型；脚本 tracerSize/Color override 未实现；见 [TRACER-FP](TRACER-FP-0.4.71.md)、[TRACER](TRACER-0.4.69.md)；0.4.78 长度只读诊断与分析，见 [TRACER-LENGTH-0.4.78](TRACER-LENGTH-0.4.78.md) |

### 阶段 6：皮肤 🟡

| 项目 | 状态 | 说明 |
| --- | :---: | --- |
| 手臂跟随动画 | ✅ | 0.3.11 |
| 读取玩家皮肤 / 经典皮肤绑定（宽/细手臂与袖层） | ⏸ 0.4.73 实机崩溃，已回退（分支 `shelved-skin-bind-0.4.73`） | **2026-11-14 hi2：第一人称绘制手臂时崩溃（0xC0000005），栈 `std::string ==` ← `findRenderSkinTexture` `SkinTextureSource.cpp:267`（读注册表条目的 `mFullId`），日志无 `[arm-skin]`。推断：`ClientSkin`/`ClientSkinInfoData` 在 26.60 的布局与 SDK 头不一致，旧线程门此前一直挡在循环之前，循环从未在 26.60 上跑过；dump 不含堆，未证实。** 后续若恢复：注册表循环加 VirtualQuery/SEH 防护与布局探针，先防崩再绑定。设计： 去掉已删除字段的线程门；只接受 custom/customslim（ASCII 大小写不敏感）与 64/128 方形，臂枚举只诊断；非空 geometry JSON 可接受但 UV 风险待验；保留身份、dirty、更新 revision、GPU 发布检查，无新 hook。见 [SKIN-BIND-0.4.73](SKIN-BIND-0.4.73.md)；0.4.86 已实现回调单对象关联、析构失效与 VirtualQuery/SEH 加固，64×32 安全回退；待实机，见 [SKIN-ARMS-0.4.86](SKIN-ARMS-0.4.86.md)；0.4.86 实机仅默认臂、无崩溃；0.4.87 已实现逐项元数据诊断、经典 JSON 限定放宽与 strict A/B，待实机，见 [SKIN-DIAG-0.4.87](SKIN-DIAG-0.4.87.md)；0.4.87 放宽实机通过，现停在 texture-no-handle；0.4.89 已补颜色句柄逐步诊断、失败缓存 500ms 限频重试，新增皮肤评估分段计时和稳态去格式化；0.4.89实机450–600FPS/CPUmean约0.22ms；0.4.90定位variant-empty/旧版invalid，改走0.4.91自有像素上传，外观待实机，见 [SKIN-HANDLE-0.4.89](SKIN-HANDLE-0.4.89.md)；0.4.91已实现受保护像素复制与自建上传、成功缓存/失败500ms限频、上传释放计数，外观与≤0.30ms目标待实机，见 [SKIN-PIXELS-0.4.91](SKIN-PIXELS-0.4.91.md) |
| Persona 皮肤 | ⬜ | 新SDK皮肤/资源声明可供后续调查；不据“头文件已完整”宣称渲染绑定或Persona兼容已实现 |
| 右手袖层末端细线（袖层 UV 向内收半个皮肤像素） | 🟡 初步验收通过 | 0.4.25（2026-11-05）：此前普通 / deferred / RTX 三个后端都有的肤色细线，部署后用户确认**细线看不到了**。**只算初步通过**：用户的默认手臂在根部袖层位置没有像素，因此看不出袖层有贴图时收缩后的实际表现（袖口色行位移、64 图 3/4/12 跨度保留约 66.64%/74.98%/91.66%、自定义皮肤棱边可能色差）。三个后端是否各自确认、普通 / deferred 是否也消失，用户未逐一说明。需待经典皮肤绑定后，用带袖层贴图的皮肤复查；收缩量由 `sleeveUVInsetTexels`（`src/model/PlayerArms.h`）控制，设 0 即恢复原样。见 [SLEEVE-INSET](SLEEVE-INSET.md) |

### 阶段 7：后续里程碑 🟡

| 项目 | 状态 | 版本 | 备注 |
| --- | :---: | --- | --- |
| 配件与改装界面 | 🟡 | 0.4.75–0.4.120 | 核心流程已实测通过：配件数据/规则/NBT/改装界面/3D 视角/自动匹配原生九宫格提示框（0.4.116）/Shift 16 列武器图标网格（0.4.117）/第一人称加法激光束与 HSV 滑条实时变色（0.4.117–0.4.119）/槽位适配器过滤与 3D 增高导轨渲染与开镜对齐（0.4.120）/扩容弹匣与消音器火焰抑制（0.4.83）；改装变体在 Java 原版已被弃用；待补：消音器音效、近战附件来源（M5）、卸下/松手音频确认 |
| 枪械工作台 | ⬜ | — | 后续里程碑 |
| 第三人称持枪、手持与掉落物外观 | 🟡 | 0.4.121–0.4.127 | 0.4.121–0.4.126 已实测通过：第三人称枪械（含配件与槽位适配器）、独立配件、3D 弹药盒的尺寸/朝向/右手掌心位置均正常；0.4.127 已实测：第三人称激光束（改装拖动滑条未实时同步待修）、掉落物 3D 外观（缺捡起动画待修）、Java 同款双层柔边发光曳光弹模型；待补：第三人称双臂持枪姿势（等 `mcapi-requests` 符号）、展示框 3D 外观与右键交互放枪 |
| 自己的第三人称抛壳与枪口火焰 | ⬜ | — | 阶段 5 移交；其他玩家效果见阶段 8 |
| `/tacz reload` | ⬜ | — | 重新加载枪包并触发客户端资源重载（类似切换资源包），尚未实现。Java：客户端调 `ClientAssetsManager.reloadAllPack`，专用服务端调 `CommonAssetsManager.reloadAllPack`，完成后回报耗时毫秒 |
| `/tacz attachment_lock <目标> <布尔>` | ⬜ | — | Java `AttachmentLockCommand`：对目标实体主手枪设置配件锁定标记（`setAttachmentLock`），返回受影响数量。依赖配件与改装界面（阶段 7）；我们目前没有该 NBT 字段 |
| `/tacz dummy <目标> <数量>` | ✅ | 0.4.66 | 实现与离线验证完成，实机待验：实体选择器、主手枪、非负 int、修改计数；直接写 DummyAmmo，不按 MaxDummyAmmo 截断，同 Java setter。现有 HUD/换弹/库存供弹读取该字段。见[说明](ADMIN-COMMANDS-0.4.66.md) |
| `/tacz hide_tooltip_part <目标> <掩码>` | ✅ | 0.4.66 | 实现与离线验证完成，实机待验：写 HideFlags Int，保留其它 NBT，复用主手单槽同步与现有 tooltip 位过滤。见[说明](ADMIN-COMMANDS-0.4.66.md) |
| `/tacz config <key> <布尔>` | ⬜ | — | Java `ConfigCommand`：键为 `defaultTableLimit`、`serverShootNetworkCheck`、`serverShootCooldownCheck`，分别写同步配置。我们没有对应的配置系统，射击网络与冷却校验的实现方式不同，需先确认这三项在 Bedrock 上有没有意义 |
| `/tacz overwrite <布尔>` | ⬜ | — | Java `OverwriteCommand`：开关"启动时是否用模组自带内容覆盖 `.minecraft/tacz` 下的默认枪包"。参数 `enable=true` 表示允许覆盖，命令内部存的是 `PreLoadConfig.override = !enable`（配置项 `DefaultPackDebug`，为 true 时不覆盖，便于调试自己改过的默认包），`GunPackLoader` 读取该值；只在启动客户端或专用服务端时运行覆盖。我们的默认包随模组分发，是否需要该开关待定 |
| `/tacz debug <布尔>` | ⬜ | — | Java `DebugCommand`：开关全局 `DEBUG` 标志并提示。我们另有若干诊断命令（`/taczskin diag`、`/taczammo diag` 等），是否需要等价的统一开关待定 |
| `/tacz convert` | → 不需要 | — | Java `ConvertCommand`：把旧格式枪包（`config/tacz/custom` 下）转换为新格式。我们直接读取 TACZ 原格式枪包，不做转换；只有在需要支持旧格式包时才考虑 |
| 创造模式物品分组/页签 | ⬜ | — | 列出已加载枪包全部枪械、配件和弹药（对应 Java creative tabs），尚未实现 |
| attachable-based muzzle flash experiment (RTX translucency) | 🔘 ⬜ | — | 后续可选，用户决定暂缓 |

### 阶段 8：服务端 ⬜

按用户决定，放在阶段 0–7 的客户端/玩法工作之后。

| 项目 | 状态 | 版本 | 备注 |
| --- | :---: | --- | --- |
| BDS + 客户端联调 | ⬜ | — | 阶段 8 整体验收待做；此前各版本的本地 BDS 实测不等于本阶段完成 |
| 枪包数据同步与一致性校验 | ⬜ | — | 服务端与客户端枪包数据一致性 |
| 只装服务端模组时给玩家提示 | ⬜ | — | 客户端未安装模组时提示 |
| 其他玩家听到开枪声 `shoot_3p` | ⬜ | — | 0.4.0 从阶段 1 移入 |
| 其他玩家抛壳与枪口火焰 | ⬜ | — | 阶段 5 移交 |
| 进入视野时补发射手同步状态（Java StartTracking） | ⬜ | — | 对方状态变化前仍显示默认值；目前无第三人称使用方 |

### 阶段 9：Arcana 扩展 ⬜

- Arcana 扩展字段与 Lua 接口
- Arcana 扩展兼容

#### TACZ 1.2.0：基岩版无对应 / 需其它 mod 的功能（暂不实现）

A 为 Java 平台/格式无直接对应，B 为第三方 mod 联动或已核对候选；共 A 20 项、B 14 项核对记录，含明确标注的不适用/未找到项，不代表 34 个新增功能或实现承诺；`→` 仅链接既有条目，不改变其状态。

| 项目 | 类别 A/B | 说明 | 状态 | 详见文档 |
| --- | :---: | --- | --- | --- |
| A01 进度路线树 | A | 23 个 Java advancement，未来可做独立模组挑战系统。 | ⬜ 暂不实现 | [A 表 A01](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A02 标靶命中挑战及触发器 | A | 默认要求至少 128 格命中，与第四节原版标靶红石回调不同。 | ⬜ 暂不实现 | [A 表 A02](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A03 改装进度触发器 | A | 依赖阶段 7 改装及独立挑战系统，按改装前后物品变化触发。 | ⬜ 暂不实现 | [A 表 A03](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A04 Forge 配置契约 | A | 用本项目配置替代，相关命令已有阶段 7 入口。 | → 已被[阶段 7 config](#阶段-7后续里程碑-)条目覆盖 | [A 表 A04](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A05 Forge 事件总线与 Java API | A | 保留机制语义，跨 mod 扩展另定义原生接口。 | ⬜ 暂不实现 | [A 表 A05](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A06 版本 overlay / convert universal | A | NeoForge 1.21.1 日志项，本次 Forge 源码未找到，不适用。 | → 已被[阶段 7 convert](#阶段-7后续里程碑-)条目覆盖 | [A 表 A06](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A07 创造筛选侧栏与 pack logo | A | Java UI 不能直搬，随原生创造目录评估。 | → 已被[阶段 7 创造页签](#阶段-7后续里程碑-)条目覆盖 | [A 表 A07](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A08 镜片畸变/色差/染色/暗角 | A | OpenGL FBO、stencil 与 shader 需原生捕获/后处理等价入口。 | ⬜ 暂不实现 | [A 表 A08](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A09 镜片夜视 | A | 镜片限定后处理与全屏原生夜视不是同一契约。 | ⬜ 暂不实现 | [A 表 A09](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A10 镜片热成像 | A | 白热/黑热/铁红依赖实体热源 mask、深度与镜片合成。 | ⬜ 暂不实现 | [A 表 A10](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A11 Java VBO/静态与世界网格 | A | 复用已有原生网格基础，世界外观按阶段 7 推进。 | → 已被[阶段 1](#阶段-1里程碑-1ak47-单枪可玩)/[阶段 7](#阶段-7后续里程碑-)条目覆盖 | [A 表 A11](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A12 Java PBR 材质路径 | A | 枪身材质等原生通道映射，局部弹孔/枪口 PBR 已有阶段 5 入口。 | ⬜ 暂不实现 | [A 表 A12](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A13 Java LOD 路径 | A | 低细节资源与选择策略随世界模型评估，不复制 Java renderer。 | → 已被[阶段 7 世界外观](#阶段-7后续里程碑-)条目覆盖 | [A 表 A13](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A14 Java/Forge registry tags | A | Bedrock 有自身标签，但 Forge 标签格式/合并与注册语义无直接桥接。 | ⬜ 暂不实现 | [A 表 A14](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A15 Java/Forge recipes | A | 用原生配方或自定义工作台替代 Java serializer 与 NBT 产物契约。 | → 已被[阶段 7 工作台](#阶段-7后续里程碑-)条目覆盖 | [A 表 A15](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A16 loot table 与全局掉落注入 | A | Bedrock 有战利品表，Forge 追加奖励箱与 set_nbt 需独立适配。 | ⬜ 暂不实现 | [A 表 A16](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A17 多语言/Crowdin | A | 已有语言对应，Crowdin 是协作流程，非玩家运行时依赖。 | → 已被[阶段 3 语言](#阶段-3物品系统-)条目覆盖 | [A 表 A17](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A18 SnowStorm 扩展与 Java 粒子 | A | SBM 已嵌入，扩展组件、动态注册与 Java 粒子名继续等 API。 | → 已被[第四节粒子后续](#四搁置中的工作)条目覆盖 | [A 表 A18](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A19 队伍禁友伤穿透 | A | Java Team 联盟/friendlyFire 需原生规则或独立队伍提供方。 | ⬜ 暂不实现 | [A 表 A19](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| A20 枪声仇恨 AI | A | Java 生物分类/目标与关系规则需原生 AI 接口取证。 | ⬜ 暂不实现 | [A 表 A20](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#2-a-类平台边界与原生替代20-项) |
| B01 JEI 适配与配方查询 | B | 独立目录可满足枪—配件—弹药查询，Java JEI API 不移植。 | ⬜ 暂不实现 | [B 表 B01](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B02 JEI 配方转移 | B | 实际请求工作台选择配方，未搬运材料。 | → 已被[阶段 7 工作台](#阶段-7后续里程碑-)条目覆盖 | [B 表 B02](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B03 Cloth Config GUI | B | 未装仅提示，未来可用原生设置界面替代。 | ⬜ 暂不实现 | [B 表 B03](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B04 Controllable/Framework | B | Java 手柄输入和震动联动可由 Bedrock 原生能力另适配。 | ⬜ 暂不实现 | [B 表 B04](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B05 Shoulder Surfing | B | 越肩准星与自适应持枪属于独立相机扩展。 | ⬜ 暂不实现 | [B 表 B05](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B06 Carry On | B | 联动只把 TACZ 方块加入搬运黑名单。 | ⬜ 暂不实现 | [B 表 B06](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B07 Accelerated Rendering | B | 可选 Java 加速管线/光照/激光适配，不是本体 VBO 必需外挂。 | → 已被[阶段 7 世界外观](#阶段-7后续里程碑-)原生实现条目覆盖 | [B 表 B07](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B08 Oculus/Iris | B | Forge 实际检测 Oculus，直接 Iris 对接是 NeoForge 日志项。 | ⬜ 暂不实现 | [B 表 B08](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B09 OptiFine | B | 只有类探测且调用者未找到，未证明完整光影兼容。 | ⬜ 暂不实现 | [B 表 B09](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B10 Player Animator | B | Forge 使用 1.x 分层玩家动画，2.x 不属于本次基线。 | → 已被[阶段 7 第三人称](#阶段-7后续里程碑-)条目覆盖 | [B 表 B10](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B11 KubeJS/Rhino/Architectury | B | 自定义枪/配方与事件桥不等于现有枪包 Lua。 | ⬜ 暂不实现 | [B 表 B11](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B12 其他 mod 订阅 API/事件 | B | 与 A05 同一机制的使用方，需独立原生扩展协议。 | ⬜ 暂不实现 | [B 表 B12](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B13 Embeddium/Sodium/Rubidium Extra | B | Gradle 有前者和 Rubidium Extra，TACZ 专用联动未找到。 | ⬜ 暂不实现 | [B 表 B13](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |
| B14 Create | B | 仅新增开发 runtimeOnly，专用功能/配方联动未找到。 | ⬜ 暂不实现 | [B 表 B14](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md#31-逐项功能与安装门槛) |

NeoForge 1.21.1 的 data components / `minecraft:custom_data` 不适用于本次 Forge 基线；不安排 Bedrock 数据迁移。

完整依据、必需/可选/嵌入及开发依赖、已有阶段关系与未核实项见 [STAGE9-NO-BEDROCK-EQUIV-1.2.0](STAGE9-NO-BEDROCK-EQUIV-1.2.0.md)。

---

## 三、已知问题

| 问题 | 影响 | 计划 |
| --- | --- | --- |
| 经典皮肤实测始终默认；Persona/自定义 3D/动画皮肤仍默认 Steve/Alex | 9条hi2日志均在local owner门禁拒绝，尚未读registry；SDK仍缺经典元数据合法读取与当前本地玩家/GPU同步关联 | 0.4.24补dirty门禁，不声称修复绑定；申请真实owner接口/语义、request/delegate与frame/geometry类型及发布契约，候选hook须另审；见[SKIN-0.4.24](SKIN-0.4.24.md) |
| normal 暗室中手持枪械/手臂/袖层仍全亮，原版手持物正常变暗 | `b9e6894` 后用户确认 deferred/RTX 正确，normal 仍异常；独立于弹孔问题 | 2026-11-03 查明 moving-block 材质使 normal fallback 选择 Lit=Off；normal 改用原版 held entity alpha-test/blend 材质，保留原生局部光采样与火焰后手臂重采样；deferred/RTX 材质保持原样。421 测试通过，normal 待实机验收，见 [`LIGHT-0.4.18.md`](LIGHT-0.4.18.md) |
| P320 等检视时略歪 | 少数枪 | 待查 |
| 其他玩家进入视野时不补发射手同步状态（Java StartTracking） | 多人：对方状态变化前看到默认值；目前无第三人称使用方 | 阶段 8 |
| 音效与Java的差距 | 听感 | 已记录、暂不修：Java开火音量为0.8²（本端0.8）；其他玩家听不到`shoot_3p`（阶段 8）；消音器音效未接 |
| RTX 枪口火焰暂用 alpha cutout | 硬边、无加法发光；普通/deferred 不变 | 后续通过原版 held-item submit variant 6 实现真正半透明，见阶段 5 |

---

## 四、搁置中的工作

用户明确决定暂缓的内容；26.60 升级已获新授权恢复，仍在此保留状态入口。**这些不是已完成项，也不会在没有新决定的情况下自行开工。**

| 项目 | 搁置原因 | 说明 |
| 近战第三人称/他人可见动画 | Java 经 `ServerMessageGunMelee` 发给追踪者并播放 `melee_upper` 系列玩家动画；Bedrock 暂无第三人称枪械动画 | 并入未来第三人称动画阶段，0.4.60 只做本机第一人称动画与声音 |
| C 键主动爬行 | 2026-11-13 用户决定暂时放下；0.4.64/0.4.65 两次实测均未让服务端进入爬行，详见阶段 4 | 恢复条件：用户批准只读 hook（服务端 `tickPlayerBoundingBoxStateUpdateSystem`，默认关，只记日志）后再决定是否改写净空字段；参考 iScale 的 hook 思路（其用手写字节签名，本项目不可照搬） |
| 近战附件来源（M5） | Java 的 V 键附带打击除枪本体外还读附件的近战数据；本项目配件系统在阶段 7 | 并入阶段 7 与配件系统一起做，`bayonet_muzzle` 动画为 M5 预留 |
| --- | --- | --- |
| 子弹命中方块时调用原版 onProjectileHit（标靶红石、钟等） | ⬜ 搁置（2026-11-06） | **Bedrock TargetBlock 需要 ProjectileComponent，当前 tacz:bullet 没有该组件；按用户要求停止接入。** Java TACZ 在 AmmoHitBlockEvent 未取消后、爆炸/弹孔前调用原版行为。仅移动 actor 到命中点不能通过门禁；可选方案与资格/命中数据要求见 [PROJECTILE-BLOCK-26.60](PROJECTILE-BLOCK-26.60.md)。未改子弹组件/类型，未接入回调。 |
| 升级到 LeviLamina 26.60 / MC 1.26.60 | 🔧 双端链接通过，待实机验收 | **用户新决定（2026-11-06）：server 临时按方块 ID 判断靶方块，client 保留 vftable，待 LL 修复 server 导出后恢复。** 0.4.26 双端 Release 编译/链接成功，缺失符号均为 0；484 用例 / 1,330,026 断言通过，双端产物与 BP/RP 已 stage。未部署/未发布；hi2 与 `F:/Games/Minecraft/BDS/LeviLamina-bedrock-server-1.26.60` 的 LL 由用户自行升到 26.60.3，本轮不操作实例。保留 overlay/helper/cursor 风险和原生手臂搁置状态，详见 [PORT-26.60](PORT-26.60.md) |
| 粒子后续（暂缓） | 等粒子 API 完善 | **用户决定（2026-11-05）：粒子相关等粒子 API 完善后再做。** 包含：爆炸粒子两个问题（0.4.29 实测，2026-11-07：约 32 格外不显示；RPG/M320 半透明，原因均未查）、campfire 尾迹碰撞（含碰撞组件的定义被引擎丢弃，原因未定位）、`smoke` / `mycelium` 迁移为自定义粒子（解决 AWP 距离与首段）、Java 任意粒子到 Bedrock 的映射（枪包扫描见下）、运行时直接注册粒子定义（TACZ 1.2.0 枪包可能自带粒子）、回收监控。**已完成的 campfire 尾迹保持现状。** 现有枪包实际用到的 Java 粒子：`mycelium` 17、`campfire_signal_smoke` 3、`lava` 4、`end_rod` 2、`crit` 2、`smoke` 1（另 11 处名字为空，模板未填，忽略）。SBM 2.6.2 SnowStorm 与枪口烟尘只读审计见 [SBM-2.6.2-SNOWSTORM-AUDIT](SBM-2.6.2-SNOWSTORM-AUDIT.md)。 |
| 经典皮肤绑定 | ⏸ 0.4.73 实机崩溃，已回退，代码在分支 `shelved-skin-bind-0.4.73` | 崩溃详情见阶段 6。2026-11-14：LL 确认 ThreadOwner 只剩 mObject，0.4.72 内容探针实测支持直接读取；本版删除旧门、按经典几何名绑定引擎纹理，保留更新中/dirty/身份/发布检查，无新增 hook。此前等待 API 的决定已由本次任务更新；ClientSkin 同步与换肤并发仍待验。见 [SKIN-BIND-0.4.73](SKIN-BIND-0.4.73.md)。 |
| 原生手臂路线（引擎自己画带皮肤的手，TACZ 只控制姿态） | ⬜ 搁置（2026-11-06） | **D2 实测崩溃，用户决定搁置分支 `native-arm-d1`，优先做 26.60 升级。** D2（`89099b3`，在 D1 基础上再加 `Model::dataDrivenDraw`、`ModelPart::generateBoneTransformMatrices` 两个只读 hook，后者 vectorcall）部署到 hi2 后，用户空手执行 `/taczarm diag 30` 即崩溃；D1 单独运行时无崩溃，故疑点在 D2 新增的两个 hook 或其观察代码，**未分析转储、未定位原因**。之前的说明保留如下：| **用户决定（2026-11-06）：继续推进。** 理由：原生玩家渲染本身支持皮肤、宽细手臂、袖层、Persona 和自定义模型，可以绕开经典皮肤读取所需的、可能永远不会开放的 marketplace 相关 API。可行性调查见 `Temp/opencode/native-arm-feasibility.md`。分阶段：D1 只读观察（已完成）→ D2 观察矩阵最终被谁使用 → E1 有限姿态覆盖实验 → E2 复杂皮肤、生命周期与三后端 |
| 原生手臂 D1：只读诊断（分支 `native-arm-d1`，`21a222e`） | 🔘 ✅ 完成（2026-11-06，hi2 / deferred） | 恰好新增 2 个只读 hook：`DataDrivenRenderer::$render`、`ClientAnimationComponent::getBoneOrientationsFromGeometry`；命令 `/taczarm diag <N>`，见 `docs/NATIVE-ARM-D1.md`（在该分支）。用户实测 4 个窗口（空手、挥手、地图、持枪），无崩溃：① 第一人称 pass 里引擎画的是**本地玩家**（`actorLocal=true`、`owningClient=true`），渲染器为 `DataDrivenRenderer`；② `default` 几何 17 块骨骼中可读到 `leftarm`、`leftsleeve`、`rightarm`、`rightsleeve`，**袖层矩阵与对应手臂完全一致**；另有 48 块骨骼的 `layer` 几何，无手臂骨骼；③ 骨骼读取全部发生在**原生渲染过程中**（`during-origin`），每次渲染读 3 次；④ 手臂姿态实时变化（窗口内右臂 15 种、左臂 11 种矩阵，含挥手与地图姿态）；⑤ 持枪时 `scopeOpened=false`、`originPasses=0`、`gunSkipped=1`，与预期一致：持枪时 TACZ 接管渲染，原版画手路径不执行。**未验证**：修改骨骼矩阵能否改变屏幕上的手臂；持枪时如何放行原版画手又不画出原版物品；`variable.is_first_person` 未读；第一人称 pass 外还有大量其他 actor 渲染，需靠 `actorLocal` 区分 |
| 原生改装界面(替换自绘界面) | 2026-11-16 用户要求先记下 | 现在的改装界面是在原生对话框场景上自绘的,里面没有原生 UI 控件树,所以不能用原生悬停提示控件。要做成真正的原生界面(自带控件、原生物品槽和提示),需要注册自己的 UI 屏幕或控件。依赖 LL 暴露的符号,未确认前不动 |
| 改装界面的原生提示框 | 2026-11-16 用户要求先记下 | Java 用原生物品提示框。0.4.101 用自绘提示框作临时替代(内容与背包提示一致)。原生版本依赖上一行的原生界面,以及 `HoverTextRenderer::$update` 等 LL 符号(见 [TOOLTIP-NATIVE-0.4.88](TOOLTIP-NATIVE-0.4.88.md)),LL 开发者回复前不动 |

---

## 五、版本记录

### 0.4.x — 机制补齐

| 版本 | 日期 | 内容 |
| --- | --- | --- |
| 0.4.91 | 11-15 | 经典皮肤改为mSkinImage受保护RGBA复制+自建上传；稳态无复制/上传、失败500ms限频、身份/epoch/hash去重与释放计数；外观/生命周期/≤0.30ms目标待实机，见 [SKIN-PIXELS-0.4.91](SKIN-PIXELS-0.4.91.md) |
| 0.4.92 | 11-15 | 皮肤关联诊断:`skin-update-not-observed` 时输出本地皮肤与每条 `updateSkin` 观察记录的身份(id/object/control/gen)及第一个不一致项(`object-differs`/`control-differs`/`id-differs`/`id-empty`),只读,不改判定。0.4.91 实机:手臂为自己的皮肤且粗细正确、持枪约 450 FPS;打开更衣室后手臂回到默认 Steve/Alex 且不再恢复,本版用于定位原因 |
| 0.4.93 | 11-15 | 修复更衣室后手臂回到默认皮肤:0.4.92 诊断显示引擎在关闭更衣室后换了本地 `SerializedSkinImpl` 对象(同一皮肤 ID,不再触发 `updateSkin`),旧的对象指针严格匹配得到 `object-differs`。改为按皮肤 ID 关联,多条同 ID 仍判歧义;像素取自本地皮肤自身。实机仅第一次更衣室后保持,之后回退为 `pixels-header-owner-mismatch`,见 0.4.94 |
| 0.4.94 | 11-15 | 去掉第二处对象相关检查:要求 `info` 自己的图像头等于本地皮肤图像头(`pixels-header-owner-mismatch`),更衣室换对象后必然不等。像素本来就取自本地皮肤并按本地头校验,故不再要求相等,仅在日志输出 `storedImage=[... sameAsLocal=]`。实机通过(用户确认 + 日志):多次开关更衣室、换皮肤、切维度后手臂均保持自己的皮肤;持枪约 430~650 FPS,枪渲染 CPU 约 0.22~0.4 ms;仅更衣室内 Persona 预览(256x256)短暂回退,约 2 秒内恢复 |
| 0.4.87 | 11-14 | 皮肤手臂逐项诊断、合规经典名 geometry JSON 放宽、client strict 0/1 对比；几何名优先判粗细；已实现/待实机，见 [SKIN-DIAG-0.4.87](SKIN-DIAG-0.4.87.md) |
| 0.4.89 | 11-15 | 皮肤 texture-no-handle 逐步诊断：颜色 data、descriptor、load、资源 block/tracker、variant/resolved 与复制身份；失败缓存 500ms 限频重试，新增皮肤评估分段计时和稳态去格式化；实机450–600FPS/CPUmean约0.22ms；引擎variant路线失败，后续0.4.91改为自有像素上传，外观待实机，见 [SKIN-HANDLE-0.4.89](SKIN-HANDLE-0.4.89.md) |
| 0.4.90 | 11-15 | 皮肤 variant 诊断:`[arm-skin]` 的 handle 段增加变体原始 64 字节、SDK 的 variant/Texture/ClientResourcePointer 大小,用于判明 `resourceKind=invalid`(读法或布局不符)。只读,无新 hook。实机:0.4.89 无瞄具持枪 450~600 FPS、CPUmean 0.22 ms,本版记录variant-empty/monostate，与0.4.89的invalid不同；后续0.4.91移除其主路径依赖，改为原始像素自建上传，外观待实机 |
| 0.4.88 | 11-14 | 原生提示框第二轮：保持枪/弹药基线原生路径；修正 update 覆盖计数，仅交付观察 hook，配件原生布局待证据，见 [TOOLTIP-NATIVE-0.4.88](TOOLTIP-NATIVE-0.4.88.md) |
| 0.4.95 | 11-15 | 瞄具性能重做：默认优化 CPU 裁剪并保留原逐组缓冲提交；合并实验默认关闭，见 [SCOPE-PERF-0.4.89](SCOPE-PERF-0.4.89.md)。实机(普通后端,AK12+ACOG):画面与 0.4.85 一致;静止/走动约 190~240 FPS(CPU 约 2.4 ms,裁剪约 1.2 ms),瞄准约 123~148 FPS(CPU 4.3~4.9 ms,裁剪 2.4~2.7 ms),瞄准开火约 110 FPS;0.4.85 同条件约 100 FPS、CPU 约 6.7 ms。未测:RTX、灵动视效(deferred)、`/taczscope perf 1`(默认关闭,仍视为未验证)、HK416D 仅 4 条样本 |
| 0.4.96 | 11-15 | 改装界面探针(阶段 7,路线二自绘):Z 键(LL `KeyRegistry`,可在键位设置中改)打开自绘屏幕,验证光标/输入接管、点击坐标、Esc 退出与状态清理;原生 common-dialog 屏幕压栈,`BeforeUIRenderEvent` 绘制,`UIScene` 三个类型化 hook(`$renderGameBehind`/`$onScreenExit`/`$onScreenEntrance`)只作用于本屏幕,任一装不上则拒绝打开。参考 Lamium。不含配件内容,实机:hook 装好(code 0)、键注册无报错,但按 Z 无反应且键位设置里没有该键,见 0.4.97 |
| 0.4.97 | 11-15 | 改装界面探针修正:`KeyRegistry` 只是排队,键位要在游戏初始化键位映射时被 LL 的 hook 读取,而 enable() 太晚;改为在 `TaczMod::load()` 注册(仍用 LL 的方式)。新增客户端命令 `/tacz refit` 单独测试界面。实机:LL 键位在 load() 注册后 Z 可打开界面(日志 key down/opened);Esc 需切换窗口才能关,见 0.4.98 |
| 0.4.98 | 11-15 | 改装界面探针:原生 common-dialog 屏幕收不到 Esc 关闭,改为自行处理 Esc(取消按键事件,`schedulePopScreen(1)`,每次打开只触发一次),并记录每次关闭原因。实机通过:Z 键(LL `KeyRegistry`,`load()` 注册)和键位设置里的 `tacz_refit` 可见;Esc 立即关闭,无需切窗口;连续开关 9 次,打开/关闭计数一致;点击 12 次,命中按钮 8 次;三个 `UIScene` hook code=0;同次进服速度正常。未测:`/tacz refit` 命令、RTX、延迟着色 |
| 0.4.99 | 11-15 | 改装界面(阶段 7):Z 键或 `/tacz refit` 打开自绘界面,6 个配件槽、背包里可装配件列表(每页 8 个,翻页)、每槽卸下按钮;打开条件(持枪、非旁观、未锁定、未蓄力)与自动关闭;新增两个可选封包 `RefitRequestPacket`/`RefitResultPacket`(协议 revision 1),服务端复用 `/tacz attach`/`detach` 的事务与规则,按序号只执行一次、枪槽或枪 id 不符回 Stale、每个请求恰好回一个结果。客户端不预测,以服务端同步回的背包重绘,3 秒无回复提示。不含 3D 枪模、变体、适配器、激光颜色、图标。实机通过(2026-11-15,BDS + 客户端,AK47 + 瞄具):安装、卸下功能正常,连续安装/卸下 5 次,服务端 `[refit]` 日志与客户端结果计数一致(success 9,无 refused/stale/error/timeout);背包满时卸下回 no-space,界面提示无空间;两端无错误日志。未测:翻页(每页 8 个)、界面打开时切换手持槽位自动关闭。用户反馈:界面与 Java TACZ 不一致(布局、图标贴图、配色风格、中间 3D 枪模),界面对齐另开版本 |
| 0.4.100 | 11-16 | 改装界面向 Java 对齐:6 个槽位在右上角一排,右侧 8 项配件列和翻页箭头,卸下按钮在选中槽位下,去掉不透明面板,世界透出;使用 4 张 Java 贴图(原样复制,CC BY-NC-ND 4.0)和物品图标;改装 3D 视角:打开界面时第一人称枪 0.25 秒内移到枪模型 `refit_view` 节点,隐藏手臂,点槽位转向 `refit_<类型>_view`,缺节点则保持原位,关闭界面时与原输出逐位一致(有测试);新增客户端诊断命令 `/taczrefitview`。未做:左侧属性图、变体/适配器/激光颜色、视角中枪口火焰与弹壳的屏蔽。已实机通过(2026-11-16,AK47):Z 打开后枪约 0.25 秒移到画面中间,手臂隐藏,点槽位转向对应部位,Esc 后回位;日志 `[refit-view]` 的打开、切换、关闭链路完整,无错误;AK47 无 `refit_grip_view`/`refit_laser_view`,这两个槽位保持原位(与 Java 一致)。视角矩阵的方向和符号没有翻转或偏移。未测:其他枪的各槽位视角、手持格切换时自动关闭 |
| 0.4.101 | 11-16 | 改装界面悬停提示改为完整配件提示文字(名称、属性增减、Shift 支持枪械列表、包名),与背包提示同源 `buildItemTooltip`。**临时替代方案**:界面里没有原生提示控件,所以自绘提示框,原生版本见第 4 节。实机通过(2026-11-16):悬停配件显示完整提示文字,Shift 展开支持枪械,用户确认内容与 Java 一致。原生提示框仍见第 4 节 |
| 0.4.102 | 11-16 | 改装界面对齐 Java 两处:悬停槽位类型名去掉黑底,删除"没有可安装配件"提示(Java 没有)。槽位和图标偏实的原因未确认:新增 `[refit-render]` 日志统计每秒绘制次数,验证是否每帧画了两次。实机通过(2026-11-16):槽位类型名无黑底,空槽位不再出现"没有可安装配件" |
| 0.4.103 | 11-16 | 改装界面半透明修复:0.4.102 日志显示界面每秒绘制约 2700 次,而游戏约 650 帧,即每帧画约 4 次,半透明槽位框的 alpha 叠加所以偏实。改为只在自己场景对应的屏幕视图上绘制一次;一秒内从未识别到自己场景则退回旧行为并写日志。实机未通过:识别自己场景正确,但保险退路在第一个只有 1 次调用的统计窗口里误触发并锁定,仍每帧画约 4 次,见 0.4.104 |
| 0.4.104 | 11-16 | 0.4.103 实机日志:识别自己场景正确(每秒约 700 次,与帧数一致),但保险退路在界面刚打开、只统计到 1 次调用的第一个窗口里被误触发并永久锁定,仍每帧画约 4 次,槽位框仍偏实。改为一个窗口内至少 30 次调用且一次也没识别到才触发,且每个窗口重新判断。实机通过(2026-11-16):日志 81 个统计窗口里 `drawn` 等于 `ours`(约 660 到 720 次/秒,与帧数一致),`drawAll=true` 为 0 次,槽位框和图标背景半透明,用户确认。未测:配件多时翻页、界面开着切换手持格是否自动关闭 |
| 0.4.105 | 11-17 | 变体（Java原版内已被弃用）、槽位适配器、激光颜色的**数据层**(无界面按钮):包加载 `attachment_variants` / `slot_adapters`(index、data、display),NBT 读写,服务端处理 `SetVariant` / `SetAdapter` / `SetLaserColor`,安装事务按所选适配器判断。协议 revision 1→2,新旧版本互不收发改装包,客户端和服务端需同时更新。构建和单元测试通过(1010 个用例),**待实机**:槽位适配器服务端规则未在游戏里测试(改装变体在 Java原版内已被弃用);默认包带 6 个槽位适配器 |
| 0.4.106 | 11-17 | 配件修改器的 Lua `function` 现在按 Java `AttachmentScriptManager` 执行(之前整条跳过):先算 addend/percent/multiplier,再按顺序运行每个函数(`x`=当前值,`r`=默认值,结果写入 `y`),`y` 不是数字或出错则保持 `x`;用 Lua 5.4 代替 LuaJ,带 100 万条指令上限。影响开镜时间、弹匣、散布、后坐、枪口火焰和配件提示箭头,你的包里 14 个带脚本的配件数值会改变。(伤害、射速等配件修改器当时未应用到实际射击,0.4.108 已补上。)单元测试通过,**待实机** |
| 0.4.107 | 11-17 | 改装界面左侧**枪械属性图表**(Java `GunPropertyDiagrams`):射击模式、弹容量、疾跑延迟加 16 项属性,白色为基础值、绿/红为配件改动;`S` 按钮只在点击时切换射击模式(无按键,条件同 Java `fireSelect`),隐藏/显示按钮在本次游戏内记忆;补 26 个 Java 语言键。图表显示的"装配件后"数值按 Java 属性缓存算(其中伤害、射速等在 0.4.108 才作用于实际射击)。构建和单元测试通过,**待实机** |
| 0.4.108 | 11-18 | 配件修改器现在作用于实际射击(按 Java `AttachmentCacheProperty`,之前只有开镜、散布、后坐、弹匣生效):射速(客户端和服务端的冷却、连发节奏、换弹/拉栓门限、动画间隔、Lua `getShootInterval`;点射间隔不变,过热仍叠加)、弹速、伤害(每个距离/伤害对分别计算)、有效射程、爆头(不低于 0)、护甲无视(夹在 0..1)、穿透(四舍五入,至少 1)、击退(不低于 0)、配件的 `movement_speed`(与枪相加,不低于 0)。**新增行为**:持枪按 `-0.015 × 重量` 降低移动速度(MULTIPLY_BASE,与 Java 一致),重枪会变慢。构建、1059 个单元测试通过,11-18 实机测试通过 |
| 0.4.109 | 11-18 | 改装界面补上**变体（Java原版内已被弃用）、槽位适配器、激光颜色**三组控件(Java `GunRefitScreen`):变体列("标准"+各变体,当前项前缀 `> `)、适配器列("无"+各适配器,不允许当前配件的项变灰并提示先卸下)、色相/饱和度两个 120×16 滑条(步长 0.01,拖动时实时变色,**关闭界面、切换槽位、安装或卸下前上传一次**)。小窗口下放不下的列直接跳过;首个槽位的变体列在配件列表左缘截止(Java 会盖住列表)。构建、1078 个单元测试通过。激光滑条拖动、实时变色与颜色上传已在 0.4.117–0.4.119 实测通过；改装变体在 **Java原版内已被弃用**；槽位适配器切换、过滤与 3D 渲染已在 0.4.120 实测通过 |
| 0.4.110 | 11-18 | 第三人称持枪的**只读探针**(不改任何画面):新增 hook `DataDrivenRenderer::$render`,先走原生绘制,再只统计该次绘制的角色是否玩家、是否本机、相机视角、手里是否 TACZ 枪。默认关闭,`/tacz3p probe 1` 开始、`/tacz3p probe 0` 停止并输出汇总、`/tacz3p status` 输出当前计数(日志 `[3p-probe]`)。目的:确认第三人称和别的玩家的手持物是否经过这条渲染入口、能否读到枪。手部骨骼矩阵尚未读取。见 [THIRD-PERSON-PROBE-0.4.110](THIRD-PERSON-PROBE-0.4.110.md)。构建和单元测试通过。**11-18 实机结果**:`DataDrivenRenderer::$render` hook 安装失败(日志 `hook=false`,其它 hook 均成功),未取得任何第三人称数据,画面无变化;该符号不能直接 hook,第三人称持枪需另找入口或向 LL 申请(未提出) |
| 0.4.111 | 11-20 | 激光配件的提示框补上"镭射颜色: #RRGGBB"一行(Java `ClientAttachmentItemTooltip`):物品上有自定义颜色用自定义的,否则用显示配置的 `laser.default_color`,位置在后坐力推动、消焰、消烟行之后、倍率行之前;不是激光的配件不显示。改装界面的悬停提示传入该配件自己的颜色。**限制**:提示文本只能带 16 种传统颜色码,该行按最接近的一种着色(不选黑和深蓝),十六进制文字本身是准确的。`tacz:laser_peq15` 标题显示原始键是默认包没有该语言条目,Java 同样如此。构建、1089 个单元测试通过,**待实机** |
| 0.4.112 | 11-20 | 改装界面补上 Java 的点击声音:所有按钮(配件槽、列表项、卸下、翻页、`S` 键、隐藏/显示图表、变体和适配器按钮)按下时播放原版界面点击音(`IClientInstance::playUI("random.click")`,虚函数,无新 hook),灰掉的适配器按钮不响,激光滑条按下和拖动无声、松开时响一次;安装配件时在发送请求时播放其显示配置 `sounds.install`,卸下时只在背包有空位时播放 `sounds.uninstall`。配件显示新增 `sounds` 解析,包里声明但缺失的音频记日志 `[attachment-assets]`。构建、1093 个单元测试通过,点击音能否听到**待实机**(若无声需向 LL 申请 UI 音效入口) |
| 0.4.113 | 11-20 | 提示框样式取样接入 `/tacztooltip diag <秒数>`，记录原生背包提示框布局、九宫格层和字体数据，以及背包和改装界面自绘配件框的实际布局。诊断默认关闭，每个窗口最多 12 行样式日志。见 [TIP-STYLE-DIAGNOSTICS](TIP-STYLE-DIAGNOSTICS.md)，**待实机采样** |
| 0.4.114 | 11-20 | 背包配件首次悬停及 Shift 展开、收起均默认使用自绘提示框。诊断原生模式只使用所选文本已有的原生排版，排版与文本不匹配时同帧改走自绘。配件包名保留 Java 枪包配置的颜色，省略基岩版会当作颜色解析的下划线和删除线码。`ccrp:laser_peq15` 包名恢复青色。**11-21 实测确认**：Shift 原地展开、收起无闪烁或跳框，`ccrp:laser_peq15` 显示与 Java 一致 |
| 0.4.115 | 11-21 | 可重绑的 F9 在游戏 HUD 中开启 30 秒提示框样式采样，与 `/tacztooltip diag 30` 共用采样窗口。0.4.114 实机提示未知命令，现可用按键取样；快捷键和命令分别记录注册日志。**hi2 实机已取样**，见 [TIP-STYLE-DIAGNOSTICS](TIP-STYLE-DIAGNOSTICS.md) |
| 0.4.116 | 11-21 | 背包配件与改装界面全部悬停提示框改为自动读取游戏当前 `HoverTextRenderer` 九宫格贴图与切片参数（未进背包前按当前资源包栈取 `textures/ui/purpleBorder`），统一对齐实测原生尺寸 `(文字宽+9, 行高总和+8)`、文字偏移 `+(5,5)`、无阴影及右缘左翻夹紧，贴图不可用时回退矩形框。**11-21 实测通过**：日志确认背包与改装界面均命中 `styleSource=native-layer`，改装右缘自动左翻，用户确认外观与原版一致 |
| 0.4.117 | 11-21 | 配件提示框按住 Shift 展开时改为 Java 同款半透明青蓝「支持枪械：」横幅 + 16 列全量武器槽位图标网格（分帧解码上传防首帧卡顿，缺图标占位兜底）；补齐第一人称与改装 3D 视角的**枪械/配件激光束渲染**（`laser_beam` / `laser_beam_<n>`，内置 `beam.png`，按显示配置长度/宽度渐隐发光，拖动改装界面 HSV 滑条时 3D 激光实时变色）。**11-21 实测**：Shift 武器图标网格与激光实时变色均正常，普通渲染下激光线因使用普通 alpha 混合而偏实心（见 0.4.118 修复） |
| 0.4.118 | 11-21 | 第一人称与改装 3D 激光束在普通与延迟渲染后端改用基岩版原生加法透明材质 `entity_beam_additive`（`SourceAlpha / One`、关闭深度写入、全亮顶点色渐隐），解决 0.4.117 激光线偏实心不半透明的问题；RTX 或材质未解析时保留原贴图混合回退。**11-21 实测**：半透明发光感与 Java 一致，但传空纹理导致 RenderDragon 采样 `#FF00FF` 缺失贴图（纯白变粉、纯绿不可见，见 0.4.119 修复） |
| 0.4.119 | 11-21 | 第一人称加法激光束（`entity_beam_additive`）改为绑定纯白 `beam.png` 而非空纹理，修复 RenderDragon 采样 `#FF00FF` 缺失纹理导致 `#FFFFFF` 白色显示粉色、纯绿色完全不可见的问题。**11-21 实测通过**：纯白、绿/蓝等全色相激光与半透明渐隐、改装实时变色均正常 |
| 0.4.120 | 11-21 | 修复改装界面选择槽位适配器后仍显示不兼容配件的问题（按当前槽位已选适配器实时过滤列表）；补齐第一人称与改装 3D 视角的**槽位适配器模型渲染**（如增高导轨 `tacz:riser_rail_high`），并按 `mount_offset` 同步垫高已安装配件、配件激光束及开镜瞄准视角。**11-21 实测通过**：切换适配器后列表实时过滤不兼容配件，安装兼容瞄具后 3D 垫高导轨与开镜对齐均正常 |
| 0.4.121 | 11-22 | 新增**第三人称持枪 3D 渲染**第一阶段（接入 `ItemInHandRenderer::renderItem` Hook，移除 0.4.110 失效的 `DataDrivenRenderer::$render` 探针）：解析 `display.json` 的 `transform.scale.thirdperson` 并按 `thirdperson_hand` 定位骨骼在世界空间渲染枪体、已安装 6 槽配件与槽位适配器，支持本机第三人称与其他玩家手持。**11-22 实测**：可见 3D 枪械与配件，因叠乘原生手部缩放导致偏小（见 0.4.122 修复） |
| 0.4.122 | 11-22 | 修复第三人称持枪模型偏小问题（绘制前归一化原生手部矩阵基底缩放再应用 `transform.scale.thirdperson`）；补齐**第三人称手持独立配件与 3D 弹药盒渲染**（无 3D 模型的弹药自动沿用 2D），零新 Hook。**11-22 实测**：尺寸恢复正常，手部朝向与位置待对齐（见 0.4.123–0.4.126） |
| 0.4.123 | 11-22 | 校准第三人称手持枪械、独立配件与弹药的手部基准变换：补齐独立配件 `attachment.json` 的 `thirdperson_righthand` 偏移 `[0, 1/16, 1/16]` 与缩放 `0.55`，核对 `thirdperson_hand` 定位逆变换，并新增 `/tacz3p align` 实时诊断校准命令与手部基底矩阵日志，零新 Hook。**11-22 实测**：采样到精确手部基底矩阵，`ClientCommandRegisterEvent` 命令在联机 BDS 不可用（0.4.124 移除） |
| 0.4.124 | 11-22 | 第三人称手持枪械、独立配件与独立弹药默认手部基准增加顺时针 90° 旋转（`Ry(-90°)`）以对齐 Bedrock 手部朝向；移除联机下不可用的 `/tacz3p align` 客户端命令，零新 Hook。**11-22 实测**：仍偏约 30～45°（根因为未抵消 Bedrock 2D 旋转，见 0.4.125） |
| 0.4.125 | 11-22 | 按实机日志精确推导并抵消 Bedrock 原生 2D 手持物品旋转（`Rz(60°)·Rx(-90°)·Rz(20°)`），再套用 Java `ItemInHandLayer` 的精确 `Rx(-90°)·Ry(180°)` 手部基底变换（消除上一版剩余的 35.9° 偏差），零新 Hook。**11-22 实测**：枪械、独立配件与独立弹药朝向全部正常，位置偏内侧（见 0.4.126 修复） |
| 0.4.126 | 11-22 | 修正第三人称手持枪械、独立配件与独立弹药的位置偏移：在还原的 `rightItem` 骨骼空间中抵消 Bedrock 原生 2D 物品向身体内侧平移的 `+5px`（`-5/16`）并恢复 `0.9375` 玩家比例，将握持原点对齐到右手掌心，零新 Hook。**11-22 实测通过**：第三人称枪械、独立配件与独立弹药的尺寸、朝向与右手掌心位置均正常；第三人称双臂持枪姿势待 `mcapi-requests` 符号导出后接入 |
| 0.4.127 | 11-22 | 新增**第三人称激光束**（按 `third_person_length/width` 与加法发光渲染枪体与配件激光）、**掉落物 3D 外观**（接入 `ItemRenderer::$render` Hook，支持掉落枪械含配件/适配器、独立配件与 3D 弹药盒，并探测展示框路径），以及**Java 同款双层柔边发光曳光弹模型**（嵌入 `basic_bullet.png` + `entity_beam_additive`）。**11-22 实测**：双层发光曳光弹（Normal/Deferred 均命中 `additive`、`vertices=48`）、掉落物 3D 外观与第三人称激光均正常；待修三处细节——第三人称下拖动改装激光滑条未实时预览、掉落物缺捡起飞向玩家动画、手持枪右键展示框被瞄准拦截；日志确认展示框未命中 `[3p-nonhand]`（展示框在基岩版走方块实体/区块渲染，不走 `renderItem`） |
| 0.4.128 | 11-22 | 四项实机细节修复（零新 Hook）：第三人称激光补接改装 HSV 滑条实时预览变色；掉落物 3D 改用引擎动画坐标与缩放恢复捡起飞向玩家动画；手持枪械右键展示框（`frame`/`glow_frame`）对齐 Java 放行原生放入交互不再触发瞄准；曳光弹在原生实体入队前直接按客户端模拟坐标提前绘制近枪口首段，并双面提交双层网格还原 Java `NO_CULL` 发光亮度。**11-22 实测全部通过**：第三人称激光实时变色、掉落物 3D 捡起动画、右键放入展示框、近枪口曳光弹观感（`vertices=96`）均正常 |
| 0.4.129 | 11-22 | 补齐**第一人称独立配件与 3D 弹药盒渲染**（复用 `renderFirstPerson` 零新 Hook，消除第一人称 2D 占位图）与**展示框（`frame`/`glow_frame`）3D 模型渲染**（接入 `BlockActorRenderDispatcher::render` Hook，支持展示框内枪械含配件/适配器、独立配件与 3D 弹药盒，按 `fixed` 定位与缩放绘制），**待实机** |
| 0.4.130 | 11-22 | 修正展示框 3D 模型朝向与离墙距离（补上与 Java `ItemFrameRenderer` 一致的绕 Y 轴 180° 翻转，并将离墙距离从 `1/16` 格调整至 `2.5/16` 格避免贴墙穿模），零新 Hook，**待实机** |
| 0.4.131 | 11-22 | 升级 LeviLamina SDK 至 **26.60.9**；微调展示框离墙距离至 `1.5/16` 格；新增**第三人称纯 C++ 双臂持枪与瞄准姿势**（接入 `ActorSkeletalAnimationPlayer::$applyToPose` Hook，不改资源包、不冲突皮肤/动画包）与**运行时动态加载枪包 Snowstorm 粒子**（零新 Hook，内存转译 `.particle.json` + `UserPackage` 上传贴图 + 注册 `ParticleEffectGroup` 并在第三人称开火发射枪口烟尘），**待实机** |
| 0.4.132 | 11-22 | 三项实机细节修正（零新 Hook）：展示框离墙距离对齐 Java 原生 `1/16` 格（`7/16` 偏移）；修复第三人称手臂袖层被双重旋转导致朝向错误；为运行时 Snowstorm 枪口烟雾传入枪口世界前向锥形扩散变量（`smoke_dir0/u0/v0`）并补齐第一人称开火烟雾粒子，**待实机** |
| 0.4.133 | 11-22 | 枪口烟雾扩散与第一人称发射对齐 Java 1.2.0（零新 Hook）：解析枪械与枪口配件的 `smoke_directions`/`smoke_spread_angle`/`smoke_direction`/`smoke_spread` 及倍率，最多 4 路局部方向转世界空间，未配置时回退 360° 均匀球面扩散；修复第一人称因手部 pass 相机坐标为 `(0,0,0)` 导致烟雾生成在世界原点的问题，**待实机** |
| 0.4.134 | 11-23 | 枪口烟雾观感对齐与无 3D 模型弹药 2D 挤出网格（零新 Hook）：带光照烟雾粒子切 `particles_blend`、提升低 Alpha 烟雾贴图密度并补齐第一人称 FOV 粒子缩放；为无 3D 模型的 2D 弹药生成像素挤出立体网格，消除手持/第三人称/掉落/展示框占位图，**待实机** |
| 0.4.135 | 11-23 | 枪口烟雾恢复 Java 白色加法混合与正常尺寸，并新增 `ItemRenderer` 下沉图标 Hook（4 个 `MCAPI` Hook）兼容 Lamium 副手/潜影盒/生物手持等第三方图标绘制，**待实机** |
| 0.4.136 | 11-23 | 修复开启屏幕动画时开关背包/暂停菜单导致快捷栏图标闪回占位符，并恢复第三人称烟雾完整水平扩散速度与更接近 Java 的半透明观感（零新 Hook），**待实机** |
| 0.4.137 | 11-23 | 修复 `MolangVariableMap` 误带 `variable.` 前缀导致烟雾方向/速度/尺寸变量未生效、快捷栏图标随屏幕动画渐显渐隐（累乘祖先 `mAlpha`）、补齐 `/tacz give gun|ammo` 与 `/tacz setgun` 的 `output.success`（零新 Hook），**待实机** |
| 0.4.138 | 11-23 | 修复运行时 Snowstorm 粒子反序列化 `MinEngineVersion` 过低（`1.10.0` → `1.21.0`）并夹紧 `smoke_spread <= 179.9°`，解决 `math.acos` 返回 `NaN` 导致烟雾粒子消失的问题（零新 Hook），**待实机** |
| 0.4.139 | 11-23 | 修复 Arke 等光影下第一人称玩家影子缺少双手持枪姿态，并新增枪包 LabPBR（`*_n.png`/`*_s.png`）运行时转码挂载至 `BedrockTexture` MERS/Normal 槽位及同名 `_n`/`_s` 后缀贴图（零新 Hook），**待实机** |
| 0.4.140 | 11-23 | 第一人称激光改用带深度写入的原版手持混合材质（`gunMaterial(7)`，对齐 Java `COLOR_DEPTH_WRITE`），解决 Arke 光影下第一人称激光显示在云后面的问题（零新 Hook），**待实机** |
| 0.4.141 | 11-23 | 修复运行时枪口烟雾触发基岩 Molang `math.acos` 分支导致粒子消失（改走 `smoke_angle_mode=0` 与 `smoke_dir_n=0` 兼容分支），并修复第一人称激光在暗处不发光的问题（零新 Hook），**待实机** |
| 0.4.142 | 11-23 | 支持枪械/配件/弹药放入副手（`minecraft:allow_off_hand`），并按 Java `offhand_show` 实现副手枪械第三人称/影子/联机挂背显示（零新 Hook、兼容 Arke），**待实机** |
| 0.4.143 | 11-23 | 枪口烟雾重写为基岩原生 `outwards` + 极简 3 变量分路发射；修复 `deagle` 默认/`minigun` 腰射第三人称姿势；第一人称副手渲染与第三人称 `hotbar_show` 挂背；第一人称激光切 `common()/lightning`（暗处自发光+写深度）；曳光弹补齐 `tracer_size` 与原版/Arke 可见度修复（零新 Hook），**待实机** |
| 0.4.144 | 11-23 | 修复第一人称激光暗处发光（恢复 `entity_beam_additive`）、恢复曳光弹纯加法双层造型（去掉半透明白壳并保留新长度/宽度优化）、恢复烟雾 `MinEngineVersion 1.10.0` 与贴近 Java 的透明度（保留原 RGB 与速度）并补参数日志、修复空手/普通物品主手时的第一人称副手拦截（零新 Hook），**待实机** |
| 0.4.145 | 11-23 | 修复枪口烟雾因 `MolangVariableMap` 跨 ABI 写入导致消失（改传空原生 `MolangVariableMap` 配合原生 `outwards` 扩散）、修复第一人称副手因 `renderItem` 传 `renderingMainHand=true` 导致漏拦、激光恢复 0.4.139 初始状态并按 Arke 最新反馈精简 LabPBR 上传（零新 Hook），**待实机** |
| 0.4.146 | 11-23 | 修复枪口烟雾（改回 1.10.0 已验证的 3 元 Molang 方向数组并调优扩散速度/寿命，日志校验 `shapes` 组件）、新增已批准 `ItemInHandRenderer::renderObject`（`MCAPI`）Hook 拦截空手/原版主手下的第一人称副手占位图（附自检/回退与文档），**待实机** |
| 0.4.147 | 11-23 | 修复 `ItemInHandRenderer::renderObject` 副手判定（改用空手/左手视图空间 `localX < 0` 替代不匹配的 `getRenderCallAtFrame` 指针比对）、补偿基岩版线性空间变暗对枪口烟雾的影响并补 `ParticleSystemEngine` 实时粒子数遥测（零新 Hook），**待实机** |
| 0.4.148 | 11-23 | 修复枪口烟雾与第三人称枪口火光粒子数为 0 的根因（恢复 `MolangVariableMap` 必需的 `variable.` 前缀以正确匹配 `v.*` 表达式、补齐定向烟雾 `variable.sdx/sdy/sdz/ssp` 与火光 `0.06s` 最小寿命、保持贴近 Java 的原 RGB 与 `targetAlpha=180`）、修复第一人称副手配件/弹药偏移到屏幕边缘的问题（零新 Hook），**待实机** |
| 0.4.149 | 11-23 | 枪口烟雾贴图恢复 Java 原始 `64/255` 透明度（消除连射时枪口堆叠白团挡视野）、主手持枪时在第一/第三人称均隐藏副手配件与弹药（保留副手枪挂背 `offhand_show`）、LabPBR `*_n.png` 全 0 无效法线像素归平为 `(128,128,255)`（零新 Hook），**待实机** |
| 0.4.150 | 11-24 | 对齐 Java 1.2.0 第一人称枪口烟雾扩散与出生距离（未配置定向的烟雾改用基岩原生单位向量 `"outwards"` 替代未归一化随机数组、`offset` 归零并在 C++ 按枪管前向推进 `muzzle_flash_offset/16 + 0.12`、初速度同步乘以 FOV 比例，消除烟雾聚集在枪口）（零新 Hook），**待实机** |

0.4.112 实测：用户确认改装按钮点击声和配件安装声可听到，卸下音和激光滑条松手声待确认。客户端改装日志累计收到 12 次成功结果，拒绝、错误和超时均为 0。反馈中的镭射图标和文字仍有差异。客户端实际使用 `tacz:laser_peq15`，图标取自默认包配置的 `tacz:attachment/slot/grip_td`，名称键缺翻译。Java 截图中的 `ccrp:laser_peq15` 已确认在 hi2 和 BDS 的枪包中，待同 ID 对照并确认颜色行。

PEQ-15 复核：实测所用 `tacz:laser_peq15` 的索引、显示配置、图标及中英文语言文件与 Java 1.2.0 默认包一致。`ccrp:laser_peq15` 有自己的图标、译名和属性。使用实机枪包验证了两种 ID 都会生成镭射颜色行，默认分别为 `#FF6060` 和 `#FF0000`，物品自定义颜色优先。现有日志没有记录镭射提示的实际绘制文本。下一轮用 `/tacz give attachment ccrp:laser_peq15` 对照背包与改装界面。如背包仍缺颜色行，用 `/tacztooltip mode 0` 和 `/tacztooltip mode 1` 对照两种绘制路径。

用户截图确认 0.4.112 的基岩版背包实际绘制了 `tacz:laser_peq15` 的颜色行，显示 `#FF6161`。该值与色相 0、饱和度 0.62 的滑条编码相符，截图无法确定写入时机。Java 截图底部明确标有 `AttachmentId: "ccrp:laser_peq15"`。同 ID 的图标、名称格式和提示内容仍待实机对照。

11-21 实测：用户确认用 `/tacz give attachment ccrp:laser_peq15` 获得的镭射显示与 Java 一致。默认包的 `tacz:laser_peq15` 显示与物品栏可见性暂缓处理。hi2 已用 TaCZ 0.4.115 / LeviLamina 26.60.8 在单人世界完成采样。BDS 仍运行 LeviLamina 26.60.7 / TaCZ 0.4.112。
| 0.4.86 | 11-14 | 第一人称经典皮肤手臂防崩恢复：回调单对象关联、析构失效、保护读取与诊断；64×32 回退默认臂；已实现/待实机，见 [SKIN-ARMS-0.4.86](SKIN-ARMS-0.4.86.md) |
| 0.4.85 | 11-14 | 瞄具镜片 V1/V2：ACOG CPU 几何裁剪、黑镜面与 ADS 世界开窗；待实机，见 [SCOPE-LENS-V1V2-0.4.85](SCOPE-LENS-V1V2-0.4.85.md) |
| 0.4.83 | 11-14 | 配件效果：扩容容量与装卸弹药、瞄具默认倍率/FOV、消音火焰与静态 ADS/后坐力/散布；待实机，见 [ATTACHMENT-EFFECTS-0.4.83](ATTACHMENT-EFFECTS-0.4.83.md) |
| 0.4.82 | 11-14 | 配件提示改由原生悬停渲染器排版并绘制边框（换 mContent、清排版缓存），失败自动回退自绘；`/tacztooltip mode` 对比；待实机 |
| 0.4.81 | 11-14 | 提示诊断命令改为 `/tacztooltip diag <秒>`；配件提示框补边框；支持枪列表暂无图标 |
| 0.4.80 | 11-14 | 第一人称已安装配件模型显示、默认骨骼与扩容弹匣外观；不改容量，见 [ATTACHMENT-RENDER-0.4.80](ATTACHMENT-RENDER-0.4.80.md)，实机待验 |
| 0.4.79 | 11-14 | 配件 Shift 提示绘制时切换、限量诊断与支持枪名截断；待实机，见 [ATTACHMENT-SHIFT-0.4.79](ATTACHMENT-SHIFT-0.4.79.md) |
| 0.4.78 | 11-14 | 曳光弹长度几何核对与限量只读 tracerdiag；数学不变，实机待采样，见 [TRACER-LENGTH-0.4.78](TRACER-LENGTH-0.4.78.md) |
| 0.4.77 | 11-14 | 配件 Java 静态提示与 Shift 支持列表、attach/detach 命令、完整 NBT 与背包交换；待实机，见 [ATTACHMENT-INSTALL-0.4.77](ATTACHMENT-INSTALL-0.4.77.md) |
| 0.4.76 | 11-14 | 配件允许表、安装/卸载 NBT、锁定与背包交换纯逻辑及离线测试；无游戏入口，见 [ATTACHMENT-RULES-0.4.76](ATTACHMENT-RULES-0.4.76.md) |
| 0.4.75 | 11-14 | 配件 index/data/display 与原始标签加载、give attachment、名称/slot 图标/基础提示；见 [ATTACHMENT-DATA-0.4.75](ATTACHMENT-DATA-0.4.75.md)，待实机 |
| 0.4.74 | 11-14 | 回退 0.4.73 经典皮肤绑定：hi2 第一人称绘制手臂时在 `findRenderSkinTexture` 读 `ClientSkin` 注册表条目崩溃（`SkinTextureSource.cpp:267`）；手臂回到默认 Steve/Alex，代码保留在分支 `shelved-skin-bind-0.4.73`；见 [SKIN-BIND-0.4.73](SKIN-BIND-0.4.73.md) |
| 0.4.73 | 11-14 | 经典皮肤绑定（已回退）：去掉旧线程门、按几何名选臂型、借用引擎纹理；hi2 实机第一人称崩溃，见 0.4.74；代码在分支 `shelved-skin-bind-0.4.73`；见 [SKIN-BIND-0.4.73](SKIN-BIND-0.4.73.md) |
| 0.4.72 | 11-14 | 默认关闭的客户端 `/taczskin probe`：两条路径各自持有 shared_ptr，逐字段验证并只读 mObject；VirtualQuery + POD/SEH 有界快照，报告 firstInvalidField；threads 停读已删除的 ThreadOwner 线程成员；渲染门禁与绑定保持原样，待实机；见 [SKIN-PROBE-0.4.72](SKIN-PROBE-0.4.72.md) |
| 0.4.71 | 11-14 | 曳光弹第一人称：独立锁定每发枪口与角度、Java 1.2.0 lateral 保 z 补偿、50 格线性衰减；客户端 tracerfp 默认 1，旧 viewOffset 保留；**BDS 实测全部通过**；见 [TRACER-FP](TRACER-FP-0.4.71.md) |
| 0.4.70 | 11-14 | 默认关闭的客户端 `/taczskin threads`：单次只读快照比较本地玩家与 UUID 玩家列表皮肤 owner 的线程标记、既有渲染线程及对象身份；不读 mObject、不新增 hook、不改渲染；待实机，见 [SKIN-THREADS-0.4.70](SKIN-THREADS-0.4.70.md) |
| 0.4.69 | 11-14 | 曳光弹第一步：Java 逐实体/逐弹丸计数、旧 JSON v1 兼容追加 tracer、现有 moving-block 路径提交彩色满亮光束、客户端 tracerforce；自己第一人称跳过、发光/半透明及三后端待实机，第二步接枪口偏移和后端适配；见 [TRACER](TRACER-0.4.69.md) |
| 0.4.68 | 11-13 | 升级到 LeviLamina 26.60.7（26.60.4–26.60.7 为客户端退出崩溃、ServerInstance 生命周期、SerializedSkinRef 构造签名修复与依赖版本更新）；ItemDescriptor 移动构造覆盖层仍需保留；仅改依赖版本。客户端与 BDS（`lip update` 到 26.60.7）均已升级，**实机回归通过**：基本射击/换弹/ADS、近战、give ammo、进退世界，以及两泵后的 katana 蓄力、Colt Python、竹节、连发 RPM 均无问题 |
| 0.4.67 | 11-13 | `/tacz give ammo` 无引号命名空间 ID 修复，兼容引号与可选数量；BDS 实测通过。见[说明](GIVE-AMMO-ID-0.4.67.md) |
| 0.4.66 | 11-13 | `/tacz dummy` 与 `/tacz hide_tooltip_part`：OP、实体选择器、主手 NBT 更新及现有库存同步，Java 非负 int / setter 规则；BDS 实测通过。见[说明](ADMIN-COMMANDS-0.4.66.md) |
| 0.4.65 | 11-13 | C 键意图包与服务端 Crawling 执行器，默认关，独立日志与下一 tick 读回判读；BDS 实测标志被引擎每 tick 清除，未趴下，功能搁置。见[意图试验](CRAWL-INTENT-0.4.65.md) |
| 0.4.64 | 11-13 | C 键试验可观测性：独立事件日志、具体未注入归因、90 秒双端诊断窗口；注入规则不变。见[试验](CRAWL-TRIAL-0.4.64.md) |
| 0.4.63 | 11-13 | C 键爬行行为试验，默认关；单次/持续注入与双端日志判读，开阔地保持待实机。见[试验](CRAWL-TRIAL-0.4.63.md) |
| 0.4.62 | 11-13 | 空手按住左/右键切枪时补发原版松开，再接手开火/开镜；客户端回退开关默认开，BDS 实测通过。见[说明](INPUT-HANDOFF-0.4.62.md) |
| 0.4.61 | 11-13 | 修复鼠标松开被误吞：空手按下后切枪再松开，原版不再卡住重复使用（活板门反复开关）；左键对称修复，待实机。见[说明](INPUT-SWALLOW-0.4.61.md) |
| 0.4.60 | 11-11 | M4 V 键近战第一人称动画（bayonet_stock/push）与声音（melee_stock/push），按键接受时本地触发，同 Java；BDS 实测通过。 |
| 0.4.59 | 11-10 | melee 逐目标只读诊断、旋转原值及 Python 阶段汇总；不改判定/伤害/击退，待 BDS 取证，见[说明](MELEE-DIAG-0.4.59.md)。 |
| 0.4.54 | 11-08 | 统一子弹强度/抗性/Java 速度击退，玩家显式运动通知与 A/B；修正候选箱和 AABB 边界，基础射程一致不改；量化刀/三叉戟调度相位差异并保留既有约束。**实机**：击退、katana 射程通过；trident 末击延迟仍约 1 秒，见 [取证与修复](MELEE-BLADE-FIX-0.4.54.md) |
| 0.4.55 | 11-08 | 默认关闭的服务端 `scripttaskdiag` 只读链路时序、trident 全连段 B/J 相位推算与日志汇总；保留每 tick 一泵与脚本语义。实机采样待验，见 [诊断](SCRIPT-TASK-DIAG-0.4.55.md) |
| 0.4.57 | 11-09 | M3 V 键附带打击：服务端权威前摇/冷却/多目标锥体/LOS/普通伤害与击退，两个 Optional 包、可改键与开关诊断；动画声音及附件留 M4/M5，待验收。见 [M3](MELEE-STOCK-0.4.57.md) |
| 0.4.56 | 11-09 | 全部脚本任务每 tick 两泵；`taskpump 1|2` 默认2、诊断模式对照、Java 原码时序与 burst 回归。**实机通过**（trident 末击约 2.07s，延迟与 Java 接近；其它枪械未专门回归），见 [两泵](TASK-PUMP-0.4.56.md) |
| 0.4.58 | 11-09 | 双端 crawlprobe 只读诊断：原生输入/flags/净空/actions/几何、身份与预算、Python 时间线及候选判读。**待实机取证，C 键仍无行为**，见 [诊断](CRAWL-PROBE-0.4.58.md) |
| 0.4.53 | 11-08 | 卸弹 no_ammo / unsupported / cannot 提示改为 action bar，缺客户端或有效 GUI 时回退聊天；文案保持，**实机通过**，见 [提示位置](UNLOAD-ENTRY-0.4.50.md#0453-提示位置) |
| 0.4.52 | 11-08 | 服务端同 VM calcSpread 逐 cycle/pellet、Java 局部向量散布与预算；6 个真近战物品待实机，A 路径未接 |
| 0.4.51 | 11-08 | typed melee 与来源、5ms 冷却、prep tick、Java 几何纯规则；离线完成，不接输入/包/原生伤害 |
| 0.4.50 | 11-08 | 主动卸弹入口、改键与 Alt+R/R 互斥；常驻 listener/槽位 revision/生命维度 scope、250ms 锁、双端处理器与操作者结果声。**实机通过**（弹药守恒、拒绝条件、各枪种、连发性能正常；同槽换枪竞态窗口仅几十毫秒，人手无法复现，改由单元测试覆盖）；提示显示位置已在 0.4.53 改为 action bar，见 [UNLOAD-ENTRY-0.4.50](UNLOAD-ENTRY-0.4.50.md) |
| 0.4.49 | 11-08 | recoil push 显式向本人发送原版 SetActorMotion，总速度与原生 input/replay tick；默认开启、可 A/B 回退，扩展既有诊断；**实机通过**，见 [RECOIL-MOTION-PACKET-0.4.49](RECOIL-MOTION-PACKET-0.4.49.md) |
| 0.4.48 | 11-08 | 默认关闭的 recoilsync 只读运动同步取证，双端独立命令、发送包/速度读回/权威状态与客户端零位移心跳；无新增 hook/包，不改变推力。已采样，定位根因（`sendMotionPacketIfNeeded` 未向所有者发包），见 [RECOIL-SYNC-DIAG-0.4.48](RECOIL-SYNC-DIAG-0.4.48.md) |
| 0.4.47 | 11-08 | 持枪原生 crawl 鼠标 pitch 上45°/下30°限制，可配置；向内恢复不 snap，ADS 缩放后夹角且不依赖 FOV base；程序化后坐力绕过。**已实现待验收**，见 [CRAWL-PITCH-0.4.47](CRAWL-PITCH-0.4.47.md) |
| 0.4.46 | 11-08 | 默认关闭的服务端 invwatch 只读库存监听诊断、影子 revision 与本模组写回标签；不接主动卸弹。**实机取证通过**（2026-11-08，BDS 与本地单人存档，非隔离世界）：同槽同 ID 不同 NBT 换枪、同 ID 两枪互换（含 NBT 完全相同的两把）都触发回调且槽位 revision 递增；回调在服务端主线程且为赋值之后；本模组写回可与外部改动区分；断线、死亡重生、换维度均先 detach 再注册新 binding，不复用旧 revision。基岩版没有数字键互换，该项不适用。结论：listener + 槽位 revision 方案成立，主动卸弹入口可接通。见 [INVWATCH-0.4.46](INVWATCH-0.4.46.md) |
| 0.4.45 | 11-08 | 枪本体 recoil push 与服务端原生运动、共享 round aim、3 tick 只读诊断；**实机未通过**：推力被客户端预测吞掉，单发推不动、连发才“瞬移”，运动同步待修，配件留阶段 7。见 [RECOIL-PUSH-0.4.45](RECOIL-PUSH-0.4.45.md) |
| 0.4.44 | 11-08 | 修复 0.4.42/0.4.43 的 BDS 握手拒绝：自动注册的卸弹前置包设为可选；编译期契约 + 全局处理器静态检查，无新增 hook/符号/空处理器，主动入口仍未接。**实机通过**（客户端可正常连接 BDS）。见 [UNLOAD-PACKET-OPTIONAL-0.4.44](UNLOAD-PACKET-OPTIONAL-0.4.44.md) |
| 0.4.43 | 11-08 | 原生 crawl 的动画、LIE 散布与镜头倍率；无新增 hook/符号/网络包，**实机通过**（该版本本身连接 BDS 会被拒绝，在 0.4.44 上验收），见 [CRAWL-NATIVE-0.4.43](CRAWL-NATIVE-0.4.43.md) |
| 0.4.42 | 11-08 | 主动卸弹前置：有界双向 codec/自动注册独立包类型（此前误写未注册，0.4.44 修正可选性）、幂等/结果身份/门禁纯逻辑；同槽同 ID 替换失效未证，**未接主动入口**、无按键/执行/声音。等待库存观察决策，见 [UNLOAD-ACTIVE-0.4.42](UNLOAD-ACTIVE-0.4.42.md)。 |
| 0.4.41 | 11-08 | TACZ 1.2.0 卸弹规则/资格：allow 字段、Lua 回调能力/分派、持枪能力同步 revision 4；无主动输入/卸弹请求。Dummy 按 Java 截断，普通返还失败余量留枪；见 [UNLOAD-RULES-0.4.41](UNLOAD-RULES-0.4.41.md)。不改阶段验收状态。 |
| 0.4.40 | 11-08 | TACZ 1.2.0 库存冷却：非主手枪按 `inventory_cooling_per_tick` 每 tick 减热并在零热解锁；背包/快捷栏/副手、旧包兼容及 Java 时间线 synthetic 回归；无新增 hook/符号/网络包。**实机通过**（背包/非选中快捷栏降热解锁、死亡重生后热量条保留并继续冷却；副手在基岩版不可用，未测），见 [INVENTORY-COOLING-0.4.40](INVENTORY-COOLING-0.4.40.md) |
| 0.4.39 | 11-07 | 冻结腰射世界基准，去除 ADS 减速叠加放大；松镜平滑交还原生 FOV，灵敏度对齐 Java 1.2.0 Expo，保留真实 base/returned 诊断。**实机通过**：PKM 稳态倍率 1.329971（修前 1.82），与 Java 目测一致；RPG-7 起变时机、疾跑、开镜中改 FOV 均正常。见 [ADS-WORLD-BASE-0.4.39](ADS-WORLD-BASE-0.4.39.md) |
| 0.4.38 | 11-07 | **仅诊断**：默认关闭的世界 FOV 双 variable/base/返回值、稳态腰射/ADS、现有世界 effects pass 投影读取；不改行为、不新增 hook/网络包，见 [ADS-FOV-DIAG-0.4.38](ADS-FOV-DIAG-0.4.38.md) |
| 0.4.37 | 11-07 | 腰射 model_fov；ADS 预设/分轴位置/模型与世界 FOV 曲线、26 easing、legacy 回归。**实机通过**（2026-11-08，世界放大另由 0.4.39 修正），见 [ADS-PRESET-0.4.37](ADS-PRESET-0.4.37.md) |
| 0.4.36 | 11-07 | AK-12 / PKM z-fighting：收益驱动等价重基、同骨连续精度域拆分，54 / 70 把枪生产 loader 回归；**实机验收通过**（z-fighting 消失、回归通过、性能几乎无下降）；实际位置格式未取证，见 [ZFIGHT-FIX-0.4.36](ZFIGHT-FIX-0.4.36.md) |
| 0.4.35 | 11-07 | TACZ 1.2.0 兼容第三批：保留帧间松开事件以重新启用半自动蓄力取消；疾跑原始输入复用取消包与逐 tick 门；Lua 无限换弹条件对齐；**实机验收通过**（1.2.0 默认包下 Taurus 943 可打断；M1014 疾跑两种顺序正常），见 [COMPAT-120-C-0.4.35](COMPAT-120-C-0.4.35.md) |
| 0.4.34 | 11-07 | TACZ 1.2.0 兼容第二批：蓄力未就绪时按住开火也能请求打断逐发换弹；保留服务端授权、逐 tick 取消门和现有蓄力行为；Rhino 357 蓄力回归正常（Taurus 943 的实机效果见 0.4.35 行），见 [COMPAT-120-B-0.4.34](COMPAT-120-B-0.4.34.md)。0.4.33 留给独立第一批 |
| 0.4.33 | 11-07 | TACZ 1.2.0 第一批兼容：Lua getBoltByInt / 服务端 unloadAmmo、声音对象、constraint 绝对值；保留旧字符串音效和旧状态机兜底，无新 hook/LL 符号/卸弹输入或包；**空仓换弹与旧包回归实机正常**；unloadAmmo 只有脚本能调用，卸弹按键未做，未实机触发；见 [COMPAT-120-A-0.4.33](COMPAT-120-A-0.4.33.md) |
| 0.4.32 | 11-07 | 背包直接供弹：服务端权威槽序扣弹与 DummyAmmo 优先、创造模式备弹豁免、膛弹规则、客户端/HUD/动画按同步背包读取；无新 hook/网络包，**实机通过**；见 [INVENTORY-AMMO-0.4.32](INVENTORY-AMMO-0.4.32.md) |
| 0.4.31 | 11-07 | 蓄力 AUTO/HOLD/DELAY 结构化数据、服务端权威 tick、输入边沿/就绪序号/射手同步、Lua 与动画真实值；无新 hook，**实机通过**；见 [CHARGE-0.4.31](CHARGE-0.4.31.md) |
| 0.4.30 | 11-07 | 过热：每发加热、总耗时冷却（含冷却延迟/过热延迟）、过热锁、HeatAmount/OverHeated 物品 NBT、间隔与散布倍率、Lua 热量 API、动画与 HUD 真实值；射手同步新增热量键；无新 hook，**实机通过**；见 [HEAT-0.4.30](HEAT-0.4.30.md) |
| 0.4.29 | 11-07 | 爆炸：命中实体/方块或引信到期时由服务端引爆，Java 的 15 点遮挡采样范围伤害与径向击退，原生爆炸表现、方块破坏按枪包开关；无新 hook，**实机通过**（爆炸粒子有两个已知问题，见第四节）；见 [EXPLOSION-0.4.29](EXPLOSION-0.4.29.md) |
| 0.4.28 | 11-06 | 用户 hi2 日志确认 selected=[-1] 阻断鼠标图标；改用 controller cursor source 与 renderer/group 的 id+aux 和完整 identity 严格匹配，冲突拒绝且不回退。删除 cursor-diag-v1 逐槽位日志，cursor 日志每世界最多 16 种状态。双端 Release 缺失 0/0，493 用例 / 1,330,084 断言通过；版本与 BP/RP 同步，方块原生回调记录为搁置；待修复版实机验收，见 [PORT-26.60](PORT-26.60.md) |
| 0.4.27 | 11-06 | 子弹候选补同维度/扫描盒内玩家，与 chunk 来源按指针去重后复用原 isTarget/位移/clip/爆头，伤害与方块逻辑不变。LL 26.51.9/26.60.3 getEntities 相同，dev 也有静态遗漏，本轮不回补。487 用例 / 1,330,052 断言通过，双端 Release 缺失 0/0，产物已 stage，未部署/未实机复测；详见 [PORT-26.60](PORT-26.60.md) |
| 0.4.26 | 11-05/06 | LeviLamina 26.60.3 / MC 1.26.60 双端 Release 编译/链接通过、缺失符号均为 0：server 经用户批准临时按 ID 判靶方块，待 LL 修复导出后恢复 vftable，client 原判断不变；双端产物与 BP/RP 已 stage；服务端 mods 目录；皮肤 SDK 大小 384/328；484 用例 / 1,330,026 断言通过。合入 dev D1/D2 文档，原生手臂路线仍搁置；未发布/未部署/未实机验收；见 [PORT-26.60](PORT-26.60.md)，曳光弹 0.4.27+ |
| 0.4.25 | 11-05 | 右手袖层末端细线试验：袖层每面四边向内收 0.5 个**皮肤像素**（64 图 0.5/64，128 图 0.5/128，按实际图尺寸），基础手臂不变；常量 `sleeveUVInsetTexels` 为 0 即恢复原样。离线：48 个袖面、104,544 个采样点面外 bilinear 权重 0，常量 0 时 384 顶点与原值逐位相同。代价：64 图 3/4/12 跨度保留约 66.64%/74.98%/91.66%、袖口色行位移、自定义皮肤棱边可能色差；Java 不收缩，属有意偏离。**用户实测细线看不到了，仅初步验收**（默认手臂根部袖层无像素，有贴图时的表现未验，见阶段 6）。484 用例/1,330,022 断言通过。见 [SLEEVE-INSET](SLEEVE-INSET.md)；曳光弹0.4.26+ |
| 0.4.24 | 11-05 | 经典皮肤SDK/Windows复核仍阻塞：独立资源entity按full ID匹配，四个关键类型仍为空；保留owner门禁、不新增hook。补valid但dirty时拒绝旧loaded纹理及A→B→A回归；调查/保护修正，未绑定未验收；曳光弹0.4.25+ |
| 0.4.23 | 11-04 | named首段下一tick/≤100ms/age1/身份/取消/64条/50候选；c关闭细步同步取证后首发第3格起烟且不卡已验。扩距后200容量截断两发丢389/387，d改6000有限预算、加peakLive，远距/连发待测，未整体验收；超Java80格依赖用户独立扩距mod。AWP/mycelium、smoke、袖层不改，曳光弹0.4.24+ |
| 0.4.22 | 11-04 | campfire-only named生产尾迹；b修复资源empty断言，c实验定位collision相关丢定义，关闭collision后用户hi2/RTX确认RPG轨迹连续、淡出像Java；初期0–8格漏段转0.4.23处理，碰撞缺失稍后再修，其余后端/负载未验 |
| 0.4.21 | 11-04 | 独立补齐蹲下腰射斜握：每帧传当前枪 `can_slide`，`shouldSlide` 按 Java 返回 crouching AND can_slide，复用默认/枪包动画与 ADS、换弹、收枪门禁；不改散布、不新增 hook。默认/AK47 状态机及换枪隔离离线验证，**2026-11-08 实机通过**；0.4.20 皮肤仍未验收，曳光弹改排 0.4.22+ |
| 0.4.20 | 11-03/04 | 经典玩家皮肤 Option A 实测未绑定：owner 门禁在 registry 前拒绝，线程/发布契约未证实；保留门禁及缺失/未初始化/不同线程、update/render 有界诊断；用户已授权尝试验证 owner/publication hook，仍未绑定。AWP 两发age0 actor未就绪、age1后距离拒绝已诊断待修。隔离粒子实现双端Release、444用例/1,245,031断言通过；近处外观/运动/消失及原尺寸distance约49格可见；12:00–12:02用户明确下落正常、8倍尺寸range四档最远实际约257.2格可见、8粒连续不卡顿，本轮隔离能力通过且无需重复。backend未注明，非原尺寸256格可辨/全backend/生产RPG或multiplayer性能/GPU/回收结论，未接生产，AWP漏首段未修；实际发射量/回收预算、particle kind映射、用户距离策略及首段补发语义待设计。本次仅文档、不构建。用户决定原0.4.20档期改做皮肤，曳光弹顺延0.4.21+ |
| 0.4.19 | 11-03 | 弹药实体模型与飞行粒子：JSON v1 视觉伴随消息、Java 姿态/路径/三块主人距离排除、smoke/mycelium/campfire 映射、原生世界弹丸驻留门禁；三后端/移除/玩法回归用户确认大体正常，方向难判、重进/换维度暂定；RPG 烟距实测 radius=32、age 1–3 各 append=10、age 4 起 distance=10、其他拒绝=0、live 约 20 / cap=200，证实为距离门；isGlobal 仍为 false，vanilla 每发射器上限（basic/mycelium 50、tall campfire 200）及粒子范围不变，无已验证的用户粒子视距设置，达到上限跳过生成，接受与 Java 全计数/淘汰差异；后续 AWP 诊断与隔离自定义粒子探针进展见 0.4.20；双端 Release、429 测试/1,244,452 断言通过不等于视觉全验收；曳光弹顺延 0.4.21+（原 0.4.20 档期按用户决定改做皮肤） |
| 0.4.18 | 11-02 | 世界空间弹孔：Java 粒子贴图/随机小片、冷却/淡出/移除规则，命中点 32 格接收，16,384 最旧先淘汰；三后端 SingleBlock 半透明、原生 UVBias；独立 U/V 修正已测试，颜色实机归因仍待确认，emissive 暂停；未验收 |
| 0.4.17 | 11-01 | 本地第一人称枪口火焰：实际每发呈现触发、首帧捕获/固定姿态、双层全亮/随机旋转/25 ms 曲线、50 ms 边界、只读枪口偏移及诊断；普通/deferred 外观已验收，RTX 暂固定 cutout（硬边、无加法发光），variant 6 半透明留后续；消音器留阶段 7 |
| 0.4.16 | 11-01 | 已验收：抛壳可见且快，Kar98 拉栓/霰弹枪泵动各一壳，普通/deferred/RTX、ADS/快转、切枪/重进及射击/命中/声音无回归；切 RTX 一次崩溃栈无 tacz.dll，判为游戏 RTX 问题；无世界物理/多人抛壳 |
| 0.4.10 | 10-30 | 双端 getAttachment、Gson 配件枚举与 LuaJ boolean 参数；已验收：BDS/客户端两种 Kar98 空仓/战术换弹及打断（TACZ clip 不打断、ClassicR 早打断后仍空仓符合脚本），拉栓不变；M16A4/SPAS-12/FN Evolys 状态机无错误 |
| 0.4.11 | 10-30 | Lua shoot/shootOnce 独立任务、safeAsyncTask、射击时间 API；Java float 补偿/延迟分支；每玩家 256 任务与生命周期清理；tick_heat 分发（热量 API/冷却仍留阶段 4 第 2 项）；切枪无条件清缓存与热时间戳，取消换弹保留缓存；手动 e2e 工具入库；实机修复：start_reload 错误保留已开始的换弹与写入，只有显式 false 拒绝，匹配 Java（Colt Python）；已验收：本地 BDS＋客户端，SPAS-12/Super90/db_short 弹丸与分支、M1887s 间隔、螳螂刀 tick_heat、Colt Python 延迟及战术换弹 4→6/5→6，M16A4/AK47/Kar98/M870 回归，无脚本错误 |
| 0.4.12 | 10-30 | 本地音效按 Java 每玩家/声音 FIFO 并发（开火/关键帧4、命中1、其他2）；懒分配有界别名池、非空间播放、五 tick END 清理、离开世界停止；修正开膛枪日志假 +1；已验收（10-30/31 本地 BDS＋客户端）：Python/AK47/M16A4 尾音重叠且位置不变，四枪开火/拉栓/换弹正常，Python 0→6、AK47 14+1→30+1，无客户端警告/错误/逐枪日志，重进无崩溃；私有内存 2940→2962→2987 MB（4＋6 枪，含资源约 4 MB/枪） |
| 0.4.13 | 10-31 | 默认关闭的双端有界命中诊断已实测：横移转向时客户端 16/16 指向静止僵尸、服务端命中 7/16；确认服务端旧朝向/位置、静止目标 stored motion 含重力及 head attachment 低 0.1；诊断有效，不代表命中玩法改动获验收 |
| 0.4.14 | 10-31 | 已验收：横移转向准星对准即命中；AK47 站立腰射 STAND 4.5、行走/跳跃 MOVE 5.0；继承速度为零；/tp、末影珍珠、紫颂果均 mark/ack，弹丸原点在新位置 |
| 0.4.15 | 11-01 | 已验收：every5 + 常开客户端 drive；0.05x F3+B 平滑，overwrites/unexplained=0/0，ages 5/10 纠正约 0.000003 格；重进无枪口停顿、命中不变；实验轮水中 snap 0.000004，最终构建未复测水；保留无模组 every5 跳动与原生范围限制，扩展可见距离移交独立模组 |
| 0.4.9 | 10-30 | 本地 LeviLamina BDS＋客户端：M870 多次拉栓、空仓逐发换弹及开火中断（中断键不发射）、M1887 long、ClassicR Kar98 总时长拉栓、SPAS-12 SEMI、AWP/M107 通过，用户确认手感/动画；Kar98 换弹未测、BURST 留到 0.4.11；已验收 |
| 0.4.8 | 10-29 | 默认拉栓、松开/按住开火自动拉栓且无多发、拉栓中开火/换弹拒绝、零时长无卡死、切枪弹药、脚本枪无假拉栓、AK47/重生/换维度/重进通过；1423ce3 每帧观察修复结束后立即开火卡死，复测通过；空弹匣未单报，日志见空仓换弹且无重复拉栓；已验收 |
| 0.4.7 | 10-29 | 七项同步生产者、Java 通用状态锁；全自动/半自动/连发、换弹→开火、切枪→开火、拒绝恢复、瞄准/冲刺及死亡重生通过；开火后立即 R 的延迟与 Java 一致；已验收 |
| 0.4.6 | 10-29 | Java 式通用射手同步数据；换弹完整状态与冲刺时间迁入，向自身及追踪者按变化发布；重进/换维度及换弹/冲刺通过，自身运行时 ID 一致、同步无拒绝/缺失/过期；已验收 |
| 0.4.5 | 10-29 | 0.4.4 转视角惯性实机验收通过（与 Java 基本一致），视角摇晃开关、手臂跟随、进世界/重生、骑乘及第三人称/菜单/重进正常；日志 1203 条、命中 1130、回退 73、拒绝 0、无错误；移除 turn-inertia 临时诊断 |
| 0.4.4 | 10-29 | 移植 TACZ root 转视角惯性，捕获原生手持晃动前矩阵并保留 Java 斜转残差；camera→残差→定位顺序、骑乘头转与相机实体门禁；移除已验收 sprint-server 日志；实机验收通过（与 Java 基本一致） |
| 0.4.3 | 10-29 | 按住开火的停止冲刺意图按变化同步，复用服务端瞄准/换弹冲刺门禁，修复冲刺反复中断且不开枪；保留原生状态计时，补生命周期清理与临时边沿日志；实机验收通过 |
| 0.4.2 | 10-29 | 按住开火停止冲刺，服务端按 sprint_time 计时并同步，双端计时归零前拒绝射击，对齐 Java；实机：姿势、普通开火/瞄准/换弹、潜行/切枪正常；冲刺中按住开火不开枪（0.4.3 修）；半自动未测；0.4.1 行走枪晃修复及原生摇晃/切枪/第三人称/菜单/重进回归已验收 |
| 0.4.1 | 10-29 | 持枪（含收枪）时仅取消原生手持通道视角摇晃，对齐 Java；保留世界摇晃与受伤摇晃，移除临时诊断；0.4.2 已记录验收通过 |
| 0.4.0 | 10-28 | 阶段 1–3 完成：他人听到枪声移到阶段 8，依赖未实现机制的枪移交阶段 4，手持与掉落物外观并入阶段 7；语言切换已验收；B93R 额外弹匣问题关闭（用户对比 Java 无差别）；无代码改动 |

### 0.3.x — 玩法、表现与物品

| 版本 | 日期 | 内容 |
| --- | --- | --- |
| 0.3.34 | 10-28 | 枪包同路径覆盖对齐Java：原生包序＋按类别取首/末包，语言按key合并；弹药标题保留包内颜色；`tacz-pack-resolve`审计工具；用户实机7项全部通过 |
| 0.3.33 | 10-28 | LL26.51.9双端签名升级独立提交；新皮肤API只记后续可用；飞行图标改机器码证实的7参数ABI，保留原生曲线与异常回退；枪/弹药飞行图标、重进弹药数已验收 |
| 0.3.32 | 10-28 | 枪NBT改原生forceBalanced，保留实时单槽包、不补take；用户确认无地面扣弹/满包地面补弹两项通过 |
| 0.3.31 | 10-28 | 消耗原生forceBalanced＋目标槽包；无地面60→30已验收，地面补弹仍交替失败，mLastSlots非根因；give不全刷，alpha实验撤回 |
| 0.3.30 | 10-27 | 删除旧库存补丁和桥运行时统计；原生生存/创造拾取、容器/拖拽/持续槽图已验收；黑透明结论后被证实为PNG不透明 |
| 0.3.29 | 10-27 | 描述符桥接按AmmoId统一堆叠上限，箱子shift双向/漏斗修复；“站在掉落物上换弹同步已修复”系误读，0.3.31更正 |
| 0.3.28 | 10-27 | 图标格子编号改用 `findCollectionIndex`（身份识别打通）；描述符桥接测量版：20 个调用点全部命中 |
| 0.3.27 | 10-27 | 撤回创造模式拾取改动，保持原版行为；图标沿父控件链查找格子 |
| 0.3.26 | 10-27 | 修复生存模式部分拾取时余量丢失（原版创造模式丢弃分支被误触发） |
| 0.3.25 | 10-27 | 描述里的弹药数改为真实值（修复整数 NBT 读成 0）；部分拾取返回值修正，复制 bug 消失 |
| 0.3.24 | 10-26 | 物品名称按语言显示、物品描述与弹药小图、give 拆分多组 |
| 0.3.23 | 10-26 | HK416D 白字闪烁修复（顶点精度）；注册真实枪/弹药/配件物品与 give 命令 |
| 0.3.22 | 10-26 | 修复 UV 越界被 16 位格式回绕（timeless_50、block_17 贴花） |
| 0.3.21 | 10-26 | 弹药 HUD 照原版逐像素复刻 |
| 0.3.20 | 10-26 | 弹药 HUD、TACZ 准星、命中/爆头/击杀提示与音效 |
| 0.3.19 | 10-26 | 多枪修复（额外弹匣、开膛枪、手枪收枪、子弹糊脸）；宽松 JSON；`/tacz guns`；325 把枪审计 |
| 0.3.18 | 10-26 | 渲染重做：网格建一次 + 骨骼矩阵，抖动/闪烁消失，光追下枪能动，CPU 大幅下降 |
| 0.3.17 | 10-26 | 镜头动画跟随"摄像机摇晃"选项；瞄准与冲刺两种情况都正确 |
| 0.3.16 | 10-26 | `camera` 骨骼镜头滚转生效；松开瞄准恢复冲刺 |
| 0.3.15 | 10-25 | 后坐力方向、机瞄位置修正；`camera` / `constraint` 骨骼 |
| 0.3.14 | 10-25 | 镜头后坐力 |
| 0.3.13 | 10-25 | 机瞄（ADS） |
| 0.3.12 | 10-25 | 皮肤监听与诊断（皮肤仍未读到） |
| 0.3.11 | 10-25 | 第一人称手臂 |
| 0.3.10 | 10-24 | 修复 0.3.9 引入的主菜单崩溃（对参数类型不完整的全局网格函数下了钩子，已删除） |
| 0.3.9 | 10-24 | 修复退出世界后贴图变粉（渲染资源生命周期）；加入光追诊断 |
| 0.3.8 | 10-24 | 走路/冲刺动画速率；修复进入世界崩溃 |
| 0.3.7 | 10-24 | TACZ 式收枪 |
| 0.3.6 | 10-24 | TACZ Lua 动画状态机 |
| 0.3.5 | 10-24 | 第一人称关键帧动画播放 |
| 0.3.4 | 10-24 | 换弹（Lua 枪械逻辑）、弹药物品、换弹音效 |
| 0.3.3 | 10-23 | 射速均匀（逐帧触发）、子弹穿过树叶/栏杆 |
| 0.3.2 | 10-23 | 射击：射速、射击模式、弹药消耗、散布 |
| 0.3.1 | 10-23 | 子弹命中实体与 TACZ 伤害 |
| 0.3.0 | 10-23 | 技术验证阶段完成 |

### 0.2.x — 枪包加载与第一人称渲染验证

| 版本 | 日期 | 内容 |
| --- | --- | --- |
| 0.2.6 | 10-23 | 子弹实体探针（行为包/资源包） |
| 0.2.5 | 10-23 | 播放枪包音效 |
| 0.2.4 | 10-23 | 第一人称枪模渲染验证通过 |
| 0.2.1 – 0.2.3 | 10-23 | 第一人称渲染探针、材质与矩阵调试 |
| 0.2.0 | 10-23 | TACZ 枪包加载器、伤害与射速计算、单元测试 |

### 0.1.x — 项目搭建

| 版本 | 日期 | 内容 |
| --- | --- | --- |
| 0.1.0 – 0.1.2 | 10-23 | 项目模板、自定义网络包、NBT 读写、拦截左键 |

---

## 六、相关文档

| 文档 | 内容 |
| --- | --- |
| [`CHANGELOG.md`](../CHANGELOG.md) | 每个版本的详细改动与用户测试结果 |
| `DESCRIPTOR-BRIDGE.md` | 描述符桥接：按 NBT 决定堆叠上限的设计（可供其他模组参考） |
| `GUNS-0.3.19.md` | 325 把枪逐把审计表 |
| `RENDER-0.3.18.md` | 渲染重做设计与性能数据 |
| `SPRINT-0.4.2.md` | 冲刺禁射的 Java 对照、服务端计时同步与离线验证 |
| `SYNC-0.4.6.md` | Java 式射手同步数据、换弹/冲刺迁移、阶段差异及验收日志 |
| `SYNC-0.4.7.md` | 七项同步生产者、Java 状态锁、瞄准使用方切换及验收清单 |
| `BOLT-0.4.8.md` | 默认拉栓、脚本钩子暂缓规则、tick/帧顺序桥接及验收清单 |
| `BOLT-0.4.9.md` | Lua 拉栓分派、时间戳写回、错误策略、剩余机制及验收清单 |
| `ATTACHMENT-0.4.10.md` | 双端只读配件查询、允许类型门禁、NBT/枚举兼容、LuaJ boolean 参数及验收 |
| `SHOOT-0.4.11.md` | Lua 射击/独立调度、异步持有上下文、时间映射、tick_heat、缓存切换审计与验收 |
| `SOUND-0.4.12.md` | Java 音效并发、control/A/B 实机证据、有界别名池、类别/停止点映射、生命周期与内存验收 |
| `HIT-0.4.13.md` | 横移近距离漏判的 Java/LL 对照、只读双端有界诊断、精确日志格式与实机步骤 |
| `HIT-0.4.14.md` | 已收到 auth input 命中修复、目标位移/生命周期/采样相位、传送确认与实机验收记录 |
| `BULLET-0.4.15.md` | every5 + 常开客户端驱动生产默认、重进世界修复、实机验收、原生范围限制与已知差异 |
| `SHELL-0.4.16.md` | 本地第一人称真实抛壳、Java 时序/骨骼/运动/FOV、缓存与生命周期、三后端实机验收清单 |
| `MUZZLE-0.4.17.md` | 本地第一人称枪口火焰、Java 首帧捕获/50 ms 边界/双层全亮、消音器接口及只读枪口偏移、三后端实机验收 |
| [`LIGHT-0.4.18.md`](LIGHT-0.4.18.md) | 手持局部光照与 normal Lit=Off 根因、deferred/RTX 验收、后续弹孔/枪口光源及 PBR 自发光阻塞 |
| `AMMO-0.4.19.md` | 弹药实体模型/飞行粒子、JSON v1 伴随消息、Java 映射与 vanilla 发射器上限差异、三后端实机验收清单 |
| `PARTICLE-PROBE-0.4.20.md` | 默认关闭的隔离自定义粒子探针、真实 Molang 类型/调用证据、预算/生命周期、近处运动与 named API 距离对照及未验收边界 |
| `TURN-INERTIA-0.4.4.md` | 转视角惯性、手持矩阵捕获、Java 斜转残差与轴向/顺序证据及验收 |
| `RTX-0.3.10.md` | 光追问题调查 |
| `UV-PACKING-0.3.22.md` | UV 回绕根因 |
| `HK-DEPTH-0.3.23.md` | 贴花精度修复 |
| `ITEMS-0.3.23.md` – `ITEMS-0.3.28.md` | 物品系统各版本的调查记录 |
| `ITEMS-0.3.30.md` | 旧适配清理、槽图持续绘制/透明/拖拽、桥统计精简与回归 |
| `ITEMS-0.3.31.md` | 原生消耗/同步调查、单槽基线、限量诊断及alpha结论纠正 |
| `ITEMS-0.3.32.md` | 原生拾取事务发送/丢弃、枪NBT阻塞根因、奇偶换弹日志及回归 |
| `ITEMS-0.3.33.md` | LL26.51.9独立检查点、飞行图标7参数ABI/原生缓动证据及回归 |
| `PACK-OVERRIDE-0.3.34.md` | 枪包同路径覆盖：Java检索链、分类规则、跨namespace语言政策、实盘核验（附`-verification.csv`） |
| `SKIN-0.4.20.md` | 经典皮肤 Option A、双平台关联证据、保守默认策略、线程边界与实机验收清单 |
| `CROUCH-SLIDE-0.4.21.md` | 蹲下斜握 Java 对照、can_slide 上下文与 Lua 触发修复、离线验证及实机清单 |
| `CAMPFIRE-TRAIL-0.4.22.md` | campfire生产named参数、Java差异/官方每帧Molang证据、当前6000本地估算与回退、扩距依赖及RPG实测步骤 |
| `FIRST-SEGMENT-0.4.23.md` | named首段状态机与Java差异；b/c历史与c首发/不卡已验；d扩距后200截断证据、6000/peakLive及远射连发复测，未整体验收 |
| `CAMPFIRE-CRASH-0.4.22b.md` | 首发RPG崩溃真实unwind栈、非空资源输出断言根因、最小修复、同步breadcrumb与再测步骤；待复测 |
| `SKIN-0.3.12.md`、`SKIN-0.3.13.md` | 皮肤调查 |
