# 0.4.35 — TACZ 1.2.0 换弹中断输入

基线 `dev` / `798e96d`（0.4.34）。所有实现与验证在 `compat-120-c` 工作树；Java 参考只读。未部署、启动游戏/BDS、push 或合并。

## 复现与已证实原因

用户实机：Taurus 943 装填中按开火不能取消，M1014 等非蓄力逐发枪正常；疾跑不能中断逐发装填。

**A 尚未证实全部实机原因。** 使用原样 1.2.0 `taurus943_gun_logic.lua` 和 JSON script_param，通过生产 GunLogic / sol2 VM 加上逐 API refresh/commit，基线已经能完整换弹，也能在 2100ms 装入两发后 interrupt、进入 EMPTY_RELOAD_FINISHING、750ms 后退出并保留两发。不是默认脚本缺 API。不能把 `lastShotSucceeded=true` 时不取消直接改掉：Java ShootKey.java:60 明确使成功的 SEMI 持续按住时 isCharge=false。

发现并修复输入适配器的可复现缺口：上一枪成功后，鼠标 up/down 若均发生在两个渲染帧之间，基线只保留最终 triggerDown=true，清成功标志的 `if (!triggerDown)` 永远看不到松开，后续充能/取消一直被旧成功标志拒绝。新增原子 release 标记，在帧内先消费并清成功锁存；既有 ChargeInputPacket 同样先转发 retained up、再转发当前 down，让服务端原有半自动锁存也看到松开。持续按住成功的 SEMI 仍不重新充能/射击。此事件修复也作用于非蓄力半自动的快速重按。

修复前失败用例 `Taurus semi reload interruption rearms when release and repress occur between frames`：cancelReload=false，期望 true；证据 `evidence/release-before-fix.log`。该用例通过生产输入决策函数建模回调与帧之间的边界，不是游戏实测。正常渲染帧间隔很短，因此仅凭此不能断言它解释了用户所有慢速重按场景；若慢速重按仍失败，需要用户日志定位同步状态、发包与实际加载枪包。

另外两个已验证差异：`Charge action matrix follows Java isCharge and semi success guard even with a synced grant` 在修复前有 8 个断言失败（成功 SEMI 的旧 ready 仍能驱动 attempt/cancel）；现按 Java isCharge 和成功保护检查，服务端 grant 规则未改。`Java infinite reload API bypasses reserve checks in actual Taurus script` 原来装入 0 发而非 8 发；补齐 Java 已有 isReloadingNeedConsumeAmmo 的 `!reload.infinite`，并用于 hasAmmoToConsume / inventory-feed consume bypass。后者与默认 Taurus（infinite=false）反馈无直接因果。证据 `evidence/before-fix.log`。

**B 根因已确认：只有疾跑屏蔽，没有取消输入接线。** 现有 `AimSprintInput` 在临时屏蔽前读取 MoveInputComponent::mRawInputState 的 SprintDown，withSprintMasked 结束后恢复原生锁存；AimSprintRaw 和包过滤操作的是其他消费者。新增 frame-only nativeSprintIntent 读取这份保留锁存、MoveInputComponent::Sprinting 与当前 player.isSprinting，覆盖键保持/原生切换锁存以及已在疾跑时换弹。客户端先合并服务端同步，取原始意图并发取消包/动画，再调用既有 aim::frame 屏蔽 processed sprint；与开火共用 reloadCancelTickGate。无需新 hook/RVA/LL 符号/网络包。

## Java 对照表

以下 Java 路径前缀为 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；P 为 `src/main/resources/assets/tacz/custom/tacz_default_gun/`。

| Java 文件:行 | 本项目文件 / 对应行为 |
| --- | --- |
| client/input/ShootKey.java:58–76 | src/gun/ChargeRules.h clientChargeActions；ClientShooter.cpp frame / MouseInputEvent 保留释放边；Java 本身按 tick 采样，本项目额外防止帧间事件丢失 |
| mixin/client/LocalPlayerMixin.java:35–42,162–175 | ClientShooter.cpp actions.cancelReload 在 shoot precheck 之前；未获 grant 的 isCharge 仍取消，成功 SEMI 持续按住除外 |
| mixin/client/LocalPlayerMixin.java:132–138 | src-client/client/gameplay/ClientAim.cpp nativeSprintIntent；ClientShooter.cpp 在 aim::frame 前调用 src/gun/Sprint.h clientSprintCancelsReload |
| 1.1.8 mixin/client/LocalPlayerMixin.java:117–123 | 同样先 cancelReload 后处理 sprint，确认不是 1.2 新行为 |
| client/gameplay/LocalPlayerReload.java:35–53,119–123 | isReloading + 主手枪/display 门；复用 CancelReloadPacket 和 anim::cancelReload，逐 tick 一次 |
| client/gameplay/LocalPlayerSprint.java:24–33；entity/shooter/LivingEntitySprint.java:16–24 | src/gun/Sprint.h blocksSprint；现有 ClientAim / server Shooter applySprintPolicy 不放宽 feeding 屏蔽，finishing 不屏蔽 |
| entity/shooter/LivingEntityReload.java:73–85,93–105,108–126 | src-server/server/Shooter.cpp handleReload / handleCancelReload / tickReload；保持原实现 |
| item/ModernKineticGunScriptAPI.java:336–340 | GunLogic.cpp getReloadTime；Shooter.cpp scriptApi 使用开始到当前的毫秒值；本项目保留非负 clamp / steady clock |
| item/ModernKineticGunScriptAPI.java:529–530 | ScriptApi.h isReloadingNeedConsumeAmmo；GunLogic.cpp 同名 live binding：needCheckAmmo && !infinite |
| item/ModernKineticGunScriptAPI.java:538–559,624–637,665–666 | ScriptApi.h getNeededAmmoAmount / getMaxAmmoCount / putAmmoInMagazine / getAmmoAmount 及其别名 getAmmoCountInMagazine；Taurus 无扩容配件，容量 8 |
| item/ModernKineticGunScriptAPI.java:577–615 | ScriptApi.h consumeAmmoFromPlayer / hasAmmoToConsume；Shooter.cpp reserve adapter（虚拟/库存供弹沿用），infinite 条件补齐 |
| item/ModernKineticGunScriptAPI.java:680–684 | ScriptApi.h / GunLogic.cpp unloadAmmo；现有 Shooter.cpp authoritative unload closure；客户端 no-op |
| item/ModernKineticGunScriptAPI.java:709–729 | GunLogic.cpp cacheScriptData / getCachedScriptData / getScriptParams：按 shooter 缓存 Lua 对象、按 gunId 缓存参数表 |
| P/data/tacz/scripts/taurus943_gun_logic.lua:25–57,73–174 | tests/Compat120Tests.cpp 真实脚本完整/中途/首 tick 前取消、重复收尾取消；NOT_RELOADING / EMPTY_RELOAD_FEEDING / EMPTY_RELOAD_FINISHING 均由生产 VM 注册 |

## 服务端时序核对

handleReload 在 mutex 内、startReload 前就设 reloadState/开始时间/枪槽标识，handleCancelReload 获取同一 mutex，因此没有“等第一 tick 才进入 reloading”的丢取消窗口。新增 `Taurus cancellation before first reload tick is accepted and finishes without loading` 验证相同顺序。Java 也在 startReload 前赋 data.reloadStateType，cancel 检查该字段；本项目 s.reloadState 与它等价，不把同步 reloadValue 当门。没有依据修改服务端门，也不跨换枪/后续 reload 排队旧取消。

可忽略窗口：客户端尚未收到开始同步时不发包；客户端收到旧 reloading 而服务端已结束时取消被忽略；换枪/死亡清状态后忽略；script start 拒绝后忽略。持续 fire isCharge / sprint 意图会在同步开始后下一可用 tick 再尝试。全部保持 Java 的同步状态门；未用 BDS 实测网络排序，不能证明跨连接所有时序。

## 合并位置

| 现有文件 | 修改位置 |
| --- | --- |
| src-client/client/gameplay/ClientShooter.cpp:81,423,499–510,542–550,755 | 输入原子变量与 world reset；frame 的 applyServerData/aim::frame 顺序、疾跑取消、release 消费与 chargeInput 发送；MouseInputEvent up 分支 |
| src-client/client/gameplay/ClientAim.cpp:227 / .h:26 | 新增 frame-thread nativeSprintIntent 读取；既有 hook 定义、签名、安装数量不改 |
| src/gun/ChargeRules.h:17–38 | clientShotSucceededAfterInput、clientChargeActions；ChargeState 服务端授权实现未改 |
| src/gun/Sprint.h:7,46–52 | 新增 clientSprintCancelsReload 与 ClientTickGate include；blocksSprint 原规则保留 |
| src/lua/ScriptApi.h:152–160 | isReloadingNeedConsumeAmmo、hasAmmoToConsume、consumeAmmoFromPlayer infinite 条件 |
| src/lua/GunLogic.cpp:228 | 已有 isReloadingNeedConsumeAmmo 的 binding 改接 live 方法 |
| tests/ChargeRulesTests.cpp / Compat120Tests.cpp / SprintTests.cpp | 文件前部新增输入矩阵、release 与真实脚本/疾跑回归 |
| xmake.lua / tooth.json / README.md | 当前版本字符串 0.4.35 |
| packs/behavior_packs/tacz_bp/manifest.json / packs/resource_packs/tacz_rp/manifest.json | header、modules、BP dependency 版本 |
| tests/ItemTooltipTests.cpp | 版本用例标题和版本断言 |
| CHANGELOG.md / docs/ROADMAP.md | 顶部 0.4.35、横幅与版本表首行；阶段状态不改 |

新文件为本文档；src-server/server/Shooter.cpp 未修改。参考 fixture SHA256：taurus943_gun_logic.lua `14C39A8FAA17B84A21F9AF82BF7C7974396E68752572CB598963A679B5EC614C`，taurus943_data.json `406A9C2399A702144D67CBDB2286989E878379215BF5CF8ECF3659114DAED2A9`。

## 取舍与验证边界

纯规则覆盖非枪/非换弹/菜单/不可用生命、全部 feeding/finishing 状态、站立换弹后按疾跑、原来疾跑后开始换弹的下一 tick、火键与疾跑共用逐 tick 门。实际 M1014 脚本经生产 VM 被取消并完成；同一 data 去掉 script 后默认 magazine interrupt 是空操作，仍完整补满，不强行停止。Taurus 测试验证逐发 consume/put、卸弹一次、总弹数守恒和重复 finishing 取消不延长收尾。

输入来自已有 26.60.3 SDK component，未新增 hook、RVA、LL 符号或网络包。采样点是既有帧线程，而非 Java aiStep 中每一次 setSprinting 调用；未证明 Bedrock 控制器/触屏/双击前进在每种模式下都把持续意图存于 SprintDown，需实测；不引入自制键位或强制 sprint 资格。shootSprintIntent 是“持枪按住开火应停止疾跑”的现有信号，不能代表玩家想疾跑，本批未把它误用为 sprint 输入。

新增 release 标记沿 world reset 清除；组件仅在有效 world/client/player 的 frame 读取；无新异步 entity 指针。保留已验收的蓄力/过热/爆炸/拉栓/背包供弹服务端授权及结算。Java API 另有扩容和原生 capability 行为；既有未实现附件能力没有在本批补齐。

## 构建、测试与产物

server → client Release 均构建成功，symbol_missing 两端均为 0；随后先保存 client/bin/tacz，再重建并保存 server/bin/tacz，最终配置恢复 client / windows / x64 / release。每端 artifact 的 tacz 下含 DLL、PDB 和 version=0.4.35 / platform 对应的 manifest；packs 单独保存。完整日志及 SHA256SUMS 位于 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\compat-120-c-artifacts`。仅 stage，不部署。

显式 `xmake build -y tacz-tests` 后直接运行 `build/windows/x64/release/tacz-tests.exe`，最终 **556 用例 / 1,375,368 断言**，0 failed / 0 skipped；相对基线 546 / 1,375,068 增加 10 用例 / 300 断言。测试 EXE `2026-11-07T09:12:58.9614095Z` 晚于最后源码修改 `2026-11-07T09:09:22.7242141Z`（证据 test-timestamps.json，使用 UTC 消除本机时区差异）。tests.log 为最终全量结果，new-test-cases.log 确认实际 EXE 包含新增用例。预期错误输入测试输出 sol2 异常文本，最终无失败；构建有原有 Hook 宏 unused-variable / u8path 等警告。

| DLL | SHA256 |
| --- | --- |
| client/tacz/tacz.dll | `6187126E3CD33FD2D9DD3C69ED599408A40B7F77F9EC065E4783E329AC95A90A` |
| server/tacz/tacz.dll | `4AFFDDA6EFCD8E82206F367D163F1F46D408017F15B4EB77B0C11FC25A277ABC` |

所有修改文件及新增本文档统一 CRLF、UTF-8 无 BOM。修改的 ClientAim/ClientShooter hook 数仍为 7 / 2，与基线相同；服务端文件无改动。主树 git status 保持干净。

## 实机验收清单（未执行）

- [ ] Taurus 943 空仓/部分弹药装填中，正常松开再按住开火取消；再测快速 up/down、从未成功射击的新枪、上一枪成功后、成功 SEMI 保持原按键（此项按 Java 不应重射）。已装入弹保留，收尾结束后一枪，不循环开火。
- [ ] M1014 站立/行走装填后按疾跑取消；保持疾跑输入，装填开始后立即中断并恢复疾跑。
- [ ] 疾跑中按换弹：短暂退出疾跑并开始装填，同步开始后下一 tick 请求取消、收尾并继续疾跑；hold/toggle/双击前进分别验证。
- [ ] Rhino 357 短按/蓄满/半自动按住/ADS、Taurus 500、M1014 开火打断回归；不允许未获服务端 grant 射击。
- [ ] 默认无脚本 magazine 枪疾跑时换弹保持原脚本空操作，不被强制打断；finishing 阶段可疾跑，重复取消不延长收尾。
- [ ] 过热、背包直接供弹、爆炸、拉栓快速回归；世界退出/重进/换维度/死亡与菜单不遗留输入。
- [ ] 若 Taurus 慢速重按仍失败，保留当次客户端/服务端 reload、shoot refused、脚本 warning 与枪包加载信息；默认 Lua 与取消函数本身已由测试排除，仍需确认实机路径。
