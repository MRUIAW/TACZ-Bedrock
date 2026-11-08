# 主动卸弹：服务端同槽同 ID 枪实例观察设计

## 结论与批准边界

- **【设计建议】推荐先做方案 A 的链接探针和默认关闭的只读 invwatch 诊断；验证通过后采用“库存 listener + 服务端槽位代际 + 生命/维度/世界 scope”，暂不写实例 NBT。** 这是最小侵入路径，而不是本次宣布 Alt+R 可以上线。若等值替换不通知、通知晚于可执行动作、或销毁安全无法证明，继续关闭主动入口；A+B 也不能自动补足这道门槛。依据：`docs/UNLOAD-ACTIVE-0.4.42.md:8–37`、`docs/DESIGN-1.2.0-STAGE4-REMAINING.md:94–102`。
- **【SDK 声明】A 在接口/导出声明层面可行：listener 可以自行继承，不需要原生 listener 构造函数或 vftable 导出。** 接口只有纯虚 `containerContentChanged(int)` 和 inline default 虚析构；注册/退订是 Container 普通虚调用，对应 thunk 亦为 MCAPI。没有发现必须新增的 hook/RVA/LL 符号；这不等于已真实编译链接。见 A.1、E。
- **【待实机】剩余核心风险是“所有替换是否及时通知”，不是“SDK 有没有 listener 类型”。** 尤其同数量/同 NBT 的等值替换、force balance、swap/clear/load、重入、线程、容器销毁和模组自行写回。头文件没有 setter 函数体，不能写成一定触发。
- **【设计建议】方案 B 单用不够；复制 NBT 会复制实例 ID。** 即使随机数没有碰撞，原品不在观察范围时用其复制品替换，也会通过 ID 比较。listener 完整覆盖成立时不用 B；覆盖不成立时 B 仅缩小部分不同 ID 替换盲区，不能批准上线。
- **【设计建议】待用户批准事项：** (1) E 的不运行最小探针，分别链接 client/server；(2) 单独诊断 patch（以当前 0.4.43 为基线时可候选 0.4.44，实际号码由主会话按 dev 进度决定，不占号）；(3) 用户自己在隔离新测试世界执行 D 的矩阵；(4) 诊断通过后另批主动入口实现。NBT、新 hook、符号申请和部署均不随上述建议自动获批。

### 固定证据、符号和限制

**【源码确定】** 本次基线 `dev@5e5c5ee2e603bf8f5497f5d00b45df34bd58dbd8`（0.4.43）；Java 只读目录 `_reference/TACZ-1.2.0`。本提交只新增本文，不修改运行代码、版本、ROADMAP/CHANGELOG，不构建探针，不运行/启停游戏或 BDS，不部署、不访问 hi3/用户存档、不 push/合并 dev、不复制官方资源。

**【源码确定】** 分支 `design-unload-identity` 从该 dev 创建；Windows worktree 使用任务指定的 Windows 用户目录下绝对路径（见交接报告），已用 `git worktree list --porcelain` 核对原始路径，不以工具显示时的路径替换文本代替核对，未落在 F: 盘的 home 目录。本次仅此 worktree 新增文档。

下文 `S/` 表示已安装 SDK include 根：`%LOCALAPPDATA%/.xmake/packages/l/levilamina/26.60.3/e3a0a9d742d44b83830e98abef0229d6/include/`；`J/` 表示 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；`L/` 表示只读 `_reference/LeviLamina-26.60.0/`。L 是 26.60.0 参考，不冒充已安装 26.60.3 的函数体或运行证据。

证据等级统一为：**源码确定**＝实际项目/Java/参考源中可见的代码；**SDK 声明**＝当前 SDK 类型/布局/API 标注，未证明函数体和实际链接；**设计建议**＝拟议算法/工程策略；**待实机**＝需运行时或后续真实探针取证（注明属于链接而非游戏测试时，不混为已测）。负向搜索只限定本次扫描的目录，不证明平台不存在其它能力。

**【源码确定】** Java `J/entity/shooter/LivingEntityUnload.java:24–41` 在门禁后比较 `stack != data.currentGunItem.get()`，是对象引用同一性，不是 NBT 相等。当前 Bedrock `src-server/server/Shooter.cpp:192–197,347–380` 与 `src/gun/DrawRules.h:35–39` 只比较 generation/slot/gunId；same-slot same-ID 不递增 generation。C++ 槽内对象地址可能被复用，本模组写回又会构造 stack 副本，不能直接移植 Java 的地址比较。

## A. 库存变化监听

### A.1 注册、继承、链接可行性

| 结论（等级） | 精确证据与含义 |
|---|---|
| 【SDK 声明】listener 是可自行实现的纯虚接口 | `S/mc/world/ContainerContentChangeListener.h:5–13`：`virtual void containerContentChanged(int slot)=0; virtual ~ContainerContentChangeListener()=default;`。无成员、无显式构造函数、无 MCAPI/MCNAPI 成员、无 `$vftable`。隐式默认构造/inline 析构和派生类虚表由本模组编译器生成；没有未实现的基类虚函数需要链接。 |
| 【SDK 声明】不是继承 Container/Inventory | `S/mc/world/Container.h:102–108,204–208,356–360` 的 Container 构造、析构和 MCNAPI `$vftable` 不属于 listener 基类，观察已有容器不需要构造/继承它们。不能把 Container 的未导出 vtable 误报成 listener 依赖。 |
| 【SDK 声明】注册/移除可普通虚调用 | `Container.h:118–120`：`virtual void addContentChangeListener(ContainerContentChangeListener*); virtual void removeContentChangeListener(ContainerContentChangeListener*);`；其 `$` thunk 在 `:277–279` 都为 **MCAPI**。通过已有 `Container&`/`Inventory&` 普通虚调用，不取 thunk 地址、不装 hook、不手造 vtable。即使编译器生成直接 thunk 引用，标注也不是 MCNAPI；最终以实际链接为准。 |
| 【SDK 声明】Inventory 是 Container | `S/mc/world/actor/player/Inventory.h:13–33` → `S/mc/world/inventory/FillingContainer.h:17,32–70` → Container。`Player.h:306` 提供 LLNDAPI `Inventory& getInventory() const`，项目现已使用。 |
| 【SDK 声明】PlayerInventory 不是容器本体 | `S/mc/world/actor/player/PlayerInventory.h:17–36`：它本身继承两个 listener，持有 `unique_ptr<Inventory>`。注册目标是 `player.getInventory()`，不是 `PlayerInventory*`。`Player.h:362` 和上述头 `:24` 都是 unique_ptr，生命周期不能凭名字假定永久。 |
| 【SDK 声明】offhand/armor 可用同一接口单独观察 | `S/mc/entity/components/ActorEquipmentComponent.h:10–16` 有 `unique_ptr<SimpleContainer> mHand/mArmor`；`S/mc/world/SimpleContainer.h:14–43` 继承 Container，并覆盖 setItem。每个现存非空容器各一个带 owner/container-kind 上下文的 listener；回调本身不带容器。`Shooter.cpp:724–730` 已使用同一组件访问 offhand 并走玩家虚 setter，证明项目已有 typed 获取路径，不证明监听语义。 |
| 【源码确定】未找到项目直接派生 mc 类的现成先例 | 扫描 `src/`、`src-client/`、`src-server/`、`tests/` 的继承声明，现有 `src/net/GunPackets.h:17–126`、`Shooter.cpp:905–1029` 是派生 **LL** PacketBase/PacketHandlerBase；`src/pack/GunPackLoader.cpp:22` 是项目 PackSource。不能将其说成“已有 mc 接口链接验收”。SDK 自己的 PlayerInventory/SparseContainer 继承只是结构旁证。 |

**【SDK 声明】** `S/mc/_HeaderOutputPredefine.h:13–17`：MCAPI 是导入，MCFOLD 也是 MCAPI（折叠函数），MCNAPI 是带“不可用”警告的 MCAPI。区分普通虚函数声明、导出 thunk、MCNAPI 直调，不把 MCNAPI 的声明存在当成功链接证据。A 的基类不存在可列为缺失的 ctor/dtor/vftable 符号，不能预填申请。

**【设计建议】** 主手卸弹的最小生产观察对象是玩家自己的 Inventory；hand/armor 先做诊断，扩展覆盖时可观察但不应每次 armor/弹药槽变化都作废当前主手 scope。若只注册主库存，也必须在枪进入主手槽时捕获该槽替换，不把 offhand 的相同 slot 编号混进主库存。

### A.2 回调到底能证明什么

| 问题 | 当前结论（等级） |
|---|---|
| 参数 | **【SDK 声明】** 只有 `int slot`，没有旧值、新值、container、事务 ID、来源、线程或 replacement 标志（`ContainerContentChangeListener.h:9`）。需每容器 listener 自持绑定上下文；旧值仅可从自己的历史副本获知，不可伪称回调传来 old stack。 |
| 通知入口 | **【SDK 声明】** `Container.h:90–94` 有 raw listener 指针集合、removed publisher、transaction-context stack；`:180,329` 有虚 `setContainerChanged(int)`/MCAPI thunk。表明存在通知机制，不证明每个 setter 都调用它或它怎样遍历。 |
| 同 ID/同数量/不同 NBT 的 setItem | **【待实机】** Inventory 覆盖普通与 force-balanced setter（`Inventory.h:31–33,63–65`），SimpleContainer 覆盖 setItem（`SimpleContainer.h:27,57`）；没有函数体，不知道是否先 equals/是否批处理/是否只通知网络变化。项目 NBT 写回走 setter，是强测试入口但不是必触发证明。 |
| 完全相同 NBT 的两把互换 | **【待实机】** 合理假设 setter 即通知，但也可能原生在赋值前或发通知前消除等值操作；事务也可能根本不提交等值动作。不能写“很可能所以通过”。若引擎真正视为 no-op（未替换任何状态/网络身份），应与“实际发生了实例替换但无通知”分开取证；诊断看不到二者的区别时仍不解除门槛。 |
| clear/swap/load/force-balance | **【SDK 声明 / 待实机】** `FillingContainer.h:34–54` 单列 remove/swap/clear/load/set，不保证它们都经 Inventory::setItem。需每条实际用户路径观察，单测 setter 不足。 |
| 赋值前还是赋值后、同步还是延后 | **【待实机】** 无函数体可定论。回调立即读容器也未必已得到新值。只要授权路径开始前 revision 已变，且消费/commit 前再验，可安全保守拒绝；若通知可能晚于执行就不够。 |
| 主线程 | **【待实机】** container raw unordered_set 以及 `Container.h:48–50` removed publisher 的 `SingleThreaded` 是单线程使用旁证，不是 content listener 的线程保证。记录线程 ID 与当前 ServerLevelTickEvent 的线程对比；不能用“库存一般在主线程”作契约。 |
| 多 listener 的顺序/重入 | **【SDK 声明 / 待实机】** 集合类型是 unordered_set，不能依赖自己的回调先于原生/其它模组。若其它 listener 在我们的回调前重入动作，不能凭最终 revision 正常证明安全；需动作阶段串行化和日志顺序。 |

**【设计建议】** 首版无 NBT 的可行性判据不是“看到过一个日志”，而是所有受支持替换路径都有及时通知，重复/批量通知只造成额外作废；在任何无法归属的通知、未知 slot（含负值或全量通知惯例）、线程不符、容器变化或日志丢失时 fail closed。NBT 内容/hash 仅辅助诊断，不能把“hash 相同”作为忽略通知的条件。

### A.3 生命周期、悬空指针与锁

- **【SDK 声明】** Container 仅持有 `ContainerContentChangeListener*`（`Container.h:90`），没有 RAII 退订 token。接口析构没有 container 参数/“即将销毁”回调。`containerClosed(Actor&)` 是另一个 UI close 接口（`ContainerCloseListener.h:10–16`），不是销毁通知，不可替代退订。
- **【待实机】** 死亡/重生/维度变化是否重建 Player、PlayerInventory、Inventory 或 equipment，SDK 的 unique_ptr 只证明允许拥有/重建，不能确定实际发生时间。每 tick 和每次动作重新解析 actor、比较 actor/container 身份，容器更换立即作废 scope；**地址比较只做容器生命周期检查，绝不作为枪实例身份**。轮询发现变化不能倒过来解引用已死的旧容器退订，也覆盖不了两次轮询间重建后复用地址的 ABA。
- **【源码确定】** 项目已有 join/die/respawn/disconnect/stopping 和动作前 dimension 观察（`Shooter.cpp:347–378,1039–1071`）。L 的 disconnect/die/respawn emitter 均在 origin 前发布（`L/src/ll/api/event/player/PlayerDisconnectEvent.cpp:7–10`、`PlayerDieEvent.cpp:17–26`、`PlayerRespawnEvent.cpp:8–13`）；这只是参考 26.60.0 的顺序旁证，不能把 respawn 事件理解为“新库存已建立”。
- **【设计建议】** 诊断和后续实现都应先同步作废生命 scope，再在仍可确认有效的旧容器上退订；join/respawn 后的稳定 tick 才重新取 live 容器注册。换维度无论容器是否重建都作废生命/维度 scope；断线/停止/disable 时先退订，再销毁本模组 listener。绑定记录不能搬动导致 listener 地址失效（用稳定分配，不存易搬迁的值对象）。
- **【SDK 声明】** `Container.h:122,281` 有虚 `getContainerRemovedConnector()`/MCAPI thunk，`:146,301` 有 `containerRemoved()`。`S/mc/deps/core/utility/pub_sub/Connector.h:19–30` 有 inline connect/纯虚 `_connectInternal`，`Subscription.h:20–22` 的 move assignment 是 MCNAPI、析构 MCAPI，`SubscriptionContext.h:7–13` 可自行继承。可作为不加 hook 的销毁观察候选；token 可考虑直接初始化稳定对象，避免调用未导出移动赋值，但仍需独立链接和触发顺序诊断。
- **【待实机】** removed connector 是否每次真实析构/重建都在对象有效期内触发、能否在其中退订或只能置 dead、迭代期间移除 listener 是否安全，均未证明。不能承诺仅凭 LL 生命周期事件彻底解决异常销毁。若没有可靠退订/removed 契约，连诊断也不得热卸载含活 listener 的 DLL；已批准实现时先设此验收门，不靠“泄漏 listener 到插件卸载以后”规避 UAF。
- **【源码确定 / 设计建议】** `Shooter.cpp:869–895` 持非递归 `mutex` tick 时会写热量，脚本/动作亦会同步写枪。listener 不可再锁 shooter mutex、执行 Lua、返弹、发包或直接重置复杂 state；只更新稳定绑定里的 revision/失效标志及有界记录，动作/tick 在既有锁内消费。异线程若出现，先用线程安全失效标志阻断授权；光排队到下 tick 会有旧请求窗口，不是修复。

### A.4 原生事务、事件总线及既有观察能力

| 能力 | 证据与边界 |
|---|---|
| LL 现成库存事件 | **【SDK 声明】** 扫描 `S/ll/api/event/` 的 inventory/slot/container/ItemChange，只有 PlayerPickUpItemEvent 的 favoredSlot 等相关匹配，未找到通用替换事件。`EventBus.h:46–54,93–99` 要求派生 ll::event::Event，原生结构不能直接 emplaceListener。pickup/use/die 无法覆盖命令与其它模组。 |
| 原生 PlayerInventoryItemChangeEvent | **【SDK 声明】** `S/mc/world/events/PlayerInventoryItemChangeEvent.h:9–23` 有 WeakEntityRef、previous/new ItemStack、slot、quantity-only 和 MCAPI 析构。不是纯 slot listener，也不是直接可订阅的 LL 事件；quantity-only 字段不证明等值替换会发事件。 |
| 原生分发候选（不是“只有一个结构名”） | **【SDK 声明】** `PlayerNotificationEvent.h:140–150` 的 variant 含该事件；`PlayerEventListener.h:162` 有虚 `onEvent(PlayerNotificationEvent const&)`，`PlayerEventCoordinator.h:20` → `EventCoordinator.h:6–7` → `EventCoordinatorPimpl.h:19–34` 有模板 MCAPI registerListener；`Player.h:739`/`ServerPlayer.h:287` 有虚 getPlayerEventCoordinator。存在 typed 路径候选，但普通 PlayerEventListener 有大量非 inline 虚默认实现（诸多 MCFOLD thunk、至少一个 MCNAPI thunk），未证明派生链接；Pimpl 本次未见公开 unregister 声明。不能靠改写 mListeners 安全退订，不能承诺这是现成 LL 方案。 |
| InventoryAction / Transaction | **【SDK 声明】** `transaction/InventoryAction.h:19–24,36` 存 source/slot/from/to 及 MCAPI 构造；`InventoryTransaction.h:21–34` 有按 source 的 actions、平衡 contents、MCAPI addAction/getActions、MCNAPI forceBalanceTransaction；`InventoryTransactionManager.h:17–19,32–36` 有 current/expected actions、MCAPI addAction。记录 action 不等于事务已成功提交，更不证明等值动作未被合并。 |
| ItemStackRequest 路径 | **【SDK 声明】** `network/ItemStackNetManagerServer.h:41–55,87–108` 有 request 队列与 MCNAPI legacy/batch/handleRequest/normalTick；`ItemStackRequestActionHandler.h:132–147,173–184` 有 armor/hand/UI runtime IDs、响应/cursor 数据、MCAPI `_handleRemove`/`_handleTransfer`。网络请求路径并不自动覆盖 /replaceitem、存档 load 或插件直接写入。 |
| old/new network callback | **【SDK 声明】** `network/SparseContainer.h:24–41,81–83,135–138,181` 有 backing Container、slot listener 和 `addItemNetworkChangedCallback`（MCNAPI）/remove（MCNAPI）。这不是 Container 上已有的无符号 old/new listener；不采用它绕过 scope 门槛。 |
| net ID 不是自动实例 ID | **【SDK 声明 / 源码确定】** `S/mc/world/item/ItemStack.h:30,64–82` 有 mNetIdVariant、复制构造/赋值和 MCAPI serverInitNetId；matchesNetIdVariant 为 MCNAPI。项目 `src/model/InventorySlotSync.h:10–15` 明确复制完整 stack/网络 ID。没证明唯一性/生命周期/等值替换必换 net ID，且模组复制写回会保留它；只可作为诊断辅助，不直接授权。 |

上表 transaction/network 文件均相对 `S/mc/world/inventory/`。

**【源码确定】** 对当前项目的修正性梳理：

1. `src/nbt/InventorySync.cpp:68–122` **不仅有发送 hook**：还已有 `InventoryTransactionManager::addAction`、`ServerPlayer::$slotChanged` 诊断；`:124–159` 有 pickup/native ranged，`:165–220` 有客户端接收诊断，`:251–263` 注册这些既有 hook。它们有 debug/cap/relevant 条件、after-origin 日志，未维护权威替换 revision；slotChanged 是 menu/sync 观察，不证明全部库存写入，addAction 不是成功提交事件。不能把旧文档简写成“只有发包”照抄为本次完整事实。
2. `InventorySync.cpp:226–249` 显式槽包发送并维护 `InventoryMenu::mLastSlots` baseline；这是网络可见值同步，不是 ItemStack 实例身份；没发包、等值替换、同 tick 换出再换回不一定能从最终快照区分。
3. `src/nbt/AmmoItem.cpp:75–92,132–167` 是命令返物/拆栈/平衡 setter/溢出掉落；`InventoryAmmo.h:9–21` 计数/提取 reserve，不观察枪实例替换。
4. `Shooter.cpp:192–197,347–380` 的 selection 观察缺失同槽同 ID；闭包保留 item 副本、commit 又靠 sameHold（`:203–209,240–253,296–305`）。仅修卸弹请求入口而不复核返物和写回边界，仍可能把旧 view 写到新枪。

### A.5 模组自己的 NBT 写回不能误作换枪

- **【源码确定】** 0.4.40 背包冷却：`Shooter.cpp:707–730` 遍历非主手槽，`nbt::writeInventoryGunHeat` 复制 stack、改热量、`writeServerInventorySlot`、发槽包、记 baseline（`src/nbt/GunItem.cpp:25–45`）；底层为 `inventory.setItemWithForceBalance(slot,item,true)`（`src/model/InventorySlotSync.h:4–9`）。offhand 则复制后 `player.setOffhandSlot`。选中枪 tickHeat 也会经脚本 commit 写入（`Shooter.cpp:698–704,296–304`），`writeSelectedGun` 同样平衡写回（`GunItem.cpp:112–135`）。
- **【待实机】** 如果该 setter/装备 setter 发 content 通知，它们必进入相同 listener，不能把每次通知都判为新枪。背包冷却不写选中槽，所以只作废 selected-slot 可以避免非主手误报；**选中枪冷却/射击/换弹仍会写 selected-slot**，不能仅靠排除冷却遍历解决。
- **【源码确定】** 现有 `InventorySync.cpp:35–40` 的 thread_local Reason 用于日志，`recordSentInventorySlot(...,"gun-nbt")` 出现在 setter 之后；这不是 setter 期间的 identity 抑制标记。不能拿 send-time reason 反推同步回调来源。
- **【设计建议】** 无 NBT 首选显式 **RAII 写回凭据**：在少数真正保持同一枪的写回函数内、实际 setter 前压入 `{owner/bindingGeneration, container, slot, writeToken, reason, expectedPostValue}`，退出时无条件清除；嵌套用栈，不是“忽略下一个 slot 回调”的全局 bool。已发生 external invalidation、容器改变、slot 不符、值不符或未知嵌套通知时不得抑制。
- **【设计建议 / 待实机】** 同步通知若一 setter 发多次，凭据只能覆盖经诊断确认的同一调用范围/阶段；单次 flag 会漏掉第二次或吞掉下一次外部替换。若通知延后，RAII 已结束就保守作废，**不得留一个延迟抑制票据给未来任意回调**。若通知在赋值前，则预期值校验需改为仅用已验证的阶段模型；不明时拒绝免作废，不伪称可读到新值。
- **【设计建议 / 待实机】** RAII 标签只证明“回调发生于本模组调用栈”，不是原生 callback 的来源证明；其它 listener 在 setter 内重入外部替换、且值恰相同，slot/expectedPostValue 都无法区分。必须先证明受支持线程/调用链不允许这种重入，或在可靠的阶段边界单独隔离后才豁免。未证实时可先让所有 selected-slot 通知作废影子 scope（安全但会频繁拒绝），不能为了避免冷却误报宽泛放行。诊断标签先用于取证，不自动启用生产抑制。
- **【设计建议】** `/tacz give`、创造栏、替换枪命令即使来自本模组，也属于新实例，不在“自身写回”豁免范围。give-ammo/extract 只改非枪槽，不能扩大为“模组所有操作忽略”。“比较实例标记而不是整个 NBT”可避免热量变化误报，但复制 ID 会让外部替换也看起来相同；不能作为独立外部通知豁免规则。

## B. 服务端枪实例 NBT 标记

### B.1 字段、生成和迁移

- **【设计建议】** 若后续另批 B，可用独立私有 compound（候选 `TaczBedrockIdentity`，含 schema/随机 epoch/counter 或固定长度 ID），不复用 Java 的 GunId、GunDisplayId 或 UnloadIdentity。64 位随机只能概率唯一；仅“递增 + 世界种子”不能防重启、世界复制/回档、跨服输入冲突，世界种子亦不是秘密。推荐至少足够随机的服务器/会话 epoch + 单调计数，校验格式/零值/长度，并且 scope 仍独立生成、不复用物品 ID 当防重放 token。
- **【源码确定】** Java `J/api/item/nbt/GunItemDataAccessor.java:25–38,105–139` 按已知键读取，setter 是 getOrCreateTag 后改单键（如 `:53–56,117–121`）；本次候选私有字段不在这些键中。`src/nbt/GunItem.cpp:68–88` 只读取已知字段，`:116–125` clone 原 tag 后写已知键，会保留额外字段。因此核心 getter 不因额外键改变 GunId；**不是保证任何第三方脚本都不遍历 NBT**。
- **【设计建议】** 新 give 可在插入前生成；创造栏模板不得预烘一个所有拷贝共用的 ID。旧存档、Java 导入、新创造物品、第三方 gun pack 的无标记枪在**首次服务端实际观察活槽位、签发 scope 前**惰性生成，写回成功且重新读取一致后才授权；不在 readGun 中隐式写，不在客户端生成，不批量扫描用户存档，不改 gun pack 官方资源。异常/重复标记保守作废重建 scope，失败不执行卸弹。
- **【源码确定 / 待实机】** 已有 `src/nbt/PackItem.cpp:49–72` 的 giveGun 构造 NBT 后 native add；`src/pack/PackItems.cpp:38–49` 的模板没有实例字段。惰性打标会新增平衡写回/槽同步，可能触发 listener、改变 net ID/菜单 baseline；UI 闪动、光标拖拽中更新、频率/存档同步待实机。只在首次、稳定服务器库存槽做，不在 callback 中写，避免递归通知；写回后续复用现有 clone-preserve 路径，不能因 GunItemState 未保存该字段而无意重建时丢失。
- **【源码确定】** 正常枪不可合栈：Bedrock `packs/behavior_packs/tacz_bp/items/modern_kinetic_gun.json:6` 的 max_stack_size=1；Java `J/item/ModernKineticGunItem.java:65` 为 stacksTo(1)。因此正常新枪不会因为独立标记损失本来允许的合栈。`readGun` 也可读 legacy 原版基础物品上的 GunId，不能据自定义 BP 推论所有遗留/异常 stack 都不可堆叠；count!=1/其它基础物品的打标语义需单独兼容策略，不能擅自拆枪/丢物。
- **【设计建议】** 方案 B 的请求可以带 server-issued instance ID，再与实际主手 NBT 比对，但必须仍带 scope/sequence/slot/gunId；扩展现有 `src/gun/UnloadProtocol.h:16–34` 要升级 codec/包版本并测试旧端拒绝。也可由现有 opaque scope 绑定服务端 ID、请求不额外携带 NBT 值，避免重复字段；无论哪种，客户端声称 ID 不是权威来源，服务器每个副作用前重读。

### B.2 无法绕开的复制漏洞

| 场景 | ID 能否单独识别（等级均为设计建议；复制路径是否保留字段待实机） |
|---|---|
| 未标记枪替换已标记枪 | scope 前发现 missing/生成新值，能拒旧请求；但不能先用旧 scope 结算再补标。 |
| 两把独立正常生成、不同 ID 的枪同槽互换 | 重读 ID 可拒旧枪，即使 slot/GunId/数量相同。 |
| 创造复制、中键（若复制完整 NBT）、编辑器/结构或容器克隆、插件 copy、带原 NBT 的管理工具 | **不能保证**。复制的是标记本身，原品/复制品同 ID；原品已经离开观察范围时本地去重表也看不出冲突。 |
| `/give` / `/replaceitem` | Bedrock 原生命令的 JSON components 不等于 Java 任意 SNBT，不承诺能用原生命令注入私有 ID；但能保留 NBT 的插件命令/导入工具仍有复制漏洞。测试 /replaceitem 的无标记基础枪也有意义。 |
| 扫玩家背包发现重复后重签 | 能修同时可见的部分重复，不能覆盖另一个箱子、掉落、离线玩家、跨世界或消失后的替换。全世界扫描并不能取代替换通知，也超本任务。 |
| 每次拿到主手都重新打标 | 若“拿到”仍靠 slot/GunId 观察，问题循环；每 tick 重签会破坏请求存活期、制造同步。若每次外部 setter 都重签，已经依赖方案 A/C 的可靠观察，不是 B 自己解决。 |

**【设计建议】** 兼容边界：不是 Java/Bedrock 世界文件可直接互读。导入器可保留不认识的键，也可丢弃；丢弃后必须视为新实例并失效 scope，不能假设标记跨格式稳定。Java 常规 getter“不认识/不消费”不等于“会删除”；上述 Java 单键 setter 通常保留额外字段。未来明确批准的转换器可在导出 Java 时去除 Bedrock 私有字段、入 Bedrock 时忽略外来旧标记重建，但当前没有实现此策略。本次不读写任何真实存档。

**【设计建议】** B 对 /tacz give、老存档和第三方枪包应该是数据层兼容扩展，不要求 pack 作者加字段；第三方脚本/转换器可能重建 NBT 丢标记，应只触发重新授权而不能返弹。实例 ID 不是防作弊签名，也不是两把物理对象不可复制的证明。

## C. 方案 3：仅列 native hook 候选，不推荐/不批准

下面是 SDK 原有 typed 声明，不是新增 hook 或符号申请清单。不写 decorated name/RVA，不构建、不取址、不安装。单点 setter/网络 hook 均不能未经调用链证据就声称覆盖全部替换。

| 候选 typed 函数 | SDK 与标注 | 为什么可能需要 / 替代和缺口 |
|---|---|---|
| `void Inventory::setItem(int, ItemStack const&)`；`void Inventory::setItemWithForceBalance(int, ItemStack const&, bool)` | `S/mc/world/actor/player/Inventory.h:31–33,63–65`：虚函数；thunk 分别 MCFOLD / MCAPI | 若 listener 忽略等值替换，观察实际 setter 调用并在进入时作废。替代为 listener；仍需确认 swap/clear/load 是否绕过。普通虚调用可用不代表可直接定位每个 override hook；折叠函数也可能影响 hook 归属。 |
| `void FillingContainer::swapSlots(int,int)`、`clearSlot(int)`、`int clearInventory(int)`、`void loadFromTag(ListTag const&)` | `S/mc/world/inventory/FillingContainer.h:36–50,96–110`：虚；对应 thunk MCNAPI | 补 bulk/swap/恢复直接写 vector 的潜在盲区。先静态/诊断证明确有绕过；不能凭候选擅申请。 |
| `void SimpleContainer::setItem(int,ItemStack const&)` | `S/mc/world/SimpleContainer.h:27,57`：虚；thunk MCNAPI | hand/armor 替换盲区候选；主库存 listener 已足够时不需要。 |
| `void Container::setContainerChanged(int)` | `S/mc/world/Container.h:180,329`：虚；thunk MCAPI | 能统一观察通知入口，但若 setter 根本不发通知则 hook 它同样无效。已有 listener 是无需 hook 的直接替代。 |
| `void InventoryTransactionManager::addAction(InventoryAction const&,bool)` | `S/mc/world/inventory/transaction/InventoryTransactionManager.h:34`：MCAPI；项目 `InventorySync.cpp:84–108` 已有诊断 hook | 不必新增同名 hook；若另批可扩展既有诊断。action 记录不是提交，不保证 command/load/等值路径。 |
| `ItemStackNetResult ItemStackRequestActionHandler::_handleTransfer(ItemStackRequestActionTransferBase const&,bool,bool,bool)` / `_handleRemove(ItemStackRequestActionTransferBase const&,ItemStack&,RemoveType)` | `S/mc/world/inventory/network/ItemStackRequestActionHandler.h:173–184`：MCAPI | 观察 UI swap/drop 原生事务，可在 listener 漏这一路时定位；不能替代命令/服务端插件 setter。 |
| `void ItemStackNetManagerServer::handleRequestBatch(ItemStackRequestBatch const&,Bedrock::NonOwnerPointer<TextFilteringProcessor>)` | `S/mc/world/inventory/network/ItemStackNetManagerServer.h:103–106`：MCNAPI | 请求批边界候选，需实际符号/线程取证；不是全部服务器写入边界。 |
| `ItemStack& ItemStack::operator=(ItemStack const&)` | `S/mc/world/item/ItemStack.h:78`：MCAPI | 过于底层，会截获临时副本/menu baseline/发包，不能天然区分活槽，也不保证 move/直接字段写；替代是容器边界。**不推荐全局赋值 hook**，不把目标地址当永久物品身份。 |

**【源码确定】** `ServerPlayer::slotChanged(IContainerManager&,Container&,int,ItemStack const&,ItemStack const&,bool)` 已在 `InventorySync.cpp:109–122` hook，SDK `S/mc/server/ServerPlayer.h:236–243,505–512` 为虚/MCAPI thunk。若需要观察 old/new，应先用既有诊断佐证，不再新增重复 hook；它仍不是未经验证的所有写入事件。

## D. 最小推荐组合与实机取证计划（只设计）

### D.1 验证后才可实现的授权模型

1. **【设计建议】** 为每个服务器世界/玩家生命/维度/容器绑定生成不复用代际；每槽维护单调 replacement revision（非0、溢出则撤销授权重建，而非 wrap 复用）。在签发/校验卸弹 scope 时绑定 selected slot/GunId/revision/生命维度代际。外部相关槽通知**立即**提高 revision/设置失效位，不等待 tick 的最终快照；同 tick A→B→A 也作废旧 scope。
2. **【设计建议】** 在 handler 进入、脚本调用前、返物前、枪 NBT commit 前校验同一 scope/活槽 revision，tick 只是消费复杂 reset/重新发布。不要只改 sameHold 的一个入口，或在锁内返物后才发现失效而宣称回滚。异步来源/重入无法排除时停止方案，不用 ID 相同兜底放行。
3. **【设计建议】** 自身保持身份的 NBT 写回用 A.5 显式凭据，非 selected 槽变化不作废主手 scope。callback 只记失效，不执行 ledger 的复杂变更、不清 Lua；现有 Ledger 的重入 invalidation 保护 `src/gun/UnloadProtocol.h:107–135` 不是原生返物事务回滚。未来卸弹执行过程中任何失效/部分副作用，都不得默认重试/重跑脚本。
4. **【设计建议】** 结果包只携带结果/声提示，不携旧 NBT 写到新枪；客户端仍用 world+scope+sequence 匹配（`UnloadProtocol.h:140–153`）。listener 保证的是**服务端**实例替换失效；客户端尚未收到新 scope 时的旧成功声/UI，还要在后续主动入口实现在本地选槽/UI替换处作废 pending 并验证消息顺序。没有这部分证据不能把服务端 listener 当双端全部验收。
5. **【设计建议】** A 全部通过则只用 A，不写 NBT。A+B 可检测部分不同 ID 的未通知替换，但复制 ID + 无通知仍漏；不得称“组合无死角”。若 A 有硬缺口，重新申请 C/LL 事件研究或继续不开主动入口，而不是默认批准 B。

### D.2 默认关闭、只读诊断版本设计

**【设计建议】** 后续单独 patch，候选名称“invwatch 诊断”，版本由主会话决定；不在 0.4.43 本提交中实现。默认关闭，不注册卸弹 handler、不发 scope、不接 Alt+R、不修改枪 NBT/返弹/库存值。允许的诊断行为只包括注册/退订观察者、给既有模组写回打临时内存标签、记录日志/影子 revision；正常冷却等行为仍由原代码执行。

- 拟议 `/tacz rdebug invwatch 1`：玩家命令仅观察当前服务器玩家；控制台不隐式全服注册。启动时校验服务器实体、记录全量初始简要快照并注册 Inventory/hand/armor；`invwatch 0` 在有效容器上退订并输出计数。开启/关闭不持久化；mod/world disable 前必须安全移除。沿用现有命令组织（`src-server/server/ServerProbe.cpp:152–210`），本次不加命令。
- 给 `writeSelectedGun`、`writeInventoryGunHeat`、offhand 热量 setter 的**调用范围内**加只读来源标签及 enter/exit 日志，不改写入顺序/数据。标签还应区分 `give-gun/new-instance` 与 `gun-state/heat/selected-commit`。普通 ammo give/extract 按实际 container/slot 记录，不一概 suppress。
- 每条日志字段建议：`[invwatch] seq,event,tick,threadId,onServerThread,worldEpoch,actorKey,lifeEpoch,dimension,bindingId,containerKind,containerAddress,containerRuntimeId,slot,selectedSlot,writeToken,writeDepth,reason,phase,revisionBefore/After`；item 辅助记录 `type/aux/count/GunId/ammo/barrel/heat/hasIdentity`、必要时 NBT 有界指纹/旧快照 vs 回调时当前值。地址和 hash 只辅助，不授权，不倾倒完整 NBT/用户信息。
- 保存 `register/callback/write-enter/write-exit/action-check/shadow-check/invalidate/life/removed/detach` 顺序。每容器 listener 自带绑定；旧快照是**上次观察副本**，日志明确 `oldSource=watcher-cache`，不是原生 oldItem。注册期间发生回调、未知 slot 或 late/dead callback 单独报警。
- listener 内只进有界 ring-buffer/影子 revision；避免 logger 重入、获取 shooter mutex 或保存 ItemStack 引用。tick 刷日志不得丢“已失效”事实。cap 溢出/队列丢失必须计数、使该轮测试无效；不能用冷却刷屏耗尽后把“没日志”当未触发。
- 影子 scope 由诊断命令 `invwatch arm`（拟议，用户批准实现时再定格式）保存当前 binding/revision，仅内存，不签发真实网络卸弹 scope；操作后 `invwatch check` 报 `would-reject`。没有 arm/check 命令也可在既有 tick 记录影子对比，但 arm/check 更易明确关联操作。本次不实现任何模拟返弹或实际卸弹请求。
- 可同时开既有 `/tacz rdebug ammosync 1` 作旁证；已有 hook 不新增。其默认限额/after-origin 日志不能代替 invwatch callback。removed connector 若采用，先通过 E 的附加探针，并先验证稳定退订，不能把不安全对象注册上去“先跑看看”。

上述均为**设计建议**，实际行为与日志结果为**待实机**。

### D.3 用户执行步骤与判断表

**【设计建议】** 只在用户批准的隔离新测试世界；本任务不创建/打开它。先单人双端同进程，再按批准范围复验远端 BDS（线程/时序不能靠单人外推）。记录 MC/LL/诊断 DLL 版本及 hash、每次命令/操作序号、完整原始日志，不操作 hi3/现有存档。

1. 用现有 `/tacz give gun tacz:ak47` 准备两把同 ID 的 A/B（实际以 `/tacz` 帮助和包可用性为准）；先做两把不同 ammo/heat/custom name 的 NBT 区分组，再做同模板、数量1、NBT完全相同的组。相同组不能靠改名标识 A/B，改名已不是等值。记录来源槽位和鼠标操作；严格相同 NBT 的确认需获批诊断仅比较有界快照/指纹且说明 hash 非身份。
2. 开 invwatch，等稳定后 arm，逐个操作，立即 check，再关/重开清晰分段；冷却为0的枪先测等值，避免热量把等值组变成不同 NBT。每例重复至少10次，再做同 tick/快速连换组；日志完整才可算该例通过。

| 用户操作 | 需要日志证明什么 / 失败条件 |
|---|---|
| 创造栏从同一枪条目重新拿枪覆盖所选热键槽 | 原 scope 后确有该 Inventory/slot 回调，影子 revision 变化；GunId/数量相同不被过滤。若 UI 不允许直接覆盖，记录具体替换操作，不虚报覆盖通过。 |
| 物品栏/箱子 UI 把 A、B 交换到同一所选槽（含拖拽、shift 快捷；基岩版没有数字键互换） | 路径分类逐一记录；回调目标是玩家 Inventory 而不是只观察箱子；different-NBT 与完全等值分别结果。只看到 slotChanged/发包不能通过。 |
| 先丢弃当前枪，再拾取 B；A 拾回；快速 A→空→B 或 A→B→A | 中间离开也提高 revision，最终 GunId/NBT 与 arm 时相同仍 would-reject；不可只检查最终快照。 |
| `/replaceitem entity @s slot.hotbar 0 tacz:modern_kinetic_gun 1 0`（先选第1槽，语法由该版帮助核对） | 该命令通常不带 GunId，所以先验证清枪/基础 item 替换的回调；不能把它称“同 ID 枪 NBT 替换”通过。同 ID NBT 组需 UI 或已批准能携 NBT 的测试工具，**不为此在本任务新增 setter/hook 命令**。 |
| /tacz give gun 同 ID、清空后再给、容器已有两把枪交换 | 新物品 insertion 不能被模组 own-write 标签豁免。若给到其它槽，应只改变那个槽 revision，不误作主手 replacement。 |
| 两把不同 ammo/heat/custom name 的同 ID 枪原位互换 | 记录旧快照/回调时当前值与后续稳定值，判明 pre/post 通知，不能把 NBT差异当接口的 old/new 参数。 |
| 完全等值枪互换、创造复制品替换、已批准的复制工具路径 | 即使 value hash 不变也必须作废旧 scope；若没有 callback 且无法证明真正 no-op，门槛失败，A+B 不能因复制 ID 相同放行。没有合法复制工具时该项记未测。 |
| 射击发热后保持持枪，另带一把热枪放背包/offhand，等冷却；正常换弹/射击模式切换 | main/背包/offhand 写回日志关联 write-enter/callback/write-exit。期望同一枪自身写回不作废，非所选槽不误伤当前 scope；未知/异步来源保守作废。不得通过关掉冷却来“修好”误报。 |
| 改 armour/offhand（允许的 item/UI 路径）、切槽、打开/关闭箱子/物品栏 | 证明 container-kind/slot 编号不混淆；UI close 不是 destroy；切槽照常失效；非主手非枪槽变化不乱撤 scope。不能原版放枪到某装备槽则记不适用，不强写装备槽。 |
| 死亡→复生（keepInventory 两种测试世界设置）、换维度、退出重进、关闭世界 | scope 先失效，记录 actor/Inventory/equipment 地址和 binding 变化、detach/removed 次序。原地址复用也不能继承旧 binding。没有安全退订、出现 dead callback/UAF/线程异常立即停止，不继续主动入口。 |
| invwatch 0、重复开关、mod disable/世界 stopping | 有效容器上退订后不再 callback，重复注册不堆叠；销毁日志不访问旧 container。热 disable 只有已证安全时才安排用户执行。 |

3. 通过条件：全部支持路径 callback 在旧请求可能执行前可见；pre/post/多次通知有明确模型；自身写回来源与外部替换不混淆；所有生命周期安全退订；无 cap 丢失、未知线程、未知 slot。影子 check 可证明“这些样本的旧授权会拒绝”，**不能单靠操作矩阵证明所有原生路径的普遍性**；还需现有源码/必要时另批的只读静态调用链证据覆盖未测入口。
4. 任一等值替换漏通知、延后窗口、未闭合生命周期、异线程写入或其它模组直接写字段路径无法约束，结论为未通过，保持 Alt+R 入口未接。诊断不返弹，所以不做弹药守恒的虚假成功验收；功能实现后再执行原有卸弹守恒/重放/迟到结果计划（`docs/UNLOAD-ACTIVE-0.4.42.md:113–128`）。

本小节的操作与判据为**设计建议**，结果均为**待实机**。

## E. 最小链接探针与 LL 符号规则

### E.1 A 当前没有发现必需缺失符号

**【SDK 声明】** 可以继承 `ContainerContentChangeListener`，没有 `ContainerContentChangeListener::$vftable` 可供申请，也无非 inline ctor/dtor 依赖；add/remove thunk 已标 MCAPI。**“可在 C++ 类型层面实现”是肯定结论，“双端真实链接已经通过”仍未核实。** 本次不构建，故无 LNK2019、无申请表、无 decorated name。

**【设计建议】** 用户批准后，可在独立探针分支新增单独、不部署的 `probes/UnloadIdentityLinkProbe.cpp`（不是当前提交），用与插件一致的双端 include/宏/编译器设置。最小内容仅如下，不包含 Player、ItemStack 实例或 Container 子类，隔离 listener 风险：

```cpp
#include "mc/world/Container.h"
#include "mc/world/ContainerContentChangeListener.h"

struct UnloadIdentityProbe final : ContainerContentChangeListener {
    void containerContentChanged(int) override {}
    ~UnloadIdentityProbe() override = default;
};
extern "C" __declspec(dllexport) ContainerContentChangeListener* identityProbeCreate() {
    return new UnloadIdentityProbe;
}
extern "C" __declspec(dllexport) void identityProbeDestroy(ContainerContentChangeListener* p) {
    delete p;
}
extern "C" __declspec(dllexport) void identityProbeAttach(Container& c, ContainerContentChangeListener* p) {
    c.addContentChangeListener(p);
    c.removeContentChangeListener(p);
}
```

**【设计建议】** 约1–2行 include、派生类3–4行、导出 create/destroy/attach 各3–4行：create 迫使发射本地派生 vtable/基类 inline 构造；delete-through-base 迫使验证虚析构；attach 的未知动态 `Container&` 强制实际注册/移除调用点，避免空 main 全部 dead-strip。导出只为不被链接优化删除，不被运行/部署；不显式调用 `$vftable` 或 Container 构造。分别 client/server 编译链接并保留原始 compile/link stdout/stderr；不能只编译 -c 便说链接通过。

**【设计建议】** 若采用 removed connector，另加一个独立 probe 证明 `getContainerRemovedConnector()->connect(...)`、inline callback、context、token 直接初始化及销毁（避免默认构造/移动赋值）均可链接。不要把复杂 connector 编译错误归咎于 content listener；其生命周期语义仍由 D 取证。插件层再单独验证 `Player::getInventory`/equipment 获取路径，已有工程使用不替代新增路径探针。

### E.2 若真实失败，如何处理

1. **【源码确定】** `docs/VALIDATION.md:30–36` 规定：只接受真实最小探针 LNK2019 原始输出，decorated name 必须从括号内真实 `__imp_?...` 提取；不得手写、拼接、套旧版本或预填申请表；请求与输出逐条脚本对照，“不在输出里”的数量必须为0。
2. **【设计建议】** 若报 listener 基类相关符号，先核对实际使用的是本 SDK 纯接口、include 路径/宏、是否误继承 Container/PlayerInventory、是否调用非 inline 原生虚默认实现、是否误取 `$vftable`；不能根据本报告凭空宣称缺某个 ctor/vftable。不存在的符号不申请。
3. **【SDK 声明 / 设计建议】** add/remove、removed getter 等当前标 MCAPI 的不重复申请；若其真实链接失败，按 SDK/包配置或已开放符号异常调查，保留输出。可选原生事件/其它 MCNAPI 成员只有真正走到失败探针后才考虑需求；模板 EventCoordinatorPimpl 特化不能照普通 mcapi Symbols 申请，应按 VALIDATION 的模板规则另议 LL feature。
4. **【设计建议】** 真需要申请时，再分别核对 client/server 平台、当前版本函数存在证据与头文件 MCAPI/MCNAPI；最终稿前脚本核对请求数/重复数/未匹配数。头文件能声明、LNK2019 有名字、函数在二进制存在、游戏语义正确，是四件不同的事。

## 最终交接清单

- **【源码确定】** 交付只有此设计文档；未执行编译、单元测试、诊断、游戏/BDS、部署或符号申请，没有把“未测”改写成验收。
- **【SDK 声明】** A 没有发现 listener 继承链接硬阻塞；两个注册 API 的 thunk 已开放，原则上不需新 hook/LL 符号。实际链接、callback 覆盖和销毁安全分别待核。
- **【设计建议】** 主会话下一步只应申请 E 探针与 D 只读诊断，不直接恢复主动卸弹。诊断/调用链全部成立后优先 A-only；B 的持久化/协议/复制政策另批，C 仅在硬缺口下重新论证。
- **【待实机】** 未核实：等值替换是否提交及通知；所有 setter/bulk/load 分支；通知 pre/post/同步/重入顺序；线程；原生事件可否安全订阅/退订；removed connector 覆盖；玩家各生命周期重建点；第三方直接写入；打标 UI/跨格式迁移；复制路径是否完整保留 NBT；远端时序与客户端旧声/inbox 门禁。
