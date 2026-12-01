# 基岩版左上角 HUD 纸娃娃（Mini Paperdoll）手持 3D 物品深度裁切分析与修复方案

本文面向基岩版客户端渲染相关模组作者，说明左上角 HUD 纸娃娃在手持长枪械等突出 3D 模型时的近裁剪面截断原因，并给出基于 LeviLamina `26.60.9` 公开 `MCAPI` 符号的工程修复方案。

---

## 一、现象与复现

- **复现条件**：玩家在开启“隐藏纸娃娃 = 关”（即左上角显示 HUD Mini Paperdoll）时，手持较长的 3D 模型物品（例如 TACZ 长步枪/狙击枪，或部分向前突出的原版 3D 方块/物品）。
- **实际表现**：
  - 在**左上角 HUD 纸娃娃（`HudPlayerRenderer`）**中，物品前端（沿角色朝向屏幕前方伸出的部分）会被沿深度方向直接裁切截断，只剩靠近手部/身体的一截。
  - 在**背包界面纸娃娃（`LivePlayerRenderer`）**中，相同物品通常不会出现被截断的现象（或仅在极端旋转角度下轻微出现）。

---

## 二、根因精确定位

结合 `hi2` 实测矩阵日志与 UI 渲染管线投影数学，问题来自**UI 正交投影近裁剪面位置**与 **`HudPlayerRenderer` 各向同性缩放**的叠加：

### 1. 基岩版 UI 正交投影的安全深度区间仅在 $z \in [-1000, 0]$

实测 UI 阶段正交投影矩阵关键元素为：

$$\text{proj}[2][2] = -0.002000, \qquad \text{proj}[3][2] = -1.000000$$

因此视空间 $z$ 映射到 NDC 深度 $z_{\text{ndc}}$ 的关系为：

$$z_{\text{ndc}} = -0.002 \, z - 1.0$$

在标准化裁剪范围 $z_{\text{ndc}} \in [-1, 1]$（OpenGL / 统一线性裁剪映射区间，近裁剪面 $z_{\text{ndc}} = -1$）下反推视空间深度：

- 当 $z_{\text{ndc}} = -1$ 时，$z = 0$（**近裁剪面就在 `z = 0`**）；
- 当 $z_{\text{ndc}} = +1$ 时，$z = -1000$（远裁剪面在 `z = -1000`）。

也就是说，UI 阶段所有顶点必须落在 **$z \in [-1000, 0]$** 内；**只要顶点 $z > 0$（即 $z_{\text{ndc}} < -1$），就会立即被近裁剪面硬裁掉**。

### 2. `LivePlayerRenderer` vs `HudPlayerRenderer` 的 Z 轴缩放差异

- **背包纸娃娃 `LivePlayerRenderer`**：在 UI 渲染中会对玩家世界矩阵施加类似 `S(-30, 30, 1)` 的非均匀缩放——X/Y 放大到 UI 像素尺寸，而 **Z 轴缩放压扁为 `1`**，从而把整个角色和手持物的 Z 厚度压缩在很小的深度范围内，不容易捅穿 `z = 0`。
- **HUD 纸娃娃 `HudPlayerRenderer`**：对玩家施加的是**各向同性缩放 `S(-15, 15, 15)`**（TaCZ 实测世界矩阵基矢缩放 `basisScale = (14.062, 14.062, 14.062)`，对应 `15 * 0.9375`），且玩家根节点本身位于靠近 `z = 0` 的浅 UI 平面上。

### 3. 为什么长枪 / 3D 物品会被瞬间截断

当角色微微朝向屏幕前方（或手持模型沿模型前向突出 `1.0 ~ 2.0` 方块单位）时，Z 轴的 `15x` 各向同性放大把本来只有零点几到一点几格的前伸坐标直接乘以 **15**：

$$\Delta z_{\text{world}} \approx +15 \times \Delta z_{\text{model}} > 0$$

原本紧贴在 `z = 0` 附近的渲染基准点瞬间被推过 `z = 0` 进入 $z > 0$ 区域（$z_{\text{ndc}} < -1$），触发光栅化近裁剪截断——模型从某个截面开始“齐刷刷消失”。

---

## 三、可落地修复方案（LeviLamina 26.60.9 `MCAPI`）

核心思路：**在 HUD 纸娃娃渲染前，将 `worldMatrixStack` 沿 `-Z` 平移进 `[-1000, 0]` 安全深区（例如 `translate(0.0f, 0.0f, -200.0f)`）**，渲染完成后立即还原矩阵栈。

> 所有以下引用的声明均已在 LeviLamina `26.60.9` SDK 头文件中验证为 `MCAPI`（无需依赖 `MCNAPI` 或硬编码偏移/RVA）。

### 方案 A（推荐）：Hook `HudPlayerRenderer::$render`

`HudPlayerRenderer` 声明于 `mc/client/gui/controls/renderers/HudPlayerRenderer.h`，其虚函数 thunk `$render` 为 `MCAPI`（而 `LivePlayerRenderer::$render` 为 `MCNAPI`，因此直接 Hook `HudPlayerRenderer::$render` 最干净、零误伤）：

```cpp
// mc/client/gui/controls/renderers/HudPlayerRenderer.h
MCAPI void $render(::MinecraftUIRenderContext& renderContext, ::IClientInstance& client, ::UIControl& owner, int);
```

通过 `renderContext.mScreenContext`（`mc/client/renderer/screen/MinecraftUIRenderContext.h`）继承自 `mce::MeshContext`（`mc/deps/minecraft_renderer/renderer/MeshContext.h`）的 `camera`（`mc/deps/renderer/Camera.h`）拿到 `worldMatrixStack`（`mc/deps/renderer/MatrixStack.h`）：

```cpp
#include "ll/api/memory/Hook.h"
#include "mc/client/gui/controls/renderers/HudPlayerRenderer.h"
#include "mc/client/gui/screens/ScreenContext.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/math/Matrix.h"
#include "mc/deps/renderer/Camera.h"
#include "mc/deps/renderer/MatrixStack.h"

LL_TYPE_INSTANCE_HOOK(
    HudPaperdollDepthFixHook,
    ll::memory::HookPriority::Normal,
    HudPlayerRenderer,
    &HudPlayerRenderer::$render,
    void,
    ::MinecraftUIRenderContext& renderContext,
    ::IClientInstance&          client,
    ::UIControl&                owner,
    int                         pass
) {
    auto& worldStack = renderContext.mScreenContext.camera.worldMatrixStack;
    // push(false) 返回 RAII MatrixStackRef，析构时自动 pop，避免异常或提前返回污染后续 UI
    auto stackRef = worldStack.push(false);
    // getTop() 内部会置位 _isDirty = true 并返回栈顶 Matrix&
    worldStack.getTop().translate(0.0f, 0.0f, -200.0f);
    worldStack._isDirty = true;

    origin(renderContext, client, owner, pass);
}
```

#### 参数与安全边界说明

- **偏移量选择（`-200.0f`）**：UI 有效深度为 `[-1000, 0]`。取 `-200.0f` 后，即便人物叠加手臂/长枪前伸 `+45 ~ +80`（按 `15x` 放大约 `3 ~ 5` 个方块长度）仍远小于 `0`；同时后背/披风向 `-Z` 延伸也不会触及 `-1000` 远裁剪面，且与背景 UI 层的深度关系可控。
- **RAII 成对入栈/出栈**：必须使用 `MatrixStack::push(false)` 返回的 `MatrixStack::MatrixStackRef`（`MCAPI ~MatrixStackRef()`）自动弹出，禁止只改栈顶不 `push` 或手动 `pop` 漏掉异常路径，否则会把 `-200.0f` 偏移泄漏到后续 HUD 控件的 `worldMatrixStack`。
- **`_isDirty` 标记**：`MatrixStack::getTop()` 在头文件内联实现中已设置 `_isDirty = true`，显式确保 `_isDirty = true` 可避免渲染器复用缓存矩阵。

### 方案 B（备选）：Hook `DataDrivenRenderer::$render`

如果希望在更底层统一处理（或者需要在同一处接入自定义附件/模型状态），可 Hook `mc/client/renderer/actor/DataDrivenRenderer.h` 中的 `MCAPI` thunk：

```cpp
// mc/client/renderer/actor/DataDrivenRenderer.h
MCAPI void $render(::BaseActorRenderContext& renderContext, ::ActorRenderData& actorRenderData);
```

在该 Hook 中需严格过滤调用时机，避免影响世界内实体和背包纸娃娃：

1. 检查 `actorRenderData.mIsInUI`（`mc/client/renderer/actor/ActorRenderData.h`）为 `true`；
2. 通过 `actorRenderData.mVariables.getMolangVariable(...)`（`mc/util/MolangVariableMap.h`，`LL_PLAT_C` 下为 `MCAPI`）读取 `is_paperdoll` 等变量，或结合当前 `worldMatrixStack.top()` 矩阵特征（HUD 纸娃娃各向同性 `|S.z| ≈ |S.x|`，背包纸娃娃 `|S.z| ≈ 1`）区分 HUD 与背包纸娃娃；
3. 再对 `renderContext.mScreenContext.camera.worldMatrixStack` 执行同样的 `push(false)` + `translate(0.0f, 0.0f, -200.0f)`。

由于 `DataDrivenRenderer::$render` 在世界和各种 UI 中都会被高频调用，**一般优先推荐方案 A（直接 Hook `HudPlayerRenderer::$render`）**，作用域精确且无额外分支判断成本。

---

## 四、为什么不建议简单把 `S.z` 压成 `1`

一种看似直观的做法是模仿背包纸娃娃，把 `HudPlayerRenderer` 的世界矩阵 Z 轴缩放从 `15` 强行压成 `1`。**不推荐这样做**，原因如下：

1. **严重深度冲突（Z-fighting）**：将 Z 轴压缩 15 倍后，原本在 3D 枪械/高精度配件/人体重叠面之间仅有 `0.001 ~ 0.01` 方块间距的多层表面，在深度缓冲（Depth Buffer）中的精度会被等比压缩 15 倍，导致近距离多层几何体在呼吸晃动或转身时发生明显闪烁撕裂。
2. **平移 `-Z` 是零失真解法**：UI 正交投影下 X/Y 投影尺寸**完全不依赖 `z`**（只要求 $z \in [-1000, 0]$）。沿 `-Z` 平移 `-200.0f` **不会改变任何画面大小、位置或透视关系**，同时完整保留 `15x` 的 3D 深度缓冲分辨率，兼顾“零裁切”与“无 Z-fighting”。

---

## 五、LeviLamina `26.60.9` 关键符号清单（已核对头文件）

| 类 / 结构体 | 符号 / 成员 | 链接性 | 头文件 |
| --- | --- | --- | --- |
| `HudPlayerRenderer` | `$render(MinecraftUIRenderContext&, IClientInstance&, UIControl&, int)` | `MCAPI` | `mc/client/gui/controls/renderers/HudPlayerRenderer.h` |
| `LivePlayerRenderer` | `$render(MinecraftUIRenderContext&, IClientInstance&, UIControl&, int)` | `MCNAPI` | `mc/client/gui/controls/renderers/LivePlayerRenderer.h` |
| `DataDrivenRenderer` | `$render(BaseActorRenderContext&, ActorRenderData&)` | `MCAPI` | `mc/client/renderer/actor/DataDrivenRenderer.h` |
| `MinecraftUIRenderContext` | `mScreenContext` (`ScreenContext&`) | 字段 | `mc/client/renderer/screen/MinecraftUIRenderContext.h` |
| `BaseActorRenderContext` | `mScreenContext` (`ScreenContext&`) | 字段 | `mc/client/renderer/BaseActorRenderContext.h` |
| `mce::MeshContext` | `camera` (`mce::Camera&`) | 字段 | `mc/deps/minecraft_renderer/renderer/MeshContext.h` |
| `mce::Camera` | `worldMatrixStack` (`MatrixStack`) | 字段 | `mc/deps/renderer/Camera.h` |
| `MatrixStack` | `push(bool isSortOrigin)` / `getTop()` / `_isDirty` | `MCAPI` / 内联 | `mc/deps/renderer/MatrixStack.h` |
| `MatrixStack::MatrixStackRef` | `~MatrixStackRef()` / `$dtor()` | `MCAPI` | `mc/deps/renderer/MatrixStack.h` |
| `Matrix` | `translate(float x, float y, float z)` | `MCAPI` | `mc/deps/core/math/Matrix.h` |
| `ActorRenderData` | `mIsInUI` / `mVariables` (`MolangVariableMap&`) | 字段 | `mc/client/renderer/actor/ActorRenderData.h` |
| `MolangVariableMap` | `getMolangVariable(uint64, char const*) const` | `MCAPI` (`LL_PLAT_C`) | `mc/util/MolangVariableMap.h` |
