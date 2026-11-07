# TACZ 1.2.0 第一批兼容（0.4.33）

2026-11-07；基线 `c657cbb`，分支 `compat-120-a`。目标为 MC Bedrock 1.26.60 / LeviLamina 26.60.3。
这是让 1.2.0 数据/脚本在继续支持 1.1.8 包的前提下可用，**不是切换默认包或宣称完整支持 1.2.0**。旧状态机兜底、枪包覆盖顺序与既有堆叠保护不变。未部署、启停游戏/BDS、push、合并 dev，也未操作用户存档。

## Java 对照

Java 路径以下省略 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；`P/` 为该参考树 `src/main/resources/assets/tacz/custom/tacz_default_gun/`。参考树只读。

| Java 文件:行 | 本次对应 | 行为/边界 |
|---|---|---|
| `item/ModernKineticGunScriptAPI.java:899-910` | `src/lua/ScriptApi.h:getBoltByInt`、`src/lua/GunLogic.cpp:registerApi` | 手动=1，闭膛=2，开膛=3，未知/null=0；不采用 C++ enum ordinal |
| `P/data/tacz/scripts/xmag_reload_logic.lua:51-68,122-124` | `tests/Compat120Tests.cpp` 的真实脚本 + synthetic 状态 | 到达空仓 feeding→finishing 边界，开膛弹匣保留满容量、不写假膛弹；手动/闭膛扣一发入膛 |
| `item/ModernKineticGunScriptAPI.java:669-684` | `ScriptApi.h:unloadAmmo`、`GunLogic.cpp:registerApi` | 参数 barrel 仅 0/1、amount≥-1；客户端不安装结算回调，返回 0；沿用既有 LuaJ 数字→int 转换 |
| `util/GunAmmoUnloadHelper.java:28-50` | 新 `src/gun/UnloadAmmo.h`、`src-server/server/Shooter.cpp:scriptApi` | Inventory 供弹拒绝；barrel 与弹匣数量独立；开膛忽略假膛弹；普通实体弹药定义缺失或 stack_size≤0 时先拒绝 |
| `util/GunAmmoUnloadHelper.java:52-81,84-105` | `UnloadAmmo.h`、Shooter 的 unload 回调及既有 `src/nbt/AmmoItem.cpp:giveAmmo` | 普通弹药盒尚无对应物品，跳过该层，使用库存→溢出掉落；创造/infinite/fuel 只卸出、不返还；Dummy 优先返还虚拟备弹 |
| `api/item/nbt/GunItemDataAccessor.java:47-69` | `UnloadAmmo.h` 的 int64 加法和 MaxDummyAmmo clamp | 虚拟备弹按 Java 上限截断，超出上限的虚拟数被有意丢弃；实体弹药守恒不受此例外影响 |
| `P/data/tacz/scripts/m870_unload_gun_logic.lua:50-94,147-170` | 真实 M870/M1897 数据 + 脚本回归 | 为测试显式提供可选 unload_time，实际经过 unloadAmmo，不仅做静态扫描 |
| `P/data/tacz/scripts/taurus943_gun_logic.lua:25-57,100-126` | 真实 Taurus 943 数据 + 脚本回归 | 弹巢作为弹匣，barrel=0；双侧 API 均可调用，客户端结算返回 0、不改弹药 |
| `client/resource/pojo/display/SoundData.java:103-161` | `src/pack/GunPackParser.cpp:parseGunDisplay`、`GunDisplay.h:SoundData/soundData` | 字符串与对象；id 必须字符串；可选数值/数值字符串；未提供 volume/pitch 不覆盖 fallback，随机范围默认 0；非法负范围/负 volume/非正 pitch 拒绝整个 display，不静默回落；显式 null 数值拒绝 |
| `client/resource/pojo/display/SoundData.java:72-91` | `GunDisplay.h:resolveVolume/resolvePitch`、`src-client/client/sound/GunSound.cpp:playGunSound` | 对象覆盖调用方 fallback，独立均匀随机 ±range，最终 volume≥0、pitch≥0.0001 |
| `client/resource/GunDisplayInstance.java:587-602,804-805`、`client/sound/SoundPlayManager.java:75-102` | `GunPackParser.cpp` 默认声音，`GunSound.cpp`、`ClientShooter.cpp` 五处播放调用 | 默认声音 ID 不变；射击/连发/空击/切模式也进入对象解析播放路径；原版事件映射边界见下 |
| `client/model/listener/constraint/ConstraintRotateListener.java:15-30` | `src/model/Animation.cpp:compose`、`FunctionalBones.cpp:constraintTransform` | 输入 abs(degrees(v)) 后逐轴 max/赋值；Pose 内仍存弧度，abs 与正比例单位换算可交换 |
| `client/model/listener/constraint/ConstraintTranslateListener.java:14-26` | 同上 | 输入 abs(v*16) 后 max/赋值；Pose 内仍存模型单位；scale 不属于此变更 |

`GunLogic::registerApi` 是唯一的 ScriptApi 注册表；src-server 的适配器既编译进 server DLL，也编译进 client DLL 供集成服使用。纯客户端没有服务端卸弹闭包，因此直接 ScriptApi 调用返回 0。动画侧 `src/lua/AnimationStateMachine.cpp:236` 注册的是独立 `AnimationContext`，不是 `ModernKineticGunScriptAPI`，Java 动画 context 也没有这两个方法；本批次不向动画 context 扩展结算 API、不动其 frozen fallback。

## 卸弹与守恒

- `amount=-1` 清空弹匣，0 保留，正数取当前弹匣与指定数量的较小值；`barrel=1` 单独卸出非开膛枪的膛弹。返回实际卸出数，包括膛弹。
- 服务端回调重新解析玩家并校验既有同手/selection-generation 身份，使用当前 ScriptApi 已刷新的弹药视图；普通包以前不调用此方法，旧 reload/bolt 行为不变。
- 实体返还直接调用现存 `nbt::giveAmmo`，不重写插入算法、不改 `AmmoItem.cpp`、`InventorySync` 或 stack-probe。仍使用 canonical NBT（AmmoId、真正自定义名/其它 NBT 不合并），先兼容栈、再空槽，`setItemWithForceBalance` + tracked slot 同步，满库存溢出掉落，按现有 1..64 原生栈限制拆分。
- **有意的原生故障保护**：Java 默认先清枪再返还；本移植原生物品生成或 drop 可返回失败，先收集 `giveAmmo` 的实际成功数，再只扣对应枪内数。部分失败保留剩余弹药，避免丢弹/凭空生成；正常情况与 Java 相同。部分返还先从弹匣扣，成功数超过弹匣数才清膛弹。无后台重试。
- Dummy 使用 Java 的 MaxDummyAmmo 截断；无 Max 时用 INT_MAX，int64 加法避免溢出。其截断语义不同于实体弹药严格守恒。损坏 INT_MAX 弹匣+膛弹的返回值同样有防溢出保护。
- 不实现 Alt+R、LocalPlayerUnload、卸弹网络包/声音通知/HUD、卸弹资格 UI、弹药盒、卸弹状态锁；本批次仅服务端脚本 API。`allow_ammo_unload`/`unload_ammo` 顶层入口留后续批次，不妨碍现有 reload 脚本按时间调用 API。

## 声音兼容

为尽可能少改旧调用方，`GunDisplay::sounds` 保留原 ResourceId 表，对象的 volume/pitch/range 放在同一 GunDisplay 的 `soundData` 表，仅对象项存在。字符串项**不消耗新随机数、不做新 clamp**，原调用 volume/pitch、并发分类、资源加载、缺失日志和临时声音管理保持不变。对象项保留自己的 ID，volume/pitch 未给时使用原 fallback。

Java 在包内 `tacz_sounds/<path>.ogg` 不存在时才查 Minecraft sound event。本次 Bedrock 只保留现有包内 Ogg 播放：`minecraft:` ID 可解析、保存且可查同 namespace 包内文件，但**没有 Java→Bedrock 原版事件映射**，缺少 Ogg 仍安全跳过。不将任意 `minecraft:` ID 视作 Bedrock 已存在声音。

## Constraint 数值差异与旧包

旋转输入以下用度表示；平移输入是 listener 的模型单位。表中为不混合时的系数，混合时在这些结果与旧系数间逐轴 max。

| 通道 / 输入 | 旧 1.1.8 / 0.4.32 | 1.2.0 / 0.4.33 |
|---|---:|---:|
| rotation -10° | 350 | 10 |
| rotation -30° | 330 | 30 |
| rotation -370° | 350 | 370 |
| rotation 0° / +10° / +370° | 0 / 10 / 370 | 0 / 10 / 370 |
| translation -0.25 | -4 | 4 |
| translation 0 / +0.25 | 0 / 4 | 0 / 4 |
| rotation -30° 与已有 20 混合 | max(330,20)=330 | max(30,20)=30 |
| translation -0.25 与已有 1 混合 | max(-4,1)=1 | max(4,1)=4 |

`FunctionalBones.cpp` 原 line 109 确为 constraint 系数的最终消费处；只改 compose 会在消费/过渡直接 pose 时再次折回角度，因此一并改为 abs(degrees)，平移最终消费也取 abs。其它非 constraint 骨骼、camera 旋转、scale 不变，`positiveDegrees` 工具仍保留供旧算法对照。

**有意兼容差异**：旧包包含负 constraint 输入（含插值产生负数）时也按 1.2.0 变化，以兼容 Blockbench 5，不按包版本切换。旧包不含负输入时结果不变；新增 synthetic 正/负对照和遍历实际 1.1.8 默认动画非负 constraint 样本的回归。CatmullRom 即使关键帧非负也可能下冲为负，实际取样为负时属于上述有意变化。

## 空 sound / particle keyframe：仅检查，不改实现

- Java 的实际修复位于 `api/client/animation/Animations.java:161-179`：非 null 且 keyframes 非空才组装声音/粒子通道，避免 first/last key 查询失败。serializer 本身并不普遍接受缺 effect 的 object（SoundEffectKeyframesSerializer:24、ParticleEffectKeyframesSerializer:44 仍用必需字段读取），不能把“空通道”扩大为“任意坏 keyframe 都可解析”。
- 我们 `src/pack/AnimationSounds.cpp:23-38` 已跳过非 object、无 effect、非字符串、空/无效 ID，并在声音列表空时不插入；`Animation.cpp:127-158` 不索引空声音列表，因此空 sound 不会加载失败。
- 粒子通道未消费，`Animation.cpp` 完全忽略 `particle_effects`，空粒子也不使解析失败；**不是已支持粒子播放**。
- 当前 duration 仍可能被空 sound 的合法时间键延长（`Animation.cpp:150-155`），这不是加载失败；本批次按“只报告”保留，新增测试明确这一现状。未发现空 sound/particle keyframe 导致的解析失败。

## 离线验证与产物

构建前复制已知有效 merge-build/.xmake 和 symbol_missing.exe，在独立 worktree 创建 `_reference` junction；Release server→client 构建，再按 client→server 分别 stage、最后回到 client 配置。测试直接运行 `build/windows/x64/release/tacz-tests.exe`，不使用会询问 y/n 的 xmake run。

完整测试结果为 **541 用例 / 1,374,952 断言，全部通过、无跳过**（基线 532 / 1,331,237，未减少）。包含真实 1.2 Lua + synthetic 服务端返还/客户端 no-op、参数/开膛/普通返还与故障保留、Dummy/MaxDummy、创造/infinite/fuel/Inventory、声音对象字段与随机边界、正负 constraint 和 1.1.8 实际默认动画非负取样回归。已有错误隔离测试会输出预期 sol2 异常日志，不是失败。离线测试不等于原生库存/掉落/音频的实机验证。

双端 Release 构建成功，symbol_missing 为 **server 0 / client 0**；最终配置 client。DLL SHA-256 随本任务最终报告列出；外部目录 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/compat-120-a-artifacts` 包含双端 DLL/PDB/platform manifest、tracked BP/RP、SHA256SUMS 和 evidence。没有新增 hook、RVA、按值占位类型或 LL 符号。

| staged DLL | SHA-256 |
|---|---|
| `client/tacz/tacz.dll` | `702f203a90f73d135a245cf18b11defca542f9a3b5143c123a3e70c638b28042` |
| `server/tacz/tacz.dll` | `da07dc62c8c2265b7a70ccc40eb37a193669278499c593ccbc7f763e2a37d677` |

## 实机验收清单（待用户验证）

- [ ] 旧默认 1.1.8 / 旧第三方包：AK47/M4A1 空仓与战术换弹、旧状态机 fallback、inspect/bolt/dry/fire-select 与旧字符串听感不变。
- [ ] 1.2 xmag 代表闭膛/手动枪与开膛枪：空仓 feeding 结算无缺 API，开膛无假膛弹/少一发。
- [ ] 在允许的测试包中启用 M870/M1897 可选卸弹参数；Taurus 943 到 unload_time 不报缺 API；一次换弹只结算一次，切枪/死亡/异步旧任务不返还到新枪。
- [ ] 服务端生存：barrel 单独、mag -1/0/正数、满库存掉落、多栈、不同 AmmoId/其它 NBT、自定义名；枪内+库存+地上物品总数守恒。卸弹后移动栈/拾取/再装填仍正常，stack-probe 无失衡。
- [ ] Dummy/MaxDummy、创造、infinite、fuel、Inventory；创造/infinite/fuel 不产生实体或虚拟返还，Inventory 返回 0。客户端本地调用不改变弹药。
- [ ] 对象声音：音量/音调覆盖，省略字段保持 fallback，随机范围内试听；射击/连发、reload、bolt、inspect、dry、fire-select 均进入消费；缺少 Ogg 的 minecraft event 安全跳过。
- [ ] 新旧 constraint 包正值表现不变，负值测试按表变化，ADS/过渡无 350° 放大；默认三个渲染后端回归。
- [ ] 空声音/粒子关键帧不阻止加载；忽略粒子不误称粒子已实现。

## 合并冲突范围

- `Shooter.cpp`：仅 include、`scriptApi` 内新增 unload 回调；没有修改 tickCharge/handleShoot/换弹打断路径。dummy reserve 仅由卸弹回调写入 context，避免把既有 extractAmmo 后的旧只读视图覆盖回去。
- `ClientShooter.cpp`：仅五处 sound::play→playGunSound 替换（基线 line 341 dry、372 shoot、520 burst、541 fire-select、562 charge-dry）；最后一处位于蓄力空击表现分支，但只换音效函数，没有修改 charge/frame 门禁或取消换弹逻辑。
- 其它功能改动：`ScriptApi.h`、`GunLogic.cpp` 注册；`GunDisplay.h`、`GunPackParser.cpp` 声音结构/解析；`GunSound.cpp` 对象播放；`Animation.cpp`、`FunctionalBones.cpp` constraint。
- 新增 `UnloadAmmo.h`、`Compat120Tests.cpp`、本文；版本与说明：xmake、tooth、BP/RP manifest、ItemTooltipTests、README、CHANGELOG、ROADMAP、VALIDATION 顶部当前版本。ROADMAP 阶段状态不变；默认包与 frozen 状态机资源未修改。
