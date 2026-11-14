# TargetBlock vftable 0.4.89 实现计划

| 阶段 | 实施内容 | 验收与提交 |
| --- | --- | --- |
| 1 | 从 dev / 3b6a781 建立 feat-target-vftable 独立 worktree，记录计划 | 立即提交本计划，核对 worktree 位于 C:\Users\MRUIAW 下 |
| 2 | 阅读仓库规则、holeTarget 调用与 SDK TargetBlock 声明，核对已有链接探针 | 不使用 IDA，不修改 SDK；记录源码证据 |
| 3 | 以 TargetBlock::$vftable 替换主判定，保留原实现为启动自检失败的退路；提取可测试纯函数 | 分块提交；不增加 hook、RVA、网络包或 MCNAPI 调用 |
| 4 | 新增测试，版本升至 0.4.89，更新中文证据文档、CHANGELOG、ROADMAP | 保持 LL 26.60.7，明确源码确定与待实机项目 |
| 5 | 复制独立构建配置，等待已有构建结束后后台构建 client / tests / server | 两端构建及 symbol_missing=0；测试全过；25 包检查；时间戳、SHA256、CRLF 与 UTF-8 无 BOM 检查 |
| 6 | 提交最终验收结果并报告全部提交、产物、退路矩阵与实机步骤 | 不部署、不启停游戏/BDS、不 push、不合并 dev |

## 范围约束

旧 holeTarget 实现必须保留为退路。启动时检查目标 vftable 非空、内存可读，失败日志每进程仅一次；红石与命中回调下游逻辑保持原样。构建只在本 worktree 执行，merge-build、_reference、SDK 与用户资源只读。新文件使用 CRLF、UTF-8 无 BOM。
