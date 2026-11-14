# 0.4.73：第一人称经典皮肤绑定

环境：MC 1.26.60 / LeviLamina 26.60.7，2026-11-14。**经典皮肤绑定已实现、待实机。** 本文的“源码确定”仅描述程序判定；构建通过不能证明引擎同步契约或最终画面正确。没有部署、启停游戏、修改 SDK 或新增 hook。

## 依据与范围

| 项目 | 源码确定 / 已有实机证据 | 本版边界与待实机 |
| --- | --- | --- |
| ThreadOwner 变更 | LL 开发者确认（用户转述及截图）新版只剩偏移 0 的 mObject；`docs/SKIN-THREADS-0.4.70.md:17` | 安装的 26.60.7 SDK 仍有旧声明，不修改 SDK，不读旧三个成员，不整体复制/赋值/sizeof ThreadOwner |
| 0.4.70 旧门误判 | initialized=108/128、checkIndex 含 `rom ` 等越界内容；`docs/SKIN-THREADS-0.4.70.md:9` | 旧线程字段没有任何授权读取意义；TACZ 自己记录的 renderThread 检查保留 |
| 0.4.72 内容探针 | 十组 firstInvalidField=none，探测字段直到 mIsPersona 偏移 490 与 SDK 相符；经典 64×64、geometry.humanoid.customslim、armRaw=1/Wide、用户确认细臂；`docs/SKIN-PROBE-0.4.72.md:72` | 这些是已有实机数据，不等于 0.4.73 已绑定；mutable geometry JSON 和其他未采字段也未得到独立布局证明 |
| 读取 | `src-client/client/render/SkinTextureSource.cpp:88`：owner 空才返回空，否则返回 &owner->mObject，ownerState=mobject-direct、ownerThreadHash=0 | `src-client/client/render/SkinTextureSource.h:25` 改为实际持有 shared_ptr，覆盖本次同步绘制；不冻结 owner 内部数据 |
| 纹理路径 | `src-client/client/render/SkinTextureSource.cpp:251`：仍匹配引擎 ClientSkin registry，`:321` 复制已发布颜色纹理的 ClientTexture 句柄 | 不读/上传 CPU 像素，不 unload 引擎纹理；默认手臂和材质/姿态代码未改 |
| threads 命令 | `src/model/SkinThreadReport.h:9`、`tests/SkinThreadReportTests.cpp:8` 已在 0.4.72 停止读取旧字段，继续输出 removed-by-0.4.72 | 该版本标签描述删除发生时间，无需改成当前版本；不把命令线程或 global update 哈希当成本地对象锁 |

## 新旧判定对照

规则实现：`src/model/ArmSkinRules.h:18`、`:28`、`:34`；选择仍为 `:64` 的无状态函数，每次按当前证据决定，不复用上一帧纹理。

| 条件 | 0.4.72 渲染规则 | 0.4.73 源码确定 |
| --- | --- | --- |
| owner 非空 | 还读已删除的线程字段，通常提前拒绝 | 仅检查 shared owner，直接读 mObject |
| geometry.humanoid.customslim | 只认 customSlim 且必须 Slim 枚举 | ASCII 大小写不敏感，细臂；customSlim/customslim/CUSTOMSLIM 都接受 |
| geometry.humanoid.custom | 必须 Wide 枚举 | ASCII 大小写不敏感，粗臂；custom/Custom 都接受 |
| arm 与几何名矛盾 / Unknown | 拒绝 | 几何名为准；armRaw 只用于诊断，标 arm-enum-mismatch，不阻止绑定 |
| geometry.humanoid、.slim、空名、Persona、其他名 | 不支持 | 仍不支持；使用 nonclassic-or-animated；不接受未经验证的别名，沿用 `docs/SKIN-0.3.12.md:66` |
| 本地和 registry 两份元数据 | geometry 与 arm 都须相同 | 两份 geometry **精确相等**，两份 arm 相等；名字对准入不区分大小写，不改变副本一致性检查 |
| 图片/纹理尺寸 | GPU 64/128 方形 | 本地皮肤图与最终 GPU 纹理均需 64/128 方形；256、64×32、非方形拒绝 |
| Persona / 动画 / pieces | 默认手臂 | 仍默认；mIsPersona、mPersonaPieces、mSkinAnimatedImages、mAnimationData 任一命中，或发布资源有 animated textures 即拒绝 |
| 非空 geometry JSON | 直接判非经典 | 在上述经典条件内可接受；不读取 JSON 内容或使用它构建网格，详见下表 |

## geometry JSON：决定与风险

| 问题 | 证据 / 本版决定 | 限制 |
| --- | --- | --- |
| 经典 JSON 究竟是否非空 | 0.4.72 仅知 type=7/object、isNull=0；empty=skipped-MCAPI，`docs/SKIN-PROBE-0.4.72.md:43` | object 不等于有成员；不能声称实机已证实非空，也不能根据类型猜测内容 |
| 读类型与空状态 | `src-client/client/render/SkinTextureSource.cpp:245`：读取 type()（SDK 内联），保留现有 empty() MCAPI 调用，分别记录原始/可变 JSON；不增加 MC/LL 函数依赖。只读 SDK `include/mc/deps/json/Value.h:170`、`:357` | object/array 的 empty=false 表示有成员/元素；不遍历或输出成员，不调用 MCNAPI；实际日志待用户执行 diag |
| 保守接受规则 | 经典 custom/customslim 名、非 Persona、pieces/图片动画/动画数据全空、图片与 GPU 均为 64/128 方形，再通过 registry 与发布保护时，不以 JSON 非空否决 | `unsupported()` 不再使用 JSON 空状态作为拒绝条件；非经典名即使 JSON 空仍拒绝 |
| 理由 | 借用引擎已经发布的颜色 atlas，使用 TACZ 自己的经典手臂网格，JSON 不参与手臂渲染 | 这是基于当前渲染路径的源码推断，**不是自带 JSON 必然是经典 UV 的证明** |
| UV 风险 | 自定义几何可能保留经典名字却改变手臂 UV，可能导致贴图错位 | 用 /taczskin diag 8 对照 geometryJsonType/geometryJsonEmpty 与画面；此版不支持任意自定义几何 |
| Persona | 已测 geometry.persona_…、256×256，不是这里验证的经典 atlas | pieces/比例/tint/合成 UV 未实现，不能因为有 GPU 句柄便当经典；保持默认 Steve/Alex |

## registry 与发布保护清单

以下均保留；sourceMutex 只保护 TACZ 状态，不是引擎皮肤数据锁。

| 检查 | 文件:行 | 拒绝结果 / 用途 |
| --- | --- | --- |
| worldToken、ownsClient、getLocalPlayer()==&player | `src-client/client/render/SkinTextureSource.cpp:220` | inactive-or-other-player |
| 已安装既有 observer，updatesInProgress==0 | `src-client/client/render/SkinTextureSource.cpp:225` | skin-observer-unavailable-or-updating |
| TACZ 记录的 renderThread 一致 | `src-client/client/render/SkinTextureSource.cpp:226` | render-thread-changed；不是已删除的 ThreadOwner 标记 |
| shared_ptr 本地保活、full ID 非空 | `src-client/client/render/SkinTextureSource.cpp:229` | skin-ref-missing / skin-owner-missing / skin-full-id-empty |
| const registry/storage/view，完整 full ID 与控制块身份同时匹配 | `src-client/client/render/SkinTextureSource.cpp:251` | 无关联、冲突、多匹配都默认，不取任意首项 |
| 两份几何名精确相等、两份 arm 枚举相等；stored 非经典仍拒绝 | `src-client/client/render/SkinTextureSource.cpp:271` | skin-metadata-mismatch |
| mReferenceCount>0、subclient 相等 | `src-client/client/render/SkinTextureSource.cpp:278` | skin-resource-unreferenced / skin-subclient-mismatch |
| initialized、不 loading、有 geometry、mValid、!mIsDirty | `src-client/client/render/SkinTextureSource.cpp:284`；`src/model/ArmSkinRules.h:53` | geometry-pending / skin-invalid / skin-publication-pending |
| animated textures 空、LoadedBit、非 missing | `src-client/client/render/SkinTextureSource.cpp:291` | nonclassic-or-animated / texture-pending / texture-missing |
| tracking 有效、variant 非 monostate、resolved resource 有效 | `src-client/client/render/SkinTextureSource.cpp:300` | texture-no-handle |
| 最终 GPU 64/128 方形 | `src/model/ArmSkinRules.h:59` | texture-layout-unsupported |
| 选择结束再次核对 updatesInProgress/revision | `src-client/client/render/SkinTextureSource.cpp:317` | skin-update-during-selection；拒绝选择中发生的更新 |
| 仅成功才借句柄；失败继续现有默认路径 | `src-client/client/render/SkinTextureSource.cpp:321`；`src-client/client/render/PlayerArms.cpp:243` | 无跨帧 native 缓存，无新增上传/unload 路径；实际并发和无空白画面待实机 |

## 拒绝原因新旧对照（基线 91c26a7）

S 表示 `src-client/client/render/SkinTextureSource.cpp`；R 表示 `src/model/ArmSkinRules.h`。readable 基线 S:85 改为当前 S:88，删除旧字段分支（基线 S:94–103），空 owner 返回规则保留。

| 原因 | 基线位置 / 行为 | 当前位置 / 行为 |
| --- | --- | --- |
| inactive-or-other-player | S:224 | S:220，保留 |
| skin-observer-unavailable-or-updating | S:229 | S:225，保留 |
| render-thread-changed | S:232 | S:228，保留 |
| skin-ref-missing | S:234，默认 reason | S:230，默认 reason 保留，定义在 SkinTextureSource.h:36 |
| skin-owner-thread-unverified → skin-owner-missing | S:237，空 owner 或旧线程门失败 | S:233，仅空 owner |
| skin-full-id-empty | S:242 | S:240，保留 |
| nonclassic-or-animated | S:243、R:36 | S:241、R:51，仍拒 Persona/动画/非经典名，经典 JSON 非空不再单独拒绝 |
| skin-registry-missing / skin-storage-missing | S:248 / S:251 | S:254 / S:257，保留 |
| registry-skin-owner-thread-unverified → registry-skin-owner-missing | S:257 | S:263，仅空 owner；缺失条目仍保守终止整个查找 |
| skin-owner-id-mismatch / skin-association-ambiguous | S:262 / S:264 | S:268 / S:270，保留 |
| skin-metadata-mismatch | S:267 | S:273，两份名字与枚举一致性保留，不要求枚举与名字一致 |
| skin-resource-not-found / skin-resource-unreferenced / skin-subclient-mismatch | S:271 / S:272 / S:275 | S:277 / S:278 / S:281，保留 |
| association-unverified | R:35 | R:50，保留（当前匹配完成后设为 true） |
| arm-layout-unverified → nonclassic-or-animated | R:37，枚举和名字必须同意 | R:52，只拒绝非经典名字；矛盾枚举可通过 |
| geometry-pending / skin-invalid / skin-publication-pending | R:38 / R:39 / R:40 | R:53 / R:54 / R:55，保留 |
| texture-missing / texture-pending / texture-no-handle | R:41 / R:42 / R:43 | R:56 / R:57 / R:58，保留 |
| texture-layout-unsupported | R:45，GPU 尺寸 | R:60 保留，另增 S:243 本地图片尺寸检查 |
| skin-update-during-selection | S:312 | S:318，保留；无成功句柄 |

## 日志

| 日志 / 字段 | 源码 / 语义 | 判读 |
| --- | --- | --- |
| `[arm-skin] bound native skin full-id=… geometry=… slim=… size=WxH` | `src-client/client/render/SkinTextureSource.cpp:328`，每个 full ID 每个 world token 只记录一次成功选择 | 默认开启，无需 diag；维度/资源清理不重置该世界的 ID 集合，A→B→A 不重复报 A；是绑定路径证据，不是 GPU 画面验收 |
| `/taczskin diag 8` | `src-client/client/render/SkinTextureSource.cpp:111`，30 秒内最多 8 次不同决策；相同状态去重 | 不是强制输出 8 帧；稳定状态可能只有一条，必要时重新执行 |
| source / reason / ownerScope | `src-client/client/render/SkinTextureSource.cpp:364` | native/default、具体拒绝步骤、最后检查 local/registry；源路径仍是本地 mSkin→registry |
| fullId / geometry / slim / armRaw / armCheck | 同上 | armRaw 为 SDK 原始枚举 0=Slim/1=Wide；矛盾或未知枚举在经典名下为 arm-enum-mismatch，仅提醒 |
| size | 同上 | registry 资源存在后是 GPU 尺寸，之前是本地图片尺寸；尚未读取为 0×0 |
| geometryJsonType / geometryJsonEmpty / mutableGeometryJsonType / mutableGeometryJsonEmpty | 同上 | 类型 -1 表示尚未采样，bool 默认值此时无证据意义；经典准入后分别读 type 与 empty，不输出成员 |
| ownerState / ownerThreadHash | readable 与同上 | mobject-direct 或 missing；未检查为 not-checked，哈希固定 0，不能当成线程证据 |
| revision / renderThreadHash / global update 字段 | 同上 | TACZ 自有观察；global update 可能属于其他玩家，哈希只供关联 |

## 离线验证与待实机

规则测试 `tests/ArmSkinRulesTests.cpp:31` 覆盖 ASCII 大小写、Slim/Wide/Count/Unknown 与名字一致/矛盾，`:50` 覆盖 Persona/空名/未验证别名，`:60` 复现实测 Wide+customslim 与 64/128/256/64×32；`:71` 逐个验证保护失败，`:93` 和 `:132` 保留 dirty/A→B→A/无旧帧复用。threads 报告测试继续使用 0.4.72 的删除标记语义。

| 离线检查 | 结果 |
| --- | --- |
| 双端 Release | client configure/build、tests build/run、server configure/build、回 client configure 全部退出码 0；两端均强制重建，独立 stage 至 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-bind-artifacts`；未部署 |
| 单元测试 | 828 用例 / 16,606,732 断言全部通过，0 failed / 0 skipped（原 826 + 新增 2 用例） |
| 符号 | client missing=0 / weak=0，server missing=0 / weak=0；两端各保存 symbol_missing.json/txt |
| 新依赖核对 | llvm-nm 对比 feat-skin-probe 的 SkinTextureSource.cpp.obj：没有新增 MC/LL 函数依赖；新增未定义项仅 CRT `_fltused`、`ceilf`，没有新增 hook/RVA/网络包 |
| 时间戳（本机） | 最后源码/构建脚本 xmake.lua：2026-11-14 02:17:15.9862129；最后 C++ tests/ItemTooltipTests.cpp：02:17:15.9856858；测试 EXE：02:18:58.6633086，晚于最后源码修改 |
| client DLL SHA256 | `07CB74C6CF235611C046E91AC6EB3BAEDAF4744CA5AD598116485E575073722D` |
| server DLL SHA256 | `DE0A8C6419CCA889363D64968C2E9640688F9421526250566DAEE61E967D2083` |
| 文本与范围 | 13 个改动文件按字节检查均 CRLF、UTF-8 无 BOM；默认 PlayerArms.cpp 逐字未变，README 文档链接未变；主树 dev 保持 91c26a7、无未提交修改 |
| packet handlers | 25 包、0 缺失、0 错误；无新包 |
| 版本 | xmake/tooth/BP/RP header/modules/dependencies/tests/README 版本句同步 0.4.73，LL 26.60.7 断言与旧文档链接保留 |
| 实机 | 尚未执行；不能把上述离线检查当作绑定画面/并发稳定性验收 |

| 用户实机步骤 | 操作 | 预期与回传 |
| --- | --- | --- |
| 1 | 确认加载 0.4.73；进入世界，第一人称持枪看双手与袖层 | 应显示自己的经典皮肤；保存首次 bound native skin 日志，若默认则执行 /taczskin diag 8 回传完整行 |
| 2 | 用一个 64×64 经典细臂、经典粗臂，以及有的话一个 128×128 | 几何名决定臂宽；核对左右手、袖层、纹理/透明度；不能只凭“没崩溃”判断绑定成功 |
| 3 | 同世界换皮肤（若游戏要求退出则走其正常流程），A→B→A | 手臂应更新，不持续用旧皮肤；变化中无崩溃或闪烁空白；稳定后再次 diag |
| 4 | 换 Persona | 应仍显示默认 Steve/Alex，reason=nonclassic-or-animated；不算 Persona 支持 |
| 5 | 普通、deferred、RTX 后端各观察一次 | 分别确认经典贴图、宽细臂、袖层/alpha，无空白或新异常；附后端名与 diag |
| 6 | 切第三人称再回第一人称，退出世界再重进 | 应重新选择当前皮肤，不带入上一世界资源；同 full ID 新世界可再次出现首次绑定日志 |

| 不确定之处 | 当前可以说什么 | 还不能说什么 |
| --- | --- | --- |
| JSON 含义 | 已有实测只读到 object；本版允许它非空并报告空状态 | 未检查内容，不能证明实际导入 JSON 都使用经典手臂 UV |
| ClientSkin 与 mSkin 同步 | owner/full ID/两份元数据、dirty、revision 都通过才选择，源码有拒绝路径 | 不证明引擎一定保留相同控制块或同步更新；可能一直 skin-owner-id-mismatch / skin-resource-not-found，需实机日志 |
| 并发换肤 | shared_ptr 防 owner 释放；observer 更新中拒绝，结束后核 revision | 不是原子快照，也没证明所有写入都穿过既有 hook；并发 string/vector/registry 写入契约仍未知，不承诺绝无竞态 |
| 128×128 袖层 UV | 规范化经典 UV 与现有网格支持 128 方形，规则测试通过 | 尚未验证所有导入皮肤袖层与 0.4.25 收缩效果；不改袖层网格 |
| alpha / 材质 | 沿用 `docs/SKIN-0.3.12.md:86`：借用纹理不重写 alpha；默认 PNG 仍基础层不透明/袖层 alpha | 不保证所有经典透明皮肤或所有后端与 Java 材质一致 |
| 回退 | `src-client/client/render/PlayerArms.cpp:243` 任一拒绝继续默认路径，未改默认上传/外观/姿态 | 离线测试不能证明换肤过程中不会空白/闪烁/崩溃，必须执行上述实机清单 |

## 实机结果（2026-11-14，hi2）：崩溃，已搁置

| 项目 | 内容 |
| --- | --- |
| 现象 | 进世界持枪、第一人称绘制手臂时客户端崩溃，[arm-skin] 日志一行都没有 |
| 异常 | 0xC0000005，读  x53EF00EBBC0；栈：std::operator==（string）← indRenderSkinTexture SkinTextureSource.cpp:267 ← drawPlayerArms PlayerArms.cpp:243 ← drawGun |
| 位置含义 | 267 行是注册表循环里 stored->mFullId.get() == out.fullId，即读某个 ClientSkin 条目的 mSkinInfoData->mSkin->mSkinImpl->mObject.mFullId 时地址无效 |
| 推断（未证实） | 旧线程门一直在循环之前拒绝，该循环在 26.60 上从未执行过；ClientSkin/ClientSkinInfoData 的 SDK 布局很可能与游戏不一致。minidump 不含堆内存，无法确认具体条目与偏移 |
| 影响范围 | 只有走到注册表循环才会崩；Persona 在更早的位置被拒绝 |
| 决定 | 用户决定先搁置。恢复时先做防崩（注册表循环读取前用 VirtualQuery+SEH 校验）和 ClientSkin 布局探针，再谈绑定；也可考虑不依赖注册表的路径 |
