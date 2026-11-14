# 0.4.87 皮肤手臂诊断与判定放宽：实施计划

状态：计划已记录，待实现/待实机。基线 dev/7c4ef1e，2026-11-14。

| 阶段 | 工作 | 验收 |
| --- | --- | --- |
| 1 | 核对当前 Metadata、选择规则、client 命令及实机拒绝证据 | 区分已知日志与 JSON 非空的推断 |
| 2 | 提取 strict/relaxed 纯规则；新增 persona、容器空状态及 JSON type/size 诊断 | 经典名限定放宽，Persona/动画等继续拒绝，表驱动测试 |
| 3 | 增加 /taczskin strict 0/1，默认 0；逐项日志、臂宽来源与放宽标记 | 复用已有命令和 hook，无新包/MCNAPI |
| 4 | 同步 0.4.87 字符串、CHANGELOG、ROADMAP 和最终文档 | LL 26.60.7 不变；CRLF UTF-8 无 BOM |
| 5 | 隔离后台构建 client/tests/server 并回 client 配置 | 测试全过、双端符号为 0、EXE 时间戳、packet 与 SHA256 |

## 已提供实机证据与假设

| 项目 | 证据等级 | 含义 |
| --- | --- | --- |
| source=default、reason=nonclassic-or-animated-or-custom-geometry，经典 customslim 与 Persona 交替 | 用户提供实机日志摘要 | 当前元数据总拒绝门触发，尚不清楚具体字段 |
| hooksUpdate/hooksDtor/selfcheck=true，dtorCalls 增长，VQ/SEH 拦截为 0，无崩溃 | 用户提供实机日志摘要 | 已观察路径工作；不证明全部生命周期/布局都安全 |
| 导入经典皮肤的 geometryData/mutable 非空导致误拒绝 | 待验证推断 | 本版逐项输出后确认，不能提前写成实测事实 |

不新增 hook，不使用 IDA，不改主树/merge-build/SDK/枪包/存档，不部署、不启停游戏/BDS、push 或合并 dev。每块完成后提交。
