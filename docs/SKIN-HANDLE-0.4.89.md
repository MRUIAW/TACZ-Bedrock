# 0.4.89 皮肤 texture-no-handle：实施计划

状态：计划已记录，待调查/实现/实机。2026-11-15，基线 dev/a51b5d8。

| 阶段 | 工作 | 验收 |
| --- | --- | --- |
| 1 | 核对 textureHandle 的所有返回分支、SDK 和 Playback/LL 参考实现 | 区分源码确定、实机证据与推断；若需要新原生入口则报告精确声明，不擅自调用 |
| 2 | 提取 handle 检查纯规则，补逐步诊断及表驱动测试 | 保持几何名粗细优先和 0.4.87 元数据策略；无新增 hook/MCNAPI/包 |
| 3 | 在现有入口能力内修复确定的错误，保留逐帧重评估 | 不缓存失败，不复用旧皮肤句柄，不放弃现有内存/生命周期保护 |
| 4 | 同步 0.4.88→0.4.89 字符串、CHANGELOG、ROADMAP 和最终报告 | LL 26.60.7 断言不变；文件 CRLF/UTF-8 无 BOM |
| 5 | 源码定稿提交后隔离后台构建 client/tests/server，回 client 配置 | 构建期间不改源码；测试全过、两端缺失符号 0、EXE 新于源码、25 包/0 缺失、DLL SHA256 |

| 用户提供实机证据 | 当前解释 |
| --- | --- |
| customslim、64×64、Persona=false，动画等全空，两个 JSON 为 object/type=7、size=2；relaxed allowed=true，strict allowed=false | 0.4.87 限定放宽已按预期生效，不调整 |
| slim=true、candidate/selected=true，但 texture-no-handle；VQ/SEH=0，无崩溃 | 句柄验证路径返回 false，具体分支尚未知；不能直接认定异步加载 |
| 偶尔 skin-update-not-observed，dtorCalls 增长 | 独立的观察关联状态，记录但不新增 hook |

Worktree：C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-skin-handle。只读 merge-build 配置/工具与参考目录；不部署、不启停游戏/BDS、不使用 IDA、不 push/合并 dev。每块完成后提交。
