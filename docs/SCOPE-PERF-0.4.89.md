# 0.4.89 瞄具窗口性能重做

## 初始计划

| 阶段 | 实施 | 验收 |
| --- | --- | --- |
| 1 | 从 dev 7c4ef1e 建立 feat-scope-perf2，立即提交计划 | 核对 worktree 路径在 C:/Users/MRUIAW 下，不合并旧分支 |
| 2 | 调查共享 QuadList Mesh 范围参数，区分源码证据、实机证据与推断 | 不把 SDK 参数名或离线顶点测试当作 GPU 语义证明 |
| 3 | A：复用纯 CPU 裁剪优化与冻结 0.4.85 参考，默认开启 | 保持逐组双缓冲、原局部原点、原矩阵和 renderMesh(...,0,count) 提交方式 |
| 4 | B：共享缓冲范围提交设为运行时实验功能，默认关闭 | 客户端 /taczscope perf 0 或 1；开启打印警告；分段计时保留 |
| 5 | 更新 0.4.86→0.4.89 字符串、CHANGELOG、ROADMAP 与本文 | LL 26.60.7 断言不变，不改阶段状态符号 |
| 6 | 隔离后台 client→tests→packet→server→恢复 client→stage | 两端符号为 0、全量测试、EXE 时间戳、SHA256、CRLF/UTF-8 无 BOM |

## 已知问题与边界

| 证据 | 结论 |
| --- | --- |
| 用户 0.4.87 实机 | ACOG 出现大量黑色碎片和尖刺，视觉未通过；dev 已整体 revert，不能直接合并旧分支 |
| 用户性能观测 | AK47+ACOG CPUmean≈1.0 ms、uploadsMax=2、clipMean≈1.4–1.7 ms、FPS≈193；性能改善不抵消视觉失败 |
| 本轮默认策略 | 优先恢复已验收的引擎提交路径，仅改变 CPU 算法；范围合并默认关闭，未证明前不建议启用 |
| 操作约束 | 不新增 hook/网络包、不调用 MCNAPI、不使用 IDA、不部署、不启停游戏/BDS、不改主树或 merge-build |
