# 0.4.38 世界 FOV 只读诊断

基线 `dev@30891f650a84c6718be5fbcd89c06f2956e99afc`，2026-11-07。
背景与假说见 [ADS-ZOOM-DIAG](ADS-ZOOM-DIAG.md)、[ADS-PRESET-0.4.37](ADS-PRESET-0.4.37.md)。
本版仅增加默认关闭的观测：不改任何原生/目标/返回 FOV、平滑器、输入、移动速度、
模型投影或资源，不新增 hook、RVA、LL 符号及网络包。未部署或运行游戏。

## 怎么用

使用集成服务端的单人世界，持无配件 PKM，保持同一 FOV 设置、窗口尺寸和渲染后端。
沿用已有 `/tacz rdebug` 注册机制，新增独立开关：

```text
/tacz rdebug adsfov 1
/tacz rdebug adsfov 0
```

默认 0；重复执行 1 会重新武装计数、稳态及腰射基准，不触发 renderRevision 或网格重建。
需要 `/tacz` 的 GameDirectors 权限。该开关与 mesh/freeze/depth 无关，不必改变它们。
命令在 BDS 上只改变 BDS 自己的开关，无法远程启用客户端诊断；没有为此增加通信。

1. 启用后关闭聊天界面，机位可沿用 `(-74.5,-60,-49.4)` 朝北；不要移动、转向、射击、换弹或疾跑。
2. 腰射站定 3 秒，保存完整窗口截图。
3. 按住右键开镜站定 3 秒，再截图；松开后继续站定 3 秒，确认下一次腰射样本。
4. 关闭开关，保留客户端日志中 `[world-fov]`、`[world-projection]`、`[ads-fov-hip]`、
   `[ads-fov-steady]` 及既有 `[ads-fov]`。记录设置 FOV、窗口大小、后端及其它相机模组状态。

## 日志与限频

```text
[world-fov] state=hip|ads progress=... variable=true|false base=... returned=... screen=WxH aspect=... frame=... calls=... frames=... maxCallsPerFrame=... windowSeconds=... world=... gunId=...
[world-projection] source=renderEntityEffects-after-origin state=hip|ads progress=... frame=... valid=... p00=... p11=... p23=... p33=... vertical=... horizontal=... aspect=... base=... returned=... resultAgeMs=... resultValid=... cameraFov=... cameraAspect=... world=... gunId=...
[ads-fov-hip] base=... world=... gun=... gunValid=... progress=0 heldSeconds>0.5 gunId=...
[ads-fov-steady] base=... world=... target=... smoothed=... gun=... gunValid=... ironZoom=... hipWorld=... magnification=... ratioValid=... progress=1 heldSeconds>0.5 gunId=...
```

- `[world-fov]`：`base` 是 `origin(alpha,variable)`，`returned` 是本 hook 的原样返回值。
  variable 两个通道各最多每秒一行；首次累计满 1 秒才输出。`state=ads` 表示 aiming 或 progress>0。
  非 variable 调用仍原样透传，不能据此当成世界镜头；也不修改 lastBaseFov 等运行状态。
  screen 来自 SDK `GuiData::mScreenSizeData.clientScreenSize`，单位为客户端像素，非 UI 缩放尺寸；
  不是 GPU viewport 证明。不可用时 0x0/aspect=0。
- `frame` 是已有 `aim::frame` 回调的观测序号；`calls/frames/maxCallsPerFrame` 是该变量通道在
  `windowSeconds` 内调用总数/出现调用的不同序号数/单序号最大调用数，可算 `calls/frames`。
  它不是 GPU 帧号；窗口边界处同一帧的调用可能分属两个窗口，max 是窗口内计数。
- `[world-projection]` 世界 effects pass 每秒最多一行；`valid` 要求有限正 P00/P11、P33≈0、P23≠0。
  空栈会输出 valid=false/reason=empty-stack，不读取 top。非透视矩阵的角度不能当成有效 FOV。
  `base/returned` 是同身份最近一次 variable=true 结果，`resultAgeMs` 为年龄，≤500ms 才 resultValid。
  cameraFov/cameraAspect 是 SDK 相机元数据原值，cameraFov 单位未由该日志验证，不参与计算。
- 两个端点日志要求 progress **严格等于** 0/1 并连续观察 >0.5 秒；每次进入端点只打一行，
  离开端点、切枪/世界/资源/reset serial 或重新武装后重计时，观测间断 >0.5 秒也重新计时。
  world 是返回世界 FOV，gun 是手部绘制现有算法已经算出的实际模型 FOV（非重新推进平滑器）。
  无同身份且≤500ms的新模型读数时 gun=-1/gunValid=false，不能拿旧枪模型数值比较。
- `[ads-fov-steady]` 的 smoothed 是当前实际返回值，smooth=false 时仍沿用旧字段名。
  持续半秒仅是端点计时条件，不保证所有帧率/持续变化的 base 下数学上完全收敛；
  应同时看 3 秒内 `[world-fov]` 后续值是否稳定。原有首次 progress=1 的 `[ads-fov]` 完全保留。
- hip returned 通常等于 base；松镜后 progress=0 的平滑尾差可能暂时使两者不等，保持真实读数。
  该尾差不能靠诊断强行清零，否则会改变行为。`hipWorld` 取同身份最近一次稳定腰射返回值；
  ratioValid=false/-1 表示没有有效腰射基准。改变设置或窗口后应重新启用诊断并重新采集。

## 世界投影读取点与证据边界

**无需新增 hook，已能读取世界 pass 的当前 CPU 投影矩阵。**
现有 `src-client/client/render/BulletHoles.cpp` 中 typed `HoleEffects`：

```cpp
void LevelRendererPlayer::renderEntityEffects(BaseActorRenderContext& context)
```

该入口已有 `Effects` 成员指针签名 static_assert，hook 使用 SDK 的 `$renderEntityEffects`。
在现有 origin 后、ammo::draw 和弹孔 draw 前，且本世界/本客户端有效时调用只读 observer。
不依赖弹孔或弹药数量，不更改原有 origin/绘制顺序，不注册新 hook。
SDK 26.60.3 中 `BaseActorRenderContext.h` 的 `mScreenContext` 是 typed ScreenContext&，
`ScreenContext` 继承 MeshContext，camera 是既有世界 draw 使用的相机。
读取 `context.mScreenContext.camera.projectionMatrixStack->top()._m`；
`Camera.h` 已声明 projectionMatrixStack，`MatrixStack::top() const` 只返回 const back，
不调用会置 dirty 的 getTop、不 push/pop、不保留相机指针。
额外拒绝 isDrawingFirstPersonObjects=true 的调用，不将 GunRenderer 手部 pass 当作世界。

这证明日志来源是当前世界 effects pass 的投影栈，**尚不能证明它等于最终 GPU 提交/后处理投影**。
RenderDragon 可能已捕获矩阵；后续 pass、后处理或其它模组可能继续修改它。
需要日志与截图一起判断；不能仅凭 CPU 栈一致就声称排除了所有下游缩放。
本轮读取不缺 SDK 成员，无需候选 hook 或新增符号。实机后若此点不代表所需最终投影，
再单独提出精确入口并取得授权，不能在本版猜 RVA 或加 hook。

## 如何计算与区分原因

角度单位为度；以下 tan/atan 前须转弧度：

```text
V = degrees(2 * atan(1 / P11))
H = degrees(2 * atan(1 / P00))
aspect = P11 / P00
M_return = tan(radians(worldHip)/2) / tan(radians(worldAds)/2)
M_projection_vertical = tan(radians(Vhip)/2) / tan(radians(Vads)/2)
M_projection_horizontal = tan(radians(Hhip)/2) / tan(radians(Hads)/2)
M_pixels = screenshotAdsStripePeriod / screenshotHipStripePeriod
```

同窗口/相同轴下，日志 magnification 为 M_return。实际矩阵倍率也可用
`P11ads/P11hip`、`P00ads/P00hip` 交叉核对；像素尺寸变化时需乘对应 viewport 尺寸比。
相机位置/朝向、标记深度/宽高比变化会破坏简单对比。

先比较稳态 hip base 与 ads base，判断原生基准变化；再比较本端返回比值、投影比值与截图比值。
若 M_return≈1.50 而 M_projection≈1.80，说明该 effects pass 之前或此处的投影消费链还存在额外因子；
若两者≈1.50、截图≈1.80，应继续调查后续矩阵捕获/后处理/其它模组或截图条件。
轴名不同本身不增加标准透视的相对倍率，固定 aspect 时横纵倍率应一致。
Java 311→410≈1.32、Bedrock 310→559≈1.80 是背景像素测量线索，不是本版已经复现的结果。

## 离线验证

`tests/WorldFovDiagnosticsTests.cpp` 对生产诊断 helper 做 synthetic 测试：
GLM 独立透视矩阵与逆矩阵角点 oracle、双轴倍率、非法输入、双 variable 限频/调用计数、
连续端点计时/重入/间断/时钟回退。既有全部用例继续执行；构建、symbol_missing、
测试二进制/源码时间戳与制品 SHA256 见制品目录 evidence 和 SHA256SUMS。
本轮显式重编译并直接运行测试 EXE：**577 用例 / 13,612,204 断言全部通过，0 跳过**；
基线 573 / 13,611,857，新增 4 用例 / 347 断言。
离线测试不能代替上述游戏日志和截图采集。
