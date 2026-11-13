# C 键主动趴下：实现设计（0.4.58 取证之后）

本文是 `DESIGN-CRAWL-KEY.md` 的后续。那份文档回答“能不能做”，本文回答“用哪条路做、先做多少”，并列出需要用户批准的事项。

标注沿用原文：**日志证据**（本次 BDS 实测）、**SDK 声明**（头文件）、**源码确定**（本仓库代码）、**设计建议**、**待实机**。本文没有写任何代码，没有安装 hook，没有申请符号。

## 1. 取证结论

证据文件：`crawl-evidence-console.txt`（BDS）、`crawl-evidence-client.log`（客户端）、`crawl-summary.txt`（汇总脚本输出）。服务端 revision 与客户端 revision 各自独立计数，不能当作同一组。

### 1.1 已证实

| 结论 | 证据 |
| --- | --- |
| 原生进入爬行时，AuthInput 带 `StartCrawling`（位 40） | 客户端 revision 5 序号 1195，packetInputTick=11449，`start=true`；服务端 revision 7 序号 1371，同一 packetInputTick=11449，`start=true`，两边 `authBits` 完全相同，是同一次进入 |
| 原生退出爬行时，AuthInput 带 `StopCrawling`（位 41） | 服务端 revision 7 序号 1554（tick 11590）、1782（tick 11762）为 `stop=true` |
| 服务端爬行状态可读 | revision 7 有 273 行、revision 9 有 51 行 `crawl=true`；这些行同时 `rawCrawl=true`、`horizontal=true`、`sneak=false`、`swim=false` |
| 客户端爬行状态可读 | revision 5 有 89 行 `crawl=true` |
| 进入的服务端状态转换紧跟 Start 包 | revision 7：Start 在 tick 11449（序号 1371），状态转换在序号 1374 |
| 爬行与游泳、潜行互斥 | 汇总里 crawl=true 的位姿元组 swim、sneak 均为 false；游泳和潜行转换单独出现 |

### 1.2 未证实

| 问题 | 原因 |
| --- | --- |
| 客户端“退出爬行”的完整事件 | 客户端只有 1 次 `start=true` 和 0 次 `stop=true`。客户端采样不连续，且有些 revision 因窗口到期而缺行 |
| 位 40/41 是否就是“触发”爬行的原因 | 日志只证明 Start 与进入同时出现，不能区分“客户端先判定再上报”还是“上报后才判定”。`actionsRaw` 全 0，动作位 32/33 在采样点没被观察到 |
| 开阔地注入 Start 是否会被服务端接受 | 所有阳性样本都在低顶或活板门下，没有开阔地样本，也没有注入试验 |
| 净空字段 | 服务端 `unblockedStand/Sneak/Crawl` 全部 `unavailable`；本次没有逐项核对客户端净空字段 |
| 单人模式 | 本次只测了远端 BDS |

### 1.3 对上一轮结论的更正

上一轮我把汇总里的位姿元组当成了爬行转换。元组是 `(crawl, swim, sneak)`（`scripts/summarize-crawl-probe.py` 的 `pose()`），其中大多数转换其实是潜行或游泳。本节 1.1 的数字是重新按 `crawl=true` 过滤得到的，已替换上一轮的说法。

### 1.4 补充取证（可选，仍只读）

要回答“注入 Start 是否被接受”，只读取证不够，需要行为试验，见 4.3。若只想补净空字段：在客户端探针里为 `PlayerInputRequestComponent` 的三个净空字段单独加一行输出即可，不需要新 hook。

## 2. 候选方案对比

SDK 位置（均为 LeviLamina 26.60.0 头文件）：

- `PlayerAuthInputPacketPayload.h:67-68`：`StartCrawling = 40`、`StopCrawling = 41`。
- `PlayerActionType.h:39-40`：`StartCrawling = 32`、`StopCrawling = 33`。
- `SynchedActorDataAccess.h:32`：`MCAPI void setActorFlag(EntityContext&, ActorFlags, bool)`，`ActorFlags::Crawling = 114`（`ActorFlags.h:120`）。
- `Actor.h:215`：`isCrawling()` 读取同一个 flag。
- `SneakTriggerSystem.h:26-37`：`MCNAPI void doIntentTick(...)`。`MCNAPI` 表示该符号被有意标记为不可用，按 LeviLamina 的约定不得调用，需走 mcapi-requests。
- 源码确定：客户端已有 `LoopbackPacketSender::$sendToServer` hook，会在 origin 前改 `PlayerAuthInputPacket.mInputData->mContainer`（`ClientAim.cpp:223-242`，目前用来过滤冲刺）。

### 方案 A：经已有发送 hook 注入原版 Start/Stop 位

- **触发路径**：客户端按 C，在下一个 AuthInput 里把位 40 置真（退出时位 41）。
- **客户端预测一致性**：差。改的是出站包，不会倒流成本地模拟，本地玩家姿态、碰撞箱、相机仍按原生逻辑算。可能出现所有者预测相反、来回纠正。
- **服务端权威**：服务端自己决定接受与否，空间不够可能直接拒绝，或接受后下一 tick 又被原生判断站起。无法区分“C 键请求”和“低顶被迫”。
- **开阔地保持**：**未证实**，很可能不能保持。
- **持枪/空手**：包不带来源，服务端不能区分是不是 C 键。`can_crawl`、`EnableCrawlWithoutGun` 只能靠客户端自觉。
- **对低顶避碰的影响**：无，不改原生逻辑。
- **失败回退**：关掉开关即可，不留状态。
- **新增 hook/符号/包**：无。这是最大优点。
- **风险**：可能完全无效；服务端资格校验缺失。
- **工作量**：小（约 1-2 天），且可以作为探针先验证。

### 方案 B：服务端 `setActorFlag` 写 Crawling 标志

- **触发路径**：需要某种方式把 C 键意图送到服务端（没有现成通道，要么复用 A 的包位，要么另开包）。服务端收到后调用 `setActorFlag(..., Crawling, true)`。
- **一致性**：**日志里没有证据**说明写 flag 会自动更新碰撞箱尺寸和眼高。原设计文档已指出“手拼 flag+AABB 不建议产品化”。
- **服务端权威**：强，资格可在服务端校验。
- **开阔地保持**：flag 能写，但原生每 tick 的空间判断可能把它清掉。**待实机**。
- **新增 hook/符号/包**：`setActorFlag` 是 `MCAPI`，可直接调用，不需要新符号。但需要意图通道。
- **风险**：尺寸和相机不同步；与原生 Stop 抢写。
- **工作量**：中。

### 方案 C：新增 `doIntentTick` hook

- **触发路径**：在 `SneakTriggerSystem::doIntentTick` 里，当 C 键意图有效时直接往 `PlayerActionComponent& actions` 写 32，让引擎自己走完整的爬行转换。
- **一致性**：最好，走的是原生决策链，客户端预测和服务端权威使用同一套逻辑。
- **开阔地保持**：每 tick 持续写动作位即可保持，**待实机**。
- **资格校验**：服务端同一个 hook 里可读主手并判断 `can_crawl`。
- **新增 hook/符号/包**：**需要用户批准**。而且 `doIntentTick` 在头文件里是 `MCNAPI`，按 LeviLamina 规则不能直接调用；hook 它要先确认链接是否可行，并走 `docs/VALIDATION.md` 的符号申请流程，用真实链接器输出，不手写修饰名。
- **风险**：签名含多个 ECS 组件引用，生命周期和线程需要核实；hook 一个每 tick 都跑的系统，影响面大。
- **工作量**：中到大。

### 方案 D：自定义 CrawlIntent 包加服务端执行器

- **触发路径**：客户端发意图包，服务端校验后执行。
- **执行器**：仍要靠 B 或 C 才能真正改姿态，所以 D 只解决“意图怎么送达”，不解决“怎么执行”。
- **新增包**：**需要用户批准**，并且要通过 `scripts/check-packet-handlers.py`，默认 `Optional=true`。
- **工作量**：大。

### 推荐

**先做方案 A 作为行为探针，不当产品交付。** 理由：它不需要任何新 hook、符号或包，成本最低，且能直接回答最关键的未知——“开阔地注入 Start 会不会被服务端接受并保持”。结果决定下一步：

| A 的试验结果 | 下一步 |
| --- | --- |
| 开阔地能接受并稳定保持 | 补服务端资格校验（见 4.2），A 就是最小可交付版本 |
| 被接受但很快被原生清掉 | 申请 C（`doIntentTick`），在原生链里持续写动作 |
| 直接被拒绝 | 评估 B 加意图通道，或申请 C |

不推荐一开始就做 C 或 D：它们都需要用户批准，而 A 的结果可能使它们不必要。

### 两档范围

- **最小可交付**：A 加客户端门禁（`can_crawl`、`EnableCrawlWithoutGun`、状态锁），hold/toggle、10 tick 冷却，默认 C 键可改键。服务端暂不校验来源，作为已知差异记录。
- **完整**：在 A 被证明可行的前提下，加服务端资格校验；若 A 不够，再叠加 C。

## 3. 规则映射

Java 参考：`LivingEntityCrawl.java`（服务端 `setCrawling`、`canCrawl`）。其他规则沿用 `DESIGN-CRAWL-KEY.md` 第 7 节，这里只列需要按所选方案调整的行。

| Java 规则 | Bedrock 实现（方案 A） | 差异 |
| --- | --- | --- |
| `setCrawling(isCrawl && canCrawl())`（`LivingEntityCrawl.java:21`） | 客户端判断 `canCrawl` 后才置位 | 服务端不重判，见 4.2 |
| `ENABLE_CRAWL` 总开关（`:35`） | 读本端配置 | 同上 |
| 无效状态：死亡、旁观、乘载具（`:38`） | 客户端门禁，同样拒绝 | 同上 |
| 无效运动：正在跳跃、游泳、不在地面（`:39`） | 客户端门禁，同样拒绝 | 同上；Bedrock 的“跳跃”读 `MoveInputComponent`，需单独核实 |
| 不兼容姿态：睡眠、滑翔、自旋攻击（`:40`） | 客户端门禁拒绝睡眠、滑翔；自旋攻击是 Java 专有 | Bedrock 无对应概念 |
| 爬行中每 tick 重判，失败则退出（`tickCrawling`，`:24-32`） | 每个客户端 tick 重判，失败置位 41 | 退出不受 `EnableCrawl` 门禁 |
| 无枪时 `ENABLE_CRAWL_WITHOUT_GUN`（`:51`） | 客户端读配置，空手也能触发 | 同上 |
| 切枪后重新判定资格 | 每个客户端 tick 重判 | 无 |
| 低顶被迫趴下不受 `can_crawl` 限制 | 不改原生逻辑 | 一致 |

与现有消费者的关系：0.4.43 的原生爬行动画、镜头倍率和 0.4.47 的 pitch 限制都读原生 `Crawling` flag（`NativeCrawl.h`）。方案 A 不改 flag 的写入方，只借原生流程设置它，所以这些消费者不需要改动。

## 4. 状态机与数据流

### 4.1 状态

- `inputDesired`：C 键当前期望（hold 看实际键态，toggle 看切换结果）。
- `ownedIntent`：TACZ 已经请求、尚未被收回的爬行意图。
- `nativeObserved`：原生 `Crawling` flag 的当前读数。
- `serverAccepted`：服务端状态读数；方案 A 下客户端读不到，只能从 flag 同步间接推断。

```
C 键事件(输入线程)
   -> 写 inputDesired (原子量)
客户端 tick(游戏线程)
   -> 门禁: gameplay、存活、非旁观、非载具、非游泳、can_crawl/空手配置、10 tick 冷却
   -> 通过则标记 ownedIntent, 下一个 AuthInput 出站时置位 40
   -> 松键/失焦/死亡/换维度/换世界: 先清 ownedIntent, 置位 41
sendToServer hook (出站)
   -> 改 PlayerAuthInputPacket 位 40/41 (已有 hook, 不新增)
服务端原生流程
   -> 自行决定接受或拒绝, 写 Crawling flag
客户端
   -> 读 nativeObserved; 与 ownedIntent 不一致时记录, 不强写
```

### 4.2 服务端资格校验（方案 A 的缺口）

AuthInput 的位 40 与低顶被迫的 Start 在服务端没有区别，因此不能一律拒绝 `can_crawl=false` 玩家的 Start。最小版本接受这个缺口并记录为已知差异。要补上，必须引入 C 或 D。

### 4.3 行为试验（方案 A 的验收）

建议加开关 `/taczcrawl try 1|0`（客户端，默认关）。开启后按 C 在下一个 AuthInput 置位 40，并复用现有 `crawlprobe` 记录两端结果。判读：

- 服务端 `crawl` 变真且持续 ≥ 20 tick → 开阔地可行。
- 变真后在 2 tick 内回 false → 被原生清掉。
- 始终不变真 → 被拒绝。

单人与 BDS 各做一遍；空手和持枪各做一遍。

## 5. 分阶段计划

版本号从 0.4.62 起（0.4.61 是右键卡键修复）。

| 阶段 | 版本 | 范围 | 验收 |
| --- | --- | --- | --- |
| 1 | 0.4.62 | 方案 A 行为试验：`/taczcrawl try`，复用 crawlprobe，不做门禁和 UI | 回答上表三种结果之一，附日志 |
| 2 | 0.4.63 | 按结果实现最小可交付：C 键、hold/toggle、冷却、客户端门禁、可改键 | 单人与 BDS 的开阔地 hold/toggle、松键起身、切枪、死亡、换维度 |
| 3 | 视结果 | 服务端资格校验或方案 C（需批准） | 另行制定 |

回退开关：`/taczcrawl try` 默认关；阶段 2 加 `meleeKey` 同类的 `crawlKey` 配置，可设为 `Disabled`。

## 6. 需要用户批准的事项

目前**没有**必须现在批准的事项：阶段 1 只用已有 hook，不新增 hook、符号或包。以下仅在 A 的试验结果不足时才提出：

| 事项 | 具体内容 | 为什么现有手段不够 | 边界 | 开关 |
| --- | --- | --- | --- | --- |
| 新 hook：`SneakTriggerSystem::doIntentTick` | 签名见 `SneakTriggerSystem.h:26-37`，`MCNAPI` | 仅当 A 的试验显示注入包位不能稳定保持或被拒绝 | 仅读写 `PlayerActionComponent`；默认关；先走符号申请，不手写修饰名 | 待定 |
| 新网络包：CrawlIntent | 客户端到服务端意图，必要时加结果包 | 仅当需要服务端区分 C 键与低顶 | `Optional=true`，运行 `scripts/check-packet-handlers.py` | 待定 |

## 7. 风险与未决问题

- 注入 Start 在开阔地是否被接受：**未证实**，是整个方案的前提。
- 客户端预测与服务端不一致时的表现（抖动、相机拉回）：待实机。
- `doIntentTick` 是 `MCNAPI`：能否 hook 取决于链接器，不在本文判断范围。
- 单人模式未取证：集成服务端与客户端同进程，不能想当然沿用 BDS 结论。
- 本文的证据只来自一次远端 BDS 测试，revision 5 是唯一完整窗口，样本量小。
