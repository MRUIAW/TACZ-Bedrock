# 第一人称真实皮肤手臂 0.4.86：防崩设计与新增 hook 报告

2026-11-14。基线 dev/a524c72，独立分支 feat-skin-arms；本文仅设计，**未实现、未升版本、未实机验收**。按任务的“若需要新增 hook，先停下来，在报告里写清精确 C++ 声明、用途、失效退路，不要提交实现”要求，在生命周期 hook 审阅点停止。

## 工作记录

| 阶段 | 内容 | 状态 |
| --- | --- | --- |
| 计划落盘 | 指定 C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-arms，从 dev/a524c72 建立；先提交计划 | 完成，99778d3 |
| 根因调查 | 阅读五份历史文档、实际崩溃记录、4127242 源码及 26.60.7 SDK | 完成；结论区分如下 |
| 选路 | 选择 A 的单对象关联方向；发现必须补生命周期观察 | 完成设计，待新增 hook 审阅 |
| 实现、版本与测试 | 绑定、保护、诊断、纯规则、64x32 UV、版本文档、双端构建 | 未执行，遵循任务暂停条件 |

## 崩溃根因与证据

| 证据 | 来源（文件:行） | 确定性与结论 |
| --- | --- | --- |
| 0xC0000005，读取 0x53ef00ebbc0；RCX=0x53ef00ebbb0；指令 mov rax,[rcx+0x10] | hi2/logs/crash/trace_2026-11-14_02-35-01.log:18、:25、:37 | 日志确定：读取字符串 size 所在位置失败；不是普通“不匹配” |
| std::operator== → findRenderSkinTexture → drawPlayerArms | 同一日志:40、:41、:42 | 日志确定：异常来自纹理选择中的字符串相等比较，发生在绘制前 |
| 4127242 的 registry 循环与 fullId 比较 | git show 4127242:src-client/client/render/SkinTextureSource.cpp:260、:262、:266；日志把调用点归在 :267 | 源码确定：该提交 :266 是 stored->mFullId.get()==out.fullId，:267 是 association；geometry 比较在 :272。不能把调试行号 :267 精确断言为 geometry 比较；优化可能改变行号映射 |
| 当前 dev 同一路径会先读过时线程字段 | src-client/client/render/SkinTextureSource.cpp:85、:94、:98、:237 | 源码确定：旧门位于 registry 循环之前。移除门后暴露后续不安全访问；线程门本身不是有效修复 |
| 本地/列表路径 10 组 firstInvalidField=none，直到 persona 偏移 490 | docs/SKIN-PROBE-0.4.72.md:72、:74、:83 | 历史实机证据：本地 SerializedSkinImpl 已采样字段可信度高于任意 registry 条目；不能推广到 ClientSkinInfoData 或全部字段 |
| 实测 customslim、小写 s，armRaw=Wide 但用户看到细臂 | docs/SKIN-PROBE-0.4.72.md:79、:84 | 历史实机证据：当前严格 enum+大小写规则会误拒绝经典细臂 |
| SDK 中 mSkinInfoData 按值嵌入 ClientSkin，并非 shared_ptr | SDK mc/client/components/ClientSkin.h:23 | 源码确定：不能从该字段制造 weak_ptr<ClientSkinInfoData>；sizeof 通过仅证明本机 SDK 编译布局 |
| 最可能原因 | 当前 src-client/client/render/SkinTextureSource.cpp:254、:256、:260、:265 | 推断：全量遍历中取到了无效或布局不符的 stored SerializedSkinImpl。可能是失效/并发条目，也可能是 ClientSkin/Info 布局差异；现有栈不含足够堆证据，不能区分，也不能证明必然是其它玩家 |

SDK 根为只读 C:/Users/MRUIAW/AppData/Local/.xmake/packages/l/levilamina/26.60.7/0c9d6a56b95f499d8db5504863d8baba/include；下文 SDK 路径相对此目录。历史 SKIN-BIND-0.4.73.md 末段存在 NUL/控制字符及多余 CR，读取时仅在输出中替换控制字符，未改历史文件。

## 路径比较与选择

| 候选 | 已有证据 | 风险/缺口 | 选择 |
| --- | --- | --- | --- |
| A：updateSkin 回调关联本地玩家，只轮询一个 info | 既有 ObserveClientSkinTexture，src-client/client/render/SkinTextureSource.cpp:69；SDK mc/client/persona/ClientSkinInfoData.h:35、:71 | update 设置 valid+dirty 早于独立 frameUpdate 上传，docs/SKIN-0.4.24.md:53、:54 是旧版本证据；26.60 时序仍待实机。info 无 owner，回调后的 this 不自带寿命保证 | 优选方向；需要下面的析构失效 hook，尚不实现 |
| B：保留 registry，逐步 VirtualQuery+SEH 并缓存 | 已有 POD 读取先例 src-client/client/render/SkinObjectProbe.cpp:33、:50 | 检查页面不证明对象存活；遍历器自身仍可能遇并发修改/布局差异；复制 shared_ptr 还会访问控制块。修补字符串不足以保护整条链；不应在崩溃版本上继续全表猜测 | 不采用 |
| C：player.mSkin 直接定位纹理 | SDK mc/world/actor/player/SerializedSkinRef.h:34；mc/world/actor/player/SerializedSkinImpl.h:28 | 这里有 CPU 元数据/图像，没有 BedrockTexture/ClientTexture；重新上传违反本任务。当前 Player/Actor 渲染上下文也没有已证明的当前 GPU 快照，docs/SKIN-26.60.md:40、:46、:63 | 未找到可替代 A 的已证实路径 |
| C：update 返回时复制纹理，之后只用 weak texture | SDK mc/client/persona/ClientSkinInfoData.h:21；mc/deps/minecraft_renderer/renderer/BedrockTexture.h:25 | 此时可能仍为旧纹理或空；旧资源存活不证明它是新 fullId 的发布结果，之后无法取得新句柄。不能在 dirty 时“等一下再用同一快照” | 不采用 |

选择 A 不代表 SDK 已证明并发安全。明确目标是消除全 registry 查找，限定为已有回调提供的对象，保留可审阅的失效与保护层；若这一方向仍不能证明读取窗口，继续默认臂。

## 为什么需要新 hook，精确声明及退路

| 项目 | 内容 |
| --- | --- |
| 已有 hook | void ClientSkinInfoData::$updateSkin(SerializedSkinRef const&, mce::Image const*, mce::Image const*)，SDK mc/client/persona/ClientSkinInfoData.h:71；继续复用 ObserveClientSkinTexture |
| 最小新增候选 | **MCAPI void ClientSkinInfoData::$dtor();**，SDK mc/client/persona/ClientSkinInfoData.h:65；原 C++ 虚析构声明 virtual ~ClientSkinInfoData() override，:33 |
| 类型化目标 | LL_TYPE_INSTANCE_HOOK，ClientSkinInfoData，成员函数指针 &ClientSkinInfoData::$dtor，返回 void、无参数；不手写修饰名/RVA，不调用 MCNAPI |
| 用途 | 在 origin() 之前按 this 地址撤销候选，递增 TACZ 自有生命周期世代。轮询与析构入口使用同一 TACZ 锁，防止已观察到的析构穿过正在进行的句柄借用；native origin 不持锁执行 |
| 必要性 | update 只有更新通知，没有释放通知。world/resource clear 不覆盖同世界独立资源 remove；update 世代不能识别未 update 的析构或地址复用。weak_ptr<SerializedSkinImpl> 也不会延长按值 info 的寿命 |
| 安装失败 | 不保留任何 info 地址，关闭真实皮肤绑定，默认 Steve/Alex；记录 skin-lifetime-observer-unavailable。必须在允许保存候选之前确认两个 hook 均安装成功 |
| 自检失败 | sizeof/字段合理性/控制块或页面检查异常时撤销缓存并全局禁用本轮绑定，记录字段名、偏移、拦截计数和 fallback 原因；不能继续尝试下一个条目 |
| 仍需验证 | native 析构是否确实经此 MCAPI thunk 目标、更新/卸载/纹理 writer 的全部路径、hook 返回后 info 尚在构造搬移的情况。声明存在不等于所有释放都可见；不能承诺单加 dtor 就已解决全部生命周期问题 |
| 暂停边界 | 此提交只有文档；没有定义/安装/调用新增 hook，也没有绑定实现。主代理审阅并取得授权后再继续；若还需要 unload/其它 hook，仍须先报告 |

## 拟实施的保护层（未实现）

| 层 | 设计 | 边界 |
| --- | --- | --- |
| 入口身份 | world token、owning client、当前 local player、subclient、资源世代；更新前后重新核验 | token 不是引擎对象锁 |
| 安全读取 | 复用 SkinProbeRules 地址/页权限规则；VirtualQuery 跨 region，MEM_COMMIT 且可读，拒绝 GUARD/NOACCESS/溢出。仅 POD 的独立 __try/__except 小函数读取；C++ 对象留在外层 | 页面检查有 TOCTOU，SEH 只防访问异常，不证明对象语义 |
| 本地 mObject | 先保护 player.mSkin/ref/owner 读取，再保护 mObject 起址与字段范围；不读/复制/sizeof 旧 ThreadOwner 线程尾部 | shared_ptr 的控制块获取也必须保护；不能对可能伪造的控制块直接 .lock()/复制后任由析构执行 |
| 元数据快照 | 有界复制字符串元数据/缓冲到 POD；验证 SSO/size/capacity、图像尺寸、vector 三指针、persona/arm 原始字节；只读合格经典本地对象 | 不调用 native std::string 比较，不遍历未知 vector 元素 |
| 回调关联 | 只在本地 owner/fullId 能对应本次 skin 时保存 this+世代，拒绝冲突；render 只读取该对象，核对关联身份与 dirty | 允许仅 fullId 的条件尚须确定；A→B→A 不能仅凭同字符串复活旧候选 |
| 布局自检 | 现有 SDK sizeof(ClientSkin)=384、sizeof(ClientSkinInfoData)=328 是编译证据；回调活对象上另核对 mSkin、subclient、bool、vector、texture 字段合理性 | 不通过全局禁用；无需对任意 registry ClientSkin 做运行时追踪。合理值也不能单独证明布局 |
| GPU 发布 | valid、!dirty、动画纹理为空、LoadedBit、非 missing、尺寸匹配、tracking valid、variant/底层资源有效；取得类型化 ClientTexture owner，借用到同步 draw 结束 | 不自行上传皮肤像素；共享所有权不证明纹理属于当前请求 |
| 失效 | 换世界/玩家/皮肤/维度/资源世代、更新开始、析构入口均撤销；失效前开始的回调不得晚到恢复旧世代 | 资源清理后若没有新的 update，可能持续默认；必须设计重新关联，不能留旧 raw 指针冒充弱引用 |
| 日志 | /taczskin diag 保留；[arm-skin] 带 path=update-observer-single-info、reason、WxH、slim、ready、revision、VirtualQuery/SEH 拦截总数；按决策变化去重并限频 | 默认回退原因同样限流；无需每帧输出 |

现有失效入口：src-client/client/render/PlayerArms.cpp:216、:235；GunRenderer.cpp:296、:1071、:1579；ClientShooter.cpp:959。它们可以处理 TACZ 世界与资源变化，但不能证明原生同世界 info 析构一定先执行这些入口。

## 拟实施的回退矩阵（未实现）

| 条件 | 动作 | 原因/证据要求 |
| --- | --- | --- |
| 两 hook 任一缺失 | 全局禁用本轮绑定，默认臂 | observer/lifetime-observer-unavailable |
| 页面/SEH/布局自检失败 | 撤销候选、计数、禁用异常路径，默认臂 | pointer-unreadable / seh-intercepted / layout-selfcheck-failed |
| 世界/玩家/资源世代变化、析构 | 清候选，默认臂；不复用上一帧 native | identity-or-generation-changed |
| update 进行中、dirty、加载未完成 | 默认臂，等待可验证的本次发布 | skin-updating / skin-publication-pending / texture-pending |
| 没有本地匹配、owner/fullId 冲突 | 默认臂 | association-unverified / owner-id-conflict |
| Persona/pieces/动画/自定义 geometry | 默认臂 | nonclassic-or-animated / custom-geometry；不能照搬 0.4.73 允许非空 JSON 的放宽策略 |
| 宽高异常或 CPU/GPU 不一致 | 默认臂 | texture-layout-unsupported / texture-size-mismatch |
| 确认经典细臂/粗臂但 native 未就绪 | Alex/Steve；未知宽度用 Steve | 几何名需兼容实测 customslim；枚举矛盾需诊断 |
| 任意 native 失败且默认资源可用 | 始终提交默认纹理和对应网格 | 不能出空白；现有 prepareDefault 在默认 PNG/textureGroup 失败时会不绘制，PlayerArms.cpp:168、:184，绝对无空白仍需补默认缓存/资源策略并实机验证 |

## 与 0.4.73 的差异及待实施规则

| 项目 | 0.4.73 | 本设计 |
| --- | --- | --- |
| 来源 | 遍历所有 ClientSkin，直接解引用 stored 字符串 | 回调关联一个 info；禁止 registry 全量遍历 |
| 寿命 | serialized shared owner 防释放，但 info 来源未加固 | 独立 info 失效观察与世代；新增 hook 未获本阶段实现授权 |
| 指针保护 | 无逐步 VirtualQuery/SEH | POD 小函数、页检查、字符串边界、运行时布局自检，异常关闭 |
| ThreadOwner | 删除旧门后直接 mObject | 同样删除旧字段依赖，但保护读取链每一步 |
| 自定义 JSON | 可非空 | 本任务明确要求自定义 geometry 回退；标准导入是否带非空原生 JSON、如何区分仍需明确证据，不能直接认为 object=custom 或一律放行 |
| 64x32 | 拒绝 | 需要新增 legacy UV：左右臂共享旧右臂岛并镜像左侧，无袖层；当前 PlayerArms.cpp:18 使用现代左臂岛，不能仅放宽尺寸规则 |
| 128 | 经典归一化 UV | 继续按实际尺寸控制 inset；需确认像素尺寸与归一化 UV，不重复上传 |
| 测试 | 历史 828 用例通过但实机崩溃 | 待基线 902+新增；表驱动覆盖生命周期策略、dirty/A→B→A、保护分类、宽细臂和 legacy UV。纯规则测试不能证明游戏原生寿命 |

## 主代理实机步骤

| 步骤 | 操作 | 验收 |
| --- | --- | --- |
| 1 | 经典粗臂/细臂，64x64/64x32 各一（若可得），另测 128；/taczskin diag | source=native、选中路径明确，左右手与本人皮肤一致；legacy 无越界/虚构袖层 |
| 2 | 游戏设置换肤 A→B→A | 本次发布后及时更新，无旧候选复活，无空白/闪烁 |
| 3 | 换维度、退出重进、资源重载、普通/deferred/RTX | 无崩溃；失效后重新关联或明确默认原因 |
| 4 | Persona、动画与自定义几何 | 默认 Steve/Alex，不崩溃，不串用上一个经典皮肤 |
| 5 | 连续开火、换弹、收放枪、转视角 | 骨骼动画及贴图稳定 |

## 验证记录与明确未完成项

| 项目 | 本轮结果 |
| --- | --- |
| 文件范围 | 仅 docs/SKIN-ARMS-0.4.86.md；未动主树/merge-build、游戏/BDS、SDK、参考源、枪包、存档 |
| 文本 | 新文档统一 CRLF、UTF-8 无 BOM，提交前按字节核对 |
| 实现/版本 | 未实现；xmake/tooth/BP/RP/测试/README 仍 0.4.85，LL 26.60.7 不变；未添加 CHANGELOG/ROADMAP 的功能交付声明 |
| client/server/test 构建 | 未执行，只有文档；无 0.4.86 DLL，不提供旧 DLL 哈希冒充新产物 |
| 测试数/断言/EXE 时间戳 | 未运行、未核验；902+新增验收未完成 |
| symbol_missing/weak、双端 SHA256 | 未产生新构建报告或 DLL，不能声称 0 |
| packet 检查 | python scripts/check-packet-handlers.py：25 包、0 缺失、0 错误；无新包 |
| 部署/实机/push/merge | 均未执行 |

下一步所需审阅是上述 **ClientSkinInfoData::$dtor() 新 hook**，以及是否有足够证据覆盖原生释放/卸载路径；不是请求采用 B 绕开生命周期问题。此报告不把“类型声明存在”或“SEH 能拦截”当成已经恢复真实皮肤的证据。
