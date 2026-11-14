# ACOG 镜片 V1/V2（0.4.85）

## 实现计划（2026-11-14）

基线 dev / 0aba0fe；隔离分支 feat-scope-window。设计依据为 SCOPE-LENS-DESIGN-0.4.84.md 第 1、2.2、3.3、3.4、4 节。本计划提交后逐块实现并提交，完成前不将计划视作已验证结果。

| 阶段 | 实现与检查 | 状态 |
| --- | --- | --- |
| 1 | CPU 齐次投影多边形差/交；插值原始位置、UV、法线；处理近裁面、退化、空窗和全覆盖；表驱动测试 | 待实现 |
| 2 V1 | 仅 ACOG 精确识别 ocular 功能节点，恢复物理 ocular0；scope_body 按实际 ocular 投影 O 裁剪，ocular_ring 独立；评估 scope_pos + scope_view ADS 定位 | 待实现 |
| 3 V2 | Java eye-box z=-90、radius=80*p，W=O∩eye-box；枪体去 W、镜身去 O、黑面保留 O−W；path0/1 共用帧内 CPU 窗口，远离窗口组复用缓存 | 待实现 |
| 4 | 三后端使用已有 Mesh/Tessellator MCAPI；CPU 捕获不保存原生上下文；身份/资源/后端变化失效；非 ACOG 保持原路径 | 待实现 |
| 5 | 版本指定字符串升至 0.4.85、CHANGELOG/ROADMAP、最终证据与实机步骤；client/tests/server/client/stage；符号/包检查、时间戳、SHA256、CRLF/UTF-8 无 BOM | 待实现 |

## 边界

不新增 hook、MCNAPI 调用、RVA、修饰名或网络包。若确需新 hook，停止该实现并报告精确声明、用途与失败退路。分划、暗角、畸变、热成像不实现。其他瞄具、无瞄具保留 0.4.83 路径。参考树、SDK、用户枪包只读；不部署、不启动游戏、不 push、不合并 dev。

## 验证记录

当前仅完成隔离 worktree 与计划，算法、两端构建和实机结果均待验证。三后端视觉结果必须区分源码确定与待实机；最终文档补齐文件:行号、性能计数、限制和操作步骤。
