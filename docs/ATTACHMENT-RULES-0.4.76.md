# 0.4.76 配件允许判定与安装/卸载纯逻辑

本版本仅有无游戏头依赖的规则、可替换 NBT 回调和离线测试。源码确定的行为与离线验证不等于 Bedrock 实机验收；没有接入命令、网络包、渲染、加载器或真实背包。

## Java → C++ 对照（源码确定）

Java 路径均相对于 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`，以 1.2.0 为准。

| Java 文件:行号 | 本项目 文件:行号 | 行为 |
| --- | --- | --- |
| `api/item/attachment/AttachmentType.java:5`；`api/item/gun/AbstractGunItem.java:319` | `src/gun/AllowAttachment.h:17`；原有 `src/gun/AttachmentRules.h:19` | 类型常量精确匹配；允许表接受 Gson 序列化名及常量别名；空/未知枪数据拒绝 |
| `api/item/gun/AbstractGunItem.java:304`；`util/SlotAdapterHelper.java:111` | `src/gun/AllowAttachment.h:34` | 配件 ID 判定；NONE 拒绝；本项目另先检查允许类型（见偏离表） |
| `util/AllowAttachmentTagMatcher.java:24`、`:32`、`:61` | `src/gun/AllowAttachment.h:34` | 根表独立展开、访问集合防环、未知标签为空；不缓存局部递归结果 |
| `resource/manager/AttachmentsTagManager.java:38`、`:73`、`:100` | `src/gun/AllowAttachment.h:27`、`:46` | 文件 ID 与枪允许表映射；单表接口保留原文件 ID 作为枪表键 |
| `api/item/nbt/GunItemDataAccessor.java:227`、`:298`；`api/item/nbt/AttachmentItemDataAccessor.java:26` | `src/gun/AttachmentInstall.h:53`；原有 `src/gun/AttachmentRules.h:44` | 复用原只读查询：`Attachment<TYPE>/tag/AttachmentId`，空返回 `tacz:empty` |
| `api/item/nbt/GunItemDataAccessor.java:307` | `src/gun/AttachmentInstall.h:31` | 调用方先判定允许，整体写入完整序列化物品栈 |
| `api/item/nbt/GunItemDataAccessor.java:324` | `src/gun/AttachmentInstall.h:45` | 类型允许后写空栈，保留槽位键 |
| `api/item/nbt/GunItemDataAccessor.java:91`、`:100` | `src/gun/AttachmentInstall.h:57`、`:64` | `AttachmentLock` byte，缺省/错误类型 false，写 0/1 |
| `network/message/ClientMessageRefitGun.java:47`、`:53`、`:57`、`:69` | `src/gun/AttachmentExchange.h:48` | 用真实配件类型选枪槽，旧真实件回选中来源格；虚拟旧件不归还 |
| `network/message/ClientMessageUnloadAttachment.java:43`、`:48`、`:51` | `src/gun/AttachmentExchange.h:64` | 空槽不动；虚拟标记直接清除；真实件有空间才卸下 |

## 标签表约定（源码确定 + 本接口约定）

`AttachmentTagTable` 是 `std::map<std::string, std::vector<std::string>>`，所有键由提供者预先转成规范 `namespace:path`，不在查询时扫描/重写整张表。值顺序保留，重复值不影响成员判定，但计入工作量预算。

| 输入/来源 | 单表键/条目示例 | 说明 |
| --- | --- | --- |
| Java `data/fixture/tacz_tags/attachments/allow_attachments/rifle.json` | `fixture:allow_attachments/rifle` → `["fixture:lens", "#fixture:optics"]` | Java manager 实际另存到 `allowAttachments[fixture:rifle]`；本接口为防止枪 ID 与普通标签重名，保留原文件 ID |
| Java `data/fixture/tacz_tags/attachments/optics.json` | `fixture:optics` → `["fixture:lens", "#fixture:long_range"]` | 普通标签可递归 |
| 枪 `fixture:rifle` | `attachmentAllowKey` 生成 `fixture:allow_attachments/rifle` | 不是直接查 `fixture:rifle`，不是来自 `exclusive_attachments` 或 `builtin_attachments` |
| `#fixture:allow_attachments/rifle` | 视为空 | Java 普通标签映射中没有这个保留路径；`allow_attachments/` 本身（无后缀）按 Java 条件仍属普通标签 |
| 空枪路径 | 无根表 | Java `path.length() > 18` 才产生枪允许表 |

ID 按 Java `ResourceLocation.tryParse` 的调用及集合成员比较处理：缺省/空命名空间变为 `minecraft`；合法字符限小写 ASCII、数字、`_ . -`（路径另可 `/`）；不自动转小写；大写或空格无效。`lens`、`:lens`、`minecraft:lens` 相等，`fixture:lens` 不相等。复用 `AttachmentRules.h:29`，没有扩大全局 `ResourceId` 解析器。此结论由本地 Java 调用路径、已有兼容解析器与离线用例共同支持；本次未运行 Java/Minecraft 的 `ResourceLocation` 对拍，属于源码推断而非实机证明。Java manager 的 `allow_attachments/` 键约定则由 `AttachmentsTagManager.java:73` 明确确定；当前仅传内存表，尚未验证实际包加载链路。

| 展开策略 | 规则 |
| --- | --- |
| 遍历 | 显式栈深度优先；每个根查询独立访问集合，同一标签只展开一次；环跳过，兄弟条目仍可命中 |
| 未知/非法标签、非法 ID | 视为空/忽略，不报异常 |
| 默认深度 | 根深度 0，最多进入 64 层非空普通标签 |
| 默认总量 | 最多检查 4096 个条目，含重复值、标签引用和非法值；内存与工作量不随整个未访问表增长 |
| 超限 | 整次查询 false，即使之前已找到目标也拒绝，防止结果依赖提前命中；允许测试/调用方传入更低预算 |
| adapter 接口 | `AdapterAllow(gunId, realType, attachmentId) -> optional<bool>`，缺省空回调；`nullopt` 表示没有选中有效 adapter，回退枪表；bool 表示选中 adapter 的权威结果，覆盖枪表 |

本版本不选择/加载/验证 adapter，也不实现 adapter 表；回调由未来调用方提供，类型和 ID 基础校验仍先执行。预算限制普通标签展开，不限制外部回调工作量。

## NBT 与调用契约

现有 `NbtReader` 是模式 0 返回 NBT 类型、模式 1 返回原始值的函数；`GunItem.cpp:45` 与 `PackItem.cpp:46` 直接使用游戏 `CompoundTag`，没有通用纯逻辑写入器。本次 `AttachmentNbtAccess<Compound>`（`src/gun/AttachmentInstall.h:11`）复用读取器并增加整体复合写、byte 写两个回调。`Compound` 对规则不透明，测试使用带类型表的内存假复合；未来桥接必须保留所有 NBT 类型，不能把整个物品栈转成会丢失 long/byte-array 等类型的 JSON。

| 操作 | 调用方责任 / 本函数行为 |
| --- | --- |
| 安装 | 传入针对此枪、此物品及真实类型计算的 `allowAttachment` 结果；`isAttachment` 与 `type` 为可信物品信息；整体复制 `serializedStack`，不拆分/重建 tag，不验证配件注册表 |
| 完整栈 | `id`（物品注册名）、`Count`（byte）、`tag.AttachmentId`，以及 `ZoomNumber`、`LaserColor`、`Skin`、未知 tag、其它栈元数据全部由调用方带入 |
| 卸载 | `allowedTypes` 先判定；写提供者预构造的 `ItemStack.EMPTY` 序列化复合（Java 1.20.1 形态为 `id="minecraft:air"`、`Count=byte(0)`、无 tag）；绝不删 `Attachment<TYPE>` 键 |
| 返回值 | `AttachmentWriteResult` 明确拒绝、错误类型/类型不符、非配件、缺写入器；拒绝时不调用写入回调 |
| 锁 | 只接受 NBT 类型 1；非零 byte 为 true；锁检查由交换决策承担，底层 accessor 与 Java 一样不再检查锁 |
| 原子性 | 每个 accessor 最多调用一次整体写；回调须复制且自行保证写操作成功，异常不被吞掉；尚无游戏桥接或真实事务 |

空栈具体字段来自 Java 1.20.1 `ItemStack.save` 序列化约定，TACZ 本地源码明确调用 `ItemStack.EMPTY.save`，但不包含 MC 本体实现；未来 Bedrock 桥接仍须实机确认，不能直接假定 Bedrock 的 ItemStack 序列化同形。

## 交换决策顺序（源码确定 + 有意加固）

输入只含事实与已判定结果。Refit 的 `current` 必须按 `selected.type` 从枪上查询，`typeAllowed`/`attachmentAllowed` 也必须针对同一真实类型/物品。`requestedType` 是客户端声称的类型，Refit 完全忽略；Unload 则用它确定卸载槽位。

| 次序 | Refit 拒绝/动作 | Unload 拒绝/动作 |
| --- | --- | --- |
| 1 | 枪格或来源格越界：`BadSlotIndex` | 枪格越界：`BadSlotIndex` |
| 2 | 非枪：`NotGun` | 非枪：`NotGun` |
| 3 | 锁定：`Locked` | 锁定：`Locked` |
| 4 | 来源非真实配件：`NotAttachment` | 类型无效/NONE/不允许：`TypeNotAllowed` |
| 5 | 枪格与来源格同一格：`SameInventorySlot` | 空枪槽：`EmptySlot` |
| 6 | 真实类型无效/NONE/不允许：`TypeNotAllowed` | 虚拟旧件：`ClearVirtual`，无需空背包格 |
| 7 | 允许 ID 判定 false：`AttachmentNotAllowed` | 无空格：`NoFreeSlot`，整体不动作 |
| 8 | 真实旧件：`InstallAndReturnOldToSource`；空槽/虚拟旧件：`InstallAndClearSource` | 真实旧件：`UnloadToInventory` |

成功 Refit 输出真实类型与来源背包格（旧件回同一来源格，因此背包满也允许替换）；不拆分新件 Count，保持 Java 整栈交换语义。枪的同一配件槽内替换允许；“枪物品与新配件共用一个背包格”另行拒绝。失败 action 为 None，不修改输入。成功 Unload 的目标具体背包格留给未来执行层选择，不从纯函数发任何包。

空间模型约定：`freeSlots` 是非负的可供完整旧件使用的空格数，当前只建模不堆叠的配件整栈（一个配件占一格），不模拟 `Inventory.add` 的堆叠/部分插入；若后续支持可堆叠配件，执行层必须先以完整栈容量规划后提交，不能先改背包再判断失败。虚拟标记只作为调用方布尔事实，不读取/生成 OEM。

## 有意偏离与范围

| 项目 | 说明 |
| --- | --- |
| 槽位范围检查 | Java Refit `:47-49` 未显式检查槽号，本接口两种操作都先检查；同时拒绝来源等于枪格，避免覆写枪；属于有意加固 |
| 类型先判定 | Java `AbstractGunItem.allowAttachment` 经 `SlotAdapterHelper` 不再调用 `allowAttachmentType`；本次按任务要求组合类型与 ID，严格拒绝不允许的类型，诊断原因更明确。`allowAttachmentType` 本身仍兼容 NONE 允许表，实际安装/交换拒绝 NONE |
| 深度/总量上限 | Java 有 visited 防环但没有这两个上限；本接口超限整体拒绝 |
| 决策原因细分 | Java 直接 return，本接口区分各拒绝原因；Unload 对类型不允许报告 `TypeNotAllowed`，Java `getAttachment` 会表现为空槽 |
| 整体不动作 | 按本任务要求，满背包真实件卸载必须先拒绝；没有把真实 `Inventory.add` 的潜在部分插入带入纯模型 |

不在本版本范围：命令/网络/加载器接线、真实 NBT 桥接与背包事务、渲染/改装 UI、扩容弹匣容量和退弹、变体、adapter 实现、虚拟 OEM 实现、modifier 求值、`exclusive_attachments`/`builtin_attachments` 的求值。

**后续扩容弹匣备忘（用户已决定照搬）**：创造模式换扩容弹匣时 Java 直接把弹数设为新最大容量，不退弹，见 `api/item/gun/AbstractGunItem.java:213-217`；需要保留该函数在 `:190-209` 的背包直读、当前弹数 <= 0、虚拟备弹等前置分支。容量计算只读参考 `util/AttachmentDataUtils.java:79-88`。本次未实现。

## 离线验证与待实机

| 项目 | 证据 / 状态 |
| --- | --- |
| 新增表驱动测试 | `tests/AttachmentInstallTests.cpp:55` 起；直接/嵌套/环/未知标签、大小写/命名空间、边界预算、adapter 回调、完整 typed tag 往返、保留空键、旧 getAttachment、锁、所有拒绝原因与优先级、满背包/虚拟旧件/来源格替换 |
| 原测试 | `tests/AttachmentTests.cpp` 未修改 |
| 双端构建/整套测试/符号/包检查 | 2026-11-14：client/server Release 构建通过，840 用例（826 + 新增 14）、16,606,869 断言全部通过；两端 missing=0、weak=0；25 包、0 缺失、0 错误；新文件 CRLF、UTF-8 无 BOM；`git diff --check` 通过 |
| 时间戳与产物 | 测试 EXE `2026-11-14 02:45:52 UTC` 晚于最后源码修改 `02:43:57 UTC`；配置回 client；产物在 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-attachment-rules-artifacts`，含两端 DLL/PDB、BP/RP、符号报告、日志和校验记录；未部署 |
| 待实机 | 当前没有入口，不能宣称游戏安装成功；NBT 空栈桥接、真实背包容量/事务、Java ResourceLocation 对拍、实际枪包标签加载待后续集成验收 |
