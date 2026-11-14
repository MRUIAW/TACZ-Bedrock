# 0.4.75 配件数据、物品与 give attachment

本版本仅完成阶段 7 第 1、2 步：加载配件原始数据与标签，并提供获取和查看配件物品的入口。以下“源码确定”表示 Java 对照、纯逻辑测试或构建检查结果；所有游戏画面、原生背包插入和掉落表现均待实机。

## 目录与字段

Java 路径均相对于 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；本地 1.2.0 参考源含扩展字段，以所读源码为准。

| 目录（相对于枪包） | ID 与内容 | Java 来源 | 本移植 |
| --- | --- | --- | --- |
| `data/<ns>/index/attachments/**/*.json` | 文件相对路径成为配件 ID | `resource/pojo/AttachmentIndexPOJO.java:9` | `src/pack/GunPackParser.cpp:341`，`AttachmentIndexData` |
| `data/<ns>/data/attachments/**/*.json` | index.data 引用的数据 ID | `resource/manager/AttachmentDataManager.java:15` | `src/pack/GunPackLoader.cpp:239`，`AttachmentData` |
| `assets/<ns>/display/attachments/**/*.json` | index.display 引用的显示 ID | `client/resource/pojo/display/attachment/AttachmentDisplay.java:15` | `src/pack/GunPackParser.cpp:368`，`AttachmentDisplay` |
| `data/<ns>/tacz_tags/attachments/allow_attachments/**/*.json` | 去掉 allow_attachments 前缀后成为 gunId | `resource/manager/AttachmentsTagManager.java:38`、`:73` | `GunPackRegistry::allowAttachments()` 原始条目表 |
| `data/<ns>/tacz_tags/attachments/**/*.json`（不含上行） | 文件相对路径成为 tagId | `resource/manager/AttachmentsTagManager.java:77` | `GunPackRegistry::attachmentTags()` |

真实 hi2 包与 Java 均使用上述 `tacz_tags/attachments/allow_attachments` 路径，不是 `tacz_tags/allow_attachments`。

| 字段 | Java 来源行 | 本移植字段/默认值 | 使用情况 |
| --- | --- | --- | --- |
| index `name`、`tooltip` | `AttachmentIndexPOJO.java:10`、`:13` | name / tooltip 字符串，缺失为空 | 名称与静态多行提示 |
| index `data`、`display`、`type` | 同上 `:20`–`:27` | 可空 ResourceId、type 字符串 | 关联数据、图标与类型提示 |
| index `sort`、`hidden`、`builtin_attachment` | 同上 `:17`、`:29`、`:32` | sort 夹至 0..65536；布尔默认 false | 只保存；没有新增创造页签 |
| stack size | `item/AttachmentItem.java:36`–`:38` | `AttachmentIndexData::stackSize=1`；BP 已为 1 | Java index 无 stack_size 字段，raw 中的额外字段仍保留 |
| data `weight`、`extended_mag_level` | `AttachmentData.java:17`、`:20` | weight=0、extendedMagLevel=0 | 只保存，不改移动或容量 |
| data `flash_hider`、`smoke_hider`、`smoke_speed_scale`、`smoke_count_scale` | 同上 `:27`、`:34`、`:43`、`:51` | 可空浮点 | 只保存，不调用 getter 求值、不改粒子 |
| data `smoke_direction`、`smoke_directions` | 同上 `:70`、`:75` | 原始 JSON | 保留单/多方向与坏格式，不归一化 |
| data `smoke_spread`、`smoke_spread_angle` | 同上 `:80`、`:89` | 可空浮点 | 只保存 |
| data `melee` | 同上 `:93` | 复用 `AttachmentMeleeData` / `parseAttachmentMeleeData` | 只解析；不连接近战逻辑 |
| modifier 根字段、未知扩展、function 字符串 | `AttachmentDataManager.java:27`–`:42`；`Modifier.java:12`–`:23` | data.raw 与 data.modifier 完整保留整个 JSON 对象 | 注册 modifier 实际位于根，不能仅读取名为 modifier 的字段；不编译脚本、不求值 |
| display `slot`、`model`、`texture` | `AttachmentDisplay.java:19`–`:26` | 可空 ResourceId | slot 用现有 PNG 图标路径，其余只保存 |
| display `zoom`、`views`、`views_fov` | 同上 `:52`、`:56`、`:72` | 可空 float/int 数组，保持顺序 | 只保存，不改 ADS |
| display `scope`、`sight`、`fov` | 同上 `:60`、`:66`、`:69` | false / false / 70 | 只保存 |
| display `show_muzzle`、`show_mount` | 同上 `:36`、`:39` | false / true | 只保存 |
| display `idle_scope_height_adjust`、`muzzle_flash_offset` | 同上 `:46`、`:76` | 0 / 0 | 只保存原值，不执行 display.init 校正 |
| 其它 display：lod、scope_lens、laser、sounds、text_show、adapter、mode、mount_offset 等 | 同上 `:16`–`:87` | display.raw 完整保留 | 不接渲染、变体或 adapter |

数据类型声明见 `src/pack/AttachmentData.h:10`。只读查询 `attachment(id)` 与 `attachmentDisplay(displayId)`，表查询 `attachments()`、`allowAttachments()`、`attachmentTags()` 位于 `src/pack/GunPackLoader.h:94`。未修改 `src/gun/AttachmentRules.h`，未新增允许判定函数。

## 覆盖、合并与容错（源码确定）

| 场景 | 规则与依据 |
| --- | --- |
| index/data/display 同路径冲突 | 复用 collect/parseAll 的 Listed 查询，后 delegate 覆盖前 delegate；多层文件路径完整保留。`src/pack/GunPackLoader.cpp:80`、`:216`；Java `resource/NamespaceFilteredPackResources.java:39` |
| 贴图字节冲突 | 图标只返回 `assets/<ns>/textures/<slot>.png`；原有图片读取使用 Direct，首个包含路径的 delegate 胜出。`GunPackLoader.cpp` 的 resolve；不另开覆盖规则 |
| 标签同路径冲突 | Java scanDirectoryAll 遍历资源栈，AttachmentsTagManager 以 LinkedHashSet 合并；本移植用 ListedStack，按 delegate 顺序去重，不覆盖整个列表。Java `util/ResourceScanner.java:74`、`AttachmentsTagManager.java:56` |
| `#tag`、多层引用、自环/互环 | 字符串原样存储，不展开，所以环不会触发递归。判定算法由后续逻辑消费 |
| 缺失/null 可选字段 | 保留默认/空值。data `{}` 有效；display `{}` 有效但无图标 |
| 缺 type、未知 type、缺 data 引用或数据文件 | 单配件 index 跳过并 warn，其他配件继续；与 Java CommonAttachmentIndex.java:28、`:36` 对齐 |
| 坏 JSON、字段类型不符 | 复用宽松 JSON 与 Gson 风格字段读取；该文件跳过并 warn，不让整包失败。被选中的坏覆盖文件不回退到旧文件 |
| display 坏/缺失 | 配件公共数据仍保留，display 查询为空、图标回退；日志带配件 ID 或文件目录 |
| 标签坏列表、非字符串/null 元素 | 当前供应者整列表跳过并 warn，其他供应者继续；不泄漏坏列表中的部分条目。空列表保留 |
| 重载/clear | 配件、display、两类标签表均清空，沿用 generation 失效机制 |

## 命令与物品（源码确定 / 待实机）

| 项目 | 行为 |
| --- | --- |
| 用法 | `/tacz give attachment tacz:scope_acog_ta31`；也接受 `"tacz:scope_acog_ta31"`。只给一个，**无数量参数** |
| RawText 解析 | `src/pack/GiveAttachmentArguments.h:7`；命名空间内冒号不经原生命令字符串拆分；省略命名空间沿用 ResourceId 的 `minecraft`，不是自动补 tacz |
| 命令注册 | `src-server/server/ServerProbe.cpp:408`；沿用 GameDirectors 权限与 Player only；不更改 give gun/ammo |
| 缺/非法参数、坏引号、多参数 | `Usage: /tacz give attachment <attachmentId>`；完全缺参数时也可能由 Bedrock 原生命令解析器先报告语法错误（待实机） |
| 合法但不存在 ID | `Unknown attachment id: <输入>`；不生成空身份物品 |
| 创建与 NBT | `src/nbt/PackItem.cpp:77`；创建现有 `tacz:attachment`，复用 writeAttachmentId，仅写 AttachmentId，不固化 display.Name |
| 背包满 | 复用 give gun 的原生 add、原空槽增量同步与 drop；无法注册/掉落失败报 `Inventory full or tacz item BP unavailable`，实际行为待实机 |
| 名称 | `src/pack/PackItems.cpp:112`；index.name 经当前完整语言代码查询、英语回退；未知 ID 显示 ns:path，与 gun/ammo 一致 |
| 图标 | `src/pack/PackItems.cpp:119`；display.slot 加 `textures/` 与 `.png`，不存在返回 nullopt；不新增 hook |
| 提示 | `src/pack/ItemTooltip.cpp:34`；名称、可选 tooltip 多行、类型、可选枪包名；类型采用 Java 的 `tooltip.tacz.attachment.<type>` 六种中英原文；保留 custom name |

Java 的静态说明与枪包名来源：`client/tooltip/ClientAttachmentItemTooltip.java:59`、`:166`；名称：`item/AttachmentItem.java:43`。本版本不显示 Shift 支持枪械面板、modifier 计算结果、烟火效果增减、倍率/扩容等级或激光状态，避免承诺尚未接入的属性/渲染行为。Java tooltip 没有独立通用 type 行；本移植按任务要求增加类型行，使用 Java 已有类型语言键，不宣称整面板与 Java 相同。

| 客户端路径 | 既有实现（本次未修改 GunHud） | 状态 |
| --- | --- | --- |
| 热栏/背包/箱子 | `src-client/client/ui/GunHud.cpp:370`、`:414`、`:444`，slot identity → itemIcon | 源码确认共用；配件实机待测 |
| 飞行物品 | 同上 `:481`、`:487`，readItemIdentity → itemIcon | 同上 |
| 鼠标拿起 | 同上 `:341`，cursorIconIdentity → slot identity → itemIcon | 同上，无 ItemKind switch 漏分支 |
| 名称/悬停 | `src/nbt/PackItem.cpp:117`、`:137` 的既有通用身份路径 → itemName/buildItemTooltip | 同上，无新增 hook 或 LL 符号 |

## hi2 真实枪包数量

只读扫描 `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/mods/tacz/gunpacks`（2026-11-14）。Python pathlib 对每包分别 glob `data/*/index/attachments/**/*.json`、`data/*/data/attachments/**/*.json`、`assets/*/display/attachments/**/*.json`、`data/*/tacz_tags/attachments/allow_attachments/**/*.json`，普通标签为 attachments 全部 JSON 减 allow 子目录。**下表为文件数，非跨包去重后的有效注册数**，不统计 attachment variants/skins。

| 枪包 | index | data | display | allow 枪列表 | 普通标签 |
| --- | ---: | ---: | ---: | ---: | ---: |
| tacz_default_gun（1.2.0） | 128 | 129 | 130 | 67 | 58 |
| Cyber Armorer-1.1.5_for114 | 29 | 29 | 29 | 28 | 16 |
| [Tacz1.1.5-]TWX_T1.1.0[无配件] | 9 | 9 | 9 | 53 | 52 |
| [TACZ1.1.8+Arcana]ClassicRCCRP 1.1.6_release_hotfix2 | 56 | 54 | 56 | 185 | 46 |
| [Tacz1.1.8+]MS-Mobius Gunspack v1.5.8 | 83 | 71 | 83 | 57 | 14 |
| 合计（逐包相加） | 305 | 292 | 307 | 390 | 186 |

未将用户包拷入仓库。自动冒烟使用 `_reference` 中 1.1.8 默认包及存在时的 1.2.0 默认包；其余异常、覆盖、标签环与回退使用测试内最小合成 PackSource。

只读检查 index.type 发现 ClassicRCCRP 有 1 个 `module` 类型，Java 1.2.0 的 `AttachmentType.java:5` 无该类型，因此本版按未知类型跳过并告警；56 个 index 文件不能直接视为 56 个有效配件。其余四包仅含六种标准类型，实际可加载数量仍由 data 引用、字段与覆盖结果决定。

## 验证与待实机

| 检查 | 结果（2026-11-14，本机时间） |
| --- | --- |
| client Release / server Release | 均通过，最终配置回 client |
| 全量 doctest | **834 / 834 用例，16,607,064 / 16,607,064 断言，0 失败、0 跳过**；基线 826，本次新增 8 个用例 |
| 测试 EXE 时间 | `2026-11-14 10:51:20.066153`；晚于最后源码修改 `tests/AttachmentDataTests.cpp` 的 `10:50:44.433182` |
| client symbol_missing | missing=0、weak=0；plainObjects=79、pulledObjects=823 |
| server symbol_missing | missing=0、weak=0；plainObjects=48、pulledObjects=613 |
| packet handlers | 25 包、0 缺失接收处理、0 错误；没有新增包 |
| 差异检查 | `git diff dev --check` 通过；AttachmentRules.h、src-client、src/net 均无差异，无新增 hook 声明 |
| 新文件编码 | 4 个新文件逐字节确认 CRLF、UTF-8 无 BOM |

首轮 client 已链接成功，但符号扫描遗漏了生成的 `bedrock_runtime_api.lib`，报告 262 个既有符号；完成 server 后回 client 再构建，最终扫描包含生成导入库并为 0。未改 `symbol_missing.lua`、SDK 或源码来规避检查。构建过程中修正了测试的 doctest CAPTURE 宏写法；上表为修正后的最终全量结果。

| DLL | SHA256 |
| --- | --- |
| client/tacz/tacz.dll | `28AD10547C94C91D77C0B705F374DE6D278B919F9444EAA563FAAA3AE9F5F05F` |
| server/tacz/tacz.dll | `0216C931D78A357A25D363A667E5972073A6FD75A97971DDBB9AA47E4838186D` |

工作树：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-attachment-data`，分支 `feat-attachment-data`，从 dev `2316a44` 创建。交付目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-attachment-data-artifacts`，含 client/server、packs、SHA256SUMS；构建日志为同父目录 `feat-attachment-data-full.log`。未部署、未启动游戏/BDS、未 push、未合并 dev。

| 改动文件（共 23 个） | 内容 |
| --- | --- |
| `src/pack/AttachmentData.h`（新） | index/data/display 类型、完整 raw |
| `src/pack/GiveAttachmentArguments.h`（新） | 单 ID RawText 解析，无数量 |
| `src/pack/GunPackLoader.h`、`src/pack/GunPackLoader.cpp` | 注册表、只读访问器、标签栈合并 |
| `src/pack/GunPackParser.h`、`src/pack/GunPackParser.cpp` | index/data/display 解析，复用近战数据 |
| `src/pack/PackItems.cpp`、`src/pack/ItemTooltip.cpp` | 名称、slot 图标、基础提示与回退 |
| `src/nbt/PackItem.h`、`src/nbt/PackItem.cpp` | giveAttachment，复用已有 NBT/背包/掉落 API |
| `src-server/server/ServerProbe.cpp` | give attachment 注册与错误 |
| `resources/tacz/lang/en_us.json`、`resources/tacz/lang/zh_cn.json` | 六种标准类型语言键 |
| `tests/AttachmentDataTests.cpp`（新）、`tests/ItemTooltipTests.cpp` | 8 个新增用例、语言内嵌数目和版本断言 |
| `xmake.lua`、`tooth.json`、`packs/behavior_packs/tacz_bp/manifest.json`、`packs/resource_packs/tacz_rp/manifest.json`、`README.md` | 0.4.75 字符串/版本数组，LL 26.60.7 不变 |
| `CHANGELOG.md`、`docs/ROADMAP.md`、本文件（新） | Added、阶段 7 备注（状态符号不变）、交付说明 |

用户实机步骤（本代理未启动游戏、未部署）：

1. 使用本版本 client/BP/RP 进入 hi2 测试世界，检查日志 `Loaded ... attachment(s)` 与附件 warn。
2. `/tacz give attachment tacz:scope_acog_ta31`，确认得到一个配件，`/tacz nbt` 有 `AttachmentId:"tacz:scope_acog_ta31"`。
3. 查看热栏/背包 slot 图标、悬停名称/类型、鼠标拿起图标、shift 移动飞行图标；与真实包的 `attachment/slot/scope_acog_ta31.png` 对照。
4. 切中英文后重新悬停同一件物品，确认名称、类型、枪包名切换；自定义名称应保留。
5. 输入带引号 ID、省略命名空间 ID、不存在 ID、额外数量，核对上表错误；省略命名空间查 minecraft，不自动查 tacz。
6. 填满背包后再次 give，确认配件掉在脚边且数量为 1；清出空槽拾取，再观察拿起/悬停图标。
7. 使用独立 BDS 对应产物重复基本 give 与 NBT；网络枪包同步未实现，客户端需有相同枪包。

不确定之处：原生 add/drop/槽位同步及各 UI 图标路径仅有源码依据，未在 MC 1.26.60 实机验收；原生 RawText 自动补全和完全缺参提示由引擎决定，本版本未新增补全系统。第三方扩展字段只存 raw，不意味着支持其机制。

明确不在本版本范围：安装/卸载、是否允许判定、改装界面、渲染、ADS/FOV 应用、后坐力、弹匣容量、modifier 求值/脚本、变体、adapter、OEM 行为、创造页签、hook/RVA/LL 符号、网络包/同步。既有身份/通用图标路径按原样复用。
