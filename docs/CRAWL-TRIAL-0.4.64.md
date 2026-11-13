# 0.4.64：C 键试验可观测性

以 dev@d2701fd 的 0.4.63 为基线，只增加日志与诊断可用性。`src/gun/CrawlTrial.h` 原文保持不变；40/41 的置位规则、清理、单次/持续请求、原生 Stop 延期均沿用 [0.4.63](CRAWL-TRIAL-0.4.63.md)。不新增 hook、RVA、LL 符号或包，不写 PlayerActionComponent/flags，不部署或启动游戏。

## 用户操作

1. 客户端执行 `/taczcrawl try 1`，看聊天回显 `try=true`、revision、`diagRemainingMs`、`diagExpired`、`lastKeyMs` 和 injected/skipped。未开 diag 时提示“diag 未开启，输入记录将缺失；试验日志不依赖 diag”。时间窗口不再有固定剩余帧，`diagFramesRemaining=unavailable(time-window)` 明确标识，另显示输入/状态剩余行数。
2. 可选执行 `/taczcrawl diag 1`；要判断服务端接受/保持，再在服务端执行 `/tacz rdebug crawlprobe 1`。BDS 与单人均分别开启两端探针。未开探针仍能判断按键/门禁/注入链，但无法判断服务端接受。
3. 关聊天框，等一个客户端 tick，在开阔地按 C。读客户端 `[crawl-trial]`：`key-event` → `inject` 或 `skip`，用下表定位。按 C 再次请求退出，至少观察 4 秒。hold 仍需 `try 1` 之后执行 `/taczcrawl try hold 1`。
4. `/taczcrawl try status` 可随时查计数；结束执行 `/taczcrawl try 0` 输出 summary，探针分别关 0。保存完整日志，运行 `python scripts/summarize-crawl-probe.py console.txt latest.log --trial-wait 40`。原版低顶阳性、空手/持枪、单人/BDS 及失焦/死亡/换维度回归步骤仍见旧文档。

## 独立试验日志

每行公共字段：`event revision trySequence clientTick world runtime dim subId localMonotonicMs`。tick 未知写 unavailable；毫秒为客户端 steady clock，不能和服务端相减。`key-event` 记录只在 try 开启时产生，默认关闭的入口在读取游戏状态、锁与格式化之前返回。

| event | 信息 |
| --- | --- |
| `try` | action=on/off、enabled、hold；每次 on 新 revision、清试验状态及日志预算 |
| `hold` | action=on/off、enabled、hold；不补充注入请求 |
| `key-event` | down、edge、eligible、conflict（melee/unload）、modifiers、textboxFocused、inGameplay、enabled、gateReason；调用 key 后 desired/pending/scope.valid/scopeInvalid |
| `inject` | 实际置位的 packetInputTick、sender/subId、request、original40/original41、nativeStop；原来已为 true 仍算实际应用 |
| `skip` | pending 或持续 enter 存在时的 scope-invalid/scope-mismatch/sender-mismatch/subId-mismatch/nativeStop-deferred/non-auth-input；失焦/生命周期/refresh 清 pending 也记录解释 |
| `trial-state` | 每两秒最多一行，enabled/hold/desired/pending/scope.valid、lastInjectTick、累计 injected/skipped、nativeCrawl |
| `summary` | 关闭/重开旧 revision 时的 injected/skipped/suppressed 与逐原因计数 |

scopeInvalid 列出 world/actor/client/sender/subId/gameplay/alive/spectator 缺失项；提前无法取得世界、client、actor 时记录首个阻断项，绝不为了补字段改变 `current()` 返回身份。nativeCrawl 只在已有 ClientLevelTickEvent 的确切本地玩家/level 上调用探针已用的 `isCrawling()`，不在按键/发送/渲染线程读 ECS；无法确认时 unavailable。最近 key 的 lastKeyMs 是同一进程绝对单调毫秒。

预算独立于 diag：每次 try on 至多 199 普通行加 1 条最终 summary；每秒最多 19 普通行，预留 summary 第 20 行。超额只累加 suppressed；hold 不重置预算。关闭/重复 on 在高频发生时，各 revision 独立计费。计数始终更新，预算耗尽仍照常执行原决策；try off 的普通事件可能被限流，最终 summary 的 reason=try-off 保留关闭事实。默认关闭时 tick/注入/按键入口无游戏读取、锁或日志分配。

合成样例（不代表实机）：

```text
[crawl-trial] event=try revision=1 trySequence=0 clientTick=unavailable world=1 runtime=55 dim=0 subId=0 localMonotonicMs=1000 enabled=true hold=false action=on
[crawl-trial] event=key-event revision=1 trySequence=1 clientTick=20 world=1 runtime=55 dim=0 subId=0 localMonotonicMs=3000 down=true edge=true eligible=true conflict=false modifiers=0 textboxFocused=false inGameplay=true enabled=true gateReason=none desired=true pending=enter scope.valid=true scopeInvalid=none
[crawl-trial] event=skip revision=1 trySequence=1 clientTick=21 world=1 runtime=55 dim=0 subId=0 localMonotonicMs=3050 reason=nativeStop-deferred packetInputTick=21 sender=4 pending=enter scopeInvalid=none nativeStop=true
[crawl-trial] event=inject revision=1 trySequence=1 clientTick=22 world=1 runtime=55 dim=0 subId=0 localMonotonicMs=3100 packetInputTick=22 sender=4 request=enter original40=false original41=false nativeStop=false
```

## 90 秒窗口与限额

客户端不再用 4000 frame 到期，服务端不再用 400 server tick 到期。两端都用单调时间 90,000 ms，客户端首个有效存活玩家 tick 起算；服务端首个玩家 tick 起算，尚无玩家时 origin 为空、status/control 显示 waitingForPlayer=true，world=0 不会空耗窗口。已有 origin 后连续计时，换世界不延长，也不自动重开。expired 后必须重新开 1。

每个 revision、每个已准入玩家身份窗口保留原输入 1024 行上限，新增状态 4000 行上限；换 scope 不补充额度。共享进程 128 行/秒（普通 96，优先保留 32）及最多 64 玩家不变。客户端计数 frame 仅作为诊断值，不再决定到期。输入无变化 heartbeat 从 4 tick 改为 20 tick，各输入变化和原生转换仍优先采样；状态采样频率不降低，以免破坏原连续 serverTick 的 accepted-held/rejected 判据。与 C 自动重开相比，固定时间窗口避免多次 C 无限延长/补充预算；相应取舍是大量连续输入变化仍可提前耗尽 1024 行，回显剩余行数并在 summary 说明 dropped，需新 revision 重测。90 秒内状态仍受总量与共享速率限制，不能保证无丢样。

## 汇总与离线证明

`trial-events` 按客户端本地毫秒列出开关、按键门禁、注入和跳过。没有注入证据时输出 `trial=no-injection reason=...`：key-not-reached-module、eligible=false:分量、scope-invalid:项、scope-mismatch、sender/subId-mismatch、nativeStop-deferred、non-auth-input、no-pending 或 pending-without-auth-input-evidence。key-not-reached-module 表示开启到日志结束没有模块记录，无法单独证明用户确实按了 C；日志 suppressed 时明确告警，summary 已有 injected>0 而事件缺失时不能误判无注入。独立日志证实 inject 但无 diag 收发/状态/summary 时，接受判读仍为 inconclusive。原 accepted-held/accepted-cleared/rejected 判据不变。

纯原因、日志预算与时间窗口位于 `src/gun/CrawlObservability.h`，无游戏头。`tests/CrawlTrialOracle0463.h` 冻结 d2701fd 的 Trial（只改 namespace），随机种子 0x04630464、100,000 次状态操作逐步比对所有字段、注入返回值和包位；另有边界/序列测试与 Python 合成日志、调用点静态检查。离线通过只能证明决策与可观测接线，开阔地服务端是否接受、是否保持、客户端预测/相机/AABB 一致性仍待实机。

交付路径 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-observe-artifacts`；最终提交、测试数量/断言/时间戳、两端 SHA256 与 missing/weak 见工件 evidence。没有 push、合并 dev、访问用户存档或启停 BDS。

2026-11-13 离线结果：Windows x64 Release 双端构建通过；C++ **784 用例 / 16,602,553 断言**全通过（基线774，新增10）；Python **49 项**通过；packet handlers **24 包、0 缺失、0 错误**。两端符号均 **missing=0 / weak=0**。最后 C++ 源码 UTC `2026-11-13T10:34:41`，强制重建测试 EXE UTC `2026-11-13T10:35:58`，严格晚于源码。变更文本统一 CRLF、UTF-8 无 BOM，版本 header/modules/dependencies 为 0.4.64。

```text
client SHA256 F62AE7ED4E8A89FA0A37B737F7B970D409A5620E4858D12B42539B2F44B51DA8
server SHA256 492AB46065587F2BA9B930BB00CA2202715B3533CD24816D70230474FB070037
```
