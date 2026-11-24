# PaperDoll 挂背/腰间挂枪渲染 Hook 清单（0.4.155）

> 适用平台：Minecraft Bedrock `1.26.60.05` + LeviLamina `26.60.9`（Client）
> 关联文件：`src-client/client/render/GunRenderer.cpp`、`src/model/ThirdPersonTransform.h`、`tests/ThirdPersonGunTests.cpp`

## 一、目的与范围

在 `0.4.154` 实现纸娃娃（PaperDoll，`HudPlayerRenderer` 与 `LivePlayerRenderer`）主手 3D 持枪/配件/弹药渲染的基础上，本轮补充：

1. **纸娃娃挂背/腰间挂枪渲染**：同步绘制副手枪械（`offhand_show`）与快捷栏 `0..8` 槽位中非主手选中且配置了对应 `hotbar_show[slot]` 的枪械及其已安装配件、槽位转接件。
2. **修复 `0.4.154` `mIsOnScreen` 误判缺陷**：将 `drawWorldGun` 与 `drawThirdPersonItem` 中误把 `BaseActorRenderContext::mIsOnScreen`（构造默认 `true`，表示视锥内而非 UI 通道）当作 `uiPass` 的条件，更正为 `context.mScreenContext.isDrawingUI`。

`ThirdPersonGunHook` 已在 `paperDollPass && !renderingMainHand` 分支拦截副手枪械占位图，因此纸娃娃副手不会出现重复绘制。

---

## 二、已审批 SDK 声明（零 `MCNAPI`、零 RVA）

### 1. Hook 目标：`DataDrivenRenderer::$render`

来自 `mc/client/renderer/actor/DataDrivenRenderer.h:119`（LeviLamina `26.60.9`）：

```cpp
MCAPI void $render(::BaseActorRenderContext& renderContext, ::ActorRenderData& actorRenderData);

using DataDrivenRenderFn = void (DataDrivenRenderer::*)(BaseActorRenderContext&, ActorRenderData&);
static_assert(std::is_same_v<decltype(&DataDrivenRenderer::$render), DataDrivenRenderFn>);
```

Hook 定义：

- Hook 名称：`PaperDollSlungGunHook`
- 优先级：`ll::memory::HookPriority::Normal`（遵守 Arke 兼容约定，保留 Arke 的 `Highest`）
- 目标方法：`&DataDrivenRenderer::$render`

### 2. 辅助调用：`ActorRenderData::getDamageOrGlidingXYRotation`

来自 `mc/client/renderer/actor/ActorRenderData.h:76-77`（LeviLamina `26.60.9`）：

```cpp
MCAPI static ::std::optional<::std::pair<float, float>>
getDamageOrGlidingXYRotation(::Mob const& mob, float actorFrameAlpha, bool isFirstPersonPlayer);

using DamageOrGlidingXYFn = std::optional<std::pair<float, float>> (*)(Mob const&, float, bool);
static_assert(std::is_same_v<decltype(&ActorRenderData::getDamageOrGlidingXYRotation), DamageOrGlidingXYFn>);
```

### 3. 只读数据字段（`ll::TypedStorage` / 虚函数）

- `DataDrivenRenderer::mIsAttachable`（`DataDrivenRenderer.h:33`）
- `ActorRenderData::mActor`、`mItemStack`、`position`（`ActorRenderData.h:26-28`）
- `mce::MeshContext::isDrawingUI`（经 `ScreenContext` 继承，`MeshContext.h:41`）
- `Actor::mIsRenderingInUI`、`mPreviousRenderTransform`、`isPlayer()`、`isSneaking()`、`getInterpolatedBodyRot(float)`（`Actor.h:193,214,246,326,375`）

---

## 三、门控、坐标变换与三后端约束

### 1. 严格门控与重入保护

- 入口使用 `thread_local int paperDollSlungDepth = 0;` RAII 守卫递增/递减深度，记录调用前 `depth`。
- **始终无条件优先调用 `origin(renderContext, actorRenderData)`**，绝不跳过或修改原生玩家绘制。
- `origin` 返回后仅当以下条件全部满足且 `worldMatrixStack` 非空时才执行挂枪绘制：
  `!this->mIsAttachable && depth == 0 && actorRenderData.mItemStack == nullptr && actor && actor->isPlayer() && renderContext.mScreenContext.isDrawingUI && actor->mIsRenderingInUI && world != 0 && shooter::ownsClient(&renderContext.mClientInstance)`。

### 2. 纸娃娃玩家根矩阵与模型空间挂点

- `model::paperDollPlayerModelRoot(M_entry, actorRenderPos, bodyYawDeg, damageOrGlidingXYDeg)`：
  计算 `M_entry * T(actorRenderPos) * Ry(180 - bodyYawDeg) * [Rx(first) * (if second != 0: Ry(second))] * S(-1, -1, 1) * S(0.9375)`，并对所有非有限输入做 `finiteOrZero` 保护。
- **不施加 `T(0, -1.501, 0)`**：`DataDrivenRenderer::$render` 在 `isDrawingUI && Player` 分支会跳过 `-1.5078125` 抬升，避免纸娃娃挂枪整体向上错位 `1.5` 格。
- **不做基向量归一化**：完整保留 `LivePlayerRenderer` 的非均匀 `S(-30, 30, 1)` 与 `HudPlayerRenderer` 的 `S(-15, 15, 15)`，确保 X/Y 屏幕比例、Z 深度量级（`O(1)`）及手性符号（`det` 符号）与原生纸娃娃一致。
- `model::layerGunShowInModelSpace(sneaking, pos, rotate, scale)` 与世界空间 `offhandGunShowTransform` 共用同一份数学定义，站立与潜行均代数等价。

### 3. 材质、光照与 Arke 兼容

- 同步提交在原生 `DataDrivenRenderer::$render` 回调内，复用 `renderContext.mItemInHandRenderer` 的 `mMatAlphaBlock` / `mMatBlendBlock` UI 材质与 `model::setupHeldLighting`。
- 跳过激光束、第三人称抛壳与枪口火焰粒子；`worldMatrixStack` 推栈受 `try/catch` 成对弹栈保护。

---

## 四、自检日志、回退策略与生命周期

| 项目 | 行为 |
| --- | --- |
| 启动安装自检 | `enable()` 输出 `[3p-paperdoll-slung] DataDrivenRenderer::$render hook=true\|false`；安装失败时仅记录状态，不影响原生纸娃娃与世界渲染 |
| 首次绘制自检 | 每个资源代次（`resourceSerial`）首次成功绘制时输出 `[3p-paperdoll-slung] first draw kind=offhand\|hotbar slot={} gun={} sneaking={} basisScale=({:.3f},{:.3f},{:.3f}) prevDiff={:.4f}`，其中 `prevDiff` 将 `modelRoot` 与 `(*player.mPreviousRenderTransform.get()) * S(16)` 逐元素比对（无效或非有限时为 `-1.0000`） |
| 异常与资源回退 | `origin` 之后的绘制逻辑全程 `try/catch`，任何异常或资源缺失经 `paperDollSlungFallback` 每资源代次记录一次 `[3p-paperdoll-slung] render skipped: {}`，不影响已完成的原生纸娃娃绘制 |
| 卸载恢复 | `disable()` 中与 `enable()` 成对执行 `PaperDollSlungGunHook::unhook()` 并复位 `paperDollSlungHooked = false` |

---

## 五、版本升级核对表

| 核对项 | 完成标准 |
| --- | --- |
| SDK 签名与布局 | `DataDrivenRenderer::$render` 与 `ActorRenderData::getDamageOrGlidingXYRotation` 均为 `MCAPI`，两个 `static_assert` 全部通过；字段仅通过 `TypedStorage` 读取 |
| 双端符号校验 | Client Release 与 Server Release 全量构建通过，且 `symbol_missing.json` 均为 `missing=0, weak=0`（Server 不包含该客户端 Hook） |
| 单元测试 | `tacz-tests` 覆盖 `layerGunShowInModelSpace` 站立/潜行等价性、`HudPlayerRenderer`/`LivePlayerRenderer` 位置与 Z 深度与手性、`damageOrGlidingXYDeg` `Rx->Ry` 顺序、潜行下移与前倾及 `NaN`/`Inf` 防护 |
| 运行时日志 | 进服后确认 `[3p-paperdoll-slung] DataDrivenRenderer::$render hook=true`；装备副手/快捷栏挂枪打开背包与 HUD 纸娃娃确认 `[3p-paperdoll-slung] first draw ...` 且 `prevDiff` 接近 `0` |
| 三后端与回归 | 在 Normal / Deferred / RTX 下核对：纸娃娃主手/副手/快捷栏挂枪位置正确、无重影、潜行同步倾斜；世界第三人称恢复正常 PBR 材质、激光束、抛壳与枪口火焰 |
