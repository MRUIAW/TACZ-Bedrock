# 26.60 光标图标诊断 v1（0.4.27，尚未修复）

日期：2026-11-06；基线 `925dcf1`。用户已部署 0.4.27 并通过玩家命中验收。本轮仅调查鼠标拿起枪/弹药后的占位图标，不将诊断构建标记为 0.4.28 修复。

## 已确认和未确认

- dev 的 cursor 分支使用 `_isCursorSelectedActive()`；LL v26.51.9 的 `src-client/mc/client/gui/screens/controllers/ContainerScreenController.h` 声明该函数，26.60.3 已删除。当前替代条件是 cursor 专用控件 + container controller + 本地玩家 cursor group 非空 + selected slot 等于静态 cursor slot。SDK 声明本身没有证明后两个条件等价于旧函数。
- 当前 resolution 的祖先遍历在最近有效 collection 处可提前停止；cursor 名称若出现在更外层，可能未识别。这是待验证的候选原因，不是已经观察到的实际失败。
- 原 ancestor 诊断每 screen/category 只采样最初三次，普通槽位可能提前消耗。原 resolve 日志还会跳过空 source，不能据此区分 group 空、selected 不等、没有进入分支、没有经过该 renderer。
- 只读用户指定的 hi2 `latest.log`，发现 `2026-11-06 18:19:49.158` 有 `[item-icons] flatPasses=true flying=true clone=true cursor=controller-slot`。该消息在 `enable()` 中输出，表示 hook 安装状态，不是 cursor 分支执行证据。没有修改实例或读取存档。
- 实际 cursor collection/control、具体失败谓词仍待实机；没有依据将其写死为 `cursor_items` 或 `flying_item`，也没有删除 selected-slot 条件。

## 诊断边界

只扩展现有 InventoryItemRenderer update/render 和 FlyingItemRenderer hook 的日志，不新增 hook、不改变七参数 flying detour 的既有 ABI。所有访问使用安装的 LL 26.60.3 声明；不传占位类型值，不用 RVA；`InventoryItemRenderer` 的次基类字段继续用 C++ 具名成员访问，由编译器调整指针。

`[cursor-diag-v1] slot` 记录 phase、screen、owner/renderer 数值、world、container/player、实际 resolution 的 branchCursor、独立完整祖先链识别 ancestorCursor、held、selected/cursor 的 collection/index、equal、gate、hidden、visual id/aux/NBT、cursor group id/aux/NBT/identity、resolved/ambiguous、chain 和各层 indices。`render-entry` 的 branchCursor 仅表示 owner 名直接匹配，resolved 表示当前绑定；实际 resolution 分支应看 `update` 或 `render`，其 ambiguous 才是 selection 的结果。

独立诊断祖先遍历仍限定 32 层、检测循环，只访问当前控件及父级，不搜索兄弟/hovered slot。`probe` 仅在 held 且静态 cursor slot 合法时读取 `_getVisualItemStack`，报告 empty/NBT/identity/visualMatch。probe 不调用绑定缓存、不替换 resolution 结果，即使成功也不会使图标开始绘制。`flying` 在资源/尺寸检查失败时也会报告，便于区分飞行动画和持续 cursor 控件。

配额按 world 分开记录 ordinary/held/cursor/flying/render-held/render-cursor/guard，分别最多 24/64/96/32/96/96/8 种状态；去重不包括坐标或帧号。仅保存字符串和值，不保留 native 指针所有权；世界释放/disable 清理，纹理重绑不会单独重置诊断配额。无世界或非本地 client 不读取 cursor 物品；现有 world/owner 校验、id+aux 匹配、歧义拒绝和原生 fallback 保持。

## 构建验证

server → client Release 均编译/链接成功，缺失符号均为 0；最终配置 client Release。新增 2 个纯逻辑配额/生命周期测试，全套 489 用例 / 1,330,066 断言通过，退出码 0。失败的 client 编译尝试原始日志另存 evidence，不冒充缺 API：typed-storage 的 bool 为标量别名，scene 为引用，已改为按实际声明访问。

核对基线确认 cursor 解析/选择代码及 hook 数量不变；CRLF。独立目录有 DLL/PDB/manifest、STATUS、SHA256SUMS，根目录 SHA256SUMS 也包含诊断目录。原 0.4.27 发布 payload 保留。

| 诊断 DLL | SHA256 |
| --- | --- |
| server | `F051A7AC406F9BA6950792C902009711067B23D916CE6FCFB75450666DF45D9E` |
| client | `A60BF212C4BC78760770E314608E29E242952D2224DE20BB7B5B76E6331A9958` |

## 用户实机步骤

产物独立放在 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/port-2660-artifacts/diagnostics/cursor-v1/`，避免把未修复的诊断 DLL 当成新的发布。该目录的 client/server manifest 仍为 0.4.27；日志中的 `[cursor-diag-v1] enabled ... diagnosticOnly=true` 用于确认诊断 DLL 已加载。本代理不部署或启停实例。

1. 由用户自行替换 hi2 的 `mods/tacz/` 下 client DLL/PDB，保留现有 0.4.27 BP/RP。BDS 可继续现有已验收的 0.4.27；server 诊断产物仅用于双端构建留证，不要求替换。
2. 自行启动/进入原来复现问题的世界或服务器，确认日志有 `[cursor-diag-v1] enabled`。先打开背包，空光标停留 2 秒。
3. 左键拿起一把枪，将光标移到背包空白处停留 2 秒，再移到另一把不同 GunId 的枪上停留 2 秒，放回空格。记录占位图是否持续，以及操作的大致时间。
4. 对一种弹药重复上一步；再右键拿起半组弹药、放下一个、放回。可再用两种同 native id/aux 但不同 AmmoId 的弹药交替，检查身份混淆。
5. 在普通箱子界面重复一次拿起枪/弹药；可 Shift 点击触发飞行动画，区分其与持续跟随鼠标的物品。关闭背包、退出世界回菜单，再进入并重复一次，确认配额与生命周期重新开始。
6. 返回本次 `latest.log` 中的 `[cursor-diag-v1]` 全部行，以及同一会话的 `[item-icons]` 启用/resolve/source/flying/失败行。日志可能轮转，请在下次启动前保留；请同时说明背包/箱子、鼠标左右键动作和图标是否恢复。

## 如何判读下一步

| 观测 | 能得出的结论 |
| --- | --- |
| update/render 的 branchCursor=true、held=true、equal=false，probe 非空且 identity/visualMatch 成功 | selected-slot 相等条件阻止了该次解析；再核对真实 cursor 控件和同 id/aux 身份后设计修复 |
| branchCursor=false、ancestorCursor=true | resolution 提前结束，未到达 cursor 专用祖先 |
| 画面拿起物品但 held=false | 当前 group 不能证明 cursor 活跃；结合控件/collection、probe 和 flying 定位来源 |
| gate=true 但 probe empty、无 identity 或 visualMatch=false | 继续区分 controller source 空/NBT 丢失/id+aux 不符，不能放宽匹配 |
| 有 update 无对应 render-entry，且 resolved=false | 可能仍走原生 batch；需结合已有 batch 日志，不能据此直接新增 hook |
| 只有 flying 行 | flying hook 确实进入，但还需对照操作时段，不能把短暂动画当成持续 cursor |
| 没有 cursor 控件/held/flying 证据 | 现有路径不足以确认来源；先检查启用标记和操作时段，必要时提出 typed API/MCNAPI 方案，按 VALIDATION 的真实链接与平台规则请求批准 |

仅 SDK 声明和当前旧日志不足以完成根因归属；本轮不声称修复成功。后续修复独立升 0.4.28，补充对应纯逻辑测试和双端构建/验收证据。
