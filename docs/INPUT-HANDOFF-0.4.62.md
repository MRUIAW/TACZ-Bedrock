# 0.4.62 鼠标按住切枪交接

0.4.61 已保证空手按下、切枪后真正松开的事件可以到达原版，解决松开被吞造成的卡键。但 BDS 实测：空手按住右键操作活板门时切枪，仍会持续开关直到松手；左键挖掘中切枪仍继续挖掘且不开火。原因是原版已经收到按下并保留 hold 状态，而 TACZ 左键没有收到持枪按下，无法取得扳机。右键 hold 虽有预输入，仍未结束原版交互。

## 方案与 SDK 依据

| 方案 | 能处理的状态 | 取舍 |
| --- | --- | --- |
| 对已有 MouseDevice 补一次 DataUp | 经原版输入流水线清理按钮/后续交互，涵盖左右键 | 本次采用；原版消费队列时机与 BDS 效果待实机 |
| GameMode 停止动作、Player 停止使用 | 停止当前挖掘/建造/物品使用动作 | 不保证清掉上游按钮 hold，下一 tick 可能重新开始；不作为成功交接的替代 |

查阅 `_reference/LeviLamina-26.60.0/src-client/mc/deps/input/Mouse.h:14`：`Mouse::_instance()` 是 MCAPI，可取得现有全局鼠标实例。`MouseDevice.h:15–16` 是 `_x`/`_y`，`:29–30` 的 `feed` 是 MCAPI。已同时核实实际安装的 LL 26.60.3 include 中这些声明与行号一致。无需 ClientInstance→InputHandler 路径，无需新增 hook、RVA、LL 导出或网络包，也不缓存事件回调中的不存在的 this。

`MouseAction.h:10–11,17–18` 定义 Left=1、Right=2、Up=0、Down=1。LL 的 `ll/api/event/input/MouseInputEvent.cpp:40–59` 在 feed 内先发布可取消事件，再调用 origin。因此 frame 线程调用 `Mouse::_instance().feed(button, DataUp, 当前_x, 当前_y, 0, 0, true)` 时，使用 thread_local RAII 标志让自己的 MouseInputEvent 监听立即返回，原版得到 up，物理键/TACZ 状态不被误清。recursive_mutex 串行化本模块真实左右键回调与交接事务，同时允许同线程同步重入；不持有 shooter 的 serverStateMutex/stateLockMutex。

备选声明也已核实：`src/mc/world/gamemode/GameMode.h:135,143,167` 的虚函数 stopDestroyBlock、stopBuildBlock、releaseUsingItem；`:247,255` 的前两者 `$` 入口是 MCAPI，`$releaseUsingItem` 不可用；`src/mc/world/actor/player/Player.h:1021,1066` 的 releaseUsingItem/stopUsingItem 是 MCAPI。没有调用这些函数，因为它们的声明无法证明能复位 HID 按住，也不需要额外动作终止与 DataUp 双发。

## 交接规则

`src/gun/InputHandoff.h` 只有纯决策：物理仍按着、当前 press 未被 TACZ 吞、发生选到枪、gameplay、开关启用、非重入，才输出一次原版松开和 TACZ 接手。用实际主手 gun identity/slot 变化检测，包含枪包显示暂不可用的情况；随后仍由既有显示/拔枪/状态锁门禁决定何时开镜和开火。

MouseInputEvent 对空手放行的按下也记 physicalLeft/physicalRight；UI、焦点丢失、世界退出与生命周期切换清掉预输入，不从 OS 状态重新复活。清理物理状态时保留 swallowed 配对，真正松开仍服从 0.4.61 规则。

补发后右键设置 rightDown、swallowed 并加一次 togglePresses；toggle 点击保留到拔枪/收枪门禁允许 ADS，切空手/UI/重置时丢弃。左键设置 triggerDown、leftSwallowed，复用现有单发成功锁存、连发节奏和拔枪/蓄力限制。选枪重复帧、枪→空手→枪不重复补发或增加点击，直到真实松开清掉 press 配对。

`/taczinput handoff 1|0` 为客户端本地命令，默认 1，不持久化、不发网络包。0 不合成输入且不接手，回到 0.4.61 行为。推荐在新一轮鼠标按下前设开关；已经交接的按住不会被关闭开关反向还原成原版按住。

## 与 Java 1.2.0 的对应

以下路径相对 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`：

- `client/event/ClientPreventGunClick.java:21–41` 每次 InteractionKeyMappingTriggered 都检查**当前**主手，持枪即取消原版交互（交互键按住、展示框例外）。它不取消物理 mouse press，不重置 KeyMapping。
- `client/input/AimKey.java:39–45,56–78` 在 hold 模式每 tick 读取 AIM_KEY.isDown，因此空手按住再切枪可预瞄；toggle 模式只由实际 press 调用，`:71–72` 明确拒绝预输入。`GunInputHandler.java:59–67,79–91` 只在 GLFW_PRESS 调用按下动作，没有“切枪算一次点击”的逻辑。本次 toggle 接手点击是需求指定扩展，不能声称完全等同 Java。
- `client/input/ShootKey.java:40–78` 每 tick 对当前主手枪读取 SHOOT_KEY.isDown，空手按住再切枪会尝试开火；全自动持续、半自动成功后等待松开。`client/gameplay/LocalPlayerShoot.java:120–163,188–207` 仍检查切枪状态锁、同步拔枪冷却、换弹/拉栓/疾跑等，因此“随后开火”不绕过拔枪时间。
- 反向枪→空手：ClientPreventGunClick 的取消条件立即消失，原版 KeyMapping 的物理 down 没被吞，可在后续原版处理时恢复交互；ShootKey 的 IGun 分支不再执行，LocalPlayerShoot 返回 NOT_GUN；`LocalPlayerAim.java:54–61` 将瞄准进度归零（此分支并未显式清 clientIsAiming）。Java 没有“首按吞了就必须吞松开”的所有权配对。本移植按要求保留 0.4.61 的反向松开吞掉策略，**不**补发原版按下，故反向原版交互需松开重按；这是平台适配差异。
- `GunInputHandler.java:110–118` 明确清除松开的 TACZ KeyMapping；`mixin/client/MouseHandlerMixin.java` 的注入是瞄准灵敏度，不提供此交接。

## 风险与验证界限

纯函数测试左右键各覆盖空手→枪、枪→空手、已松开、重入、焦点丢失、UI、快速往返、关闭开关；静态检查确认游戏调用和监听 guard 顺序，不用单元测试调用游戏函数。双端构建和 symbol_missing 只能验证 ABI/链接，不能证明 Bedrock 原版何时消费 feed 的释放队列。

全局 Mouse 实例针对当前 Windows 键鼠，不宣称多鼠标/分屏、触控、手柄语义。feed 后最早下一个原版输入消费周期终止动作；这里未实机测量一帧内的可见时延。其它模组仍可能取消 synthetic up；本模块不会绕过其它监听器。当前线程门禁只串行本模块回调，未修改引擎线程调度。这些都需实机确认，不把编译通过写成已验收。

## BDS 实机步骤

1. 客户端执行 `/taczinput handoff 1`。空手按住右键指向活板门，中途滚轮/数字键选枪且不松手：原版停止重复开关，hold ADS 在拔枪门禁允许后进入瞄准；松手退出。toggle 配置也应进入瞄准，松手不退出，再点一次退出。
2. 空手按住左键挖较慢的方块，中途选已装弹枪：停止挖掘，拔枪完成后开火；AUTO 连发，SEMI 只成功打一发，松开重按可再打一发。测左右键同时按住。
3. 持枪按住左右键切空手，再松开：不恢复原版攻击/交互、不残留按住；重按后原版正常。再在同一按住内快速空手→枪→空手→枪，确认无重复 synthetic 松开/意外额外单发。
4. 按住切枪前松开、打开物品栏/聊天/暂停、Alt-Tab、退出重进：不从旧按住自动开镜/开火。UI/失焦后重按仍正常。重复测不同枪与拔枪冷却。
5. 松开所有按键后执行 `/taczinput handoff 0`，重复 1/2：回到 0.4.61，原版继续当前 hold 直到真实松开，松开后不再卡键。重新设 1，下一轮再次启用。

本轮不部署、不启动客户端/BDS；以上实机验收尚未执行。
