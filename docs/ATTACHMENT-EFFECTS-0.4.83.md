# 配件效果 0.4.83

基线：dev `6059b73`（0.4.82）。Java 参考为 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`，只读。本文路径行号为设计时基线；实现后的行号可能移动。阶段 1 先提交；阶段 2/3/4 分别提交实现和验证记录。

## 源码确定的规则

| 效果 | Java 源码与规则 | Bedrock 数据与接入点 | 权威边界 / 新 hook、符号、包 |
|---|---|---|---|
| 通用数值 | `resource/modifier/AttachmentPropertyManager.java:79`：`(base + Σaddend) * max(1 + Σpercent, 0) * Πmax(multiplier, 0)`；最后依配件顺序执行 function。`resource/pojo/data/attachment/Modifier.java:13` 默认 0/0/1 | `src/pack/GunPackParser.cpp:350` 已保留完整根 JSON；新增纯函数求值器，不能逐件对 base 连续乘百分比 | 纯函数无需新增；function 脚本不在静态求值范围，不声称支持 |
| 容量 | `util/AttachmentDataUtils.java:54`：等级 <=0 为 0，>3 截至 3，优先枪械 exclusive；`:79` 取枪械 `extended_mag_ammo_amount[level-1]`，不是加数，也不是通用 Modifier | `src/pack/GunData.h:144` 已解析数组；`src-server/server/Shooter.cpp:287,914` 脚本 getMaxAmmoCount / 满匣判定；`src-client/client/gameplay/ClientShooter.cpp:342` 预测；`src-client/client/animation/GunAnimation.cpp:154` 动画；`src-client/client/ui/GunHud.cpp:688,694` 仅弹药分母/颜色 | 服务端权威；客户端同 NBT 同算法。无需新增 |
| 装卸弹匣 | 实际类名是 `network/message/ClientMessageRefitGun.java:68`、`ClientMessageUnloadAttachment.java:60`，服务端执行后调用 dropAllAmmo；`api/item/gun/AbstractGunItem.java:189` 退整个弹匣，膛内弹保留；背包直读跳过；dummy 退到备弹，燃料清空不退；创造填新容量不退实物（Java 有 ammo<=0 提前返回及 dummy 分支优先；本版依用户决定创造一律填新容量） | `src/nbt/AttachmentItem.cpp:113` 槽位计划与事务；`src/nbt/AmmoItem.cpp:160` 既有退弹/落地能力；`src/gun/AttachmentCommand.h:33` 多格事务含回滚 | 服务端。已有写格与同步可复用，无需新包；背包不足复用既有 giveAmmo，见下文失败保留规则 |
| 瞄具倍率 | `api/item/nbt/GunItemDataAccessor.java:334` 优先安装瞄具，zoom[ZoomNumber % length]；缺省第一档；无瞄具使用 iron_zoom。`client/resource/index/ClientAttachmentIndex.java:130` zoom>=1 | `src-client/client/gameplay/ClientAim.cpp:344,388` 发布现有 Snapshot；`src/model/Aiming.cpp:174` 世界倍率 FOV 和现有灵敏度；`src-client/client/animation/GunAnimation.cpp:141` 相机动画缩放 | 客户端读手持栈，无需新增；本版固定第一档，不提供切换键 |
| 模型 FOV / views | `client/event/CameraSetupEvent.java:123`：模型 idle 用枪 model_fov；ADS 用配件 views_fov，回退配件 fov（index 构造），无配件回退枪 zoom_model_fov；`:99` 世界 FOV 用 magnificationToFov；`client/event/FirstPersonRenderGunEvent.java:170` views 为 1 起始视点索引 | `src-client/client/render/GunRenderer.cpp:1121` 已预留；`ClientAim.cpp:388` Snapshot 的 model FOV 接入现有插值。views 模型视点与 stencil 放大镜留后续，倍率/FOV 不依赖它 | 无需新 hook/包；不实现 stencil、倍率键、变体与 builtin scope |
| ADS 时间 | `resource/modifier/custom/AdsModifier.java:39`：ads Modifier，缺失用旧 ads_addend；初值 gun aim_time；`client/gameplay/LocalPlayerAim.java:106` 从缓存取修改后时间推进进度 | `ClientAim.cpp:344` 与 `src-server/server/Shooter.cpp:1190` 现有进度推进前取值；两端相同纯函数，保留 effectiveAdsTime 安全处理 | 无需新增；客户端预测，服务端进度权威 |
| 后坐力 | `resource/modifier/custom/RecoilModifier.java:46,83`：recoil.pitch/yaw Modifier；旧 recoil_modifier.pitch/yaw 是 percent；实际调用 `client/event/CameraSetupEvent.java:215` 对 ADS/趴下综合系数求值后传给随机曲线生成 | `src-client/client/gameplay/ClientRecoil.cpp:93` 系数计算后分轴求值，随后原随机曲线生成保持不变 | 客户端已有读取点；每次开火保存曲线，配件变化不改已有尾段；无需新 hook/包 |
| 散布 | `resource/modifier/custom/InaccuracyModifier.java:45`：inaccuracy 影响普通姿态，不影响 AIM/SNEAK；aim_inaccuracy、sneak_inaccuracy、lie_inaccuracy 各自覆盖；旧 inaccuracy_addend 作普通加数 | `src-server/server/Shooter.cpp:394` 在 `authInputInaccuracy` 现有姿态/开火模式计算边界求值；纯函数可先提供和测试 | 服务端权威；若边界不清晰则延期，不加新包 |
| 弹速/重量等 | `resource/modifier/custom/AmmoSpeedModifier.java:33` ammo_speed；`WeightModifier.java:38` weight_modifier，旧 weight 加数；其它 custom 各自读 damage、rpm、armor_ignore、effective_range 等 | 当前 GunData 已有初值，静态求值器支持通用三项；重量尚无统一移动语义，不冒充已接入；弹速在服务端弹道构造读取点可后续接入 | 无需新 hook 的纯函数可做；未接入项目逐项记录 |
| 消音与火焰 | `resource/modifier/custom/SilenceModifier.java:34,54`：silence.distance Modifier（旧 distance_addend），use_silence_sound 为 OR；`client/particle/MuzzleParticleManager.java:497,537` 从枪口配件及 exclusive 取消音布尔/flash_hider；display.show_muzzle 是原枪口模型可见性，不是火焰开关 | `src/model/MuzzleFlash.h` suppressedByAttachment 已预留；`src-client/client/render/GunRenderer.cpp:742` 触发前接入 Snapshot 中枪口效果。`src/model/AttachmentRenderState.h:7` 已处理 show_muzzle，不重复混淆 | 仅客户端视觉，无需新 hook/包；音效另列 |
| 消音音效 | `client/gameplay/LocalPlayerShoot.java:329` 第一人称 silence 分支；`item/ModernKineticGunScriptAPI.java:208` 第三人称 silence_3p | 已有声音并发分类识别 silence（`src/sound/SoundConcurrency.h:29`）；需进一步核实本地资源分发及远端事件，未确认前只记录 | 不新增音频路径、hook 或包；若发现必须新增，停止该效果待用户批准 |

## 实施边界与回归

服务端从实际选中物品 NBT 读取配件，拒绝错槽/空栈/未知 ID；客户端复用 0.4.80 的手持栈及已安装配件数据。exclusive 数据优先；只支持已安装配件，builtin 和变体留后续。无配件分支必须原值返回，原 ADS 曲线、FOV 平滑、火焰及声音保持 0.4.82。禁止新增 hook/RVA/LL 符号/网络包/修饰名；任何效果若需要这些资源，停止该效果并单列需求。

离线表驱动验证：容量等级、缺失数组、exclusive、装卸与创造/生存/dummy/燃料；三项求值顺序及负百分比/负乘数；瞄具默认档/FOV 回退；消音布尔与无配件逐点回归。沿用现有测试集合并运行双端构建及符号检查。

## 用户实机步骤（待实机）

1. `/tacz give gun tacz:ak47`，记录无配件装弹上限、HUD 分母、ADS 和火焰。
2. `/tacz give attachment tacz:extended_mag_1`，使用 `/tacz attach <背包格>`；创造弹匣应变新最大值且不退弹，卸下用 `/tacz detach EXTENDED_MAG`。生存应退整个弹匣并保留膛内弹，再装弹验证新上限。
3. `/tacz give attachment tacz:scope_acog_ta31`，装/卸后比较 ADS 世界视角和模型 FOV，退出重进再确认；本版仅第一档倍率，无倍率键和 stencil 镜内独立放大。
4. `/tacz give attachment tacz:muzzle_silencer_mirage`，装/卸后开火比较枪口火焰；普通/RTX/延迟三后端分别确认。1.2.0 默认包 Mirage 的 `flash_hider=0.13` 显式覆盖消音默认隐藏，应看到缩小的火焰；没有 flash_hider 的消音配件才完全隐藏。音效本版不改。
5. 无配件逐点回归；退弹时背包满、dummy、燃料/背包直读及多人库存同步单列测试。

## 进度与不确定之处

| 阶段 | 状态 | 证据 |
|---|---|---|
| 1 设计 | 源码核对完成 | 本提交；未做游戏实测 |
| 2 扩容 | 已实现，离线验证通过，待实机 | `src/gun/AttachmentEffects.h` 容量/装卸纯函数；`src/pack/AttachmentEffects.h` exclusive 优先；`GunItem.cpp` 同 NBT 求值；服务端脚本/装弹、客户端预测/动画及 HUD 分母；`AttachmentItem.cpp` 多格事务含退弹回滚 |
| 3 瞄具 | 已实现，离线验证通过，待实机 | `src/gun/AttachmentEffects.h` scopeView 固定第一档；`ClientAim.cpp` 同步世界倍率/灵敏度/模型 FOV Snapshot；`GunRenderer.cpp` 使用该模型 FOV；`GunAnimation.cpp` 相机动画缩放同倍率。未装瞄具原值返回 |
| 4 消音/静态属性 | 已实现，离线验证通过，待实机 | 消音/flash_hider 接入现有火焰开关及比例；ADS 时间双端；后坐力系数客户端；散布服务端在热修正前。三项求值和旧字段兼容、无配件逐点回归均有离线测试 |

所有 Java 行为结论均为源码确定；Bedrock 视觉、库存事务与跨帧同步效果仍待实机。stencil 镜内放大、内置/变体瞄具、倍率切换和 function 脚本不在本版范围。最终构建、用例数、符号和 SHA256 将在完成实现后补充。

阶段 2 最终边界：配件、枪弹药与背包可容纳的退弹槽位先复用 force-balance / tracked-slot 多格事务，任何写入失败都尝试完整回滚。超出背包空间的弹药暂保留在枪内，事务成功后调用既有 `giveAmmo` 落地路径，仅扣除已确认返还的数量（与既有卸弹保护相同）。若落地失败，提示并保留未返还弹药，不丢弹；这种失败情况下可能临时超容，需实机覆盖。dummy 返还遵循 MaxDummyAmmo 上限；燃料清空不返还；背包直读跳过；膛内弹 NBT 始终不动。创造优先填新容量，包含原弹匣为空的情况，遵循用户已决定语义。

阶段 4 延期项：silence 音效未接入，保持原声音；没有新增音频资源路径。重量、弹速以及 damage/rpm/armor 等仅通用纯函数可求值，未接入实际游戏消费点；movement/recoil_push 替换、function 脚本均不执行。带 function 的单项 Modifier 整体跳过，避免伪称 Java 脚本兼容。内置配件、变体与 exclusive-only 未注册 ID 留后续。以上均不需要本次新增 hook/包；未提出新 hook 请求。

换件后延期任务保护：枪栈保存本地 `TaczAttachmentRevision` IntTag，现有服务端持枪任务凭据额外比较该值和已安装 ID；现有 tick 观察变化后取消旧装弹/连发/蓄力/拉栓任务。同 ID 换同 ID 配件也更新 revision。使用既有物品 NBT 同步，不新增网络字段或包；无配件且从未换件的枪 revision 缺省为 0，保持原行为。

真实参考包源码值：`data/tacz/data/guns/ak47_data.json:11` 基础容量 30，`:13` 扩容数组 34/37/40；`assets/tacz/display/attachments/scope_acog_ta31_display.json` zoom[0]=2.5、fov=30；`data/tacz/data/attachments/muzzle_silencer_mirage_data.json` flash_hider=0.13。集成测试从只读参考包通过生产注册表解析这些值；用户实际枪包可覆盖，仍需实机确认。

## 静态数据求值范围

以下 Java 路径均相对 `resource/modifier/custom/`。通用纯函数不自动处理所有属性的初始化、取整和游戏消费语义。

| 根字段 | Java 定义位置 | 本版范围 |
|---|---|---|
| ads / ads_addend | `AdsModifier.java:39` | 双端 ADS 时间，现代对象优先 |
| recoil.pitch/yaw / recoil_modifier.pitch/yaw | `RecoilModifier.java:46`、`api/modifier/ParameterizedCache.java:46` | 分轴综合系数，旧值作 percent |
| inaccuracy / aim_inaccuracy / sneak_inaccuracy / lie_inaccuracy | `InaccuracyModifier.java:52` | 服务端姿态散布；普通字段仅 STAND/MOVE，后乘热修正 |
| weight_modifier / weight | `WeightModifier.java:38` | 纯函数与测试，未影响移动速度 |
| ammo_speed | `AmmoSpeedModifier.java:117` | 纯函数与测试，未接弹道 |
| damage / armor_ignore / head_shot / effective_range / knockback | `DamageModifier.java:153`、`ArmorIgnoreModifier.java:128`、`HeadShotModifier.java:128`、`EffectiveRangeModifier.java:120`、`KnockbackModifier.java:120` | 通用三项可以求值，未接伤害/弹道 |
| rpm / pierce | `RpmModifier.java:51,111`、`PierceModifier.java:46,96` | Java 最后 Math.round；本版不声称已实现该整数属性消费 |
| silence.distance / distance_addend / use_silence_sound | `SilenceModifier.java:34,54` | 火焰用枪口布尔，声音距离与音效分支未接 |
| explosion / ignite / movement_speed / recoil_push | `ExplosionModifier.java:97`、`IgniteModifier.java:77`、`ExtraMovementModifier.java:71`、`RecoilPushModifier.java:39,56` | 含布尔/结构/替换语义，不能当单个数字 Modifier；留后续 |

容错差异：空/坏倍率数组安全回退；无法有限求值时保留 base。容量数组值按 Java 原值替换，不私自限制为基础容量或正数。旧枪不带 `TaczAttachmentRevision` 时按 0；不存在任何配件时直接返回原数值。

该 Java 参考树没有名为 `getTotalAmmoCount` 的方法；`item/ModernKineticGunScriptAPI.java:538` getNeededAmmoAmount 与 `:558` getMaxAmmoCount 均取配件容量，`api/item/gun/AbstractGunItem.java:149` 满匣检查同样取配件容量。本项目 Lua getMaxAmmoCount、getNeededAmmoAmount 和装弹脚本统一消费 ScriptApi.maxAmmo，故修改现有字段即覆盖上限。

## 提交与改动清单

| 阶段 | 独立提交 |
|---|---|
| 1 中文设计 | `58a2a28` |
| 2 扩容容量/库存事务 | `e620c44` |
| 3 默认档瞄具 | `e4748c5` |
| 4 消音/ADS/后坐力/散布 | `fef2a9e` |
| 可选装填类型修复 | `4a5dc87` |
| 旧任务失效及 Java 边界 | `7d23700` |
| 真包与跨槽求值测试 | `85401e7` |
| 0.4.83 版本/文档 | `816cb40` |

| 文件 | 用途 |
|---|---|
| `src/gun/AttachmentEffects.h` | 容量、装卸规则、静态 Modifier、瞄具与火焰纯函数 |
| `src/pack/AttachmentEffects.h` | 注册表解析、exclusive 优先、多配件聚合 |
| `src/gun/AttachmentCommand.h` | 多格提交/回滚 |
| `src/gun/ShooterInaccuracy.h` | 热修正前静态散布接口 |
| `src/nbt/GunItem.h/.cpp` | 手持配件和 revision、容量/ADS 读取 |
| `src/nbt/AttachmentItem.cpp` | 装卸退弹/创造补满及批量事务、溢出落地 |
| `src-server/server/Shooter.cpp` | 装弹/脚本容量、权威 ADS/散布、旧任务失效 |
| `src-client/client/gameplay/ClientShooter.cpp` | 满匣预测 |
| `src-client/client/gameplay/ClientAim.h/.cpp` | 现有 Snapshot 中瞄具 FOV/倍率和配件、ADS 时间 |
| `src-client/client/gameplay/ClientRecoil.cpp` | 分轴静态后坐力系数 |
| `src-client/client/animation/GunAnimation.h/.cpp` | 动画容量/等级/相机倍率与火焰快照 |
| `src-client/client/render/GunRenderer.cpp` | 模型 FOV 和火焰抑制/比例 |
| `src-client/client/ui/GunHud.cpp` | 仅 draw 内容量分母/颜色，提示框代码未动 |
| `src/model/MuzzleFlash.h` | 原预留独立抑制开关参数 |
| `tests/AttachmentEffectsTests.cpp` | 新增离线表格、事务回滚、逐点与真包测试 |
| `tests/ItemTooltipTests.cpp` | 仅版本字符串/数组替换；26.60.7 断言保留 |
| `xmake.lua`、`tooth.json`、BP/RP `manifest.json` | 仅版本号 0.4.83 |
| `README.md`、`CHANGELOG.md`、`docs/ROADMAP.md` | 版本句、新增发布记录/阶段 7 备注（状态符号不变） |
| 本文、`docs/ATTACHMENT-INSTALL-0.4.77.md` | 设计/验证和旧限制说明更新 |

## 离线验证记录（2026-11-14）

- 工作树：`C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-attachment-effects`，分支 `feat-attachment-effects`，从 `6059b73` 快进开始。主树后续由其它会话继续推进，本分支未合并 dev。
- 最终测试：885 用例全部通过（基线 873，新增 12），16,620,292 断言全部通过，无失败/跳过。
- 测试 EXE：`build/windows/x64/release/tacz-tests.exe` 本地时间 16:13:57（UTC 08:13:57）；最后源码修改 `tests/AttachmentEffectsTests.cpp` 16:12:22（UTC 08:12:22），EXE 更新较晚。之后仅修改本文。
- 编码检查：28 个改动文件 UTF-8 无 BOM、bare LF=0，包含全部新文件；`git diff --check` 通过。
- `python scripts/check-packet-handlers.py`：25 packets，0 missing required receiving handlers，0 errors；没有新增包。新增代码不包含 hook/RVA/LL 符号声明。
- 构建/测试在独立 worktree 后台运行；构建前检查 xmake/tacz-tests 进程；只读复制 merge-build 的配置与 symbol_missing 工具，没有在 merge-build 内构建。
- 产物 stage：`C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-attachment-effects-artifacts`；未部署、未启停游戏/BDS、未 push。
- 最终 CLIENT CONFIGURE/BUILD、TESTS BUILD/RUN、SERVER CONFIGURE/BUILD、CLIENT RECONFIGURE 全部 exit 0；脚本最终 exit 0，已回 client 配置。
- 客户端 DLL：2026-11-14 16:13:44；服务端 DLL：16:19:36（本地时间），均晚于最终实现源码。

| 端 | symbol_missing | weak | DLL SHA256 |
|---|---:|---:|---|
| client | 0 | 0 | `5C4DD35565C94440857E9B4EA72A36CD1790DA646C6346BDAF48513108BA3A54` |
| server | 0 | 0 | `E09BE95195BBBDABFFF394EA2A1F25BE821550542D9D53CAC56E044BE0225A84` |

完整验证记录/包检查/构建日志、各端 `symbol_missing.json/.txt` 与 DLL/PDB、packs 均保存在上述 artifacts 目录。源码实现的提交为 `816cb40` 及其先前分阶段提交；最后的验证记录提交只改本文，不影响测试 EXE 时间戳有效性。
