# 用户提供的 cursor-diag-v1 实机摘要

来源：用户本轮消息，hi2 latest.log，2026-11-06 23:36–23:38；代理未重新读取该实例。本文件为用户证据摘要，不冒充原始日志。

- 用户反馈鼠标拿起的物品全部显示占位图，Shift 快捷移动图标正确。
- 控件链：selected_item_icon > default > inventory_selected_icon_button > root_screen_panel|root_panel > ...。
- branchCursor=true，ancestorCursor=true，held=true。
- visual=tacz:modern_kinetic_gun，id=855，aux=0；groupId=855，groupAux=0，groupNBT=true，groupIdentity=tacz:ak47。
- cursor=cursor_items[0]，selected=[-1]，equal=false，gate=false，resolved=false，indices 为空。
- controller cursor probe 非空，sourceId=855，有 NBT，identity=tacz:ak47；其它槽位 probe 的 visualMatch=false 对应其它槽位 visual，属正常现象。
- flying 行正确解析 identity/path。

结论：旧 selected-slot==cursor-slot 条件阻断持续 cursor 分支；0.4.28 删除此条件，增加 source 与 renderer/group 的 id+aux、完整 identity 双重核对。修复版尚待用户复测，不将诊断实测等同修复验收。
