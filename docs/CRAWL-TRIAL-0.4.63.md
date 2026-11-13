# 0.4.63：C 键爬行行为试验

> 0.4.64 操作与独立日志说明见 [CRAWL-TRIAL-0.4.64.md](CRAWL-TRIAL-0.4.64.md)。本文保留 0.4.63 历史行为与交付记录；4000 帧/400 tick 窗口已由新版替换。

阶段 1、方案 A；从 dev@7ef91fa 开始。默认关闭，只复用现有发送 hook 注入原版 AuthInput 40/41；不新增 hook、符号或包，不写动作/flag。0.4.62 已被并行输入任务占用，因此试验改用 0.4.63，设计文档的阶段 2 版本顺延待定。

开阔地是否接受并稳定保持仍待用户实机，离线测试不能回答该行为问题。不做产品 UI、可改键、hold 按键语义、资格门禁或冷却；空手与持枪一视同仁。

## 命令与输入

| 命令 | 行为 |
| --- | --- |
| `/taczcrawl try 1` | 开启试验，增加独立 tryRevision，清期望/排队请求/键态/身份/注入标记，恢复单次模式 |
| `/taczcrawl try 0` | 关闭并清状态；不补发 Stop 或强制起身 |
| `/taczcrawl try status` | 显示开关、revision、hold、desired、pending 与有效身份 |
| `/taczcrawl try hold 1` | 持续请求模式：清当前意图后，每包 Start，直到再次按 C 退出；C 仍然 toggle |
| `/taczcrawl try hold 0` | 恢复单次请求模式，清当前意图 |
| `/taczcrawl diag 1 / 0 / status` | 现有客户端只读诊断，独立开关/revision/预算 |
| `/tacz rdebug crawlprobe 1 / 0` | 现有服务端只读诊断，独立开关/revision/预算；不带参数显示状态 |

无修饰 C 的真实按下边沿切换 enter/exit，重复 down 不重触发；松开 C 仅重置边沿。不吞键盘事件。若现有 meleeKey 或 unloadKey 与该键弦匹配，原有绑定优先，试验不发请求；默认 V / Alt+R 无冲突。开试验后先关聊天框，等一个 tick 建身份再按 C。未处理的连续 C 操作合并为最后期望，避免回放过时 enter。

注入位置为现有 `ClientAim.cpp` 的 `LoopbackPacketSender::$sendToServer`、`origin(packet)` 之前，且早于探针 send-pre。只在已加入世界的 exact local client/player、gameplay HUD、前台进程、存活且非旁观时工作；每次注入重新检查 world/actor/client/runtime/dimension/sender/subId。只修改本地玩家 sender + subId 匹配的既有 PlayerAuthInputPacket，其他包零写入，不构造或额外发送包。

- enter：下一个不带原生 Stop 的 AuthInput 置 40、清 41；单次模式随即消费 pending。
- exit：下一个 AuthInput 置 41、清 40；持续模式同时停止。
- 持续模式每个合格 AuthInput 都请求 enter；**已有原生 Stop 位 41 的包完整保留**，该包不注入 Start，pending enter 延后。此例外用于遵守“不吞原生 Stop”的边界。
- 只写位 40/41，不改其他输入位，不写 PlayerActionComponent、flags、净空、AABB 或相机。原有 sprint 过滤仍按原逻辑执行。

失焦沿已有 focus hook 立即清状态；frame/tick 和发送入口同时核对生命、HUD、旁观、维度、世界与玩家身份。退出世界沿已有 clear 清理。任何失效清 desired/pending/keyDown/身份，不自动恢复旧请求，也不补发停止包；开关仍保持开启，需重新按 C 请求。观察相位之间完全不可见的死亡/复活无法证明捕获，这是现有观察点的限制。

## 记录与判读

复用客户端 `[crawl-probe-input]` send-pre/post，每行增加：

| 字段 | 含义 |
| --- | --- |
| `tryRequest=enter|exit|none` | 这个包实际注入的请求；延期/未请求为 none |
| `tryInjected=true|false` | 是否在该包应用试验位，即使该位原先已真仍记 true |
| `tryRevision` | 试验独立计数，与客户端 diag 和服务端 revision 不等同 |
| `trySequence` | 当前试验 revision 内的 C 按下编号；持续 enter 共享同一编号 |
| `tryHold=true|false` | 单次/持续包请求模式；并非按住 C 的产品模式 |

注入时刻用 `packetInputTick` 同服务端既有 `received-pre-native` 的 Start 对齐，无服务端改动、无来源包；服务端位 40 本身不能辨别原生与试验，来源只由双端日志关联。客户端 send-pre 已是注入后，send-post 表示原 send 返回，不证明交付。关闭 try 时仍可使用原探针，字段为 none/false/0。

```text
python scripts/summarize-crawl-probe.py "console.txt" "latest.log" --context 4 --trial-wait 40
```

`--trial-wait N` 默认 40 input tick，至少 20；在注入之后 N 个输入 tick 内查找首次服务端 crawl。确认收到同 tick Start、单一双方 scope、有关闭 summary、无 malformed/丢样/限速且服务端 serverTick 连续，才能判读。服务端持续时长用连续 serverTick，不能用可能停留/回放的 currentUpdateTick 伪造 20 tick。下一次 C 请求或退出截断当前观察，多个持续 enter 按 tryRevision/trySequence 合并；两端 probe revision 可不同，但同一 input tick 出现多个接收 scope 时返回 inconclusive。既有相关性汇总仍按原版规则独立输出。

| 输出 | 判据 |
| --- | --- |
| `trial=accepted-held` | baseline 为 false；N tick 内变 true，随后连续 ≥20 server tick 保持 true |
| `trial=accepted-cleared` | N tick 内变 true，≤2 server tick 后回 false |
| `trial=rejected` | 完整观察到注入后 N tick，服务端始终不变 true |
| `trial=inconclusive` | 缺对齐/summary/连续样本、scope 冲突、原先已 crawl、持续不足20且清除晚于2、窗口过短或未知值 |

accepted 标签只描述本组观测。低顶组不证明开阔地可行，hold 阳性不证明单次可保持，短窗口 rejected 不证明以后永远拒绝；本地预测、相机/碰撞与服务端保持仍需同时观察。原生 Stop 得以保留，若接受后被清可查相邻 Stop，而不把它屏蔽。

合成日志预期输出（不是真机结果）：

```text
trial=accepted-held tryRevision=3 trySequence=1 runtime=55 packetInputTick=100 waitTicks=40 acceptedAfterInputTicks=1 heldServerTicks=44 reason=server-crawl-at-least-20-ticks
trial=accepted-cleared tryRevision=3 trySequence=1 runtime=55 packetInputTick=100 waitTicks=40 acceptedAfterInputTicks=1 heldServerTicks=2 reason=server-cleared-within-2-ticks
trial=rejected tryRevision=3 trySequence=1 runtime=55 packetInputTick=100 waitTicks=40 acceptedAfterInputTicks=None heldServerTicks=None reason=no-server-crawl-within-window
```

## 用户实机步骤（待执行）

用户自行在独立测试环境加载本版两端工件，记录 MC 1.26.60 / LL 26.60.3、DLL hash、枪包、网络延迟、试验组号、按键与方块净空。**远端 BDS 与单人各完整做一遍**，单人同样需要分别启用两端探针。每组保留完整 server console 与 client latest.log，不只截取成功样本。

1. 空手，开阔平地静止。服务端 `/tacz rdebug crawlprobe 1`，客户端 `/taczcrawl diag 1`，各查 status；等身份建立并确认 baseline crawl=false。客户端 `/taczcrawl try 1`，关聊天框等一个 tick 后按 C 一次；至少等 4 秒，观察本地姿态、碰撞、相机与服务端 crawl。再按 C 一次请求退出。
2. 两端探针关闭以输出 summary，客户端 `/taczcrawl try 0`。立即保存该组 console/latest.log，运行上方汇总，核对注入 tick 与收到 Start，记录 trial 输出。若 suppressed/dropped 非零或不完整则单玩家新 revision 重测。
3. 持枪在同一开阔平地重复步骤 1–2（至少空手和持枪各 3 次），不做 can_crawl 资格过滤。
4. 空手与持枪分别新开一组，先 `/taczcrawl try 1`，再 `/taczcrawl try hold 1`；按 C 后等至少 4 秒，查连续注入及原生 Stop，第二次 C 退出。两端关探针、保存双日志并汇总。开启 1 会恢复单次，故 hold 必须在 try 1 之后设置。
5. 低顶对照：用已知可触发原生 crawl 的活板门/1 格高通道，先记录原生阳性，再在低顶按 C；空手/持枪、单次/持续分别记录。若按 C 前已 crawl，脚本应判 inconclusive；该组用于检验输入、Stop 与尺寸对照，不当主动进入阳性。
6. 另验 UI/失焦、死亡/重生、维度切换、退出重进：先有待处理或持续请求，触发失效后查 status desired=false，回到 HUD 不按 C 应无新注入。检查默认关闭状态 C 不产生试验行为，原生低顶爬行、潜行、游泳、近战和卸载附件不受影响。
7. 结束 `/taczcrawl try 0`、`/taczcrawl diag 0`、`/tacz rdebug crawlprobe 0`。保存从开启前到关闭后的全量日志/summary、操作录像与汇总。400 server tick 窗口约20秒，接近到期就另开组。

未部署、启停游戏/BDS、push 或合并 dev；没有访问用户存档。方案 A 试验如无效，仅报告真实日志与缺口，不自行升级到 doIntentTick、新包或写 flag。

## 离线验证与交付

2026-11-13，分支 `feat-crawl-trial`，基线 dev@7ef91fa；单提交 `feat: add C-key crawl injection trial (0.4.63)`（最终 hash 见工件 evidence/commit.txt）。实际 worktree 核对输出：

```text
F:/MyProject/Minecraft/TaCZ-Bedrock                                7ef91fa [dev]
C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-trial       <commit> [feat-crawl-trial]
```

构建缓存从 merge-build/.xmake 复制，symbol_missing.exe 同源，`_reference` 为指向主树参考目录的 Junction。构建/测试均后台执行，没有部署。输出为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-trial-artifacts`，包含 client/server 的 DLL/PDB/manifest、项目 BP/RP、本文、汇总脚本与合成日志。

| 验证 | 结果 |
| --- | --- |
| 显式 `xmake build -r -y tacz-tests` 后直接运行 EXE | **754 用例 / 14,639,717 断言通过**，0 失败、0 跳过；基线746，新增8个状态序列用例 |
| C++ 纯逻辑覆盖 | 默认关闭、单次 enter/exit 消费、重复 down/快速重按、持续请求、原生 Stop 保留、仅修改40/41、foreign sender/subId、失焦/死亡/旁观/维度/世界/玩家/运行时/client 变化、重复1 revision清理 |
| Python 全量 | **31 项通过**（新增11项试验判读与静态接线检查）；20/2边界、完整阴性窗口、缺样/summary/身份/来源、scope/revision独立、持续合组、退出截断、过时currentUpdate与重放 |
| packet handlers | **24包，0缺失，0错误**；`src-server` 与 `src/net` 相对基线无差异 |
| 双端 Windows x64 Release | 客户端和服务端均成功编译链接，分别 **missing=0 / weak=0** |
| 最后C++源码UTC | `tests/ItemTooltipTests.cpp`，`2026-11-13T09:59:08.849994Z` |
| 重建测试EXE UTC | `2026-11-13T10:00:00.554385Z`，严格晚于全部C++源码/头文件 |
| 工件资源/版本 | 双端manifest=0.4.63，项目packs逐文件bytes核对；BP/RP header/modules/dependencies版本同步 |
| 编码/差异 | 18个变更文本均CRLF、UTF-8无BOM；git diff --check通过，无新增hook/RVA/符号/包 |

DLL SHA256：

```text
client E0D5943DFBF57CFC9E921A816C07C4AAC98A007A11E3715CD024B9FB43BA8B83
server 090420A8FF238FE76D95EBDA75E56A2BDD480DD691FEA0A8D9FCA4C61DE16939
```

evidence/build.log 保存全部构建轮次（首轮漏ActorRuntimeID完整头、第二轮测试漏ostream均为已修编译错误，最终全部成功）；client/server-symbol_missing.json/txt 为实际符号扫描。evidence/synthetic/{accepted-held,accepted-cleared,rejected}/{console.txt,latest.log,summary.txt} 可直接复跑CLI。evidence/timestamps.txt、encoding.txt、worktrees.txt、commit.txt、packet-handlers.txt与python-tests.txt保留最终核对。

仍未核实：开阔地单次/持续请求服务端是否接受、是否保持、单人与BDS是否不同、客户端预测纠正/相机/AABB是否一致；这些都需要上述实机步骤，不能从合成日志或链接成功推出。默认关闭的试验不是主动爬行产品交付。
