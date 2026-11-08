# 0.4.55：脚本延迟任务只读时序诊断

基线 `dev@a5582e1`，2026-11-08，MC 1.26.60 / LeviLamina 26.60.3。目标是量化 trident_dea 重击第二次连段的末击时刻。默认关闭，不修改 CycleTasks、任务上限 256、每 tick 一泵、回调顺序、Lua 脚本或任何射击语义；不新增包、hook、RVA、LL 符号。不把用户脚本或 Java 参考资源复制进提交。实机“约 1 秒”是用户体感，尚无本版采样。

## 开关与日志

服务端 `/tacz rdebug scripttaskdiag 1` 开启，`/tacz rdebug scripttaskdiag 0` 关闭。进程内 atomic bool，默认 false，不持久化；集成服务端也可用。关闭时各观测入口只做一次 relaxed load，不分配或格式化诊断内容。开启只跟踪新 shoot；中途开启不补记旧任务。每个 chain 最多 64 条事件，随后输出一次 `[taskdiag] budget exceeded chain=N` 并静默；每次命令1开始新采样代次，旧链停止记录，新 shoot 使用新预算，避免将停采期间的泵遗漏误记成连续样本。

每条日志一行，统一 `[taskdiag]` 与 key=value：

| 事件 | 字段及含义 |
|---|---|
| `shoot` | shooter=服务端 uid，gun=枪 ID，chain=递增链 ID，wall_ms=system_clock epoch 毫秒，mono_ms=steady_clock 毫秒，tick=当前服务端回调计数，triggerTs=原 ShootPacket 时间戳 |
| `task_create` | chain、task=链内递增序号、parent=创建者任务（顶层 0）、delay_ms、period_ms、cycles、mono_ms、since_shoot_ms |
| `task_fire` | chain、task、elapsed_ms=自创建以来、req_delay_ms、over_ms=elapsed−req（可负）、ticks=该射手自创建以来实际服务端任务泵次数、since_shoot_ms；重复回调每次各记一条 |
| `shoot_once` | chain、task=当前任务（顶层 0）、since_shoot_ms；缓存存在原始数值 spread 时加 spread_idx。每 cycle 第一个子弹实体成功创建后记一次，不按 pellet 刷行 |
| `tick_gap` | gap_ms；现有服务端 tick 入口相邻 steady_clock 间隔严格大于 75ms，独立于链预算 |

`shoot` 是 ShootPacket 通过既有门禁并进入 shoot 脚本的时刻，不含被拒绝包，也不等于网络收包入口。tick 直接取既有服务器回调计数（复用 recoilPushTick）；task_fire 的 ticks 则是每射手真正的任务泵计数。delay/period 原样取 LuaJ 整数转换后的毫秒，不做单位修正。达到 256 上限时仍用原拒绝路径和告警；task_create 没有 task_fire 也可能是拒绝、取消或生命/持枪校验失败，不能单凭缺行判定延迟。

元数据位于 GunLogic 内部，随任务闭包和射手 owner 生命周期管理；异步任务只在现有主线程泵上执行。只保存 uid/数值、共享 chain 与弱 owner，不增加 actor 指针或跨线程 Lua 闭包。clearTasks/切枪/死亡/离线使 owner 失效并按原路径清任务。旧 chain 不会因新 shoot 继承错链；回调内捕获最初 ScriptApi 仍通过动态回调上下文找到 parent。关闭后旧任务照常执行，但不发日志。

示例为格式示意（不是实机证据，wall/mono 值不代表采样）：

```text
[taskdiag] shoot shooter=123 gun=sfms:trident_dea chain=8 wall_ms=1794160000000 mono_ms=500000 tick=100 triggerTs=1794160000000
[taskdiag] task_create chain=8 task=1 parent=0 delay_ms=600 period_ms=0 cycles=1 mono_ms=500000 since_shoot_ms=0
[taskdiag] task_fire chain=8 task=1 elapsed_ms=250 req_delay_ms=600 over_ms=-350 ticks=5 since_shoot_ms=250
[taskdiag] shoot_once chain=8 task=1 since_shoot_ms=250 spread_idx=1.000000
[taskdiag] task_create chain=8 task=2 parent=1 delay_ms=8000 period_ms=0 cycles=1 mono_ms=500250 since_shoot_ms=250
[taskdiag] tick_gap gap_ms=101
```

不向子弹到命中链路携带 chain。配合 `/tacz hitdiag server 1` 的 uid、gun、triggerTs 对齐 spawn/命中；HitFeedback/声音不等于 hurt。wall_ms 可用于同机 BDS/客户端对时，steady_clock 不可跨机器对时。同步日志本身有开销，开启仅供短时取证，不能当成零扰动探针。

## B/J 确定时钟模型

依据：`src/gun/CycleTasks.h:21–89`、只读 Java `util/CycleTaskHelper.java:20–105`，以及只读安装包 `jumonji_yari_mk1_logic.lua:58–109`。延迟分支每次从 delay 减“自创建累计 duration”，timestamp 不更新；因此不是 ceil(delay/50)，大延迟实际增长近似 sqrt(D)。delay 清零后再减它的现有行为也保留，float 秒与严格 `>` 完全照原实现。

- 时钟锚点 1000ms，shoot 在 `1000+p`，p=0..49ms，步长 1ms。
- B：20TPS，在 1050/1100/... 每 tick 一泵；若 shoot 恰在锚点，下一泵为 1050。
- J：20TPS，START=1000+50n，END=START+e，e=0..49ms，步长 1ms。shoot 恰好等于检查点时先创建再泵；e=0 的两泵同一毫秒，顺序仍为 START→END。此为相位边界输入，不代表实际服务器 END 恒为 0ms。
- B 共 50 个样本；J 共 2500 个 (p,e) 样本，各等权。中位数采用排序中间两个值平均；它是输入网格统计，不是实机概率分布。
- 嵌套阶段创建时刻取上一段回调所在泵时刻。CycleTasks snapshot 和 Java TEMP 两列表确保新建的延迟任务下次泵才执行；J 可在同 tick 的 END 执行 START 回调创建的任务。delay<=0 的立即调用仍保留，不能把 snapshot 解释为所有新任务一律延后。
- 表中 B−J 对相同 p 的 B 与每个 (p,e) 的 J 配对后再求统计；不是两端 extrema 或 median 相减。

生产 GunLogic 的默认任务时钟仍是原有 system_clock（本版未动）；诊断 elapsed 使用独立 steady_clock。模型输入单调、无墙钟跳变，运行时校时造成的任务时钟跳变同样属于模型外因素。

以下全部为自 shoot 起累计毫秒，格式 min / median / max：

| 场景与阶段 | B 一泵 | J 双相位 | B−J 配对差 |
|---|---:|---:|---:|
| 重击2 上挑（600；2次 shootOnce） | 221 / 245.5 / 270 | 150 / 173 / 199 | 50 / 68 / 100 |
| 重击2 重戳（嵌套 8000；1次） | 1121 / 1145.5 / 1170 | 781 / 808 / 849 | 300 / 350 / 384 |
| 重击2 横扫（再嵌套 7000；2次） | 1971 / 1995.5 / 2020 | 1365 / 1408 / 1449 | 550 / 600 / 650 |
| 重击2 末击重戳（再嵌套 8000；2次） | **2871 / 2895.5 / 2920** | **1981 / 2055 / 2099** | **800 / 850 / 934** |
| 轻击（600） | 221 / 245.5 / 270 | 150 / 173 / 199 | 50 / 68 / 100 |
| 重击1 首段（700） | 240 / 264.5 / 289 | 163 / 187 / 212 | 50 / 79 / 105 |
| 重击1 后段（4000，与700并列创建） | 608 / 632.5 / 657 | 423 / 447 / 472 | 150 / 195.5 / 219 |
| katana（300） | 150 / 174.5 / 199 | 100 / 123 / 149 | 1 / 50 / 98 |

B 的 p=0 完整嵌套链为 250→1150→2000→2900ms；J 的 p=0、e=10 为 160→800→1400→2050ms。每段多次 shootOnce 首 cycle 同步立即执行，理想模型同一时刻；实机两次间可有少量执行耗时。700/4000 是重击1并列任务，不能累加。完整连段指第二次重击的 shoot 起点；第一次重击到第二次用户按键的间隔不在模型内。

### 与 0.4.54 对账及测试来源

`tests/ScriptTaskTimingModel.h` 的 J 是逐行对照 Java 的 C++ 独立参考实现，未调用 CycleTasks。对应关系：Java 20–34/54–66 为构造与立即调用；36–41 为 active/TEMP 两列表转移；68–78 为 epoch/首次调用/次数门禁（固定 epoch）；79–91 为累计 delay 分支；92–105 为严格 > 与 compensation catch-up。B 则直接运行生产 CycleTasks。测试将 B 每个 p、每一阶段逐点与字面量期望表比较，不用复制自身实现作 oracle。

另在提交外以可控 GunTime stub 直接编译只读原 `CycleTaskHelper.java`（javac -encoding UTF-8），对四个场景全部 2500 个相位组合逐阶段比对：Java CSV 与 C++ J CSV 各 20,000 行，差异 0。外部 harness/CSV 仅留在本机工件 evidence，无 Java 官方源文件副本。实际 Java epoch/暂停不在此固定时钟模型内。

固定 p=0、e=10 的单任务检查点与 0.4.54 表逐项一致（ms）：

| delay | B | J |
|---:|---:|---:|
| 300 | 150 | 110 |
| 600 | 250 | 160 |
| 700 | 250 | 200 |
| 4000 | 650 | 450 |
| 6000 | 750 | 550 |
| 7000 | 850 | 600 |
| 8000 | 900 | 650 |

## 实机采样与判读

1. BDS 开 `/tacz rdebug scripttaskdiag 1`，同时 `/tacz hitdiag server 1`。使用现有 `/tacz setgun sfms:trident_dea` 给手中物品设置枪；保持同一持枪，不切枪、不死亡。
2. ADS 重击两次完成完整连段：第一次两段结束且脚本重击计数变为1后及时触发第二次，避免超过脚本重置窗口。每组等待末击完成，重复 2–3 组；必要时逐组重新开 hitdiag（其独立预算可能耗尽）。另采轻击、katana 与重击1作为对照。
3. `/tacz rdebug scripttaskdiag 0`、`/tacz hitdiag server 0`；保留 BDS `logs/console.txt`，用 `python scripts/summarize-task-diag.py "<BDS路径>/logs/console.txt"`。脚本 UTF-8 读取并剥 ANSI，逐 chain 展示 task 的请求/实发/差值/累计时间及每次 shoot_once；只有识别完整 600→8000→7000→8000 parent 链且末任务至少两次 shoot_once 才标记末击。
4. 理想 B 末击范围为 **2871–2920ms**。若实测 since_shoot_ms 明显大于 B max，说明还有别的延迟来源，例如服务端卡顿、任务创建/执行开销；先查 tick_gap、ticks 与各段 elapsed。包调度主要发生在 shoot 之前，不能靠 since_shoot_ms 检出，须结合 wall_ms、客户端发包和 triggerTs。若落在 B 范围内，则相对本任务 J 模型的约 0.8–0.934 秒差完全可由现有调度模型加脚本解释；“体感1秒”本身不能作为更精确的实测值。
5. 末击在范围内但 HP/声音仍迟，按 hitdiag 的 triggerTs 对齐生成→扫描→命中，再查反馈网络和客户端声音；不要调整 delay 或泵率去掩盖未定位的下游问题。短少日志/预算超出/切枪取消不可视为完整样本。

尚未部署或启停游戏/BDS；当前表为稳定 20TPS、无执行耗时的离线预期，不能承诺卡顿环境的硬上界。本版不解决任何实机延迟，只提供后续决定所需的数据。

## 离线验证与工件

2026-11-08 完成，以下时间为 UTC。worktree 为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-task-diag`，分支 `feat-task-diag`，由 `dev@a5582e1` 创建；git worktree list 已核对位于 C:/Users/MRUIAW 下。

| 检查 | 结果 |
|---|---|
| 显式 `xmake build -y tacz-tests` 后直接运行 EXE | 698 用例 / 13,824,042 断言，0 失败、0 跳过（基线 691 / 13,803,587） |
| 新增 synthetic 用例 | 7 个：B 逐点相位表、J 相位统计、0.4.54 对账、诊断关闭/回调/生命周期/重开、链预算、重叠链与立即任务 parent、256 上限 |
| Python 汇总测试 | 3 个通过：ANSI/完整链/卡顿、上下界、不完整链/并列任务/预算耗尽 |
| 最后源码 mtime | `tests/ScriptTaskTimingModel.h`，09:15:02.769808 |
| 重建后测试 EXE mtime | 09:15:43.938673，晚于全部 C++ 源码（含头文件） |
| 测试日志 mtime | 09:17:12.687268 |
| packet handler audit | 22 包，0 缺失，0 错误；没有新增网络包 |
| Java 原源码 vs C++ J 参考 | 各 20,000 行，0 差异；CSV SHA256 `d6111b889e2082feed84f8714988a374f67beb613575d73e936a58b7cac400e5` |
| client / server Release | 均成功，symbol_missing 均 missing=0 / weak=0 |
| 构建与 stage 顺序 | client 构建并复制 → server 构建并复制 → 恢复 client 配置 |
| 资源核对 | 两端各25个 BP/RP 文件，与项目 packs 逐文件 SHA256 一致，没有用户/官方枪包副本 |
| 编码与差异 | 21个变更文件 UTF-8 无 BOM / CRLF；git diff --check 通过；CycleTasks.h 与 ROADMAP 横幅未改 |
| 主树 | 干净，dev HEAD 仍为 a5582e1；未部署、未启停游戏/BDS、未 push/合并 |

DLL SHA256：

```text
client 89492ca85f8aff6a2db9c342dc38c609a6ed870178ebf88009cafccf2241bd47
server 1b5280ad958b9d84f6d8779d835da4e73bdb6fb72cc60fc7a29094f9bd98e33d
```

工件根 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-task-diag-artifacts`：client/server 的 tacz 各含 DLL/PDB/manifest、behavior_packs、resource_packs；根目录附汇总脚本、本文和 SHA256SUMS。evidence 保存最终双端构建与 symbol_missing、全量测试、Python 检查、packet audit、完整 git worktree list、Java/C++ CSV 与临时原创 harness、相位表、时间戳和提交记录。示例日志/汇总明确为 synthetic，并非实机采样。
