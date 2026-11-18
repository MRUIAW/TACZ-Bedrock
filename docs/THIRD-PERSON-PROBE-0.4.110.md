# 第三人称持枪只读探针 0.4.110

目的:阶段 7"第三人称持枪、手持与掉落物外观"之前先取证。我们现在只接管第一人称(`ItemInHandRenderer::renderFirstPerson`)。第三人称和别的玩家的手持物经哪条渲染路径画、能否读到枪、手部骨骼矩阵怎么取,都还没有证据。本探针只回答前两个问题,不改任何画面。

## 行为

- hook 先调用原生 `origin(...)`,返回后只读 `ActorRenderData` 的 `mActor`、`mItemStack`、`mIsInUI`,以及 `BaseActorRenderContext::mClientInstance`。不画东西,不写任何原生字段,不保存 `Actor*`、`ItemStack*`,不在 `origin` 之前读写。
- 默认关闭。`/tacz3p probe 1` 开始统计,`/tacz3p probe 0` 停止并输出汇总,`/tacz3p status` 输出当前计数。未开启时 hook 只做一次原子计数(`entries`),用来证明入口被走到。
- 日志 `[3p-probe]`,最多每 2 秒一行且仅在有新调用时输出。字段:`entries`(hook 入口总数)、`calls`、`players`、`local/remote`、`localFirst/localThird`、`localThirdGun`、`remoteGun`、`withItemStack/itemGun/selectedGun`、`inUi`、`nested`、`otherThread`、`verdictLocal`、`verdictRemote`、`handBone=unread`。
- 观察失败(抛异常)时自动解除开启状态并记一行警告,不会每帧重复。

## 这次要回答

1. 第三人称下本机玩家、别的玩家是否经过 `DataDrivenRenderer::$render`(`localThird`、`remote`)。
2. `mActor`、`mItemStack` 能否读出玩家和 TACZ 枪(`selectedGun`、`itemGun`、`remoteGun`)。
3. 调用是否在同一线程(`otherThread`)、是否嵌套(`nested`)。
4. 不回答:手部骨骼世界矩阵怎么取。这需要另外的受支持入口,本次未读取(`handBone=unread`)。

## Hook 清单与升级核对表

| Hook ID | 源码文件 | 类+完整签名+重载选择 | SDK/MC版本 | 原声明 | 链接/安装结果 | CPU阶段/线程/重入 | GPU | 所有权及恢复 | 后端验收 | 升级动作 | 失败退路 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ThirdPersonActorProbe | `src-client/client/render/ThirdPersonProbe.cpp` | `void DataDrivenRenderer::$render(BaseActorRenderContext&, ActorRenderData&)`,`LL_TYPE_INSTANCE_HOOK(ThirdPersonActorProbe, ll::memory::HookPriority::Normal, DataDrivenRenderer, &DataDrivenRenderer::$render, void, BaseActorRenderContext& renderContext, ActorRenderData& actorRenderData)` | LL 26.60.7 / MC 1.26.60;`mc/client/renderer/actor/DataDrivenRenderer.h:119` | `virtual render` 的 `$render` thunk,头为 MCNAPI;仅 hook 取址,不直接调用 | 以 `symbol_missing`(missing=0/weak=0)和日志 `DataDrivenRenderer::$render hook=` 确认;入口次数以 `entries` 确认 | 渲染线程,每个绘制的角色一次;可重入(`depth` 计数),`origin` 返回后才观察;不持锁跨 `origin` | 无新增 pass/RT/材质,无绘制 | 不保存任何原生指针;disable 时成对 unhook,并先关闭开启状态 | 普通/Deferred/RTX 外观应与关闭探针时完全一致,待实机 | 升级时核对 `static_assert` 的成员指针类型、头文件、`symbol_missing`;不猜虚槽 | 安装失败只报告,探针命令报错,其余功能不受影响;`entries` 为零则停下调查,不扩大范围 |

| 升级检查 | 完成标准 |
| --- | --- |
| 类型/布局 | `static_assert(std::is_same_v<decltype(&DataDrivenRenderer::$render), void (DataDrivenRenderer::*)(BaseActorRenderContext&, ActorRenderData&)>)`;读取的 `ActorRenderData` 字段(`mActor`、`mItemStack`、`mIsInUI`)和 `BaseActorRenderContext::mClientInstance` 经 `TypedStorage` 访问 |
| 导出 | client 产品链接与 `symbol_missing` 均 missing=0/weak=0;server 不含该 hook |
| 安装与覆盖 | 日志 `[3p-probe] DataDrivenRenderer::$render hook=true`;开启后 `entries` 持续增长 |
| 视觉/性能 | 关闭探针时每次绘制只多一次原子加和一个 `thread_local` 计数;开启时每次绘制多一次读和一次加锁计数,仅用于诊断 |
| 回归 | 关闭探针时第一人称枪、第三人称原生外观、菜单/重进不变 |
