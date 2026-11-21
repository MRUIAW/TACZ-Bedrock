# 第三人称持枪渲染 0.4.121

阶段 7 Phase 1。在第三人称世界通道中，从当前渲染的物品读取枪械状态。主手绘制静置姿态的 3D 枪械、配件和槽位转接件，副手隐藏 TACZ 枪械。其他通道和普通物品沿用原生渲染。`DataDrivenRenderer::$render` 探针已退出安装流程。

`transform.scale.thirdperson` 在定位和缩放时使用。`ground` 与 `fixed` 已解析，留给对应的渲染阶段。缺失或无效的缩放使用单位向量。`thirdPersonHandBasis()` 集中定义手部坐标对齐，当前以入口世界矩阵为手部基准，实际轴向和位置待实机核对。

## Hook 清单与升级核对表

| Hook ID | 源码文件 | 类和完整签名 | SDK/MC 版本 | 原声明 | 链接和安装 | CPU 阶段、线程和重入 | GPU | 所有权及恢复 | 后端验收 | 升级动作 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `ThirdPersonGunHook` | `src-client/client/render/GunRenderer.cpp` | `void ItemInHandRenderer::renderItem(BaseActorRenderContext&, Actor&, ItemStack const&, bool, ItemContextFlags, bool, bool)` | LL 26.60.7 / MC 1.26.60，`mc/client/renderer/game/ItemInHandRenderer.h:278-286` | `MCAPI`，`LL_TYPE_INSTANCE_HOOK`，Normal 优先级 | `symbol_missing.json` 的 `missing=0`、`weak=0`，日志 `[3p-gun] ItemInHandRenderer::renderItem hook=true` | 客户端持物渲染调用，每次使用当前物品和局部骨骼帧，调用 `origin` 前释放缓存锁 | 复用刚性网格和原生持物光照，透明枪械先绘制不透明组，配件使用 cutout | 资源按世界、客户端、GPU 服务、采样和资源包代次换代，作用域结束时恢复矩阵栈，disable 时解除 hook | 普通、Deferred、RTX 待实机验证 | 核对成员指针类型、通道位和入口手部矩阵 | 安装失败或资源不可用时沿用原生渲染，绘制失败按资源代次记录一次回退 |

| 升级检查 | 完成标准 |
| --- | --- |
| 签名和通道 | 成员指针 `static_assert` 通过，`WorldPass` 为第 1 位，`FirstPersonPass` 和 `UIPass` 分别为第 0、2 位 |
| 导出 | client 和 server 均为 `missing=0`、`weak=0`，hook 仅在 client 安装 |
| 安装和覆盖 | 安装日志为 `hook=true`，每个资源代次首次提交记录 `[3p-gun] first draw`，分别验证本机第三人称和远程角色 |
| 手部对齐 | 检查 `thirdperson_hand` 的位置、轴向和非等比缩放，同时记录 `json`、`matrixAsIs` 两个入口标志 |
| 外观和回归 | 验证主手枪、弹匣、机瞄、配件和转接件，检查副手隐藏、普通物品、第一人称、UI、切换后端及重进世界 |
