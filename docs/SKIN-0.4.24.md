# 0.4.24：经典皮肤绑定复核（仍阻塞，未验收）

结论：本机 26.51.9 SDK 的现有字段可描述颜色纹理，但**不足以建立绕过
ThreadOwner 的合法本地玩家读取路径**。本轮不启用新的绑定路径、不新增 hook。
保留失败关闭和每次 draw 重新获取资源；另补 `mIsDirty` 门禁，避免 metadata
已更新而 GPU 纹理仍为上次结果时被选中。该修正不解决实机一直显示 Steve 的问题。

基线为 dev `5e1e2e7`，独立分支 `skin-bind`；版本按任务安排为 0.4.24，
曳光弹顺延 0.4.25+。0.4.23 仍未整体验收。袖层 UV/几何不属于本轮。

## 本机 SDK 究竟补全了什么

实际读取目录：
`C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.51.9/f04924d4f7ae4527a4fb879ce97dfc54/include/mc`。
核对日期为 2026-11-05（环境日期）；日志事件日期为 2026-11-04。
本轮没有收到更新前的完整 SDK 快照，因此不推断申请的历史 diff；对照的是
[0.4.20 调查](SKIN-0.4.20.md) 已记录的字段/声明及现有源码。

| 头文件 | 当前内容与证据等级 | 与旧调查对照 |
| --- | --- | --- |
| `client/components/ClientSkin.h:19–24` | **确凿**：initialized/loading/refcount、独立 `OwnerPtr<EntityId>`、296 字节 ClientSkinInfoData、GeometryGroup shared owner；总大小 0x160 在客户端编译断言 | 旧代码已使用这些成员，旧文档 185–195 行已经列出，不能当作新发布契约 |
| `client/components/ClientSkinSystem.h:49–95` | **确凿**：update/create/frameUpdate/tick/reload/remove/shutdown、name readiness、skin ID→玩家集合 | 旧文档 188–195 行已有同样函数；没有返回当前玩家皮肤只读快照的 accessor |
| `client/persona/ClientSkinInfoData.h:20–26` | **确凿**：SubClientId、skin/cape/LOD texture、animated texture vector、valid | 无独立的 arm size、Persona/custom JSON/animation admission 字段 |
| `world/actor/player/SkinInfoData.h:20–23` | **确凿**：default mesh name、SerializedSkinRef、alpha test、dirty | 经典资格所需字段仍在 mSkin→ThreadOwner::mObject 内；mesh 名/alpha test 不能替代完整资格判断 |
| `GeometryPtr.h` | **确凿**：`class GeometryPtr {};` | 仍空占位；禁止调用返回/接收该类型 by-value 的 geometry 方法，也不实例化其 map 来猜布局 |
| `SkinProcessingRequest.h` | **确凿**：`class SkinProcessingRequest {};` | 仍空占位；无法用类型化 request sequence 复核 Windows 取消/替换 |
| `PersonaNetworkHandlerDelegate.h` | **确凿**：`class PersonaNetworkHandlerDelegate {};` | 仍空占位；没有可用的 apply/completion 声明及真实继承布局 |
| `FrameUpdateContext.h` | **确凿**：`class FrameUpdateContext {};` | 仍空占位；已有 frameUpdate 签名仅能安全地按引用描述，不能自行构造或 by-value 传递 |
| `deps/ecs/gamerefs_entity/EntityContext.h:30–38` | **确凿**：tryGetComponent 在**该 context 自己的 entity**上调用 registry.try_get | 模板可编译不代表该实体实际含 ClientSkin，也不赋予 native writer 排他性 |

外部产物 `evidence/sdk-inventory.json` 保存以上原文及逐文件 SHA256。
`frameUpdate` 与 `createOrUpdate` 的真实 SDK 签名现有编译断言已补齐；不调用它们、
不依赖占位对象大小、不进行 secondary-base 强转。若将来接入真实多继承对象，
必须用完整继承类型做正常 C++ base adjustment，不能从文档地址或对象首地址猜 `this`。

## hi2 Windows 只读静态证据

只读取任务授权的 `Minecraft.Windows.exe`，SHA256：
`e3bd6b85f5f37c7814b131ba4e0c412957397e2804b71871e6180c773f69605b`，
PE image base `0x140000000`。未加载/查询任何 IDA，未读取 hi3 或用户世界/zip。
`scripts/research-skin-bind.py` 通过 PE section、`.pdata` 函数范围、Capstone
反汇编和确认指令边界后的 direct call 搜索产生外部 evidence；不运行游戏代码。
以下 VA **只作研究引用，不用于运行时 RVA 调用或 hook**。

证据等级：确凿=实际头文件/日志/指令与数据流；强=多项数据流支持的函数身份；
弱=未追全调用链的推断。未发现旁证不等于证明引擎从不这样读取。

| 位置 | 观察 | 结论及界限 |
| --- | --- | --- |
| `ClientSkinSystem::createOrUpdate` `0x14448DC70` | **确凿**：函数自身日志明确命名；`0x14448E049` 查 hash `0x83B213AB`；`0x14448E0F3` entry stride=0x160；`0x14448E153–19C` 比较 incoming/stored full ID 长度与字节 | 按 serialized full ID 查独立资源集合，不能据模板名改成当前玩家 ECS lookup |
| 同函数 `0x14448E447–599` | **确凿**：无匹配时从 registry 创建新 entity，再为该 entity 查/创建 ClientSkin storage；保留 `_createEntity()` 断言字符串 | ClientSkin 的 entity 是资源 entity。其 mEntity 不能直接解释为 Player EntityContext 或玩家身份 |
| 同函数 `0x14448EA98`、`0x14448ED20` | **确凿**：调用 `_updateClientSkin` `0x14448A6B0`；后者自身日志确认名称，并在 `0x14448AB60` 调 `ClientSkinInfoData::updateSkin` | 链路已对应 Windows，仍不证明调用方之间的互斥/所有权 |
| `ClientSkinInfoData::updateSkin` `0x141404DC0` | **确凿**：`0x141404E00–0B` 复制 incoming shared owner，`0x141404EFF` 可改 CPU image；`0x141404F38` 写 valid=1，`0x141404F3F` 写 dirty=1 | valid 不等于本次 GPU 已发布；shared owner 也不冻结 metadata |
| frameUpdate **强候选** `0x1444843F0`，唯一找到的 direct caller `0x145DA78C0` 在 `0x145DA7A4D` 调它 | **确凿指令/强身份**：同 hash/stride 资源枚举；`0x14448479E` initialized 检查、`0x1444847AA` dirty 检查；`0x144484954/987` 纹理构造链，`0x144484A30` 替换 entry+0x70；`0x144485C7F` 最后清 dirty | Windows 同样存在独立逐帧上传阶段。调用者继续虚调用/子系统工作，但尚未证明到 ItemInHandRenderer owning draw 的串行/join 及 native writer 排他性；没有把“frame”名称当作契约 |
| `0x1444AEDF0` completion，`0x1444AF080–0AD` | **确凿指令/强身份**：weak client 成功后遍历同 registry，按 full ID 命中才清 loading；失败分支也继续后部 callback 流程 | geometry completion 不是 texture publication；它既不单独证明本地玩家身份，也不能代替 dirty/texture gate |
| shutdown `0x14448C9B0` / remove `0x14448FC60` | **确凿**：内部日志明确命名，操作同皮肤资源集合与引用计数 | 明确存在撤回路径；仍须证明与 draw/晚到完成的排序 |

同时扫描 `.text` 中 ClientSkin type hash 的所有字面量，找到上述系统函数、
存储 type helper 和 `0x146191A30` 回调候选；后者同样按 stored full ID
遍历，并调用 unload/reset。该字面量搜索不能涵盖所有间接/template/优化路径，
不能声称已穷尽 PlayerRenderer/ActorRenderer。**未取得引擎在现有 owning
first-person 同步窗口按准确 local player 读取完整经典资格和当前 GPU color
的旁证**。不据全局 `mSkinIdToPlayersMap` 任取首个玩家或皮肤。

## 实际日志

读取 hi2 `logs/latest.log` 与 `logs/2026-11-04.1.log`，后者找到 9 条
`[arm-skin]`（2640、2666、2686、2706、2715、2722、2745、2770、2776 行），
本次读取时 latest 中无该标签。摘录在外部 `evidence/arm-skin-log-extract.txt`。

- 全部 `source=default size=0x0 reason=skin-owner-thread-unverified ownerScope=local`。
- revision 11/77 是 `ownerState=uninitialized ownerThreadHash=0`。
- revision 27/43/95 是 `different-thread`，owner hash 为
  `16411426146695429603` 或 `15706390998025020680`；render hash 固定
  `412704397966770426`。
- global update hash 与 render 相同，`lastGlobalUpdateSameRender=true`。
  这是全局 observer，可能来自其他 skin，不能证明当前 serialized owner 可读。

这些是 **确凿拒绝证据**，没有走到 registry 或颜色纹理选择，不能归因为缺纹理，
也不能用相同 global thread hash 取消真实 owner 门禁。

## 还缺什么，下一步申请什么

优先请求**现有引擎函数及其类型声明/契约**，不要求 SDK 发明一个不存在的 accessor：

1. 补全 `Bedrock::Application::ThreadOwner<SerializedSkinImpl,0>` 的真实只读
   访问接口/检查语义，以及 Windows 原生 first-person/actor render 调用中使用它的
   位置与 writer 排序。要能在该窗口合法、连贯地读取 full ID、arm size、default
   geometry、Persona pieces、geometry JSON、animation 元数据；仅再开放字段不足。
2. 补全 `PersonaNetworkHandlerDelegate`、`SkinProcessingRequest` 的真实成员、
   继承、request sequence 和 apply/completion 方法声明，追通准确 local player
   的当前 request 与资源 entity 的关联，覆盖 A→B→A、账户、subclient、世界替换。
   具体方法的 Windows 签名尚未恢复，不把 Education 猜测签名写成可 hook API。
3. 补全 `FrameUpdateContext`（及其真实依赖）、`GeometryPtr`，并开放/定位引擎
   已有的“当前 actor skin resource”读取函数；需证明 frameUpdate 完成至 owning
   renderFirstPerson 的顺序、native reload/remove/shutdown/几何完成之间的排他性。
   `mValid`/`LoadedBit`/`mInitialized`/引用计数均不是同步或世代契约。

如果主代理决定向用户申请新增 hook，可明确审阅的第一处**调查候选**是
`static void ClientSkinSystem::frameUpdate(FrameUpdateContext&, IClientInstance&)`
（SDK `ClientSkinSystem.h:79`），在原函数返回后研究颜色纹理发布。理由是现有
updateSkin observer 太早。**该 hook 单独仍不能解决 serialized 合法读取和 per-player
request provenance，不能承诺加完即可绑定**；需要上述排序证明、真实参数类型及
已有 world/resource lifecycle 失效链。此次未新增、注册、调用或请求执行任何 hook。
若只能证明 texture publication 而无法证明经典资格读取，继续默认，不做半套绑定。

## 实现、测试与 Java 差异

代码仅新增 conservative `mIsDirty` 拒绝（`skin-publication-pending`）和 ABI 断言。
保留准确 `client.getLocalPlayer()==&player`、owning client/world token、full ID/owner
双重唯一匹配、subclient、reference count、initialized/loading/geometry、Persona/
custom/animated、LoadedBit、有效 GPU handle、64/128 方形、arm/geometry 一致性。
未读全局玩家 map；未增加 native cache、worker/menu 查询、CPU upload 或原生资源卸载。
world/dimension/pack/resource 清理及 arm submit 借用寿命继续沿用原实现。

新增有效 synthetic 回归模拟：旧纹理仍 loaded、metadata 已 valid+dirty 的换肤中间态，
包括 wide A→slim B→wide A、dirty 清除但 texture 尚未 loaded 时仍拒绝；沿用原有
宽窄/几何名、尺寸、身份冲突、资源撤回/无前帧复用测试。合成测试验证策略，
**不证明 native 同步、真实失效事件执行或绑定已生效**。

Java TACZ 委托 vanilla PlayerRenderer 绘制手臂与袖层；本项目批准的 Option A
是在 TACZ 现有经典 cubes 上采样当前引擎 atlas，不能从 Java 的合法 render 调用
推导 Bedrock 私有字段访问权限。Persona、自定义 3D、动画皮肤继续回落默认。
本轮没有触碰袖层细线修复。

本轮实际通过 server/client Windows x64 Release（34.454 s / 43.703 s），server
DLL/PDB 已在切换 client 配置前 stage，最终 `target_type=client, mode=release`，
包路径仍是指定的 `f04924d4f7ae4527a4fb879ce97dfc54`。全量 **483 用例 /
1,297,062 断言通过，零失败、零跳过**；skin focused **6 用例 / 80 断言通过**
（其余 477 用例按过滤跳过）。首次测试编译因新增 string_view 断言缺 `<ostream>`
失败，补 include 后完成重编译与上述完整成功运行，未把首次失败计为通过。
已有集成测试依赖的 Java resources 只读复制到 worktree 的 ignored `_reference`；
新皮肤测试只用 synthetic 输入。验证命令：

```powershell
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build -y tacz
# stage server DLL/PDB before the following client configuration
xmake f -y -p windows -a x64 -m release --target_type=client
xmake build -y tacz
xmake build -y tacz-tests
xmake run tacz-tests
xmake run tacz-tests '--test-case=Skin:*'
```

产物目录为 worktree 同级 `skin-bind-0.4.24-artifacts`；含双端 DLL/PDB/manifest、
BP/RP、构建/测试日志、SDK 原文与 hash、Windows asm/call index、实际日志摘录，
逐文件 SHA256 见该目录的 `SHA256SUMS.txt`。改动文件 CRLF/UTF-8 无 BOM。
`git diff --check` 与 Python 脚本编译检查通过。没有部署、启停游戏、push、合并 dev
或实机验收；构建/测试通过不证明 native 同步和真实皮肤绑定。

## 用户精简复测（绑定路径补齐后再做）

本构建仍预期 owner 拒绝，**不要求用户再反复换肤证明静态契约**。主代理审阅并取得
可证明安全的实现后，每项重新 `/taczskin diag 16`：

1. 用手臂颜色/图案明显不同于 Steve/Alex 的经典宽、细皮肤；第一人称左右手应与
   第三人称/角色预览一致，日志需 `source=native`、64x64 或 128x128。仅看“不是蓝袖”
   或 `layout=slim` 不能证明真实皮肤绑定。
2. 持枪换 A→B→A，等待加载完成；中间可默认，不能闪旧 A/B 或其他玩家皮肤。
3. 退出重进世界，再换维度；菜单不查询 world，无崩溃/旧纹理。重载资源后复查。
4. normal/deferred/RTX 分别看宽细手、袖层透明度、ADS/换弹/射击；Persona/自定义
   3D/动画应默认。独立袖层末端细线不作为本次绑定判据。
