# 原生提示框第二轮调查（0.4.88）

## 计划与停止条件

| 阶段 | 工作 | 验收/停止条件 |
| --- | --- | --- |
| 1 | 从当前 dev 7c4ef1e 建独立 worktree，先提交本计划 | 核对实际 worktree 路径 |
| 2 | 对照 SDK、参考项目、旧实现与实机计数 | 区分源码确定、实机事实与推断；不使用 IDA |
| 3 | 定位枪/弹药退自绘回归，限定新逻辑只针对配件 | 新入口无效时枪/弹药保持基线原生路径 |
| 4 | 核对获批 update hook 的实际安装/入口计数诊断 | 若需改挂同类其它入口，先记录精确声明并停下，不实施 |
| 5 | 根据调查结果决定是否交付最小诊断版本 | 只有证据支持才重做原生框；不得宣称原生排版已修复 |
| 6 | 若交付：统一 0.4.86 → 0.4.88 元数据、文档与独立双端构建验证 | 保存两端符号、测试、时间戳、哈希及包检查证据 |

## 约束

- 旧七个提交已被 dev revert，不合并旧分支；仅按证据选择性复用。
- 不写 RVA/手写修饰名、不直接调用 MCNAPI、不新增网络包、不操作 idalib。
- 不修改 SDK、参考源、枪包或存档；不部署、不启停游戏/BDS、不 push、不合并 dev。
- merge-build 只读；构建在本 worktree，后台等待已有 xmake/tacz-tests 结束。
- 用户实机事实：枪/配件/弹药全部退自绘，diag update=0；这尚不能单独证明 hook 函数体从未进入。

## 调查结论与本轮决策

| 结论 | 证据 | 等级 |
| --- | --- | --- |
| 三类物品全自绘的直接原因是上一轮扩大了配件缓存范围 | 旧 `00d4006:src/nbt/PackItem.cpp:183` 新增 else rememberStaticTooltip；旧 `GunHud.cpp` 的 rememberStaticTooltip 把枪/弹药登记成相同双态；matchedTooltip 后进入相同采用检查及自绘分支 | 源码确定，解释用户实机回归 |
| 旧 update=0 不能证明 hook 从未进入 | 旧 `00d4006:src-client/client/ui/GunHud.cpp:586–610`：enabled/world/ownsClient/nativeAllowed、snapshot、matchedTooltip、origin 全部通过之后才 tooltipTrace("update")；回退锁定后在最前方直接 origin，不再计数 | 源码确定；上轮将此计数当覆盖证明有误 |
| 必须重新测量真正入口次数 | 本轮 `PackTooltipUpdate` 第一条语句原子计数，早于任何物品判断、origin 或 mode；累计 calls 不因开启 diag 重置，windowCalls 使用窗口基线 | 源码确定，实际数值待实机 |
| hook 成功不等于控件走该地址 | LL `Hook.h:83–86,208–218` 对成员指针使用 toFuncPtr/resolveIdentifier 再 hookEx；返回码只说明安装结果，没有提供调用覆盖保证 | 源码确定 |
| 头文件没有支持“$thunk 一定被虚表绕过”的证据 | `HoverTextRenderer.h:34,57` 分别声明 virtual update 和非虚 $update；LL `Hook.h:183–190` 明确要求虚函数 hook 使用 $ 前缀。InventoryItemRenderer 同样声明 virtual update / $update，项目既有 PackSlotUpdate 用法完全相同 | 源码确定；不能反推 Hover 的运行时 vtable 地址等于或不等于该符号 |
| UI 存在多种回调，render 出现不能推出 update 每帧执行 | `UICustomRenderer.h:37,39,41,47` 分别为 update/frameUpdate/render/getNumRenderPasses；`MinecraftUICustomRenderer.h:24–32` 有 UI/MC frameUpdate/render 重载；`CustomRenderComponent.h:21,44` 持有 renderer 并声明 updateCustom；`UIControl.h:103–106` 持有 components/renderable/customFrameUpdate 列表 | 头文件确定；具体调用边与条件没有实现源码，仍未知 |
| Playback 先例搜索结果 | 本地 `_reference/Playback-26.50` 全文无 InventoryItemRenderer；仅 ClientTickHooks.cpp:162 使用 ClientInstance::$update，不是同一 UI 入口；其它参考中命中的是 SDK 声明 | 本地检索事实，不虚构先例 |

本轮决定只交付 **0.4.86 基线行为 + 可信入口诊断**，不恢复上一轮 NativeTooltip 状态机和三类缓存登记，不宣称原生配件框已修复。当前 dev 已整体撤回旧实现，因此 `src/nbt/PackItem.cpp:175` 仍只登记配件，枪/弹药继续走原有 render origin 与弹药小图路径。现有配件 native 尝试、自绘框、mode 和 Shift 文本保持基线。新增 update hook 只计数并转发 origin，不写 mContent、不清格式缓存、不改变返回值。

## 下一步判据与候选（本轮不改挂）

| 实机结果 | 能下的结论 | 下一步 |
| --- | --- | --- |
| update=false / code 非 0 | 安装失败；旧日志无警告不足以覆盖所有异常原因 | 检查 LL 安装返回码/版本/导出；原提示行为保持 |
| update=true，calls/windowCalls 增长 | $update 实际进入，排除“完全没挂到” | 对照 owner、slotUpdate 和 phase；下一轮再分析绑定覆写/排版时机，不马上改 hook |
| 启动 calls>0，悬停窗口 windowCalls=0 | 此窗口未进入，可能是缓存/可见性/场景差异 | 首次打开背包、移入新物品与静止 Shift 分别取样；不能断言引擎不用 update |
| 启动以来 calls 始终 0，slotUpdate 增长，render=hover_text 增长 | 观察到 Hover 的已安装入口无覆盖，而同签名槽位入口有覆盖 | 向 LL 核对符号地址、真实实现与虚表关联；才决定是否申请不同入口 |

| 候选精确声明 | 用途/当前证据 | 约束 |
| --- | --- | --- |
| `virtual bool HoverTextRenderer::update(IClientInstance&, UIControl&, UIScene const&)` | SDK HoverTextRenderer.h:34，运行时虚表真实目标尚未验证 | 直接取虚成员指针交 typed 宏会触发 LL virtualDetector；不猜槽号、不写表、不实施改挂 |
| `bool HoverTextRenderer::$update(IClientInstance&, UIControl&, UIScene const&)` | 当前已批准入口，SDK :57 仍 MCNAPI；上轮 client 链接通过，本轮仅观察 | 向 LL 申请确认导出与实际虚表实现是否一致，不能只把 MCNAPI 注释改名 |
| `void MinecraftUICustomRenderer::$frameUpdate(UIFrameUpdateContext&, UIControl&)` / `void MinecraftUICustomRenderer::$frameUpdate(MinecraftUIFrameUpdateContext&, UIControl&)` | SDK MinecraftUICustomRenderer.h:42,44；不同类、不同重载，只是候选线索 | 未获准新增，不实现；请求 LL 提供 HoverTextRenderer 排版/文本绑定的真实调用阶段 |
| `bool CustomRenderComponent::updateCustom(IClientInstance&, UIScene const&)` | SDK CustomRenderComponent.h:44，MCNAPI；可观察更上层 update 路由的申请线索 | 不同类、未获准，不取址/调用/新增 hook |
| `int UICustomRenderer::$getNumRenderPasses() const` | SDK UICustomRenderer.h:73，HoverTextRenderer 未声明自己的覆盖；不是排版证据 | 不同类且无法证明可触发排版，不新增 |

如果修正入口计数后仍为零，本轮到上述报告与诊断为止。任何改挂（含运行时虚表目标）都先给精确声明和证据，再由用户决定；不凭“virtual/$”命名自行假设地址关系。
