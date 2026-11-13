# mObject 只读内容探针：0.4.72

环境：MC 1.26.60 / LeviLamina 26.60.7，2026-11-14。**本版本只取证，不改变任何渲染、绑定、默认手臂或原有渲染日志。** 源码与离线检查不能代替实机布局验证。

## 背景与本版边界

| 项目 | 已有证据 / 源码确定 | 待实机 / 限制 |
| --- | --- | --- |
| ThreadOwner 变更 | LL 开发者确认（用户转述，附头文件截图）新版只剩 `mObject`，旧三个线程成员已删除；`mObject` 偏移 0。旧记录见 `docs/SKIN-THREADS-0.4.70.md:17` | 安装的 26.60.7 SDK 仍声明旧成员，不能把头文件大小当成游戏对象大小；本次不修改 SDK |
| 0.4.70 异常值 | initialized=108/128；checkIndex=544042866（字节 `72 6F 6D 20`，ASCII `rom `）、1113325568、3986841600，见 `docs/SKIN-THREADS-0.4.70.md:9` | 这些是旧偏移的越界内容，不再用作线程证据；没有读取其新值 |
| 本次 probe | `SkinObjectProbe.cpp:200` 的显式命令路径只从所持有 owner 的 `mObject` 取地址；不拷贝、赋值或 sizeof ThreadOwner，不调用 SerializedSkinRef 成员函数 | SerializedSkinImpl 后段偏移可能仍旧；必须逐字段看结果 |
| threads 命令 | `src-client/client/render/SkinTextureSource.cpp:145` 仅保留 shared_ptr 存在性、use_count、身份比较和 TACZ 自己记录的线程；旧字段打印 `removed-by-0.4.72`；纯报告见 `src/model/SkinThreadReport.h:10` | 命令名与 `[skin-thread]` 标签保留，不读取 mObject |
| 渲染保持原样 | `src-client/client/render/SkinTextureSource.cpp:85` 的 readable 与 `:222` 的 findRenderSkinTexture 正文、返回值及日志与 0.4.71 相同 | **readable 仍会读旧线程字段并拒绝，默认 Steve/Alex 行为保留。这是明确的两步走，不表示旧门有效或已安全修好。0.4.73 再去门并绑定** |

旧文档 `SKIN-THREADS-0.4.70.md:17` 曾将“去线程门”写在 0.4.72；本版范围以本文为准，去渲染线程门顺延至 0.4.73。

## 命令与两条路径

进世界后执行 `/taczskin probe`。默认不运行，没有常驻开关、每帧采样或新 hook；每次执行只生成一组 `[skin-probe]` 日志。注册见 `src-client/client/render/GunRenderer.cpp:1273`。

| 路径 / 门禁 | 源码确定 | 待实机 |
| --- | --- | --- |
| 世界门 | worldToken 有效、ownsClient 成立、Level 和 LocalPlayer 非空；读取前与日志前再次核对 worldToken，变化则丢弃整组日志；`SkinObjectProbe.cpp:200` | worldToken 不提供对象内部互斥，不保证执行中没有换肤 |
| 路径① | getClientInstance → getLocalPlayer → player.mSkin → **先复制 shared_ptr** → `&owner.get()->mObject`；`SkinObjectProbe.cpp:208` | mFullId 是否当前皮肤 ID，实际内容布局是否一致 |
| 路径② | `const Level::getPlayerList()` 虚函数 → `find(player.getUuid())` → 对应 mSkin 的 shared_ptr 副本；`SkinObjectProbe.cpp:212`；不拷贝 PlayerListEntry，不调用 MCNAPI | 列表可能滞后于本地皮肤，不保证两条路径同步 |
| 身份 | sameObject 直接比较 owner 指针，sameControlBlock 使用 owner_before 双向比较；`SkinObjectProbe.cpp:216` | 同一对象也可能在两次采样之间被内部更新；共享所有权只防释放 |

公共头行为 `world/path1Present/path2Found/path2Present/sameObject/sameControlBlock/threadFieldsRead=0/pixelRead=0/jsonContentRead=0`。随后两路各 12 条字段日志，再各输出一行 `firstInvalidField=<name|none>`。字段带 `path=1/2 field=... offset=... status=ok|invalid|unreadable` 和对应标量。

## 安全读取规则与字段

源码文件简写 `SkinObjectProbe.cpp` 均指 `src-client/client/render/SkinObjectProbe.cpp`；下列规则文件是无游戏头依赖的 `src/model/SkinProbeRules.h`。下面偏移为 SDK 推算，日志输出实际编译偏移；不证明游戏布局一致。

| 字段（按日志顺序） | SDK 偏移 | 输出 / 合理性规则 | 源码 |
| --- | ---: | --- | --- |
| mFullId | 32 | size/capacity/SSO/dataReadable 与转义内容；size≤2048、size≤capacity、capacity≤1MiB，SSO capacity=15 或 heap capacity≥16 | `SkinObjectProbe.cpp:110`；`SkinProbeRules.h:24` |
| mId | 0 | 同上，输出内容 | 同上 |
| mDefaultGeometryName | 96 | 同上，输出内容 | 同上 |
| mResourcePatch | 64 | 同样验证字符串，只报告大小/容量/页状态，**不读内容** | 同上 |
| mSkinImage | 128 | width/height/bytes/format/depth/usage/alphaUsage；宽高≤4096，同时为 0 或同时非 0；bytes=0 或 width×height×4（非零图）；format=0..5、depth=0..1、usage/alphaUsage=0..2；合理后检查整个数据区是否可读 | `SkinObjectProbe.cpp:134`；`SkinProbeRules.h:29`、`:35` |
| mCapeImage | 176 | 同样独立验证，日志只宽高/字节数和页状态；无披风可为 0×0/0 bytes | 同上 |
| mSkinAnimatedImages | 224 | begin≤end≤capacityEnd，空指针只能是全零三元组；字节差必须整除 SDK 元素 sizeof；count 与 capacityCount≤1024；检查分配区页面；**不解引用元素** | `SkinObjectProbe.cpp:151`；`SkinProbeRules.h:41` |
| mGeometryData | 248 | 只读公开 type_，0..7；由 type==0 推导 isNull，不调用函数；`empty=skipped-MCAPI`，不遍历内部指针或 JSON 内容 | `SkinObjectProbe.cpp:171`；`SkinProbeRules.h:50` |
| mArmSizeType | 400 | 以 uint8 POD 输出 raw，接受 0..2；SDK Slim=0、Wide=1、Count=2、Unknown=3；经典皮肤实际应为 0/1 | `SkinObjectProbe.cpp:164`；`SkinProbeRules.h:48` |
| mIsPersona | 490 | 以 uint8 POD 读，不把无效 bool 表示当 C++ bool；raw 必须为 0/1 | `SkinObjectProbe.cpp:164`；`SkinProbeRules.h:49` |
| mPersonaPieces | 376 | 同 vector 规则；独立于更晚 mIsPersona 的状态，不读元素 | `SkinObjectProbe.cpp:151` |
| mAnimationData | 312 | 同 string 规则；只大小/容量/页状态，不读动画内容 | `SkinObjectProbe.cpp:110` |

| 安全措施 | 实现 / 理由 | 限制 |
| --- | --- | --- |
| 每个字段前验证对象前缀 | `SkinObjectProbe.cpp:96` 验证对象起址到当前字段末端可读，之后只复制目标字段的 POD；Json 也检查完整字段范围。一个字段失败不会中止其他字段 | 可读页可能属于邻近堆对象，不能证明真实对象边界；后段字段尤其需要实机对照 |
| Windows 页面检查 | `SkinObjectProbe.cpp:33` 使用 VirtualQuery 跨 region 遍历；MEM_COMMIT、可读 Protect，拒绝 GUARD/NOACCESS；检查地址溢出与 region 前进。判定纯化于 `SkinProbeRules.h:12`、`:17`，函数仅用 POD、无 try/catch | 页面检查与读取之间可能变化，不是锁 |
| 有界读取与 SEH | `SkinObjectProbe.cpp:50` 是仅 POD 的小函数，先页面验证再 `__try/__except` memcpy；不与需要展开的 C++ 对象混在同一函数 | 捕获映射变化导致的访问异常，不保证内容在并发写入时一致 |
| 字符串防错位 | 先复制 32 字节元数据到 POD，验证数值，capacity 而非 size 决定 SSO；heap 验证 capacity+1 范围，然后只复制至多 2048 字节到本地固定缓冲，再生成转义日志；不直接拷贝 native std::string，不用 c_str | heap 字符串缩短后 size<16 仍可使用堆；不能因短 size 就当 SSO。乱码需当作布局疑点 |
| 图片/容器/JSON | Image 的 48 字节只是 POD 标量头，既不拷贝 SkinImage/Blob 对象也不读像素；vector 只读三指针、计算计数、检查页面；Json 只 type_ | colorspace 无独立 SDK 成员，日志明确说明，usage=SRGB(1) 提供色彩用途线索；没有可选首 16 像素字节读取 |
| 首个失败字段 | `SkinProbeRules.h:69` 按**物理 offset 最小**的失败项生成 firstInvalidField；invalid 和 unreadable 都算失败，不用显示顺序猜测 | 例如 mId 晚于 mFullId 输出，但 offset=0；mAnimationData 也比 mArmSizeType 靠前 |

SDK 引用（相对于安装包 include/mc）：`util/ThreadOwner.h:10`，`world/actor/player/SerializedSkinRef.h:34`，`world/actor/player/SerializedSkinImpl.h:27`，`deps/core/image/Image.h:18`，`deps/core/container/Blob.h:29`，`deps/json/Value.h:147`、`:174`、`:357`，`deps/shared_types/persona/ArmSizeType.h:7`。Blob 元数据采用 MSVC x64 release unique_ptr<bytes[], stateful Deleter> 的 deleter/data/size 布局假设；代码静态检查 Image/Blob 指针包装/STL 大小，**没有调用 LL 的 Blob::data()/size()，也没有为本探针新增 LL 符号**。这些编译检查只能验证 SDK/编译环境，游戏 Blob/STL ABI 仍属待实机。

## 用户实机步骤与判读

| 步骤 | 操作 | 回传 / 预期 |
| --- | --- | --- |
| 1 | 进入世界，等本地玩家出现后执行 `/taczskin probe` | 发回完整 `[skin-probe]` 日志，包含两条路径和两个汇总 |
| 2 | 换一次皮肤，回到世界后再次执行 `/taczskin probe` | 标明换肤前后；比较 fullId、图片尺寸、arm raw、两路 sameObject |
| 3 | 如果有皮肤，分别用一个 64×64 经典皮肤和一个 128×128，或 slim/wide 不同臂型，各执行一次 | mFullId 应像用户皮肤 ID 字符串；width/height 常见 64/128（也允许 256）；arm raw 应为 Slim=0 / Wide=1 |
| 4 | 观察 firstInvalidField | 之前的已探测字段通过当前合理性规则，可优先相信；从失败字段起，后段布局应标为可疑，后续即便 ok 也不证明正确 |
| 5 | 如果 firstInvalidField=none | 仅表示所有被探测字段通过规则；仍需确认 ID、几何名、宽高、臂型与当前皮肤吻合，不能当作绑定成功 |

探针只记录内容，第一人称手臂仍可能保持默认 Steve/Alex，这是本版预期。此处“之前可信”只限被探测字段的合理性，不包含未采样的 MinEngineVersion/map/Color/ProfileHash 等，也不是布局或并发安全证明。

## 实机结果（2026-11-14，hi2，用户，5 次采样 × 2 路径，无崩溃）

全部 10 组读数 `firstInvalidField=none`，`threadFieldsRead=0`、`pixelRead=0`。字段偏移一直到 `mIsPersona`（偏移 490）与 SDK 头文件一致，说明 0.4.20/0.4.24 的线程门拒绝只是读了已删除的 `ThreadOwner` 成员。

| 采样 | 皮肤 | 图片 | 几何名 | `mArmSizeType` 原始值 → 枚举（`Slim=0, Wide=1`，`ArmSizeType.h`） | 用户所见 |
| --- | --- | --- | --- | --- | --- |
| 1 | Persona `persona-…-8` | 256×256，262144 字节 | `geometry.persona_…-8` | 0 → Slim | 细臂 |
| 2、3 | 导入经典 `…skin1` | 64×64，16384 字节；披风 64×32 | `geometry.humanoid.customslim`（**小写 s**） | 1 → **Wide** | 细臂 |
| 4 | Persona `persona-…-20` | 256×256 | `geometry.persona_…-20` | 1 → Wide | 粗臂 |

要点：
- 路径②（`PlayerListManager`）在经典皮肤上与路径①是同一对象，在 Persona 上是另一个对象但内容一致；路径①足够。
- **经典皮肤 2、3 次：几何名为 `customslim`（细），`mArmSizeType` 却是 Wide（粗），与用户所见（细）矛盾。** 因此以几何名为准，不再要求两者一致；且几何名是**小写 `customslim`**，现有 `ArmSkinRules.h:19` 比较的是 `customSlim`（大写 S），原规则本来也不会匹配。
- Persona 为 256×256，不在现有"经典 64/128 方形"支持范围内，继续显示默认手臂。

## 尚不确定与下一版

| 不确定项 | 当前结论 |
| --- | --- |
| SerializedSkinImpl 的实际布局 | 靠前四字符串和图片更有参考价值，后段 SDK 字段可能错位；当前偏移/Blob/STL 布局只是源码推断，未实机确认 |
| 并发换肤 | shared_ptr 只保活 owner，不冻结内部字符串/图像/vector，worldToken 也不能提供快照一致性；换肤中结果需要稳定后重复对照 |
| Persona / 动画 / 特殊几何 | 本次只报告部分字段；无内容遍历、无渲染支持判断或新绑定行为；晚字段即便数值合理也可能碰巧 |
| JSON 访问约定 | SDK 有公开 type_ 与内联 isNull，但 empty 是 MCAPI；本次直接读 type_，不调用 empty，不解引用任何 JSON 内部指针；真实运行时类型布局仍待验证 |
| 0.4.73 计划 | 根据两路实测确定内容布局后去掉旧 readable 线程门，推进经典皮肤关联与绑定，并保留更新中/身份/dirty 等有效保护；本提交不做这一步 |

## 离线验证

表驱动规则测试见 `tests/SkinProbeRulesTests.cpp:10`，覆盖字符串/SSO、图像边界与 enum、内存权限/区间溢出、vector 顺序/步长/上限、arm/bool/Json 原始字节及首个失败字段按存储顺序计算。threads 报告测试见 `tests/SkinThreadReportTests.cpp:8`。

| 检查 | 结果 |
| --- | --- |
| 网络包 | `python scripts/check-packet-handlers.py`：25 包、0 缺失、0 错误；无新增包 |
| 渲染保护 | 与基线 92c02c5 做函数正文比较，readable / findRenderSkinTexture 归一换行后逐字一致 |
| 双端 Release | client / tests / server / 回 client 配置各步退出码 0；产物 stage 到 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-probe-artifacts`；未部署 |
| 单元测试 | 826 用例 / 16,606,599 断言全部通过（原 817 + 新增 9 用例），0 failed / 0 skipped |
| 时间戳（本机） | 最后源码 `tests/SkinProbeRulesTests.cpp`：2026-11-14 01:49:04.036；测试 EXE：01:49:08.406，晚于最后源码修改 |
| 文本 / 版本 | 17 个改动文本均 CRLF、UTF-8 无 BOM；xmake/tooth/BP/RP header/modules/dependencies/ItemTooltip/README 同步 0.4.72；LL 26.60.7 断言与 README 文档链接保留 |
| 符号报告 | client missing=0 / weak=0；server missing=0 / weak=0；两端各保存 symbol_missing.json/txt。client 增量构建曾因缺缓存的 prelink 导入库报 262 个既有符号，随后 `xmake build -r -y tacz` 重新运行 prelink，最终报告为 0，不以中间报告交付 |
| client DLL SHA256 | `0698AE030D35D3AE3C3045AAA9D7E4C8B9493171776D912AA902F2B97D8B181B` |
| server DLL SHA256 | `FED18E7174A94DCB53AE09D3167FF0801E6A433C4FA43435B7010A2BA6B72937` |
| 探针外部依赖 | llvm-nm 检查 SkinObjectProbe.cpp.obj：没有 Json/Blob/SerializedSkinRef 的新函数依赖；游戏/LL 只复用 getClientInstance/getUuid 与虚表路径，页面检查增加 Windows VirtualQuery |
| 实机 | 未执行，等待用户上述采样 |
