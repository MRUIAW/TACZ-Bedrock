# 0.4.26 — LeviLamina 26.60.1 / Minecraft 1.26.60 移植

日期：2026-11-05。**进行中，链接阻塞，未发布、未部署、未实机验收。**

## 结果与环境

| 项目 | 结果 |
| --- | --- |
| 分支 / 基线 | `port-2660`，从 dev `6546514` 创建 |
| SDK | 标准 `add_requires("levilamina 26.60.1", {configs={target_type=...}})` 成功，无需 hash 回退 |
| SDK 源码 commit | `4b37628c65019ca0c93bc2c6f0bd45d7d009dcd9`（已核对 xmake 下载源码） |
| 工具链 | Windows x64 Release，clang-cl 22、MSVC 14.51 link、MD、C++20 |
| Client | 全量编译 62 个对象成功，0 条编译 error；链接 LNK1120，2 个未解析符号 |
| Server | 全量编译 39 个对象成功，0 条编译 error；链接 LNK1120，3 个未解析符号 |
| 纯逻辑测试 | `tacz-tests` 构建成功，484 用例 / 1,330,026 断言，0 失败、0 跳过，真实进程退出码 0 |
| 其它工具 | `tacz-pack-audit`、`tacz-pack-resolve` 构建成功，未运行部署或联机脚本 |
| DLL/PDB | **没有成功产物，不得部署残留/不完整 linker 输出** |

SDK 安装目录（相对 `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.1/`）：

- client：`ab02b550cc5e4957904b435aafc53e6c/include`，`LL_PLAT_C`；自动依赖 `bedrockdata v26.60.5-client.7`。
- server：`5df4e2c3be79453a810d243900a47b9b/include`，`LL_PLAT_S`；自动依赖 `bedrockdata v26.60.6-server.7`。
- prelink v0.8.8，未手写 bedrockdata 替代依赖或变更全局 SDK 缓存。

## API 迁移（旧 → 26.60.1）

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
| `ItemDescriptor` 原仅声明 copy ctor | 26.60.1 删除 copy 声明、保留 virtual destructor 与 unique_ptr 成员，因而既不可 copy 也无隐式 move；现有按值 hook 返回局部 descriptor 无法编译。见下节本地 overlay，未虚构 native copy/move 符号 |
| 旧 `sizeof(ClientSkin)==0x160` | 实际 clang SDK layout dump 与编译诊断均为 **0x180 / 384**；更新原断言，另核对 skin info 为 328。不是按“增加 32”猜测 |

`ClientSkinInfoData::setLodSkinImage`、`generateBoneTransformMatrices` 不在当前生产调用中，未添加替代调用或 hook。secondary-base 成员指针处理与原有 hook 数量保持。

### ItemDescriptor 局部 header overlay：需主代理重点审阅

`xmake.lua` 仅对 `tacz` 生成 `build/sdk-overlay/mc/world/item/ItemDescriptor.h`：从当前已安装 SDK 原样读取，在默认构造后增加 **`ItemDescriptor(ItemDescriptor&&) = default;`**。仅允许 SDK 26.60.1，缺少原锚点即停止，不修改包缓存、不导出新 native symbol、不改布局/继承/vtable。

其目的仅是允许把原生 `getDescriptor()` 返回的 unique_ptr 所有权移动到 hook 的返回对象。`ll/api/base/Alias.h:110–112` 对该成员使用真实 `std::unique_ptr`，默认 move 不走 placeholder-by-value，不克隆、不调用缺失 native copy ctor。类本身为完整 16 字节多态声明。原 bridge 在返回前 publish，保存的 impl 指针在所有权移动后不变。

**风险**：这是本地 SDK 类声明扩展，而非上游正式修复；头文件 overlay 的长期维护、ODR 一致性与按值 hook ABI/生命周期仍须主代理审阅和新版本实机测试，不能仅凭编译通过认定安全。理想后续是上游提供正式 move/copy 支持并删除 overlay。本任务未提交 issue。

赋值 hook 也需独立核查：26.51.9 是 `MCAPI void operator=(...)`，26.60.1 则是 LL 自身的 `LLAPI ItemDescriptor&` helper（源码 sibling `.cpp` 通过 `mImpl->clone()` 实现）。当前保留原 hook 名/数量并适配它的声明，但 **hook LL helper 不等于截获原生引擎赋值函数**；尚未证明 native assignment 对桥的传播覆盖。原 InternalItemDescriptor clone hook 仍在，但不能把它当全部赋值路径证明。主代理应重点审阅，若需要另一 native 入口只能另行核实/授权，不能新增 hook 或套旧 RVA。

### 用户 symbol_missing 工具

`symbol_missing.lua` 和 `symbol_missing.exe` 从主树原样复制，SHA256 分别：

- lua：`41A0BC2AF4782690764F11941D71760A80D2A03F883513BEF10E0FEAD39C0E32`
- exe：`8D5C351076FB99B0762462501F970D90B7AA24601F1BB45C2ED903C4CF72622C`

lua 入库；exe 继续被 `*.exe` 忽略、不提交，构建机需项目根或 PATH 提供工具。保留 `includes`；`add_rules("symbol_missing")` 从顶层移到 `target("tacz")`：原全局设置会令 `tacz-tests`/工具目标因不存在 `@levibuildscript/linkrule` 而失败。工具源码、`--no-fail --demangle` 和 report 参数未改。实测工具把根路径展开为 `symbol_missing.txt` / `.json` 两份文件，并非无扩展名文件。报告与真实 link 错误一致。

## 缺失符号：严格区分端与声明标记

### 客户端符号（只属于 client）

**当前剩余 0 项。** 初轮 `TexturePtr()` 是 client default ctor 缺失声明实现，无 MCAPI 标记；已用 optional 避免空构造，不列待申请。

### 双端符号

以下三条直接复制自真实链接器输出，未手写装饰名；析构没有 `__imp_`，不得人为补前缀。

| 链接器原样 symbol | 实际缺失端 / 依据 |
| --- | --- |
| `__imp_??0ActorDamageByChildActorSource@@QEAA@AEBVActor@@0W4ActorDamageCause@Legacy@SharedTypes@@@Z` | **client + server**；SDK source `src/mc/world/actor/ActorDamageByChildActorSource.h:60–64`，无 `LL_PLAT_C/S` 限制，仍为 **MCNAPI** |
| `??1ActorDamageByChildActorSource@@UEAA@XZ` | **client + server**；同 shared 头第 54 行 virtual destructor，无端限制；直接析构无 MCAPI，`$dtor` 第 76 行仍 **MCNAPI**，未用另一个未开放 thunk 替换 |
| `__imp_?$vftable@TargetBlock@@SAPEAPEAXXZ` | **只有 server 链接缺失**，但符号类型属于双端；source `src/mc/world/level/block/TargetBlock.h:72`，无端限制，**MCAPI**。client 实际可解析，server 包/prelink 库仍缺失，不应当作 MCNAPI 重复申请 |

原始链接文本已随源码保存：

- [client linker 原文](port-26.60/linker-client.txt)（2 LNK2019 + LNK1120）。
- [server linker 原文](port-26.60/linker-server.txt)（3 LNK2019 + LNK1120）。
- 同目录 `symbol_missing-client.json`、`symbol_missing-server.json` 为工具的 object 归属证据，装饰名不含 import 前缀是该工具格式，不能冒称链接器拼写。
- 完整 build 输出、direct linker 原始字节及 SDK header 快照在外部 artifact 的 `evidence/`，见下节。

`ActorDamageByChildActorSource` 用于原射手与 projectile 的伤害归属。不能为链接而降级成无射手来源、切换成不等价父 actor 来源或手工构造 vtable。TargetBlock 是既有靶方块处理，不因 server 缺失而撤销功能。**未绕过、未 RVA、未新增 hook、未 strip MCNAPI。** 本轮只保留基线调用收集诊断，不新增 unavailable 调用；当前不可发布。

证据等级：SDK 声明与真实 linker 缺失为确凿构建证据；目标 26.60 游戏中的 native 函数存在性、具体地址与 server vftable 可用性**未验证**，未静态分析用户 exe/他人 IDA/运行游戏，故这些记录不是可直接提交的已核实申请稿。

## 布局核对

只读实际 26.60.1 client headers，另用同一 Release clang 参数编译 layout TU（退出 0）并保存 `-fdump-record-layouts`：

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

外部交付目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/port-2660-artifacts`。

- `server/tacz/STATUS.json`、`client/tacz/STATUS.json`：明确标注 link-blocked / 不可部署，不伪装成有 DLL/PDB 的包；仅保存 `manifest.pending.json` 模板代入结果供审阅。
- `packs/`：版本一致的 BP/RP；尚未新版本实机验证。
- `evidence/`：两端完整日志/原始字节、原样 linker 文本、symbol_missing 报告、SDK 快照、layout dump、测试与工具构建输出。
- `SHA256SUMS.txt`：交付文件逐个 SHA256；两端 DLL/PDB 哈希为 **N/A（链接失败）**。

配置命令两端分别执行，server 先，最后恢复 client：

```powershell
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build -rvD tacz
xmake f -y -p windows -a x64 -m release --target_type=client
xmake build -rvD tacz
xmake build tacz-tests
xmake run tacz-tests
xmake build tacz-pack-audit tacz-pack-resolve
```

初轮 xmake 遇首个失败即停，未声称初轮覆盖全部源文件；随后单独编译 src-client/src-server 与 skin/HUD 并逐轮修复。已观察 **8 类编译迁移问题**：descriptor 返回/赋值、packet handler、drawText、cursor、skin size、font、resource load、modifier。最终两端全量编译诊断为 0 error；client 缺失符号 3→2，server 为 3（无额外 server 编译 error）。

PowerShell 的 `*>` 会用 UTF-16 写日志，并把测试预期 sol2 异常 stderr 当作 shell error；最终用 Python subprocess 原始字节捕获并确认测试真实退出码 **0**。sol2 的无效脚本/overflow/参数错误是已有负向测试，不是失败。

## 风险、下一步与用户实机清单

1. **先由主代理处理剩余符号及审阅 overlay/cursor 替代**：伤害来源仍 MCNAPI；server TargetBlock 已 MCAPI 但库不含。需要核对对应游戏端函数存在性，再决定反馈上游/更新 SDK；本任务不发 issue。不应合并为可发布升级或部署不完整 DLL。
2. 符号补齐后重新 server → client 全量 Release、测试与 staging，记录真正 DLL/PDB SHA256；保留当前原始失败证据。layout/header overlay 与 `PacketSide` 生命周期是重点审阅项。
3. 用户提供/确认 **BDS 1.26.60 的确切版本与目录**，不自行下载 BDS。构建成功后才由主代理部署至双方 `mods/tacz/`。
4. Client 用户实机（指定 **hi2 1.26.60.05 / LL 26.60.1**，exe SHA256 `D52FC92C6651CD553F1CB83E57AC68E4B062DD204C25ECA4CBE3C2BAAE2C1567`，未由本任务重新读取）：启动/模组加载、主菜单 idle、进世界/退世界/重进、单人内置服务器命令与发包。
5. 枪/手臂：切枪、ADS、冲刺/蹲下/换弹、HUD 字体与文字、默认 Steve/Alex 及宽细手臂回退；不放宽经典皮肤 owner 门禁。菜单换肤、资源重载、正常/deferred/RTX 后端分别回归；袖层已有实验效果另行记录，不把旧结果算新 SDK 通过。
6. 物品/伤害：背包/快捷栏/容器拖放 cursor 图标与 tooltip、相同 id/aux 不同 NBT 枪/弹药身份、堆叠上限与桥 errors、射手归属/爆头/穿甲/死亡文本、靶方块红石信号。
7. 粒子/弹孔：campfire active-RP JSON/纹理读取、命名粒子原生初始化确认、首段/连续/淡出/预算、AWP/RPG、子弹贴图与弹孔、资源/世界 generation 退出清理。读取字节可 parse 不等于 native registry 加载成功，必须检查当前已有 acknowledgment。
8. BDS：确认 `mods/tacz` 加载、命令重注册、带/不带 client mod 的联机协商、两人射击/弹药同步/伤害归属与退出重连。单人实测不能替代 BDS 验收。

没有部署、启停游戏/BDS、push、合 dev、新 hook、RVA、placeholder-by-value、issue 提交；没有接触 hi3、他人 IDA 或用户存档。主树保持用户原有 xmake 改动与 symbol_missing 文件。
