# 0.4.70：第一人称手臂皮肤的只读线程诊断

版本环境：MC 1.26.60 / LeviLamina 26.60.7，2026-11-14。实现与离线检查不能替代实机线程证据；本版本不推进阶段 6 的绑定状态。

## 实机结果（2026-11-14，hi2，用户，共 5 条 `[skin-thread]`，开镜时无法输入命令故未采）

命令线程与已记录的渲染线程是同一线程（`commandSameRender=true`）。

| 次序 | 场景 | 路径① initialized / ownerThreadHash / threadCheckIndex | 路径② | 两路径同一对象 |
| --- | --- | --- | --- | --- |
| 1 | 刚进世界 | 108 / 4152043292067631334 / 544042866 | 同路径① | 是 |
| 2 | 同世界稍后 | 0 / 0 / 0 | 同路径① | 是 |
| 3 | 换皮肤中 | 0 / 5436486313599315864 / 1113325568 | 0 / 0 / 0，useCount=1 | 否 |
| 4 | 新世界 | 128 / 7209163692234935599 / 3986841600 | 0 / 0 / 0，useCount=1 | 否 |
| 5 | 同世界稍后 | 128 / 7209163692234935599 / 3986841600 | 0 / 0 / 0，useCount=1 | 否 |

解读（**推断，未经 IDA 或字节转储证实**）：`mThreadIdInitialized` 声明为 `bool`，读到 108、128；`threadCheckIndex` 读到 544042866（字节 `72 6F 6D 20` = ASCII "rom "）、1113325568（浮点 55.0）、3986841600（`0xEDA26000`，像指针低 32 位）。这些值不像线程标记，更像把别的数据（例如末尾 `std::string` 的内联缓冲）当成了标记。指针本身有效（`implPresent=1`、`useCount≥1`），问题在标记所在偏移，即头文件里的 `ThreadOwner<SerializedSkinImpl,0>` 布局可能与运行时不一致。因此 0.4.20/0.4.24 的 `different-thread` 拒绝很可能是误判，而不是对读取安全性的证据。路径②在新世界里是另一个对象且标记为 0，不能当作读取本地玩家皮肤的入口。**LL 开发者随后确认（用户转述，附 `ThreadOwner.h` 截图）**：新版头文件把 `mThreadIdInitialized`、`mThreadId`、`mThreadCheckIndex` 三个成员删除，只保留 `mObject`，要求直接读 `mObject`、忽略其余成员。这与上面的推断一致：我们读到的"标记"是 `mObject` 之后的堆内存，不是线程信息。`mObject` 位于偏移 0，所以不改 SDK 头文件、直接读 `owner->mObject` 就是正确的；只要不读那三个字段即可。0.4.20/0.4.24 的 `different-thread` 拒绝因此作废。后续见 0.4.72（去线程门，直接读 `mObject`）。`/taczskin threads` 仍会读那三个越界字段，0.4.72 同步去掉。

| 项目 | 源码确定 | 待实机 / 未知 |
| --- | --- | --- |
| 目的 | 对比两条皮肤路径的 ThreadOwner 标记、命令线程、既有渲染线程及全局 skin update 线程 | 哪条路径在何时有合法读取窗口 |
| 触发 | 客户端 `/taczskin threads` 每执行一次打一条 `[skin-thread]`；默认不采样，无常驻开关 | 三个场景的日志 |
| 范围 | 不新增 hook、网络包或每帧工作；不改渲染函数、返回值、原有日志与默认纹理选择 | 引擎内部写入与同步契约 |
| 内容 | 只读容器/指针存在性、计数、线程标记和身份比较；本命令完全不访问 `mObject`，`metadataRead=0` | 不读图片像素、几何 JSON，也不读取 full ID / arm type / geometry name |

## 背景与两条路径

旧实机记录：2026-11-04 的 9 次本地皮肤读取全部被 owner 门禁拒绝，分别是 `uninitialized` 或 `different-thread`；全局 update 与 render 相同也不能证明该皮肤 owner 可读。证据见 `docs/SKIN-0.4.24.md:65`。

LL 开发者提供了以下思路。开发者说明服务端层面并非实时，客户端尚未研究；这是调查线索，并非客户端线程安全保证。

| 路径 | LL 提供的思路 | 本次实现（源码确定） |
| --- | --- | --- |
| ① 本地玩家 | `getClientInstance -> getLocalPlayer -> mSkin` | `ll::service::getClientInstance()`、`client->getLocalPlayer()`、`player->mSkin.get()`；再按引用读取 `mSkinImpl`。见 `src-client/client/render/SkinTextureSource.cpp:126`、`:163`、`:149` |
| ② 玩家列表 | `getMultiPlayerLevel -> getPlayerListManager -> mPlayerList[自己的 uuid] -> mSkin` | 沿用客户端 `client->getLevel()`（`:128`），调用 `const Level::getPlayerList()` 虚函数取列表，以 `player->getUuid()` 调用 const `find`（`:166`）；仅取找到项的 `mSkin` 引用地址（`:169`）。没有调用 manager 的 MCNAPI helper，也没有复制/移动 `PlayerListEntry` |

实现对路径②使用 Level 的公开虚函数访问列表，不通过 `$getPlayerList` thunk，不取任意首项，不用 `operator[]` 插入。SDK 自带 UUID 的 hash 和 equality，直接 `unordered_map::find`；并未修改 SDK。列表与 manager 内部表的引擎实现、更新时机及实时性仍待核实，不将头文件声明等同于同步契约。

## SDK 事实

下表路径均相对于只读 SDK 根目录 `C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include/mc`。

| 文件:行 | 声明确定的事实 | 使用限制 |
| --- | --- | --- |
| `world/actor/player/Player.h:403` | `mSkin` 是 `unique_ptr<SerializedSkinRef>` | 仅观察指针 |
| `world/actor/player/Player.h:248` | `getUuid()` 是 LLNDAPI，返回 const UUID 引用 | 用作查找键；`:240` 另有 `getClientSubId()`，本次不需要 |
| `world/level/Level.h:1315` | `getPlayerList() const` 是虚函数，返回 const unordered_map 引用 | 不调用 MCNAPI thunk |
| `world/level/Level.h:1321` | 有 `getPlayerListManager()` 虚函数 | 本次选上行列表访问器 |
| `world/level/PlayerListManager.h:27` | 公开 `mPlayerList` 字段是 UUID 到 PlayerListEntry 的表 | `:75` 的 `tryGetPlayerEntry` 为 MCNAPI，禁止调用 |
| `world/actor/player/PlayerListEntry.h:28` | `mSkin` 按值存储 SerializedSkinRef | 只取 const 引用/指针；不复制 entry，不调用 `:49` 的 clone 或 `:51` 的移动赋值 |
| `world/actor/player/SerializedSkinRef.h:35` | `mSkinImpl` 为 shared_ptr<ThreadOwner<SerializedSkinImpl,0>> | 不调用 SerializedSkinRef 任何成员函数（包括 isValid）；`.get()` 是 TypedStorage/shared_ptr 的访问 |
| `util/ThreadOwner.h:10` | mObject、mThreadIdInitialized、mThreadId、mThreadCheckIndex 公开 | 公开不等于跨线程可读 mObject；本次完全不触碰 mObject |
| `platform/UUID.h:28`、`:66` | 内联 UUID 相等比较及 std::hash 特化 | const `find` 可用，无额外 MC 符号 |

原有 `readable()` 仍要求 owner 非空、线程标记初始化且 `mThreadId == std::this_thread::get_id()` 才返回 `mObject`（`src-client/client/render/SkinTextureSource.cpp:85`）。诊断不绕过此门，甚至在通过时也不读取对象内容。

## 命令与日志

命令注册见 `src-client/client/render/GunRenderer.cpp:1267`；快照实现见 `src-client/client/render/SkinTextureSource.cpp:123`。无世界 token 时返回 `No world session`；客户端身份不匹配、无 Level/LocalPlayer 时返回 `No active local player/world session`，均不打快照。日志前再次校验 world token。

```text
/taczskin threads
Skin thread snapshot logged: [skin-thread]
```

| 字段 | 含义与判读 |
| --- | --- |
| `world` | 当前 TACZ 世界会话 token |
| `commandThreadHash` | 本次 handler 所在线程的 ID 哈希；不能仅凭名称称为客户端 tick 线程 |
| `renderThreadHash` / `renderObserved` | 原 `findRenderSkinTexture()` 记录的首次 render thread；未记录为 0/false。读取位置 `SkinTextureSource.cpp:136`；原记录位置 `:235` |
| `commandSameRender` | 直接比较 thread::id；哈希碰撞不会影响判定 |
| `lastGlobalUpdateThreadHash` / `updateObserved` / `commandSameGlobalUpdate` | 复用已有 update observer 的最后线程记录；该 update 可能属于别的皮肤，不证明本地 owner 可读 |
| `path1.skinRefPresent` | 本地玩家 unique_ptr 非空 |
| 两路 `implPresent` / `useCount` | shared_ptr 是否有对象、当前引用计数；按引用读取，不为采样增加 use_count |
| 两路 `initialized` / `ownerThreadHash` / `threadCheckIndex` | 直接记录 ThreadOwner 的三个标记；默认 thread::id 输出 hash=0，未初始化但非默认 ID 仍保留其 hash。未初始化时该 ID 无权限含义 |
| 两路 `sameCommand` / `state` | thread::id 原始相等结果，以及优先拒绝 missing/uninitialized 的判定：`owner-missing` / `owner-uninitialized` / `same-as-command-thread` / `different-thread` |
| 两路 `sameRender` / `renderState` | 直接比较 owner 与已记录 render ID；判定同样先检查 present/initialized，再检查 renderObserved |
| `path2.tableSize` / `found` | 列表大小，是否按本地 UUID 找到自身 |
| `path2.sameControlBlock` / `samePointer` / `relation` | 两次 `owner_before` 比较控制块，`.get()` 比较对象指针；只有两路均非空且两者均相同才是 `same-owner-object-as-path1` |
| `metadataRead=0` | 未读取 mObject 的任何内容；不打印 UUID、玩家名或皮肤内容 |

以下仅为**格式示意，非实机结果**（顶层 bool 由 logger 格式化为 true/false，纯标量报告内部为 0/1）：

```text
[skin-thread] world=1 commandThreadHash=101 renderThreadHash=202 renderObserved=true commandSameRender=false lastGlobalUpdateThreadHash=202 updateObserved=true commandSameGlobalUpdate=false path1=[skinRefPresent=true implPresent=1 useCount=2 initialized=0 ownerThreadHash=0 threadCheckIndex=0 sameCommand=0 state=owner-uninitialized renderObserved=1 sameRender=0 renderState=owner-uninitialized] path2=[tableSize=1 found=true implPresent=1 useCount=1 initialized=1 ownerThreadHash=202 threadCheckIndex=0 sameCommand=0 state=different-thread renderObserved=1 sameRender=1 renderState=same-as-render-thread sameControlBlock=false samePointer=false relation=different-owner-object] metadataRead=0
```

## 用户实机步骤：手动采样三次

每个场景执行一次命令，共三次独立快照。命令内部不循环、不 sleep、不开线程；间隔由手动操作提供。

| 次序 | 操作 | 发回内容 |
| --- | --- | --- |
| 1 | 刚进入世界后执行 `/taczskin threads` | 标注“刚进世界”；若尚未渲染持枪手臂，renderObserved=false 正常 |
| 2 | 手动更换皮肤并返回同一世界，再执行 `/taczskin threads` | 标注“换皮肤后”，保留该次完整单行 |
| 3 | 持枪开镜，打开聊天输入并执行 `/taczskin threads` | 标注“持枪开镜后”；打开聊天可能改变即时输入/ADS 状态，命令反映 handler 时刻及此前已记录的 render thread |
| 汇总 | 收集客户端日志中全部 `[skin-thread]` 行发回 | 附上三个场景对应关系、是否同一会话及是否使用联机/BDS；无需提供图片内容 |

## 如何解读与下一步

| 观察（待实机） | 允许得出的结论 | 尚不能断言 |
| --- | --- | --- |
| 路径② initialized=1，renderObserved=1，sameRender=1 | 可能存在渲染 owner 读取窗口，值得下一轮调查 | 本命令没有在 render 时刻读取，也不能证明列表/对象发布与资源同步安全；下一步才讨论实际读取 |
| 任一路 initialized=0 | 采样时标记未设置，现有 readable 门继续拒绝 | 不能因此忽略标记；要研究引擎是否检查它、何时写入 |
| initialized=1 且 sameCommand=1 | 该次 handler 线程与 owner ID 相同 | 不能自动推广到后续 render，也不能证明命令线程就是 tick 线程 |
| 两路 relation 为 same-owner-object-as-path1 | 当次指针和控制块均相同，路径②未提供独立 owner | 不代表未来换肤仍相同，引用计数不是同步证明 |
| 两路不同 owner 或路径②未找到 | 路径间发布/覆盖范围可能不同，或玩家列表当时未包含自身 | 不可用缺项证明该路径永不可用 |
| owner 与 render、command、global update 均不同 | 只知道当前已有三个观察与该 owner 不同 | 写入线程身份未知，可能是其他线程；本版本无额外 hook 去定位 |

| 不确定项 | 当前边界 |
| --- | --- |
| mThreadCheckIndex 的含义 | 仅记录数值，不把非零/变化解释为可读权限 |
| mThreadId 是否仅调试标记 | SDK 字段声明不足以证明；保留现有线程门，不能绕过 |
| 真正写入线程 | 未知；最后全局 update 线程不是特定 owner 的写入证明 |
| 客户端 tick 线程 | 没有新增 tick 采样；命令线程只能先标为 command，需引擎/LL 契约或外部证据确认是否属于 tick |
| 跨线程发布/生命周期 | const 容器和标记字段不是互斥锁；sourceMutex 只保护 TACZ 自己的 render 记录，不保护引擎皮肤/列表；命令执行线程与引擎写线程的同步契约尚未证明 |
| 哈希 | 仅用于同进程关联，可能碰撞且跨进程不稳定；所有本命令判定使用真实 ID / 指针比较 |

纯格式化/比较部分在无游戏头依赖的 `src/model/SkinThreadReport.h:10`；表驱动测试见 `tests/SkinThreadReportTests.cpp:8`，覆盖 missing、uninitialized、命令/渲染线程、控制块与指针独立组合，以及日志字段格式。游戏类型访问留在 SkinTextureSource.cpp。

## 离线验证记录

| 检查 | 结果（2026-11-14） |
| --- | --- |
| 游戏无关测试 | 813 用例 / 16,605,555 断言通过（新增 4 用例、19 断言），无失败/跳过 |
| 两端构建与符号 | Client / Server 构建通过，两端 symbol_missing=0、weak=0；最终回到 client 配置。客户端另做强制重建，避免增量扫描时 prelink 临时库被清除产生不完整报告 |
| 新源码与测试 EXE 时间 | 最后源码修改 `tests/SkinThreadReportTests.cpp` 为 00:52:29.422；测试 EXE 为 00:53:04.675（本机时间），晚于最后源码修改 |
| 网络接收检查 | `python scripts/check-packet-handlers.py`：25 包，0 缺失，0 错误；本次未改网络文件 |
| 原有行为保护 | 对基线 fd74dfd 逐段比较：readable、findRenderSkinTexture 与 diagnoseArmSkin 内容未变（仅文件前部 include 与新增命令函数导致行号移动） |
| 文本编码 | 全部 14 个改动文件按字节检查为 CRLF、UTF-8 无 BOM |
| 实机 | 未执行；线程归属、换肤时序和合法读取窗口均待用户采样 |
