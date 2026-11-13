# 0.4.61：鼠标松开只在按下被吞时才吞

## 现象

空手右键点活板门的瞬间切到枪，之后持枪时活板门被一直自动开关。

## 根因

`ClientAim.cpp` 的 `mouse()` 在持枪时对右键松开一律吞掉。空手按下时没有吞，原版已收到“按下”；切枪后松开被吞，原版收不到“松开”，认为右键仍按着，于是重复使用。

左键在 `ClientShooter.cpp` 的 MouseInputEvent 监听里有同样结构：持枪时按下和松开都 `cancel()`。空手按下攻击或挖掘，切枪后松开被吞，原版会一直攻击或挖掘。所以左键一并修。

## 修复

`src/gun/InputSwallow.h` 提供纯函数 `swallowDecision(down, swallowPress, pressWasSwallowed)`：

- 按下：是否吞由当前条件（gameplay 且持枪）决定，并记录“这次按下是否被吞”。
- 松开：只在对应按下被吞时才吞，并清除记录。

右键的记录是原有的 `swallowed`，左键新增 `leftSwallowed`。其余逻辑不变：

- 右键：`togglePresses` 仍只在被吞的新按下上累加，`rightDown` 的计算不变。
- 左键：松开仍清 `triggerDown` 并置 `triggerReleased`；`triggerDown` 仍只在被吞的按下上置真。

## 与 Java 的对应

Java 在 `ClientPreventGunClick` 里取消的是 `InputEvent.InteractionKeyMappingTriggered`，即每次“触发一次交互”，不是按键的按下和松开。Bedrock 这里取消的是原始的鼠标按下/松开事件，所以需要自己保证两者配对。这是 Bedrock 事件模型带来的差异，不是对 Java 行为的移植。

## 实机步骤

1. 空手右键按住活板门或箱子，按住期间切到枪，再松开右键。松开后不应继续重复开关。
2. 持枪右键按住开镜，按住期间切到空手，再松开。不应卡在开镜，也不应让原版右键卡住。
3. 左键对称：空手按住左键攻击或挖掘方块，按住期间切到枪再松开，不应继续攻击或挖掘。
4. 回归：持枪时左键开火、连发、右键开镜（hold 与 toggle）都正常。
