# TACZ 1.2.0 阶段 4 剩余机制设计：卸弹、recoil push、趴下与枪声仇恨

调查日期：2026-11-07 至 2026-11-08。**建议顺序：主动卸弹 → 原生 crawl 消费 → recoil push → 可选 C 键主动趴下；枪声仇恨继续搁置，先批准产品策略和 AI 取证。** 卸弹和原生 crawl 消费可沿用既有事件/hook；recoil push 有已用的运动调用，但玩家预测同步未验；任意位置主动趴下与完整仇恨暂不具备可宣称等价的原生入口。本文仅设计，不批准或实现任何功能，不改变阶段状态。

| 机制 | 推荐交付边界 | 新 hook / 新包 | 主要风险 | 估计净工作量 |
|---|---|---|---|---|
| 卸弹 | 双端主动入口、回调资格、权威返还、成功音效；复用 0.4.33 API | 不需新 hook；需独立 C→S 请求与 S→C 结果，另补卸弹资格同步 | 重复返还、同槽同 ID 换枪、部分失败、Dummy 上限、R 键冲突 | 4–6 人日 |
| 原生 crawl 消费 | `isCrawl`、慢速动画、LIE 散布、镜头后坐力倍率；后续单 patch 补 pitch | 不需新 hook/自定义姿态包；读原生状态 | 把游泳/蹲伏当趴下、动画与服务端姿态时序差 | 2–3 人日，pitch 另 1–2 |
| recoil push | 枪本体字段、每实际 cycle 一次、与弹丸共享未散布瞄向、服务端运动 | 推荐路径不需新 hook/自定义运动包；先验证原生运动同步 | 预测覆盖、叠推、方向/单位错误、骑乘、非法数据 | 2–4 人日；预测失败另估 |
| C 键主动趴下 | 独立可选研究，完整状态机/碰撞/同步成立后才交付 | 无已证明的姿态 setter；候选 hook 见第 6 节，须另批；包待验证后定 | 只改 flag 不改碰撞、低顶无法起身、双端预测纠正 | 3–5 人日取证；实现再 3–6 |
| 枪声仇恨 | 继续搁置；先限定实体/关系/消音策略，再证明 AI 入口 | 服务端计算，无客户端意图包；新 hook 尚无必要证据 | 中立分类、已有目标、友军/驯服/铁傀儡、AI 立刻覆盖目标 | 3–5 人日取证；实施再 4–7，完整配件另计 |

估算按一名熟悉项目的开发者计算，包含针对性离线测试、双端构建与一轮验收配合；不含等待 SDK、用户验收、阶段 7 配件系统或阶段 8 多人整体验收。未知入口不可用时须调整设计，不能将区间当作完成承诺。

建议逐 patch 拆分如下。**号码是基于本设计基线的候选分配，不是占号或版本修改；0.4.40 给并行库存冷却留出位置，实际合入时按 dev 已用号码顺延。** 文档分支不合并、重基或修改库存冷却代理的工作。

| 候选 patch | 独立目标与结束门槛 | 前置/失败处置 |
|---|---|---|
| 0.4.41 | 卸弹纯规则、`unload_ammo` 能力探测/分派、资格快照、Dummy 按 Java 截断 | 无主动按键；离线回调/返还用例通过后再接入口 |
| 0.4.42 | 主动卸弹输入、双端请求/结果、限时锁、声音与提示；本地实机验收 | 依赖上版；不得把失败脚本按缺回调再执行默认卸弹 |
| 0.4.43 | 原生 crawl 的动画、LIE 散布、镜头倍率接通 | 只消费引擎真实姿态；不包含 C 键控制 |
| 0.4.44 | recoil push 枪本体数据和服务端运动 | 依赖姿态消费；若原生同步被预测覆盖，停止升级，单列同步调查 |
| 0.4.45 | 持枪 crawl 的鼠标 pitch 限制，扩展已有 turn hook | 核实 Bedrock 输入到角度换算；不夹程序化镜头后坐力 |
| 0.4.46（可选） | C 键主动趴下只读取证及可行性结论 | 新 hook 必须单独批准；未证实前不发布姿态覆盖实现 |
| 0.4.47（条件） | C 键主动趴下实现/验收 | 仅在上一版证明输入、碰撞、退出和权威同步均成立后排期 |
| 0.4.48（另批） | 仇恨 AI 只读取证、分类/关系/消音契约 | 当前搁置项不自动开工；完整消音依赖阶段 7 |
| 0.4.49（条件） | 已批准范围内的服务端枪声仇恨 | 必须满足第 5 节前置；降级版应明确命名/默认策略，不称完整 Java 对齐 |

后续决策更新（0.4.41）：用户批准 Alt+R 且必须可改键，左右 Alt 均识别；批准独立卸弹请求/结果包，仍禁新 hook/RVA/LL 符号。用户明确否决 Dummy 溢出留枪，要求按 Java 截断。其余 crawl/pitch/仇恨研究决定仍以对应任务授权为准。

## 1. 固定证据与范围

| 对象 | 固定版本/路径 |
|---|---|
| Bedrock | `dev@8dfda17e8b168957517b6151383fcbe66e1e004c`，0.4.39；所有“已有/缺少”均针对该提交 |
| 文档分支/worktree | `design-120-stage4`；`C:/Users/MRUIAW/AppData/Local/Temp/opencode/design-120-stage4`，从上述提交创建 |
| Java 1.2.0 Forge 1.20.1 | `618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`，`F:/MyProject/Minecraft/TaCZ-Bedrock/_reference/TACZ-1.2.0` |
| Java 1.1.8-hotfix2 对照 | `b482eff8c94a733ac8d0910193fca3893954027c`，同目录下 `TACZ-1.1.8` |
| SDK | 已安装 LeviLamina 26.60.3，目标 MC Bedrock 1.26.60；`C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include` |

以下 `J/` = Java 1.2.0 的 `src/main/java/com/tacz/guns/`；`P/` = 其 `src/main/resources/assets/tacz/custom/tacz_default_gun/`；`S/` = SDK 的 `mc/`；Bedrock 路径相对文档 worktree。Java 原文件只读，未把官方代码、模型、音频或默认包复制进提交。

已对照 [1.2.0 审计](TACZ-1.2.0-AUDIT.md) 第 4/5/6/7 节、[验证规则](VALIDATION.md) 与固定基线 [路线图](ROADMAP.md) 阶段 4、阶段 9 A20 及第四节。近战、自带配件移交、粒子、皮肤、原生手臂、标靶回调、阶段 8 排序均不在本设计的恢复范围。

证据分为：**源码确定**（实际读取调用链/默认配置）、**SDK 声明**（能确定类型/标注，未证明链接或运行行为）、**设计建议**（拟议实现）、**待验**（运动预测、输入冲突、碰撞/AI 效果）。本轮没有构建探针、运行 Lua/游戏/BDS、部署或访问 hi3/用户存档；没有新的链接错误或 MCAPI 申请。参考 HEAD 已核对，不称它们是上游最新版本。

## 2. 主动卸弹

### 2.1 Java 输入、资格与双端流程

| 文件/接点 | 已核对语义 |
|---|---|
| `J/client/input/UnloadKey.java:18` | 默认 Alt+R，仅游戏内、存活、非旁观玩家进入本地动作 |
| `J/client/gameplay/LocalPlayerUnload.java:26–88` | 本地门禁：死亡/旁观、状态锁、charging、bolting、reloadStarting、射击尚未记录、pending burst、ADS 或 ADS 进度、冲刺；同步门禁：reload/bolt、shoot/draw/melee cooldown、sprintTime，另本地 shoot cooldown |
| `J/resource/index/CommonGunIndex.java:105–154`、`J/resource/pojo/GunIndexPOJO.java` | 禁 inventory/fuel/infinite；有脚本 ID 时，必须 `allow_ammo_unload`（默认 false）或实际函数 `unload_ammo`；无脚本 ID 可默认卸弹。脚本 ID 存在但加载失败，不等于“无脚本” |
| `J/resource/manager/GunIndexManager.java:33` | 服务端将实际回调能力写 `has_unload_ammo_script` 同步给缺少服务端 Lua 的远端客户端；不是传 Lua |
| `J/client/gameplay/LocalPlayerDataHolder.java:118–166` | 接受后为瞬时动作持限时锁 250ms；`isTimedStateLocked` 也约束通常允许绕过普通锁的射击/蓄力入口 |
| `J/network/message/ClientMessagePlayerUnloadGun.java:35–84` | C→S 带 selected slot 与 gunId；服务端校验槽 0..8、当前选中、主手枪/ID、生命/资格/非空，在服务器线程执行；比较有效膛弹+弹匣的 long 总数 |
| `J/entity/shooter/LivingEntityUnload.java:24–41` | 再验服务端、生命/旁观、reload/bolt、meleePrep、draw/shoot/melee cooldown、ADS/进度、sprintTime/冲刺；要求实际主手 stack 与 currentGunItem 引用同一对象、有效 index、非 inventory。该方法**未显式检查 charging** |
| `J/mixin/common/LivingEntityMixin.java:129`、`J/entity/shooter/GunScriptGuard.java` | 动作经 guard，校验当前枪并隔离 LuaError；失败清脚本状态并暂停至下次 draw，不清射击冷却；异常前已写入不回滚 |
| `J/item/ModernKineticGunItem.java:209–226`、`J/api/item/gun/AbstractGunItem.java:83–100` | 实际函数 `unload_ammo(api)` 优先；缺函数才走默认 `unloadAmmo(true,-1)`。脚本报错不能再默认卸一遍 |
| `J/network/message/ServerMessageGunUnload.java`、`J/client/sound/SoundPlayManager.java:222` | 枪内有效弹量确实减少后，仅给操作者 S→C（gunId、gunDisplayId），播放 display 的 `unload`，缺失按 Java 默认声回退；失败不给成功声。不是广播第三人称卸弹事件 |

本地接受时还会 `autoReloadSuppressed=true`、清 chargeProgress、停止枪声、发送 inspect break-out，并先 `ensureHasSentCarriedItem` 再发卸弹请求。空枪提示 `no_ammo`，无资格提示 `unsupported`，忙碌等提示 `cannot`。抑制自动换弹在 draw/reset 及显式动作路径清理（`LocalPlayerDraw`、`LocalPlayerMixin`、`ReloadKey`），不能留下永久禁止换弹。

### 2.2 结算与脚本边界

`J/item/ModernKineticGunScriptAPI.java:unloadAmmo` 与 `J/util/GunAmmoUnloadHelper.java:28–105` 的契约：

- `barrel` 仅 0/1；`amount >= -1`。`-1` 全弹匣，`0` 保留弹匣，正数至多卸指定数量；膛弹独立于 amount。开膛枪忽略原始膛弹 flag，不凭该 flag 返出一发。
- API 只做服务端数量结算，拒绝 inventory；不递归触发 `unload_ammo`，不要求主动入口的 allow 字段。脚本内换弹期间调用也合法。
- Java 普通返弹前先检查 ammo index 和正 stackSize；随后扣枪。Dummy 加虚拟备弹；无需检查弹药/创造、infinite、fuel 不生成实体弹药。后两者主动入口本来拒绝，API 分支仍须保留。
- 普通返还先按槽尝试同 AmmoId 的非创造弹药盒，跳过负存量盒；容量为 `stackSize * AmmoBoxStackSize(默认3) * (level+1)`，long 算术、封顶 INT_MAX，再库存/溢出掉落。非玩家走物品 handler/掉落，Bedrock 本阶段只承诺 Player。
- Java Dummy 达到 `MaxDummyAmmo` 会截断。不能据此声称任意损坏 NBT 都守恒；Java magazine+chamber 的 int 异常边界也不能照搬成无界安全承诺。

默认包逐文件核对：`P/data/tacz/data/guns/m870_data.json` 与 `m1897_data.json` 均允许主动卸弹，引用 `P/data/tacz/scripts/m870_unload_gun_logic.lua`；脚本可在换弹中调用 API，但只有有效 `unload_time` 才启用，**这两把默认 script_param 未配该值，分支未启用**。脚本没有导出 `unload_ammo`，所以主动动作将走默认全卸。

`P/data/tacz/data/guns/taurus943_data.json:113–121` 指向 `taurus943_gun_logic.lua`：intro=1.45、loop=.45、loop_feed=.10、ending=.75、unload_time=.8、unload_amount=8；在 intro 到 .8 秒调用 `unloadAmmo(0,8)`，成功后重算空位，失败立即收尾。其数据未给 `allow_ammo_unload`，脚本也无 `unload_ammo`，故该固定 Java 基线的 **Alt+R 不支持 Taurus 943**。已有换弹 API 验收不能作为主动卸弹验收。

### 2.3 Bedrock 复用点、缺口和实现建议

| 当前文件 | 可复用/需补内容 |
|---|---|
| `src/gun/UnloadAmmo.h:14` | 已有纯数量规则与 open bolt 处理；实体返还先执行，按实际 accepted 减枪，失败余量留枪；INT_MAX 膛弹有算术保护。Dummy 分支以 total 为 accepted、容量截断，用户已要求保留此 Java 语义 |
| `src/lua/ScriptApi.h`、`src/lua/GunLogic.cpp` | 0.4.33 已有 `unloadAmmo` API/注册；缺主动 `GunLogic::unloadAmmo` 分派和实际函数能力探测，不能再添加一套同名底层 API |
| `src-server/server/Shooter.cpp:201–300` | `scriptApi` 的 unload closure、NBT commit、同手检查已有；`sameHold` 比对 selectionGeneration/slot/gunId。它不等价 Java stack 引用身份，必须检查同槽同 ID 替换/客户端旧结果 |
| `src/nbt/AmmoItem.cpp:75–92,150–167` | 原生平衡 setter、库存同步、按弹药上限拆栈、NBT 兼容、合栈/空槽、溢出掉落、实际 accepted 返回已有；有意义的不同 NBT 不应误合栈 |
| `src/nbt/InventoryAmmo.h` | Dummy 优先与普通库存供弹；没有 AmmoBox 物品/视图，本轮不新增盒子系统。相对 Java 缺少“先填盒子”，须明确标记 |
| `src-client/client/gameplay/ClientShooter.cpp:762` | 现有 G/R/H `KeyInputEvent` 和帧动作派发可扩展；R 已直接换弹，需先识别 Alt+R，再排除普通 R，不得一次按键执行两种动作 |
| `src/gun/ClientStateLock.h:9–44` | 当前 None 会立即满足，不能用它代表 250ms 瞬时锁；应新增 Timed/Unload 语义及射击、蓄力门禁，不依赖同步 cooldown 伪装卸弹动作 |
| `src/net/GunPackets.h`、双端 handler/注册与生命周期 | 需新请求/结果与资格信息；已有 ReloadPacket 是独立无字段动作，不能不改协议就“复用为卸弹” |
| `src/pack/GunData.h`、`GunPackParser.cpp`、registry | 仅列后续接点：补 allow 字段/回调能力。此轮不改这些文件，与库存冷却代理集成时由其实现结果为基线做最小合并 |

建议客户端不预测扣弹/返物；服务端在现有动作串行/生命周期边界读取真实枪，检查 idle、资格、当前 selectionGeneration、slot/ID；执行一次回调或默认结算，提交实际变化，再发结果。为 Bedrock 服务端补 charging、ready grant、pending cycle 门禁是建议的权威保护，**不是声称 Java `LivingEntityUnload` 已做**。不得凭客户端 progress/弹量授权。

同槽同 ID 替换是上线门槛：`observeSelection:357–375` 当前仅比较 slot/gunId，不会为这类替换递增 generation；死亡/维度变化也不能只借该 generation 识别。实施时需给卸弹持枪 scope 加独立的生命/维度失效，并证明服务器库存替换事务能使 scope 失效。首选复用已有库存观察能力；若只能拿到 slot/ID，无法证明替换身份，就停止主动入口交付、另列观察接口需求，不能将客户端计数、NBT 内容相同或槽对象地址相同当作已解决。本文未证明存在可覆盖所有替换事务的事件，也不因此预批准新库存 hook。

0.4.42 实施结论：现有 slot/ID 观察不足；SDK ContainerContentChangeListener/原生 PlayerInventoryItemChangeEvent 仅声明不能证明等值替换完整覆盖，按门槛**未接主动入口**。仅前置 codec/未注册包类型、幂等与门禁纯逻辑；候选取证及待决策见 [UNLOAD-ACTIVE-0.4.42](UNLOAD-ACTIVE-0.4.42.md)。没有新增 hook/RVA/LL 符号。

已批准：Dummy 按 Java `addDummyAmmoAmount` 截断；例如 reserve=99/max=100、枪内5，全卸后 reserve=100、枪内0，不做余量留枪，不宣称该分支守恒。普通 give 部分失败仍保留余弹（这是不同规则）。异常后仍提交已发生的 accepted 数量，防止返物成功而枪未减；保留失败标记，不重跑整个回调。对原生写回中途失败不许承诺事务回滚，实施须验证同步边界。Bedrock 没有弹药盒，跳过 Java 的先填盒步骤，明确为已知差异。

拟议协议：`UnloadRequest` C→S（版本、服务端下发的持枪/生命 scope、请求序号、slot、gunId），`UnloadResult` S→C（相同 scope/序号、状态、gunId、displayId）；字段均有长度/范围上限，不带客户端弹量/返还量。服务端以实际状态为准，scope 由服务端生成，不能仅相信客户端 generation。每 scope 只执行递增新请求，重复请求返回既有结果而不再次执行；换枪/死亡/换维度/离世作废。客户端网络 handler 仅入带世界代际的 inbox，在主线程按身份丢弃旧结果；NBT/库存仍走已有同步，结果不写枪。成功声仅 removed>0 时播放一次。

资格快照至少覆盖当前 scope 的 `canUnload`/回调能力；服务端脚本不可通过客户端扫描推断。可用独立 S→C 持枪能力包并扩展现有 full/refusal 同步触发点，无需新增原生 hook。若改射手同步 schema，必须版本化并重验旧端拒绝；保持现有 `ProtocolRevision=3` 不代表新增动作可与旧端自由混用。双端同进程处理器表要求 C→S/S→C 使用不同类型。

本地输入只记录边沿/意图，帧中验证 UI、生命、焦点、持枪；松键与失焦清 latch。Alt 左右键均需覆盖，AltGr/布局、聊天、容器、系统 overlay、RTX 切换、自定义原版绑定留实机验收。本轮只核对了模组 G/R/H 分派，未核实完整原生/系统绑定，未读取用户设置；不能将 Alt+R 写成无冲突可用。优先做可改键与修饰键精确匹配，未证明存在 RTX 冲突，也未证明没有。

当前 Bedrock 帧流程没有 Java `ReloadKey` 那套自动换弹消费/抑制字段；不能写成已有开关可直接复用。主动卸弹仍应记录抑制意图，并在未来自动换弹入口接入；显式射击/换弹、draw/reset 按 Java 清理。250ms 限时锁必须实际挡住先于帧动作执行的 charge input 转发和 pending cycle，不只挡卸弹键连按。

### 2.4 验收与退路

| 用例 | 必须观察的结果 |
|---|---|
| AK47 普通闭膛、手动枪、开膛枪；仅膛弹、空枪；amount -1/0/正数/非法 | 有效弹量减少准确；open bolt 不返假膛弹；非法调用零变化；状态/声/提示正确 |
| 无脚本、脚本无回调且 allow=false/true、实际回调、回调错误/不卸弹 | 按资格拒绝或分派；失败不默认重跑；回调中 API 不递归；只有减少才成功声 |
| M870/M1897 默认参数、隔离测试参数启用 unload_time；Taurus 943 | 默认不误走定时卸弹分支；Taurus 换弹 .8 秒卸8、不改主动 unsupported |
| 满包、不同 NBT、最后一个槽、掉落成功/失败、部分 accepted、缺 ammo index/非法 stackSize | 普通有限弹：枪内+背包+新掉落总量守恒；失败余弹留枪；原超限栈不截断 |
| Dummy 临界/已满/异常；创造、fuel/infinite、inventory | Dummy 按 Java 截断，不做余量留枪；创造不生成免费弹药；主动禁用 feed 不绕过；脚本 API 保留合法分支 |
| Alt+R 与 R、长按、快速重按、失焦/松修饰键；ADS、冲刺、charge、bolt、reload、pending burst | 单意图、无双动作；各忙碌门双端有效；250ms 锁不绕过真实 cooldown，不出现自动立刻装回 |
| 重复/乱序/畸形请求、同槽同 ID 换枪、死亡复活、换维度/重进、迟到结果 | 不重复返还、不写新枪、不播旧声、不遗留锁；普通换弹/供弹回归 |

离线纯规则/VM/codec 测试可验证资格、计量、重复处理和锁；原生库存/掉落/时序必须实机。先保留旧 API；若输入或同步未通过，卸弹停在脚本 API 能力，不伪装主动功能已完成。

## 3. recoil push（玩家物理反冲）

### 3.1 Java 数据、时机与配件

`J/resource/pojo/data/gun/GunData.java` 的 `recoil_push` 缺省 null；`GunRecoilPushData.java:9–89`：ground/air 默认0，sneak/crawl 缺值回退 ground，per_projectile=false、projectile_multiplier=1。先按 air → crawl → sneak → ground 选择，单强度 clamp[0,4]；开启 per_projectile 后乘 `max(bulletAmount,1)*max(projectile_multiplier,0)`，再 clamp[0,4]。JSON 非有限值不能被描述成 Java getter 全部显式拒绝；Bedrock 建议解析/应用均拒绝非有限数，留一次诊断。

`J/item/ModernKineticGunScriptAPI.java:161–238` 每个 cycle 顺序：存活/原枪 → 可取消 SERVER GunFireEvent → 允许后扣弹成功 → heat 回调 → 读取本 cycle pitch/yaw → push → 逐 pellet 生成 → 声音 → GunFirePost。push 只作用 Player，乘员跳过；`crawling = !isSwimming && pose==SWIMMING`，`onGround = player.onGround || crawling`。`v' = v - directionFromRotation(pitch,yaw)*strength`，是速度增量，含垂直分量；ServerPlayer 显式发送 `ClientboundSetEntityMotionPacket`。不是改相机曲线或把玩家位置 teleport，也不是每 pellet 调一次 push。

`J/resource/modifier/custom/RecoilPushModifier.java:31–40` 以枪本体初始化，按 modifier 遍历顺序最后一个非 null **整对象替换**；不相加、不逐字段补齐。`AttachmentCacheProperty`/Lua `getAttachmentCacheProperty` 可读取缓存，`modifyProperty` 影响弹丸数等通用属性；push 自身直接读 cache，无专用 Lua push API。本项目未完成配件 cache，第一批只承诺枪本体，未来按阶段 7 的真实遍历顺序接入，不猜 NBT 顺序。

逐默认数据：`P/data/tacz/data/guns/m107_data.json`、`m95_data.json` 均 ground=.05、air=.25、sneak=.025、crawl=0；`P/data/tacz/data/attachments/ammo_mod_overpressure_recoil_data.json` 及 `db_short_data.json` 的专属配件含 .02/.1/.02/.02、per_projectile=true、multiplier=.35。AK47 内注释示例不算启用。只实现本体不能宣称这些配件已生效。

### 3.2 Bedrock 推荐接法和 SDK 证据

`src-server/server/Shooter.cpp:404–440` 已在 `fireRound` 内检查身份、扣弹、处理 heat，之后 `bullet::fire`。`BulletSystem.cpp:545–564` 每 round 从输入/rotation.x,z 求 `gun::roundAim`、未散布 direction、pellets=max(bulletAmount,1)，再每 pellet 加散布。建议抽出同一个 round aim 结果供运动和弹道使用，在 heat 成功后、pellet loop 前推一次；不能在两处重新读取可能不同的瞄向。无弹/热回调失败/旧枪任务不得 push；consume=false 的合法脚本击发仍须与实际 cycle 一致。若 spawnEntity 失败，保留 Java 的“push 在生成前”时机，不宣称该路径事务成功。

`src-server/server/AmmoExplosion.cpp:117–121` 已用 `getPosDelta()+impulse` → `lerpMotion` → `sendMotionPacketIfNeeded`。因此优先复用同一 typed 路径：

| SDK 头文件/真实声明 | 可确定内容与边界 |
|---|---|
| `S/world/actor/Actor.h:183,394,546`：`Vec3 const& getPosDelta() const`；`virtual void lerpMotion(Vec3 const&)`；`virtual void sendMotionPacketIfNeeded()` | 速度读状态组件；两虚调用已被本项目使用。传入新的总速度，不是仅传 push 增量 |
| `S/world/actor/player/Player.h:659`：`virtual void sendMotionPacketIfNeeded() override` | 玩家有覆盖实现；不等于已证明本地预测接受主动 recoil |
| `S/world/actor/Actor.h:868`：`MCAPI Actor* getVehicle() const` | 可拒绝乘员；不按客户端声明判断骑乘 |
| 同头 `$lerpMotion`/`$sendMotionPacketIfNeeded`，Player 对应 `$` thunk | 标 MCNAPI；普通虚调用与直调 thunk/取址 hook 不同，不据 thunk 标注立即申请 LL 导出 |
| `S/network/packet/SetActorMotionPacketPayload.h`、`SetActorMotionPacket.h` | payload 含 runtimeId/motion/PlayerInputTick；构造/相关 thunk 存在 MCNAPI 依赖，不能伪造布局或 vtable。MovePlayerPacket 不是速度包 |

本轮 SDK 搜索未找到名为 setVelocity/applyImpulse/push 的可直接替代 Actor 成员；不等于平台不存在其它路径。LL `getVelocity()` 对 Mob 使用 PostTickPositionDeltaComponent，与当前 `getPosDelta()` 语义不同，不混用。

推荐方案 **不新增 hook 或自定义运动包**。先验证引擎原生同步：服务端新总速度、下一 tick 位置、本地观察值应一致且无二次增量。若预测覆盖，独立调查正确 PlayerInputTick/原生 packet 构造和所有者同步；可选服务端确认的自定义运动消息必须有权威 cycle ID、scope、防重复与预测合并，未证明前不实施。不同时保留原生 motion 与第二套客户端加速度造成双推。

### 3.3 验收

纯规则覆盖 null、回退、air 优先、crawl 视作 ground、clamp 前后、负 multiplier、pellet=0/1/多弹丸、非有限值；方向用 yaw 四象限、pitch 上/下及非零初速度验证，确认单位为每 tick 速度增量、不是每秒且不乘 elapsed。M107/M95 地面 .05、空中 .25、蹲 .025、趴0，应分别可观察；乘车/坐船零 push。

单发、burst 每 cycle、霰弹 per_projectile 开关、连续射击叠速、ADS、移动中射击、跳起落地、墙/低顶、水中/飞行均验运动与弹道；默认无 recoil_push 的旧枪不变。拒射、无弹、热回调失败、切枪旧任务不得推；重进/换维度无旧增量。双端 Release 编译/链接、单人预测是第一门槛，远端延迟/丢包和其他玩家观察归阶段 8，未测不得写多人验收完成。

## 4. 趴下：先读原生姿态，再决定主动控制

### 4.1 Java 完整语义和消费位置

Java 1.1.8 已有趴下/枪包参数；1.2.0 新增空手允许并修复 hold 输入/退出，不应把整个机制当新 schema。源码路径：`J/client/input/CrawlKey.java`、`client/gameplay/LocalPlayerCrawl.java`、`entity/shooter/LivingEntityCrawl.java`、`network/message/ClientMessagePlayerCrawl.java`、`config/client/KeyConfig.java`、`config/sync/SyncConfig.java`。

默认 C、HoldToCrawl=true、EnableCrawl=true、EnableCrawlWithoutGun=true；can_crawl 默认 true。本地进入冷却10 tick，退出绕过冷却/切枪/离地；hold 在每个 END tick 重读键/手柄状态，处理先松修饰键、冷却内松键；输入禁用或不允许时 hold 模式退出，toggle 只按下切换。手柄输入属于可选联动，不等于 Bedrock 已有相同键位。

双端 canCrawl 拒绝死亡/旁观/乘员、jumping/游泳/离地、睡觉/滑翔/自旋；持枪要求 can_crawl 和有效 common index，本地另要 client index；空手玩家由新配置允许。服务端玩家检查实际主手，不要求之前 draw 过枪。只有状态变更时设/清 forcedPose=SWIMMING；每 tick 若被其它姿态覆盖或资格消失则退出，避免持续抢写姿态。C→S 传 bool，服务器重新判资格；姿态由原生实体同步，没有独立枪械 shooter sync 键。

| Java 消费者 | 语义 |
|---|---|
| `client/animation/statemachine/GunAnimationStateContext.java:309` | `isCrawl()` 读本地枪械 operator 的 crawl 状态；不是只读 swim pose |
| `client/event/TickAnimationEvent.java:35–38` | 移动输入分类先排 isMovingSlowly，避免趴着播放正常跑/走；`shouldSlide` 仍只蹲伏且 can_slide |
| `resource/pojo/data/gun/InaccuracyType.java:47–75` | 可选腾空腰射策略最先；默认该开关 false。随后 fully ADS → LIE（非游泳 SWIMMING pose）→ SNEAK → MOVE（速度>.05）→ STAND；默认 LIE=2.5 |
| `client/event/CameraSetupEvent.java:181–217` | 每次本地射击生成镜头曲线时，非游泳 SWIMMING pose 乘 crawl_recoil_multiplier，默认 .5；与 recoil push 的 crawl_strength 独立 |
| `mixin/client/MouseHandlerMixin.java:35–88` | **仅持枪鼠标输入**：先灵敏度缩放，后 crawl pitch clamp；空手提前原样返回。默认上45°/下30°，配置各[0,90]；程序化镜头后坐力不在此鼠标限制路径 |

Java pitch 以 currentPitch 算输入上下界：`min(0,(-up-current)/.15)`、`max(0,(down-current)/.15)`，允许范围外向内恢复，不强制 snap 到界内。Bedrock 必须按真实 turn 单位换算，不直接复制 .15 常数。

### 4.2 原生能力与本项目差距

`S/world/actor/Actor.h:211–215` 的 `isCrawling()` 读 `ActorFlags::Crawling`（114），`isSwimming` 独立。`S/network/packet/PlayerAuthInputPacketPayload.h` 有 StartCrawling=40/StopCrawling=41；`PlayerActionType` 有 Start/StopCrawling=32/33。证明原生已有 crawl 意图/状态同步，**不证明可在任意位置按 C 进入**。

| Bedrock 文件 | 原生 crawl 消费 patch 应补什么 |
|---|---|
| `src/lua/AnimationStateMachine.h:17–33`、`.cpp:317` | context 加 crawling 快照，`isCrawl` 从恒 false 改读快照；测试默认 false 仍成立，另补实际 true 的 Lua 分支 |
| `src-client/client/animation/GunAnimation.cpp:174–178` | 在现有本地玩家/世界身份校验内采样原生 crawl；`movingSlowly=crouching||crawling`，shouldSlide 维持蹲伏条件；不让 swim 错触发 lie 动画 |
| `src/gun/ShootRules.h`、`ShooterInaccuracy.h:17–25`、`src-server/server/Shooter.cpp:308` | 将真实 crawl 姿态传入散布分类，保留 fully ADS 优先、现有 authInputRing 位移采样和 heat 倍率；不退回 native velocity，也不改变已选定的准备期散布时机 |
| `src-client/client/gameplay/ClientRecoil.cpp:80–88`、`src/model/CameraRecoil.*` | 现纯函数已有 crawl 参数，当前调用固定1；按同一发快照传 data.crawlRecoilMultiplier，不在反冲尾段重新缩放旧曲线 |
| `src/pack/GunData.h:133,149`、`GunPackParser.cpp:344,383` | canCrawl/crawlRecoilMultiplier 已解析，Lie 数据也已解析；不重复造字段 |
| `src-server/server/BulletSystem.cpp:553`、`HitDiagnostic.cpp`、`src/gun/HitInput.h` | 已用原生 isCrawling 计算眼高；复核输入来源和 server pose 时序，避免出现眼高趴下而散布仍站立 |
| `src-client/client/gameplay/ClientAim.cpp:132–151` | pitch 限制可扩现有 `void LocalPlayer::_applyTurnDelta(Vec2 const&)` hook；保留 exact player/world 和 `recoil::isApplyingTurn` 原样路径，不新增 hook |

统一枪械计算的姿态适配建议为“原生 isCrawling 且非 isSwimming”，双端各读本端引擎真实状态；原生 flag 共存的过渡帧需验收。已在低顶原生趴下时即使 can_crawl=false，也不伪造站立或缩高碰撞；此字段首先限制未来 TACZ 主动进入。原生被迫姿态如何配合枪械禁用是明确的兼容策略差异，不覆盖引擎避碰行为。

以上消费和 pitch 不需新包。`AimSensitivityHook` 当前无 FOV base 时提前原样返回，后续加入 crawl 限制时应将它与 ADS base 可用性解耦，避免腰射或刚切枪时限角无效。输入缩放顺序仍为 ADS 后限角；不修改已经验收的 FOV 基准/倍率。

### 4.3 C 键主动控制的未证边界

本轮未找到 `setCrawling/startCrawling` 一类 typed Player setter。`S/entity/systems/sneak_trigger_system/PlayerStatusTransitions.h` 有 `optional<bool> mNewCrawlStatus`，同目录 `DetermineStatusArgs.h` 有 `mIsCrawlingEnabled`，`S/entity/components/PlayerInputRequestComponent.h` 有 `mUnblockedToCrawl`；字段可读不证明可在任意阶段写入。不能只 `setStatusFlag(Crawling)`、发 StartCrawling 包或复用 swimming setter 后宣称碰撞/眼高/移动/退出均正确。

推荐先验原生低顶 crawl 的完整消费。如要 C 键控制，另批第 6 节 doIntentTick 只读取证，定位真实动作/状态转换与客户端预测/服务端确认。必须证明：站立空间/低顶碰撞、离地/跳跃/骑乘/水中退出、不持枪也可用、其他模组改姿态时不抢写、松键/失焦不遗留、服务端拒绝时本地回退。只有确认原生输入无法承载才设计 C→S crawl 意图；自定义 bool 包并不会自动解决姿态转换。

### 4.4 验收

原生低顶进入/退出、游泳、蹲伏、滑翔、跳跃、骑乘分别检查 Lua `isCrawl`、movingSlowly、shouldSlide、服务端 LIE、眼高、镜头倍率及 push crawl 分支；ADS=1 必须仍 AIM。M107/M95 crawl_strength=0 与 Taurus crawl_recoil_multiplier=.75 可作区分样例，默认 .5 和旧包回退也需覆盖。pitch 以边界内/恰好边界/进入前已在范围外、向外/向内、ADS/腰射、程序化 recoil/镜头动画验收；空手不加 TACZ 限角。

主动 C 键另测 hold/toggle、10 tick 内松开、先松修饰键、聊天/容器/失焦、空手首次进入、切到 can_crawl=false、死亡/复活/重进、服务端禁用。三渲染后端只需确认模型和准星姿态无异常，物理判定不因后端变化。原生消费通过也不能把该整组主动控制标已完成。

## 5. 枪声仇恨：保持搁置，先核实 AI 和产品策略

### 5.1 Java 触发与过滤

`J/event/GunSoundAngerEvent.java:27–105` 以 LOWEST 优先级订阅**未取消的 GunFireEvent，位于扣弹前**，不是 GunFirePost。因此事件未取消但后续扣弹/heat 失败时，也可能已尝试仇恨。移到成功射击后是可以选择的产品差异，不应无说明地称完全同序。

`J/config/common/GunConfig.java:30–36` 默认 EnableGunSoundAnger=true、中立24、敌对32，两个距离配置[0,64]、全局最大64；`J/resource/pojo/data/gun/FireSound.java` 的 fire_multiplier 默认1，getter 不额外 clamp。半径=`min(round(base*fire_multiplier),64)`，两半径都<=0早退；合法非负基础距离配负倍率时走该早退，不应声称 Java getter 把倍率钳成0。Bedrock 建议拒绝非有限/负配置，声明非法数据处理差异。

只对真 ServerPlayer，排 FakePlayer、creative、spectator。先按玩家 AABB.inflate(maxRadius) 扫 Mob，再用到玩家的 distanceSquared 做各自球形门；无 LOS 检查，无客户端“我发出噪音”请求。只活、当前无 target、非 allied、canAttack 玩家；NeutralMob 优先（即使也属 Enemy），排所有已驯服 TamableAnimal、玩家制造 IronGolem，调用 `setLastHurtByMob(player)`；其它必须是 Enemy，调用 `setTarget(player)`；普通动物/村民不因枪声全部敌对，不覆盖已有目标。

消音门禁是检查实际安装配件 data 的 modifier 是否**含 SilenceModifier.ID**；不看最终音量、silence_multiplier、use_silence_sound=true 或配件名字。`J/util/AttachmentDataUtils.java:32–50` 遍历安装槽，枪内 exclusive data 优先，否则查公共 attachment index；空槽跳过。Lua 没有专用仇恨 API，通用射击脚本实际发出 GunFireEvent 才到该监听器。

### 5.2 Bedrock 接点与逐项 SDK 边界

现有 `Shooter.cpp:fireRound` 可集中触发每 cycle 的服务端逻辑，`AmmoExplosion.cpp`/`BulletSystem.cpp` 有实体扫描和同维度过滤可参考；不能沿用子弹 isTarget 筛选直接替代 Java Mob/NeutralMob/Enemy。现有 sound 播放、枪口火焰或网络 GunFire 表现并不是 AI 触发入口；不会因为玩家听见枪声就自动改变普通 mob 目标。

| 需求 | 真实 SDK 证据 | 未解决处 |
|---|---|---|
| 设目标/联盟 | `S/world/actor/Mob.h:175,180`：`virtual void setTarget(Actor*)`、`virtual bool isAlliedTo(Mob*)`；对应 `$` thunk MCNAPI | 普通虚调用可评估，不先申请 thunk；联盟语义与 Java Team 不自动等同，AI tick 是否保留目标待验 |
| 读取已有目标 | `S/world/actor/Actor.h:300` 有 typed `ActorUniqueID mTargetId` | 未找到对应 Actor/Mob getTarget；需证明有效 ID/实体查找/失效语义。不能把任意非零 ID 当永远有目标或直接清目标 |
| 是否可攻击 | `S/world/actor/Actor.h:689`：`MCNAPI bool canAttack(Actor const&) const` | 声明为未开放 API，尚未做真实链接探针；不能用“非盟友”代替全套攻击资格 |
| 中立触发受击记忆 | `S/world/actor/Actor.h:1090`：`MCNAPI void setLastHurtByMob(Mob*)`；`MCAPI void setLastHurtByPlayer(Player*)` | 后者名字接近但不是已证等价替代；不能以0伤害 hurt 伪造受击（会引入伤害事件/统计等副作用） |
| 驯服/主人 | 同头 `MCAPI bool isTame() const`、`MCAPI ActorUniqueID const getOwnerId() const` | 所有已驯服中立需跳过，不仅射手自己的宠物；owner ID 不等于玩家制造铁傀儡标记 |
| 中立分类/怒气组件 | `S/entity/components_json_legacy/AngryComponent.h:46,50`：`MCNAPI bool canGetAngry(Mob&,Mob*,Actor*,bool,bool) const`、`MCNAPI void restartTimer(Mob&)` | component 存在不等价 Java NeutralMob；ActorCategory::Monster 不能替代中立/敌对两类；铁傀儡头未见 isPlayerCreated getter |
| 原生振动备选 | `S/world/events/gameevents/GameEventDispatcher.h:18` 的 MCNAPI post，VibrationInfo 有 source/projectileOwner | 振动/sculk/warden 与24/32范围普通 mob 目标不是同一功能；不能自动当作仇恨替代，另有触发额外行为风险 |

第一阶段只读确认目标读取、分类、关系与攻击资格。给狼、铁傀儡、僵尸猪灵等分别核对，优先依托原生行为/组件而非通用 monster 标签；未知实体保守跳过并在能力报告中列出。若选择有限白名单降级，应命名为有限枪声警戒，列明范围及默认关闭建议，不能写“Java 中立仇恨已完成”。Java 无 FakePlayer 对应类型的事实也不能使 Bedrock simulated player 自动获准；需明确识别支持范围，未知自动化射手跳过。

完整移植需要阶段 7 配件索引、exclusive data、实际安装槽与 SilenceModifier 读取；当前 `AttachmentRules`/NBT 查询不提供完整属性缓存。可以在无配件测试枪验证 AI，但发布时不能对未知配件默认当未消音而声称兼容。建议未满足消音能力前保持功能关闭；是否接受“无配件枪先用”由用户另批。

### 5.3 两条路线与推荐

| 路线 | 收益 | 代价/批准点 |
|---|---|---|
| 严格 Java 语义 | 每未取消 pre-fire cycle 按24/32及完整门禁处理，中立走受击记忆 | 依赖可攻击/中立记忆 API、目标状态和配件；可能需真实链接探针/LL API 支持；保持搁置等待前置 |
| Bedrock 有限策略 | 仅已验证类别，成功扣弹/heat 后一次警戒，未知/关系不全时跳过 | 明确改变触发时机/覆盖实体；配置默认关闭建议；不能冒充完整移植，仍需安全 AI 入口 |

推荐先维持搁置；获准后做3–5人日取证再定路线，不先 hook 全体 AI/setTarget 进行全局改写。运行时每 cycle 扫描 Java 的空间范围，不把64格全世界扫描塞每帧；分维度、空间预筛、去重、球形细筛，不能为性能随意改成每秒一次而丢失单发语义。可做同 tick 邻域候选缓存，但每次重新验证生命/目标/关系且不得缓存裸 Actor 指针跨 tick。

### 5.4 验收

生存/冒险射手、创造/旁观、自动化射手；配置关闭/0半径；fire_multiplier=.5/1/2/超上限、非法/负/非有限数；24/32/64恰好边界、球外但AABB内、隔墙/高低差/跨维度。普通动物/村民不受影响，僵尸等敌对能获得目标；野狼与驯服狼、他人宠物、自然/玩家制造铁傀儡、典型中立各验；已有目标/联盟/不可攻击不得被覆盖。

消音 modifier 存在但 use_silence_sound=false 也应抑制；exclusive 覆盖公共 data、安装/拆卸后的下一发、未知配件按批准策略处理。burst 每 cycle、空弹/取消事件/heat 错误分别按选定触发路线验证，记录差异。AI 下个 tick 能否保留、脱战/死亡/区块卸载、多枪多玩家密集场景耗时必须实测；“调用 setTarget 未崩溃”不足以通过。

## 6. Hook、网络与 LL 支持的统一决策

### 6.1 首选方案预算

| 功能 | 新原生 hook | 自定义网络变化 |
|---|---|---|
| 主动卸弹 | 0；扩 KeyInputEvent、帧、原 handler 生命周期 | 新 C→S UnloadRequest、新 S→C UnloadResult、服务端持枪 scope/资格；双端一起更新 |
| 原生 crawl 消费 | 0；现有动画/服务端动作采样 | 无，原生实体 flag/姿态同步 |
| crawl 鼠标限角 | 0；扩已有 `LocalPlayer::_applyTurnDelta` | 无，客户端输入约束；不信任它作为服务端反作弊 |
| recoil push | 0；服务端 fireRound/roundAim 共用 | 首选原生 motion 同步；失败后单列调查，不预设加包 |
| 任意 C 键趴下 | 尚不能确定；仅以下候选供批准 | 原生输入优先；若不能承载，再审专用意图包 |
| 仇恨 | 暂无新增 hook 必要证据；已有 fireRound 可接 | 无仇恨意图包；原生 AI/实体同步，不广播客户端目标写指令 |

### 6.2 唯一新增 hook 候选（未批准、未实施）

C 键主动控制如果获准研究，候选为 SDK `S/entity/systems/sneak_trigger_system/SneakTriggerSystem.h:26–36` 的 **static/free function**（MCNAPI）：

```cpp
void SneakTriggerSystem::doIntentTick(
    StrictEntityContext const&,
    MoveInputComponent const& moveInput,
    ActorGameTypeComponent const& actorGameType,
    PlayerInputRequestComponent const& playerInputRequest,
    ActorDataFlagComponent const& actorDataFlag,
    PlayerActionComponent& actions,
    Optional<WasInWaterFlagComponent const> wasInWaterFlag,
    Optional<PassengerComponent const> passenger,
    OptionalGlobal<BaseGameVersionComponent const> const& baseGameVersion,
    ExternalDataInterface const& externalDataInterface);
```

理由：该入口连接 typed 输入请求/姿态标志与 PlayerAction 输出，可只读观察原生低顶 crawl 怎样转换动作；仅头文件声明，尚未证明确切调用端、频率、线程/registry scope和输出消费顺序。研究必须验证客户端/服务端分别是否存在及 hook 安装所需导出，按实际玩家/世界身份限定，有界记录；原调用参数/返回保持不变，不缓存组件引用跨回调。不能 cast-away-const 改输入，也不能根据字段名推测 action 格式并写入。

替代顺序：先现有 tick 采样与原生输入抓取；再扩展已有 `ClientInputUpdateSystem::inputHandlerUpdatePlayerState` / `extractRawHIDInput` / `LoopbackPacketSender::$sendToServer` 的观察范围；仅其不足以解释真实姿态转换时才考虑上述新 hook。后续覆盖姿态属于不同批准事项，不能把“允许只读取证”解释成允许写动作或强制 flag。仇恨和运动目前不列仅为“可能有用”的新 hook。

### 6.3 LL 符号申请纪律

MCAPI 已导出成员不重复申请；普通虚调用可用不等于 hook 取址/直调 `$` thunk 可用；MCNAPI 声明也不自动等于最终链接缺失。遵守 [VALIDATION](VALIDATION.md) 的原规则：将来获准构建真实最小探针，分别取得 client/server 的原始 LNK2019 等错误后，才能逐条从 `link-errors.txt` 提取 `__imp_?...`。不得手写 decorated name、猜 mangling、套用旧版本或为未来候选预填申请表。

申请前还要核实目标1.26.60符号真实存在、头文件端别与 LL_PLAT 标记、MCAPI/MCNAPI，记录证据等级；请求数/重复数/不在原始错误中的数量逐条检查，最后一项必须0。模板类型向 LL 主仓请求人工还原，缺布局与函数分别列类/符号。本文没有探针和链接输出，故**没有可提交的 LL 符号申请清单**。

## 7. 实施、回归和文档交付门槛

后续功能任务在各自隔离分支实现，一 patch 一个验收目标；库存冷却合入后再复核 `Shooter.cpp`、GunData/parser 的接点，只最小合并本项字段/动作，不能覆盖另一代理的 `tickHeat`。现有准备期散布、服务端权威 charge grant、库存返还、世界代际、同手身份、FOV 基准均保留其已验语义；任何调整应有明确新证据。

每功能 patch 先跑相关纯规则/VM/codec测试和双端 Release 编译链接，再做该节的实机矩阵；共用回归至少包括旧默认包/1.2代表枪的空仓与战术换弹、Taurus逐发中断、Minigun供弹/热量/充能、切枪/死亡复活/重进、ADS与原生移动。三后端只在动画/镜头可见变化时补代表样例，不以离线断言代替玩家物理/AI验证。阶段 8 的 BDS/延迟/追踪仍按原排序，不在本设计中提前部署。

本设计的未核实项：Alt+R 与用户原生/系统/第三方绑定是否冲突；原生 motion 是否被本地预测覆盖及正确 input tick；C 键姿态控制的调用端、碰撞与权威同步；目标 ID 语义、Java 中立/敌对分类映射、canAttack/受击记忆等 MCNAPI 的真实链接可用性；自然/玩家制造铁傀儡的可靠识别；配件完整消音支持；所有实际游戏/BDS效果和性能。均未写成已通过。

本轮交付仅此中文文档，UTF-8 无 BOM、CRLF；检查仅一个新增路径、无运行代码/hook/版本/ROADMAP/CHANGELOG 变化，并独立提交 `docs: design remaining TACZ 1.2.0 stage-4 mechanics`。不构建、不部署、不启停游戏/BDS、不 push，不操作 hi3/用户存档或其它 worktree 的改动。
