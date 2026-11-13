# `/tacz give ammo` 命名空间 ID（0.4.67）

2026-11-13，MC 1.26.60 / LeviLamina 26.60.3。实现与离线验证见下文，BDS 实机待验。

0.4.32 曾实测 `/tacz give ammo tacz:308 64` 报语法错误（意外的 `:`），
`/tacz give ammo "tacz:308" 64` 可用。0.4.67 将 ammo 子命令的尾部改为一个
`CommandRawText` 参数，由无游戏依赖的解析器拆出 ID 与可选数量；省略数量仍给 1。
`/tacz ammo <数量>`、`give gun`、`setgun` 的注册与处理逻辑均未修改。

## SDK 证据与根因边界

以下路径相对 `_reference/LeviLamina-26.60.0/src/`，行号来自本次只读检查。
另与构建实际使用的 26.60.3 client/server 包 `include/` 比较：表中七个头文件
（ParamTraits、CommandRegistrar、Overload、OverloadData、CommandHandle、
runtime/RuntimeOverload、CommandRawText）两端忽略 CRLF 后内容完全一致。

| 文件与行号 | 证据及含义 |
| --- | --- |
| `ll/api/command/ParamTraits.h:44–64,77–79` | Basic 参数通过 `CommandRegistry::parse<T>` 和 type id 生成规则；`std::string` 明确使用 `HardNonTerminal::Id`，不是命名空间 ResourceId 解析器。 |
| `ll/api/command/ParamTraits.h:147–157` | CommandMessage 是 MessageRoot；CommandRawText 是 RawText，两者与 Id 是不同规则。 |
| `mc/server/commands/CommandRawText.h:5–10` | RawText 的存储只有 `std::string mText`，可以直接交给纯解析器，无需消息生成或额外 LL API。 |
| `ll/api/command/Overload.h:26–51,82–96` | 反射字段类型决定 Traits；required/optional 只传布尔标志，text 是字面量参数，均不自动切换冒号处理规则。 |
| `ll/api/command/OverloadData.h:45–57`；`OverloadData.cpp:53–79` | 参数类型、parser、optional、rule 被原样存入 CommandParameterData，无按参数名称补救的逻辑。 |
| `ll/api/command/CommandHandle.h:34–38`；`CommandHandle.cpp:54–75` | 每个模板重载独立构造并注册；相同参数元数据才替换 factory，没有对 ammo/gun 的特殊分支。 |
| `ll/api/command/runtime/RuntimeOverload.h:16–25`；同目录 `.cpp:21–44` | runtime 注册仍复用 ParamTraits 与 addParamImpl，不会自动解决词法问题。 |
| `ll/api/command/SoftEnum.h:9–12`；`ParamTraits.h:205–214` | SoftEnum 继承 string，使用 SoftEnum 数据类型和 EnumAutocompleteExpansion，但仍使用原生 `parse<std::string>`；没有显式 RawText rule。 |
| `ll/api/command/CommandRegistrar.h:96–104,138–150`；`.cpp:228–263` | soft enum 可注册、增删、全量更新；LL 只转交原生 registry，没有在此检查/处理冒号、引号或未知值。 |
| `mc/server/commands/CommandRegistry.h:145,157–160,1176–1183,1275–1282` | Id、MessageRoot、RawText/RawTextCont 分别定义；string 与 RawText 原生 parse 只有声明，没有消费文本边界的实现。 |

旧 ServerProbe.cpp 的 `GiveAmmoParams` 为 string + int，注册 required ammoId + optional count；
只有原生参数解析成功后才会调用 `ResourceId::parse`。因此已记录的冒号语法错误发生在
ResourceId 及 ammo registry 校验之前；本次针对这一入口切换规则。
**SDK 头文件本身不能证明 Id 在所有位置都拒绝冒号，也不能证明 RawText 的精确消费边界。**
不把游戏原生 grammar 的未知实现写成已验证事实。

## 方案比较与取舍

| 方案 | 可选 count | Tab / 帮助 | 引号旧写法、错误提示 | 多枪包命名空间 | 结论 |
| --- | --- | --- | --- | --- | --- |
| **一个 RawText，手动拆尾部** | RawText 后不再注册 int；假定其接收尾部，ID 与 count 全部交给纯解析器，默认 1，验证 1..2304。即使吞掉 count，也正是预期输入。 | 保留 give/ammo 字面量补全；没有注册 ID 候选，不能承诺弹药 ID Tab；帮助会显示一个 ammoIdAndCount 字段，独立可选 int 提示消失。实际 UI 待验。 | 解析器兼容带/不带 ASCII 双引号的 ID；数量错误给 count: 1..2304，坏引号/多 token 给 Usage，未知/非法 ID 保留 Unknown ammo id。 | 不枚举已加载值；所有有效 namespace:path 最终查当前 registry。 | **采用**。无需维护枚举生命周期，无额外 LL API；尾部行为集中在可测试的纯代码。 |
| SoftEnum 注册所有当前弹药 ID + optional int | 原生保留独立 int，默认值可沿用。 | SDK 明确设 EnumAutocompleteExpansion，理论可提供当前 ID 候选；冒号 token、补全是否自动加引号、未知值行为均需实机。 | LL 源码未保证含冒号/带引号值的兼容；未知值若被原生先拒绝，可能无法保留 handler 的 Unknown ammo id。 | 要枚举全部完整 ID，并在加载顺序、重载及重复注册时更新；不能只登记 tacz。 | 本轮不选：关键冒号兼容仍无原生实现证据，增加 registry 状态及更新要求。 |
| 两个重载：give ammo string / give ammo string int | 显式区分无数量/有数量，数量为原生 Int。 | 原生独立 count 提示保留，string 仍无 ID 列表。 | 两个重载里的 ID 仍是 Id，拆分不会改变 Traits；带引号仍走原有路径，冒号问题未被证明解决。 | 不需枚举；仍受 Id 词法限制。 | 单独拆重载不是修复；若 ID 换 RawText，带 count 的重载仍有 RawText 吞尾风险；若换 SoftEnum 则继承其未知项。 |
| RawText + optional int | 尾部 RawText 可能把 int 一并吃进 mText，int 留默认值，不能据声明认定能分开。 | 表面保留独立 count，实际 token 边界不明。 | 可能将整个 id+count 当 ID，破坏旧格式。 | 无枚举。 | 排除；正是本次避免的风险。 |
| CommandMessage 后生成/拼接文本 | MessageRoot 不是独立 ID token，尾部 count 同样要自行拆。 | 不提供 ammo ID 列表。 | MessageComponent 含 selector，`CommandMessage.h:24–37,43` 还需 generateMessage；引入对资源 ID 无益的消息解释。 | 理论可包含 namespace，但未证明保真。 | 排除；RawText 的直接 string 更少转换。 |

没有新增 hook、RVA、网络包、LL 导出或手写修饰名，没有调用 MCNAPI。
RawText 使用 SDK 已声明的原生模板 parse/type-id，能否链接由双端 Release 和 symbol_missing 验证；
没有修改 SDK、Java 参考源或调用游戏函数的测试。

## 解析、兼容性与调用点

- `src/pack/GiveAmmoArguments.h` 仅依赖标准库和 ResourceId；将整段输入解析为 ResourceId、count 和错误枚举。
- 支持 ASCII 空白与 UTF-8 U+3000 全角空格作为首尾/参数间隔；引号内空格属于 ID，按原 ResourceId 规则拒绝。
- 只接受 ASCII 双引号包裹整个 ID，不接受嵌套/缺失/粘连引号；ResourceId 本身不允许引号或反斜线，因此无需转义语法。
- 数量用 from_chars，必须消耗整个 token，允许前导 + 与零，拒绝小数、指数、非整数、int 溢出、0、负数及大于 2304；多余 token 不会被静默忽略。
- 无冒号 ID 沿用 ResourceId 的 `minecraft` 默认命名空间；**仅 `64` 是合法 ID minecraft:64，数量仍为 1**，不会猜成“缺 ID 的数量”。若当前没有该弹药，handler 返回 Unknown ammo id。
- 未知 ID（含第三方 namespace）仍由当前 gunPacks().ammo 校验，字符串非法也保留 Unknown ammo id。未知 ID 与非法数量同时出现时仍优先 Unknown ammo id；坏引号/多 token 则返回 Usage。
- 空串纯函数返回 MissingId；完整命令缺 required RawText 时，引擎可能直接给语法提示，不保证进入 handler。
- ServerProbe 的静态检查确认：只注册一个尾部 RawText，没有后续 optional count；先解析与校验，最后才给弹药。`/tacz ammo` 与 giveGun lambda、两个枪械注册保持原样。

## 为什么 give gun / setgun 过去直接输入可用

`SetGunParams::gunId` 仍是 std::string；当前 ServerProbe.cpp:60–64、438–452
可见两条命令共用同一个 giveGun handler，但没有与 GiveAmmoParams 共用参数类型。
所以它们具备相同的 Id 规则风险；本次替换 GiveAmmoParams 不影响它们编译。

用户报告无引号 `tacz:ak47` 一直可用；现有文档也多次使用该形式。**仅凭目前 LL 源码无法解释其成功原因，不能推翻用户实测，也不能断言两条枪械命令一定失败。**
枪械 ID 是字母开头的 ak47 且处于尾部，已报错的弹药例子是数字路径 308 且后接 count；
这两处差异是可供实机对照的假设，不是已证实原因。原生 Id grammar/parse 实现未随参考 SDK 提供。
本轮不修改枪械命令，要求分别回归 give gun / setgun，记录是否由 Tab 插入引号。

## 离线验证

新增 3 个 doctest TEST_CASE / 127 断言，表驱动与边界循环共 61 次解析（含所有指定输入、
引号异常、其它命名空间、全角空格、INT_MAX 溢出），调用游戏逻辑的部分只做源码静态检查。

- client / server Release 构建均成功；构建后恢复 client 配置，工件暂存至
  `/home/ue1853b0b/AppData/Local/Temp/opencode/fix-give-ammo-id-artifacts`，未部署。
- 完整测试 **802 / 802 用例、16,605,161 / 16,605,161 断言**通过；基线 799 用例，新增 3。
- 最后源码修改 `tests/GiveAmmoArgumentsTests.cpp`：`2026-11-13T14:58:02.666813Z`；
  测试 EXE：`2026-11-13T14:58:38.346045Z`，已静态核对所有源码/测试头与 cpp，EXE 晚于它们。
- `python scripts/check-packet-handlers.py`：**25 包、0 缺失、0 错误**；无新增包。
- 静态检查确认 give gun/setgun handler 与注册、`/tacz ammo` 整段和 SetGunParams 相对 dev 完全不变；
  新文件 CRLF / UTF-8 无 BOM，README 仅版本句替换，`git diff --check dev` 通过。
- 最终两端 symbol_missing 报告均为 **missing 0 / weak 0**。首次 client 构建虽链接成功，
  检查报告曾有 262 项；未忽略此报告，在重新完整执行双端构建/测试后检查并保留最终零缺失报告，
  没有修改符号检查规则或 SDK。最终暂存完成时间：`2026-11-13T23:05:27+08:00`。

最终 DLL SHA256（相对 artifacts 目录；PDB/JSON 等校验值见工件中的 SHA256SUMS）：

```text
9FB9D83598EE0D039BA4C2B3C544414C5FFABEFE479B72441F4DB68867EF331C  client/tacz/tacz.dll
D112734505F678105F22C19E4F1471DD3C66427B4D29633260C415504017AFBD  server/tacz/tacz.dll
```

## BDS 实机步骤（未执行）

两端匹配 0.4.67，加载含 tacz:308、tacz:762x39、tacz:ak47 的枪包，使用 OP。
先留出背包空间，记录命令输入原文、聊天/命令输出、实际新增弹药总数。

1. 手打 `/tacz give ammo tacz:308 64`，不使用 Tab、不加引号，应得到 64 发。
2. `/tacz give ammo "tacz:308" 64` 应同样得到 64；分别输入不带数量的两种引号形式，应各得 1。
3. `/tacz give ammo tacz:762x39 120` 应得 120；再测 1、2304 边界，避免把堆叠数误当总发数。
4. 已知 ID 后分别输入 0、-1、2305、2147483648、1.5、abc，应给 count: 1..2304，不发弹药；多余 token/坏引号给 Usage 或原生语法错误，不发弹药。
5. `/tacz give ammo missing:ammo 64`、无冒号未加载 ID、仅 `64` 应给 Unknown ammo id；加载第三方弹药后用其完整 ID 验证跨命名空间。
6. 输入缺 ID、ASCII/全角空格、带引号/不带引号 + count，确认原生 RawText 交给 handler 的文本与纯函数预期一致。全角空格能否通过原生入口属于实机项。
7. 持枪执行 `/tacz ammo 64`，仍给当前枪对应弹药；不持枪仍提示 Hold a gun first。
8. 手打 `/tacz give gun tacz:ak47` 与 `/tacz setgun tacz:ak47` 回归；另外测试带引号形式，记录两者差异，不以本轮 ammo 成功代替枪械验收。
9. 在 `/tacz give`、`/tacz give ammo `、`tacz:` 后分别按 Tab，记录候选、是否插引号及帮助字段。RawText 本轮未登记任何弹药 ID 候选，不能预报补全效果。

RawText 是否完整保留 `id count`、旧引号形式能否通过原生命令层、Tab UI、集成服/远端 BDS
的一致性均须实机；纯函数测试与成功链接不能替代这些验收。本任务未部署、启停游戏/BDS、push 或合并 dev。
