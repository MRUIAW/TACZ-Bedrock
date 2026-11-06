# 0.4.26 — LeviLamina 26.60.3 / Minecraft 1.26.60 移植

日期：2026-11-06。**LL 包握手方向声明已修正，双端 Release 编译/链接成功，symbol_missing 均为 0，产物已刷新；本轮未部署，修复后进服仍待用户复测。**

前轮 `5990eec` 按用户决定，仅 server 的 `holeTarget()` 临时改为 `block.getTypeName()=="minecraft:target"`，client 保留原 vftable 判断。LL 26.60.3 的 server `TargetBlock::$vftable` 导出缺陷仍存在；用户将向 LL 报告，导出修复并通过 server 链接复核后恢复 vftable。本轮基于 `5990eec` 修复 19 个网络包的握手元数据，不改该临时方案或包 ID/版本/序列化。

26.60.1 的原报告与失败证据保留在 [PORT-26.60.1](PORT-26.60.1.md)，不能将其中的 2/3 项缺失数当成本轮结果。

## 结果与环境

| 项目 | 结果 |
| --- | --- |
| 分支 / 基线 | `port-2660`，从 dev `6546514` 创建；本轮通过 merge `03ba7be` 合入 dev `5123dba`，保留原生手臂路线、D1 结果和 D2 崩溃搁置文档 |
| SDK | 标准 `add_requires("levilamina 26.60.3", {configs = {target_type = get_config("target_type")}})` 成功，无需 hash 回退；先 `xmake repo --update` 刷新包定义 |
| SDK 源码 commit | `61aecec283d0b3cc18e6ddf89ccd8f87ab4b56d3`，tag `v26.60.3`（已核对 xmake 下载源码） |
| 工具链 | Windows x64 Release，clang-cl 22、MSVC 14.51 link、MD、C++20 |
| Server（先构建并 stage） | 全量编译 40 个对象（含 PacketContract）并链接成功，构建退出码 0；symbol_missing 为 0 |
| Client（后构建） | 全量编译 63 个对象（含 PacketContract）并链接成功，构建退出码 0；symbol_missing 为 0 |
| 纯逻辑测试 | `tacz-tests` 构建成功，484 用例 / 1,330,026 断言，0 失败、0 跳过，真实进程退出码 0 |
| 其它工具 | `tacz-pack-audit`、`tacz-pack-resolve` 的成功记录属于前轮 26.60.1，本轮未重跑；未运行部署或联机脚本 |
| DLL/PDB | server 成功后立即 stage，再构建并 stage client；两端 DLL/PDB/manifest 和 BP/RP 已在外部产物目录，manifest 均为 0.4.26、platform 分别 server/client |

SDK 安装目录（相对 `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.3/`）：

- client：`e3a0a9d742d44b83830e98abef0229d6/include`，`LL_PLAT_C`；自动依赖 `bedrockdata v26.60.5-client.9`。
- server：`82fcbbb50d8d4c1db9747f6043bc696b/include`，`LL_PLAT_S`；自动依赖 `bedrockdata v26.60.6-server.9`。
- prelink v0.8.8，未手写 bedrockdata 替代依赖或变更全局 SDK 缓存。

## API 迁移（旧 → 26.60，26.60.3 复核）

| 旧入口/约束 | 新实现与依据 |
| --- | --- |
| `PacketHandlerBase::handlePacket(netId, callback, packet)` | 增加第三参 `ll::network::PacketSide`，所有 19 个既有 handler 同步；依据 SDK `ll/api/network/packet/Packet.h:178–184`，不改变处理器原业务和世界门禁 |
| `ResourcePackManager::loadText(location, out)` | 继承的 `ResourcePackLoader::load(location, out)` 普通虚调用，保留成员函数指针断言、`UserPackage`、空输出缓冲与 JSON 解析；SDK `mc/resources/ResourcePackLoader.h`；CampfireTrail 与 ParticleProbe 同步，breadcrumb 改为 `resource.load.*` |
| `AttributeInstance::addModifier(AttributeModifier const&, context)` | `shared_ptr<AttributeModifier>`；`make_shared` 后 move 给原生 API，UUID 去重/移除、transient 标志、速度语义保持，SDK `mc/world/attribute/AttributeInstance.h` |
| `&MinecraftUIRenderContext::drawText` 歧义 | 显式 `static_cast<DrawText>` 选择原 `string&&` 重载，原 hook/绘制调用不变 |
| `_isCursorSelectedActive()` 声明消失 | 只在 cursor 图标分支，要求本地玩家 cursor group 非空，controller 的 `mSelectedSlotData` 与 `mCursorSlotData()` 同 collection/index，再读原 `_getVisualItemStack`；使用 SDK 已命名字段，保留世界/owner/视觉 id+aux/歧义拒绝。语义替代尚需实机拖放验证，不宣称原函数等价已证实 |
| `FontHandle::getFont()` 消失 | 调试 HUD 借用 `mDefaultFont` 的 shared_ptr 并检查非空，沿用生产 HUD 已有的默认 bitmap font 策略；不构造 dummy FontHandle |
| 空 `mce::TexturePtr{}` | AmmoEffects 资源改为 `optional<TexturePtr>`，只用已开放的真实纹理构造函数，清理时 reset；BulletHoles 的可选诊断结果同样改为 optional。不伪造默认构造 |
| `ItemDescriptor::operator=` 返回 void | SDK 现为手写 `LLAPI ItemDescriptor& operator=(... const&)`；原赋值 hook 与显式签名断言改为引用返回，调用 origin 后返回原引用，保留桥传播代码。**现目标变成 LL helper，不能据此证明仍覆盖引擎所有赋值调用**，见下方风险 |
| `ItemDescriptor` 原仅声明 copy ctor | 26.60.3 仍无 copy/move 声明，保留 virtual destructor 与 unique_ptr 成员；本轮去掉 overlay 实测 `StackLimitProbe.cpp:178` 报 implicitly-deleted copy constructor，随后恢复 overlay，未虚构 native copy/move 符号 |
| 旧 `sizeof(ClientSkin)==0x160` | 实际 clang SDK layout dump 与编译诊断均为 **0x180 / 384**；更新原断言，另核对 skin info 为 328。不是按“增加 32”猜测 |

`ClientSkinInfoData::setLodSkinImage`、`generateBoneTransformMatrices` 不在当前生产调用中，未添加替代调用或 hook。secondary-base 成员指针处理与原有 hook 数量保持。

### ItemDescriptor 局部 header overlay：需主代理重点审阅

`xmake.lua` 仅对 `tacz` 生成 `build/sdk-overlay/mc/world/item/ItemDescriptor.h`：从当前已安装 SDK 原样读取，在默认构造后增加 **`ItemDescriptor(ItemDescriptor&&) = default;`**。仅允许 SDK 26.60.3，缺少原锚点即停止，不修改包缓存、不导出新 native symbol、不改布局/继承/vtable。实际 SDK `src/mc/world/item/ItemDescriptor.h:124/126/131` 分别为默认构造、LLAPI 赋值 helper、virtual destructor；没有 copy/move 构造。本轮无 overlay 的编译失败原始字节见 `evidence/26.60.3/build-server.raw`。

其目的仅是允许把原生 `getDescriptor()` 返回的 unique_ptr 所有权移动到 hook 的返回对象。`ll/api/base/Alias.h:110–112` 对该成员使用真实 `std::unique_ptr`，默认 move 不走 placeholder-by-value，不克隆、不调用缺失 native copy ctor。类本身为完整 16 字节多态声明。原 bridge 在返回前 publish，保存的 impl 指针在所有权移动后不变。

**风险**：这是本地 SDK 类声明扩展，而非上游正式修复；头文件 overlay 的长期维护、ODR 一致性与按值 hook ABI/生命周期仍须主代理审阅和新版本实机测试，不能仅凭编译通过认定安全。理想后续是上游提供正式 move/copy 支持并删除 overlay。本任务未提交 issue。

赋值 hook 也需独立核查：26.51.9 是 `MCAPI void operator=(...)`，26.60.3 仍是 LL 自身的 `LLAPI ItemDescriptor&` helper（源码 `src/mc/world/item/ItemDescriptor.cpp:3–7` 通过 `mImpl->clone()` 实现）。当前 `StackLimitProbe.cpp:222–230` 的既有 hook 指向这个 helper，但 **hook LL helper 不等于截获原生引擎赋值函数**；尚未证明 native assignment 对桥的传播覆盖。原 InternalItemDescriptor clone hook（第 215 行）仍在，但不能把它当全部赋值路径证明。主代理应重点审阅；本轮未新增 hook 或套旧 RVA。

### Cursor 替代依据与限制

`GunHud.cpp:340–346` 的既有实现要求 `Player::mCursorSelectedItemGroup` 中物品非空，且 `ContainerScreenController::mSelectedSlotData` 的 collection/index 等于静态 `mCursorSlotData()`，随后调用 `_getVisualItemStack`。26.60.3 SDK 分别提供 `Player.h:398`、`ContainerScreenController.h:66/298/227`；`_isCursorSelectedActive` 仍无声明。字段和可调用接口可由 SDK 及 client 链接成功确认，但 SDK 没有旧函数的行为定义；拖放、容器、快捷栏、相同 id/aux 不同 NBT 的等价性仍需用户实机验证。本轮未修改这段替代代码，也未开展实机。

### 用户 symbol_missing 工具

`symbol_missing.lua` 和 `symbol_missing.exe` 从主树原样复制，SHA256 分别：

- lua：`41A0BC2AF4782690764F11941D71760A80D2A03F883513BEF10E0FEAD39C0E32`
- exe：`8D5C351076FB99B0762462501F970D90B7AA24601F1BB45C2ED903C4CF72622C`

lua 入库；exe 继续被 `*.exe` 忽略、不提交，构建机需项目根或 PATH 提供工具。保留 `includes`；`add_rules("symbol_missing")` 从顶层移到 `target("tacz")`：原全局设置会令 `tacz-tests`/工具目标因不存在 `@levibuildscript/linkrule` 而失败。工具源码、`--no-fail --demangle` 和 report 参数未改。实测工具把根路径展开为 `symbol_missing.txt` / `.json` 两份文件，并非无扩展名文件。报告与真实 link 错误一致。

## LL 26.60 包握手

用户实测：`5990eec` 的 0.4.26 client 连接同版 BDS 时被断开，提示 server 缺少处理 DebugAck/Bullet/SyncedShooterData/BulletHole/HitDiagnostic/BulletPlacement/AmmoVisual/AnimationDebug/HitFeedback 的模组。这 9 个包实际都由客户端处理，原声明却继承 `Both`，因而错误地要求 BDS 也提供这些 handler。反向的 C2S 包同样会令 BDS 要求客户端的 Client handler 表包含服务端 handler。本轮修复静态声明；尚未再次进服，不能将编译成功写成实机修复已验收。

已核对 LL tag v26.60.3 的源码（快照在外部 `evidence/26.60.3-handshake/sdk/`）：

- `src/ll/api/network/packet/Packet.h:45–47` 默认 `Side=Both`、`Optional=false`；第 125–132 行用派生包的元数据注册；第 169–175 行 `PacketHandlerBase<D,P,Side=P::Side>` 默认按包方向注册 handler。**Side 表示处理/接收端，不是发送端或编译平台。**
- `PacketRegistrar.cpp:201–208` 的 `getRequiredPackets(side)` 选取包含该端且非 Optional 的已注册包。
- `src/ll/core/network/PacketPeers.cpp:229–234/298–316` 交换两端实际已处理的包 ID；`checkServer():325–340` 检查所需 Server 包，`checkClient():245–267` 检查所需 Client 包，缺失则拒绝连接。
- client target 编入 `src-server` 是为了内置服务器；其 Server handler 仍应注册在 Server 逻辑端，不能据此把 C2S 包设成 Both。没有真正需要 Both 的 TACZ 包。

逐包按实际 handler 所在文件核对如下；下表路径均相对仓库。`false` 使用基类默认值，普通玩法包仍 required，未用全体 Optional 来取消兼容性检查。

| 包 | 方向 / Side（接收端） | Optional | 实际 handler / 理由 |
| --- | --- | --- | --- |
| `AimPacket` | C2S / Server | false | `src-server/server/Shooter.cpp` AimHandler；瞄准意图，服务端权威状态必需 |
| `ShootSprintPacket` | C2S / Server | false | 同文件 ShootSprintHandler；射击时停止冲刺意图，正常玩法必需 |
| `DrawPacket` | C2S / Server | false | 同文件 DrawHandler；切枪通知，服务端读取自己的物品 |
| `ShootPacket` | C2S / Server | false | 同文件 ShootHandler；射击触发与频率校验 |
| `FireSelectPacket` | C2S / Server | false | 同文件 FireSelectHandler；切换开火模式 |
| `BoltPacket` | C2S / Server | false | 同文件 BoltHandler；拉栓意图 |
| `ReloadPacket` | C2S / Server | false | 同文件 ReloadHandler；开始换弹 |
| `CancelReloadPacket` | C2S / Server | false | 同文件 CancelReloadHandler；取消换弹 |
| `SyncedShooterDataPacket` | S2C / Client | false | `src-client/client/gameplay/ClientShooter.cpp` SyncedShooterDataHandler；射手状态同步 |
| `BulletPacket` | S2C / Client | false | `src-client/client/BulletExperiment.cpp` Handler；正常子弹出生/移除/运动元数据，虽在 Experiment 文件也不是纯调试包 |
| `BulletPlacementPacket` | S2C / Client | false | 同文件 PlacementHandler；正常原生位移前的有序 age/位置元数据 |
| `BulletHolePacket` | S2C / Client | false | `src-client/client/render/BulletHoles.cpp` Handler；弹孔同步 |
| `AmmoVisualPacket` | S2C / Client | false | `src-client/client/render/AmmoEffects.cpp` Handler；弹药视觉与尾迹元数据 |
| `HitFeedbackPacket` | S2C / Client | false | `src-client/client/ui/GunHud.cpp` HitHandler；命中/击杀 HUD 反馈 |
| `DebugActionPacket` | C2S / Server | true | `src-server/server/ServerProbe.cpp` ActionHandler；probe ping/观察请求，不驱动正式射击，缺少诊断 handler 不应拒绝登录 |
| `HoleDiagnosticPacket` | C2S / Server | true | `src-server/server/BulletSystem.cpp` HoleDiagnosticHandler；开启有限弹孔诊断窗口，不参与弹孔正常同步 |
| `DebugAckPacket` | S2C / Client | true | `src-client/client/ClientProbe.cpp` AckHandler；probe/HUD 日志回执，对端可无此诊断能力 |
| `HitDiagnosticPacket` | S2C / Client | true | `src-client/client/HitDiagnostic.cpp` HitDiagnosticHandler；管理命令启用观察，非命中反馈玩法包 |
| `AnimationDebugPacket` | S2C / Client | true | `src-client/client/animation/GunAnimation.cpp` AnimationDebugHandler；`/tacz anim` 调试播放，正式动画状态走正常同步 |

合计 19 包：Server 10（required 8 / Optional 2），Client 9（required 6 / Optional 3），Both 0。Optional 只解除“缺该诊断 handler 则登录失败”的约束，不保证缺失 handler 时调试功能仍可用，不改变鉴权或收发实现。正常玩法仍要求对端支持对应的 14 个 required 包，不能宣称无客户端模组或旧版误声明 Both 的模组也能连接。用户复测应同时替换本轮两端产物。

回归检查：新增 `src/net/PacketContract.cpp`，对全部 19 个真实包类型逐个 `static_assert(Side==预期 && Optional==预期)`，由现有 `src/**.cpp` glob 在 server/client target 各编译一次；没有将 LL 注册器和游戏依赖引入纯逻辑 `tacz-tests`。删除 Side 声明以恢复 Both、把玩法包设为 Optional 或反向声明均会触发断言并编译失败。两端全量构建日志均包含该 TU，纯逻辑测试保持 484 用例 / 1,330,026 断言全通过。包类名、CustomPacketId/PacketVersion 默认值、字段、read/write 字节协议原样保留。

## 缺失符号：严格区分端与声明标记

**本轮包握手修复后的双端缺失均为 0**，[server 报告](port-26.60/26.60.3-handshake/symbol_missing-server.json) / [client 报告](port-26.60/26.60.3-handshake/symbol_missing-client.json)；[构建/测试退出码](port-26.60/26.60.3-handshake/exit-codes.json) 全为 0。完整原始输出见外部 `evidence/26.60.3-handshake/`。以下保留原 vftable 路线的失败证据及恢复依据，不能将历史缺失数当作本轮结果。

### 客户端符号（只属于 client）

**当前剩余 0 项。** 初轮 `TexturePtr()` 是 client default ctor 缺失声明实现，无 MCAPI 标记；已用 optional 避免空构造，不列待申请。

### 双端符号

原 vftable 路线曾在 server 缺下列一项；其装饰名直接复制自真实链接器输出。当前 server 不再引用该符号，client 保留原引用并可链接；不代表 LL 已修复导出。

| 链接器原样 symbol | 实际缺失端 / 依据 |
| --- | --- |
| `__imp_?$vftable@TargetBlock@@SAPEAPEAXXZ` | **只有 server 链接缺失**，但符号类型属于双端；source `src/mc/world/level/block/TargetBlock.h:72`，无端限制，**MCAPI**。client 实际可解析，server 包/prelink 库仍缺失，不应当作 MCNAPI 重复申请 |

临时方案之前的原始链接文本已随源码保存：

- [26.60.3 server linker 原文](port-26.60/26.60.3/linker-server.txt)（1 LNK2019 + LNK1120）。
- [server symbol_missing](port-26.60/26.60.3/symbol_missing-server.json) 缺 1 项、39 objects；[client symbol_missing](port-26.60/26.60.3/symbol_missing-client.json) 缺 0 项、62 objects。工具装饰名不含 import 前缀，不能冒称链接器拼写。
- 完整构建原始字节与 SDK 快照在外部 artifact 的 `evidence/26.60.3/`。server 原文从权威 `build-server-final.raw` 中按 gb18030 提取，保留链接器实际拼写（包括不寻常的 `union argetBlock`）；client 构建后再重放 server link 曾因 prelink 库已替换而报 LNK1181，该重放无效，不作为本次 server 构建证据。
- 26.60.1 的旧 [client](port-26.60/linker-client.txt) / [server](port-26.60/linker-server.txt) linker 与根目录旧 JSON 原样保留，仅属历史。

26.60.3 中 `ActorDamageByChildActorSource` 构造/析构双端已解析，SDK shared 头的 ctor / `$ctor` / `$dtor`（第 60/70/76 行）现为 MCAPI，不再列为待申请项。

保留原射手与 projectile 的伤害归属。用户本轮明确批准 server 按规范方块 ID 判断靶方块；代码只在 `TACZ_SERVER` 分支执行，非 server 的 include 和 vftable 实现保持原路径。SDK `Block.h:62` 的 `getTypeName()` 是内联转发，`BlockType.h:334` 为 LLNDAPI，`BlockType.cpp:6` 从 `mNameInfo->mFullName` 返回名称，无需新增游戏导出或 hook。按 ID 的资格判断与按 native 类型判断不同，不宣称运行时完全等价；修复后恢复 server vftable 并重新双端构建/测试。没有针对 `holeTarget` 的纯逻辑测试，未新建模拟测试；构建验证不代替实机靶方块回归。**未 RVA、未新增 hook、未 strip MCNAPI；本任务未提交 issue。**

证据等级：SDK 声明与真实 linker 缺失为确凿构建证据；目标 26.60 游戏中的 native 函数存在性、具体地址与 server vftable 可用性**未验证**，未静态分析用户 exe/他人 IDA/运行游戏，故这些记录不是可直接提交的已核实申请稿。

## 布局核对

下列详细 layout dump 属于前轮 26.60.1 的编译证据，保留在历史 `evidence/layout.*`；本轮 26.60.3 client 全量编译中的既有 size 断言通过，但没有重跑完整 offset dump，不将历史 dump 冒充 26.60.3 native 布局验证：

| 类型 / 成员 | 实测 SDK 布局 |
| --- | --- |
| `ClientSkin` | sizeof=384、align=8 |
| `mInitialized` / `mIsLoadingGeometry` / `mReferenceCount` | offset 0 / 1 / 4 |
| `mEntity` | offset 8，storage 32 |
| `mSkinInfoData` | offset 40，storage 328 |
| `mClientSkinGeometryGroup` | offset 368，shared_ptr 16 |
| `ClientSkinInfoData` | sizeof=328、align=8；`mLodSkinProfileHash` offset 288，`mValid` offset 320 |
| `mce::ClientTexture` | 实际完整类型 sizeof=24、align=8；ResourcePointer primary base，`mResourcePointerBlock` offset 8。不要把某成员 storage 16 误报为整个类型 16 |
| `GeometryPtr` | 不再为空，声明 `mGeometryInfoPtr` shared_ptr 与虚析构；未引入按值调用 |
| `FrameUpdateContext` | 不再为空，继承 `FrameUpdateContextBase`，具名 render/context/texture/tessellator 字段；未构造、未新增 frameUpdate hook |
| `SkinProcessingRequest` / `PersonaNetworkHandlerDelegate` | 已补请求/RemoteAppearance 等具名成员；不等于 ThreadOwner 跨线程权限与最新皮肤 publication 已被证明 |

证据仅证明 SDK 编译布局，不证明 native runtime 契约。本轮保留 skin owner、subclient、dirty/loading、resource validity 与 generation 门禁，不把经典皮肤调查扩成新功能。

## 服务端目录与版本

- `tooth.json` server placement 改 `mods/tacz/`；client 本来就是相同路径。
- 全仓库 tracked 脚本、`tools/e2e`、README、文档已搜索 `plugins`，旧实际安装引用只有 tooth 与 ROADMAP 旧升级条目，均已更新。没有修改用户机器的目录。
- xmake、tooth、BP/RP header/modules/dependency、manifest 测试同步 **0.4.26**；pack UUID 不变，manifest 模板仍由 modpacker代入版本。没有功能 bump，曳光弹顺延 **0.4.27+**。

## 产物与复现

外部产物与证据目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/port-2660-artifacts`。

- `server/tacz/{tacz.dll,tacz.pdb,manifest.json}`、`client/tacz/{tacz.dll,tacz.pdb,manifest.json}`：本轮 Release 产物，manifest 版本 0.4.26、platform 对应。
- `packs/{behavior_packs,resource_packs}`：从项目 tracked packs 原样复制的 25 个文件，BP/RP header/modules 与 BP→RP 依赖均为 0.4.26，UUID 保持不变。
- `STATUS.json`：双端构建/缺失符号/测试/staging 状态与产物哈希，明确未部署/未实机验收。
- `evidence/26.60.3-handshake/`：本轮两端构建、测试、symbol_missing、真实进程退出码、全部包声明/断言与 LL 握手源码快照。
- `evidence/26.60.3-target-id/`：前轮靶方块临时方案的构建与 SDK 证据；该轮产物、报告和哈希清单已归档到 `evidence/history-26.60.3-target-id/`，本轮未覆盖旧 evidence。
- `evidence/26.60.3/`：临时方案之前的 client 成功/server 失败记录，保留不覆盖。旧状态、报告、文档副本与哈希清单已另存 `evidence/history-26.60.3-pre-target-id/`。
- `evidence/history-26.60.1/`：旧 server/client 占位目录、packs、旧报告与旧 SHA256SUMS 已整体归档。`evidence/` 根下原日志/布局文件仍属 26.60.1，未覆盖或删除。
- 最终 `bin/tacz/` 对应 client；server 产物在切换 client 前已 stage，没有被后续构建覆盖。没有复制到游戏实例。
- `SHA256SUMS.txt` 记录全部产物、packs、证据与文档文件哈希（清单自身除外）；旧数据清单单独归档。

| 当前产物文件 | SHA256 |
| --- | --- |
| server `tacz.dll` | `03425182233A1ADFCD09C7EDBC9D5A1D3B7E25B6209138562953D8219165940A` |
| server `tacz.pdb` | `24374D8747ED2E3E266E223A4AE1F87663DBAEB7394CEE0A815F6E0C53201FA1` |
| server `manifest.json` | `126B6A8CC45D10FA2422345D1511BE122EB5480018ED0989D3E1D31A55EAD0A9` |
| client `tacz.dll` | `BC2012E9DFC350D4295A8A6313843275CB0A5D18439EF927B966B4A38CF2D078` |
| client `tacz.pdb` | `4B41FF46F8AD4C824E4F88ED386069745F6DC83921AC03411C7778C8680D0A89` |
| client `manifest.json` | `AA31FC36439E4CAF38F77D782D48D09EA1B60FB24F3959D1072EA709C872286D` |

### Packs 的安装位置（仅说明，未执行部署）

客户端和 BDS 都需要 BP 与 RP：BP 定义物品/实体且声明 RP 依赖；RP 包含物品图标、子弹模型、粒子和语言资源。将同一份 `packs/` 下的两个目录内容分别放入目标实例 `mods/tacz/`，与对应平台 DLL/PDB/manifest 同级：

| stage 来源 | 客户端实例内相对路径 | BDS 实例内相对路径 |
| --- | --- | --- |
| `packs/behavior_packs/tacz_bp/` | `mods/tacz/behavior_packs/tacz_bp/` | `mods/tacz/behavior_packs/tacz_bp/` |
| `packs/resource_packs/tacz_rp/` | `mods/tacz/resource_packs/tacz_rp/` | `mods/tacz/resource_packs/tacz_rp/` |

即客户端根 `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/`、BDS 根 `F:/Games/Minecraft/BDS/LeviLamina-bedrock-server-1.26.60/` 各自的上述相对路径。不要多套一层 `packs/`。依据项目 `tooth.json` 的 `mods/tacz/` placement、LL 26.60.3 `src/ll/api/mod/Mod.cpp:48–49` 的包目录，以及 `src-client/ll/core/main_win.cpp:147–155` / `src-server/ll/core/main_win.cpp:330–338` 对模组 BP/RP 的注册；源码快照已保存。安装 tooth 的 DLL 包本身没有 packs placement，手工组装时需同时复制这两类包。无需拷贝用户存档或世界包列表。

配置命令两端分别执行，server 先，最后恢复 client：

```powershell
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build -rvD tacz
xmake f -y -p windows -a x64 -m release --target_type=client
xmake build -rvD tacz
xmake build tacz-tests
xmake run tacz-tests
```

前轮处理 8 类编译迁移问题、保留必要 overlay，随后用户批准 server 靶方块 ID 临时判断以解除最后一项链接阻塞。本轮再修正 19 包的握手方向/Optional 声明，按 server 全量 Release → stage server → client 全量 Release → stage client → tacz-tests 执行，双端编译/链接退出 0、缺失符号均为 0，19 个包的编译期断言双端通过；测试 484 用例 / 1,330,026 断言全通过，0 失败/跳过，build/run 退出 0。最终 xmake 保持 `target_type=client`、Release。进服修复需用户替换两端产物后复测。

PowerShell 的 `*>` 会用 UTF-16 写日志，并把测试预期 sol2 异常 stderr 当作 shell error；最终用 Python subprocess 原始字节捕获并确认测试真实退出码 **0**。sol2 的无效脚本/overflow/参数错误是已有负向测试，不是失败。

## 风险、下一步与用户实机清单

1. **用户向 LL 报告 server TargetBlock 导出缺陷**；本任务不发 issue。导出修复后恢复 `holeTarget()` server vftable 判断，并重新 server → client Release、测试、staging；client vftable 路线一直保留。临时 ID 判断需用户实机确认靶方块命中与红石信号。
2. overlay 的 ODR/按值 hook ABI、LL helper 对原生赋值路径的覆盖、cursor 替代等价性仍需主代理审阅/用户实机，双端链接成功不解决这些风险，也不等于已发布验收。
3. 用户自行将 `F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2` 与 `F:/Games/Minecraft/BDS/LeviLamina-bedrock-server-1.26.60` 的 LL 从用户告知的 `26.60.2+ec76722309` 升至 26.60.3。本任务未访问或更改两个实例，未自行下载 BDS，部署不在本次授权范围。
4. 用户已在 `5990eec` 两端 0.4.26 上报告进服因包握手失败；本轮修正声明但未重新实机。由用户同时替换本轮 client/server，再复测 hi2 连接 BDS、重连、单人内置服务器逻辑端分发，以及调试能力缺失时的 Optional 行为。未重新读取 exe hash，不将旧 hash 用作实例已升级的证明。
5. 枪/手臂：切枪、ADS、冲刺/蹲下/换弹、HUD 字体与文字、默认 Steve/Alex 及宽细手臂回退；不放宽经典皮肤 owner 门禁。菜单换肤、资源重载、正常/deferred/RTX 后端分别回归；袖层已有实验效果另行记录，不把旧结果算新 SDK 通过。
6. 物品/伤害：背包/快捷栏/容器拖放 cursor 图标与 tooltip、相同 id/aux 不同 NBT 枪/弹药身份、堆叠上限与桥 errors、射手归属/爆头/穿甲/死亡文本、靶方块红石信号。
7. 粒子/弹孔：campfire active-RP JSON/纹理读取、命名粒子原生初始化确认、首段/连续/淡出/预算、AWP/RPG、子弹贴图与弹孔、资源/世界 generation 退出清理。读取字节可 parse 不等于 native registry 加载成功，必须检查当前已有 acknowledgment。
8. BDS：确认 `mods/tacz` 加载、命令重注册、带/不带 client mod 的联机协商、两人射击/弹药同步/伤害归属与退出重连。单人实测不能替代 BDS 验收。

没有部署、启停游戏/BDS、push、合 dev、新 hook、RVA、placeholder-by-value、issue 提交；没有接触 hi3、他人 IDA 或用户存档。主树保持用户原有 xmake 改动与 symbol_missing 文件。
