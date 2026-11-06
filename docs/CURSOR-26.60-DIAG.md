# 26.60 光标图标：诊断结论与 0.4.28 修复

日期：2026-11-06。诊断提交 `8cc1a5d`（0.4.27）已由用户在 hi2 实机运行；用户提供 `latest.log` 23:36–23:38 的结果。**根因已确认：拿起物品时 selected slot 为 [-1]，旧 selected/cursor 相等门禁始终失败。0.4.28 已按此修复，修复版画面仍待用户复测。** 本轮采用用户提供的日志摘录，没有重新访问游戏实例或存档。

## 实机证据

- 鼠标图标控件链为 `selected_item_icon > default > inventory_selected_icon_button > root_screen_panel|root_panel > ...`，branchCursor/ancestorCursor/held 均为 true。
- renderer visual 为 `tacz:modern_kinetic_gun`，id=855、aux=0；cursor group 同为 855/0，有 NBT，identity=`tacz:ak47`。
- cursor slot 为 `cursor_items[0]`，selected 为 `[-1]`，因此 equal=false、gate=false、resolved=false，indices 为空。cursor 控件已经识别，祖先提前停止不是这次实机的失败原因。
- controller 的 `_getVisualItemStack(mCursorSlotData())` 非空，id=855，有 NBT，identity=`tacz:ak47`。其它槽位 probe 的 visualMatch=false 是源与那个槽位的 visual 不同，不能算 cursor source 失败。
- 用户反馈所有鼠标拿起的物品都显示占位图，而 Shift 快捷移动贴图正常；flying 日志正确解析 identity/path。持续 cursor 与 Shift flying 是不同路径。

## 0.4.28 的解析规则

不再读取 `mSelectedSlotData` 作 cursor 活跃判断；只在 cursor 专用控件/祖先识别成功的分支解析：

1. 保留 enabled、非零 world token 和本地 client owner 校验；要求 container controller 和本地玩家。
2. 本地 `mCursorSelectedItemGroup.mItemTemplate` 非空；通过 SDK 的静态 `mCursorSlotData()` 取 slot，验证 collection/index，再读取 `_getVisualItemStack`，要求 source 非空。
3. source id+aux 同时等于 renderer visual 和 cursor group 的 id+aux。
4. source 与 group 都必须有完整 `ItemIdentity`（kind + ResourceId），且相等。采用 source identity；冲突、缺 identity 或任何不匹配直接拒绝，不借 group/renderer NBT 或普通槽位回退。
5. 继续经过 `SlotIdentitySelection::offer` 与原 world/owner/visual binding；普通槽位的歧义拒绝、最近 collection、clone owner 重解析和世界/disable 清理保持。

helper `pack::cursorIconIdentity` 只处理值与 optional，selected slot 不在它的输入中。四个新增 synthetic 用例覆盖 selected=[-1]、枪/弹药成功、非 cursor/control/controller、group/source 为空、分别与 visual/group 的 id/aux 不一致、不同 ResourceId/kind 和缺 NBT identity。既有 world/owner/ambiguity 测试继续回归；纯逻辑测试不能替代原生 UI 实机验收。

## 日志与边界

删除 `[cursor-diag-v1]` 的 slot/probe/flying/guard、重复祖先遍历，以及逐槽位 ancestor/index/resolve 诊断。cursor 专用解析最多保留一种 `[item-icons] cursor resolve ... identity=...|rejected` 消息，每世界最多 16 种去重状态；不会在普通槽位探测 cursor。世界释放/disable 清理配额，纹理重绑不重置配额。

enable 标记改为 `cursor=controller-group-match`。它只表示安装/策略；实际解析看 cursor resolve，画面效果看用户复测。原有 flying rendered、绘制/资源失败日志保持。不新增 hook，不改变七参数 flying detour ABI；继续使用完整 SDK 类型与 C++ 次基类成员访问，无 RVA 或 placeholder-by-value。

## 构建与产物

0.4.28 server→client Release 均编译/链接成功，缺失符号 0/0；493 用例 / 1,330,084 断言通过，build/run 退出 0。主 staging 在 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/port-2660-artifacts/` 的 `client/tacz/`、`server/tacz/`、`packs/`；双端版本与 BP/RP 均同步，UUID 不变。构建、测试、DLL 哈希见 [PORT-26.60](PORT-26.60.md) 和 `evidence/26.60.3-cursor-fix/`。最终配置 client Release。本代理未部署或启停游戏/BDS。

历史 0.4.27 主 payload 保存在 `evidence/history-0.4.27-player-hit/`；诊断版 `diagnostics/cursor-v1/` 原样保留，仅作证据，不能当 0.4.28 修复版。诊断版当时 server→client Release 缺失 0/0，489 用例 / 1,330,066 断言通过；server DLL SHA256 `F051A7AC406F9BA6950792C902009711067B23D916CE6FCFB75450666DF45D9E`，client `A60BF212C4BC78760770E314608E29E242952D2224DE20BB7B5B76E6331A9958`。

## 修复版用户复测

使用 0.4.28 主目录对应平台的 DLL/PDB/manifest 与 packs 后，检查 enable 中 `cursor=controller-group-match`，不应再有 cursor-diag-v1。背包与普通箱子中依次左键拿起枪/弹药、右键半组/放下一个、在空白和另一种物品上悬停、交替同 native id/aux 但不同 GunId/AmmoId 的物品；检查图标身份正确，无邻槽串图。继续回归 Shift flying、空 cursor、关闭容器、退出世界回菜单再进入。修复版尚未实机验收；若失败，返回 `[item-icons] cursor resolve` 与绘制失败行及操作结果。
