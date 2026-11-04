# 蹲下腰射斜握 0.4.21

独立动画修复，待主代理审阅、部署及用户实机验收。0.4.20 经典皮肤仍未绑定、未验收；粒子生产接入及 AWP 首段问题保持此前状态。曳光弹排期改为 0.4.22+。

## Java 来源与缺口

- `_reference/TACZ/src/main/java/com/tacz/guns/client/animation/statemachine/GunAnimationStateContext.java:315` 明确将 `shouldSlide()` 定义为“斜握枪械”：`isCrouching() && gunData.canSlide()`。`GunData.java:38` 的 `can_slide` 默认 true。
- 默认状态机 `resources/tacz/default_state_machine.lua:512` 在 shouldSlide、主轨道停止且非 isAiming 时进入 `slide`，之后循环 `slide_idle`；站起、瞄准意图或主轨道动作开始时切到 `slide_back`。这里的 slide 是斜握，不是滑铲。ADS 无需等进度达到 1 才退出。
- `resources/tacz/rifle_default.animation.json:1518` 和 `:1667` 含实际 root 倾斜关键帧。角度属于动画资源，手枪/default/custom 可以不同；不在 C++ 固定角度。`src/pack/GunAnimations.cpp` 已将缺少的动画从 use_default_animation 合并，枪包已有名字优先。
- 原移植虽解析 `can_slide`、向 Lua 暴露 `isCrouching`，但 `AnimationStateMachine.cpp` 把 shouldSlide 固定返回 false，导致依赖它的默认/第三方状态无法进入。

## 实现与边界

`AnimationContext.canSlide` 默认 true。`GunAnimation.cpp::refresh()` 每次从该 Session 的枪数据赋值，`shouldSlide()` 只计算 crouching AND canSlide；ADS 和主轨道规则留在原 Lua，允许自定义脚本自行决定是否调用该接口。直接调用 isCrouching 的脚本仍保持原语义。

`reveal()` 先销毁旧 Session，再创建新 context/controller；收枪期间 refresh 使用旧枪会话，put_away 输入及 exit 继续原 Lua 的 slide_back/controller 过渡。不会从新枪选中物品猜旧枪的 canSlide，也不缓存跨枪的斜握状态。无新 hook、枪 ID 特判或枪包修改。

站立/蹲伏散布与斜握是两条独立链。`Shooter.cpp::prepareRound` 已传 isSneaking，`ShootRules.h::inaccuracyType` 已按 aim > sneak > move > stand 选择；本版不修改散布，蹲伏散布仍待实机单独验证，不能据动画出现宣称更准已验收。

## 离线验证

新增真实默认枪包与默认/AK47 状态机集成测试：站立与 can_slide=false 不进入；蹲伏进入 slide/slide_idle 并产生 root 旋转；站起恢复；ADS 意图在进度 .1 时退出；换弹退出并在完成后恢复；put_away/exit 保留收枪过渡，新禁用枪 context/controller 不继承姿态。现有自定义脚本 API 测试覆盖 isCrouching/shouldSlide 及默认值，现有散布测试保留 aim/sneak 优先级与 3.5 样例。

双端 Windows x64 Release 已构建成功（server 先构建并暂存，client 为最终配置及 bin 产物）。生成的两端模组 manifest 均为 0.4.21，platform 分别为 server/client；BP/RP header、module、dependency 版本同步。根 manifest 保留 xmake modpacker 的版本占位符，release workflow 无固定版本号。

产物独立暂存于 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/crouch-slide-0.4.21-artifacts/{server,client}/`，各含 tacz DLL/PDB/manifest 与 packs。DLL SHA256：

| 变体 | SHA256 |
| --- | --- |
| server | `C84D3089FDF3863D29F25EE832DAC270C50FD35B78B9992AF1C7D0EC3113BCBF` |
| client | `CAE117903BF69C57AAB2D0706B8DFB082E0E024941147CBE56101043D282BF04` |

验证命令：`xmake f -a x64 -m release -p windows --target_type=server -y`、`xmake build -y tacz`；暂存 server 后改为 `--target_type=client` 并构建 tacz，最终 `xmake run tacz-tests`。全量 **445 用例、1,245,835 断言全部通过，零失败、零跳过**。首次全量仅旧版本一致性用例仍预期 0.4.20 的 3 个断言失败，同步该测试至 0.4.21 后重跑全部通过。错误分支测试中的 sol2 异常输出属于预期覆盖。

离线换枪隔离验证使用与 reveal 对应的新上下文/控制器，未启动 Minecraft，原生客户端 Session 交接仍待实机验收。构建已有 `_AutoHookCount`、u8path 弃用及飞行图标函数转换警告，本改动未新增 hook。`git diff --check` 通过，修改文件保持 CRLF。离线通过不等于已部署或实机验收。

## 实机清单

1. AK47 站立腰射 → 蹲下腰射 → 站起，确认斜握进入、保持、回正与射击/命中/音效正常。
2. 蹲下时按 ADS 再松开，换弹后继续蹲伏，确认瞄准/换弹回正，结束后恢复包内斜握。
3. 蹲伏切 AK47 → M249（can_slide=false）→ AK47，再切普通物品，确认禁用枪与普通物品无旧斜握残留；重进世界一次。
4. 普通/deferred/RTX 分别快速检查；若用户对比的是第三方动作，记录枪包版本及枪 ID 后按其脚本验收，不能将某包的战术姿态当作所有 Java 枪的规则。
