# 0.4.56：服务端脚本任务每 tick 两泵

基线 `dev@ca2ff14`（0.4.55），2026-11-09，MC 1.26.60 / LeviLamina 26.60.3。用户明确推翻 0.4.11 的一泵决定；全部 CycleTasks 任务统一改为每服务器 tick 两次检查，包含 safeAsyncTask、周期 burst、延迟 Shot 和立即任务的后续周期。立即首调用仍同步执行。没有修改 `CycleTasks.h`、Lua 参数、算法、float 秒、严格 `>`、累计 elapsed、Limit=256、cancelShots 或 pendingShots。

## 证据与根因

0.4.55 的 BDS 采样由用户提供，本任务没有启停或连接游戏取得新样本；以下“实测”指这份既有证据。

| 项目 | 末击 since_shoot_ms / 状态 |
|---|---|
| 0.4.55 trident 重击2完整连段实测 | 2870–2915ms |
| 同次诊断 | 无 tick_gap，无其它已识别延迟来源 |
| 一泵模型，50个创建相位 | 2871 / 2895.5 / 2920ms |
| Java START/END全相位模型，2500个组合 | 1981 / 2055 / 2099ms |

实测与一泵模型吻合，约800–900ms差异来自泵次数。Java `util/CycleTaskHelper.java` 延迟分支每次从剩余 delay 减去“自创建起累计 duration”，不重设 timestamp；累计扣减近似按检查次数平方增长。`event/ServerTickEvent.java` 不过滤 START/END，每tick两泵。因此单纯把长延迟当成 ceil(delay/50) 会误判。0.4.54 取证C与0.4.55原记录保留，不回写历史。

## 位置与生命周期

第一泵保持 aim/sprint 之后、reload 之前。第二泵在同一 `Shooter::tick` 的每玩家循环末尾，`tickCharge` 之后、全部 `publishShooterData` 之前。既有顺序仍为 aim→sprint→第一泵→reload→bolt→heat→inventoryHeat→charge→第二泵→publication；没有新增监听器、native hook、RVA、LL符号或网络包。

选择候选(b)，因为它让第二泵观察本tick的换弹、拉栓、过热、蓄力处理结果，也让该泵 shootOnce 的弹药/热量/冷却变化同tick发布。候选(a)紧邻第一泵会在上述处理之前触发任务；离线fixture用第一泵后耗尽延迟的Shot和heat补弹证明差异：A在补弹前拒绝射击，B在补弹后成功，测试固定这一可测顺序。两处若同一ms且中间没有状态改变，纯时钟模型结果一致；有执行耗时则按真实elapsed变化。B更接近Java END在tick处理后的语义。

离线/非玩家分支清理并continue，不能到达第二泵。第一泵前已死亡者清理并记录本tick不合格，不因后续处理到第二泵；第二泵仅mode2进入，重新fetch实体并检查玩家与生命，失效则clearTasks。clearTasks使snapshot中的任务失活、owner过期，第二次调用不能复活；GunLogic回调原有alive/sameHold门禁继续生效。未新增Actor闭包或跨线程调度。

Java TEMP列表与C++ snapshot均保证回调新建的正延迟任务本泵不被推进，下泵才检查。START回调创建的任务可在本tick第二泵被检查；同ms创建时elapsed=0不消耗正delay，偏移10/25/40ms时可推进。delay<=0仍会在add中立即调用，不能把snapshot解释成禁止立即首调用。snapshot与TEMP的容器组织、Java全局队列与本移植每玩家队列保持各自现状；本版本对齐调用次数和检查点顺序，不承诺并发任务遍历顺序的全局等价。

## 独立复算与Java对账

生产 `CycleTasks` 使用可控整数ms时钟；shoot=1000+p，p=0..49（步长1ms），第一可用Bedrock泵为1050ms，之后50ms一tick。mode1一泵，mode2第二泵为第一泵+e，e=0/10/25/40ms；先完成创建再推进下一tick。每组50个相位各等权，中位数为排序中间两值平均，不是实际相位概率。

同时直接用javac编译只读原 `CycleTaskHelper.java`，仅注入原创可控GunTime（固定epoch），在完全相同的检查点逐阶段对比生产C++输出。六个延迟场景和四种4轮burst、两模式、四偏移共 **10,400行/端，0差异**；`evidence/PumpOracle.java`、GunTime stub、CSV与比较器可重现。原Java文件通过绝对路径编译，未复制源码。既有C++ JavaReference也逐点对比mode2；0.4.55的原Java全相位模型仍保留测试。

以下单位ms，格式min / median / max。主表采用第二泵零间隔，来源 `ScriptTaskTimingTests` 的 `pumpmodel` / `pumpburst` 输出。

| 场景 | mode1 | mode2，e=0 |
|---|---:|---:|
| 单任务100 | 75 / 99.5 / 124 | 50 / 74.5 / 99 |
| katana单任务300 | 150 / 174.5 / 199 | 100 / 124.5 / 149 |
| 轻击/单任务600 | 221 / 245.5 / 270 | 150 / 174.5 / 199 |
| 重击1首段/单任务700 | 240 / 264.5 / 289 | 163 / 187.5 / 212 |
| 重击1后段/单任务4000 | 608 / 632.5 / 657 | 423 / 447.5 / 472 |
| 单任务8000 | 870 / 894.5 / 919 | 608 / 632.5 / 657 |
| trident重击2上挑600 | 221 / 245.5 / 270 | 150 / 174.5 / 199 |
| 嵌套重戳8000累计 | 1121 / 1145.5 / 1170 | 800 / 824.5 / 849 |
| 再嵌套横扫7000累计 | 1971 / 1995.5 / 2020 | 1400 / 1424.5 / 1449 |
| 再嵌套末击8000累计 | **2871 / 2895.5 / 2920** | **2050 / 2074.5 / 2099** |

重击1的700/4000任务并列创建，不应相加。末击从第二次ADS重击的shoot计，不包括第一次攻击和下一次按键之间的时间。

| mode2场景 | e=10 | e=25 | e=40 |
|---|---:|---:|---:|
| 100 | 55 / 71.5 / 94 | 59 / 73 / 87 | 54 / 74 / 93 |
| 300 | 105 / 123 / 144 | 111 / 124 / 137 | 104 / 124.5 / 143 |
| 600 | 156 / 174 / 195 | 161 / 174 / 187 | 155 / 175 / 194 |
| 700 | 168 / 187 / 207 | 176 / 188 / 200 | 169 / 190 / 208 |
| 4000 | 428 / 447.5 / 467 | 435 / 447.5 / 460 | 429 / 448 / 468 |
| 8000 | 613 / 632.5 / 652 | 621 / 633 / 645 | 613 / 633 / 652 |
| trident完整链末击 | 2046 / 2070.5 / 2095 | 2011 / 2024 / 2037 | 2045 / 2069.5 / 2094 |

| burst周期，4轮 | mode1总时长 | mode2 e=0总时长 | 相邻轮间隔（两模式相同，150个间隔） |
|---|---:|---:|---:|
| 100 | 300 / 324.5 / 349 | 300 / 324.5 / 349 | 50 / 100 / 150 |
| 75 | 226 / 250.5 / 275 | 226 / 250.5 / 275 | 50 / 100 / 125 |
| 50 | 151 / 175.5 / 200 | 151 / 175.5 / 200 | 50 / 50 / 100 |
| 400 | 1201 / 1225.5 / 1250 | 1201 / 1225.5 / 1250 | 400 / 400 / 450 |

首轮同步调用、后续补偿机制保持实际周期，零间隔第二泵不会让RPM翻倍。10/25/40ms也逐点匹配Java，同一4轮总时长保持3×period到3×period+50ms边界。短burst有量化抖动，不能把间隔最小值当成稳定RPM。

### 残余相位差异

Java START和END包围整个原生server tick、间隔不均匀；本移植两泵仍在既有PRE监听器内，间隔是每玩家模拟的实际耗时，不能复现Java原生END。没有sleep、人造25ms或固定40Hz。0.4.55的J模型允许shoot恰在START/END前创建，p/e各0..49，共2500组合；其1981–2099ms与本版零间隔模型2050–2099ms输入边界不同，不能混成一个承诺范围。

Bedrock任务时钟仍为原system_clock整数ms，Java GunTime是可暂停、含epoch的时钟；诊断另用steady_clock。执行耗时、ms截断、墙钟校时、tick卡顿、每玩家队列与Java全局队列顺序均未被本模型模拟。表格是稳定20TPS离线预期；实际第二泵小间隔和同步日志开销可令采样偏离常量边界，卡顿时无硬上界。发弹到首次子弹扫描、伤害、声音、网络的既有相位差异继续存在。

## 开关与诊断

`/tacz rdebug taskpump 2`为默认；`1`恢复0.4.55；无参数回显当前值，只接受1/2。进程内atomic<int> relaxed存取，不持久化、不发网络包；mode1只增加开关读取/分支，不进入第二泵、实体检查、日志或任务分配。“关闭零额外开销”指第二泵路径零执行，运行时开关本身不可避免有一次原子读取/分支。

`/tacz rdebug scripttaskdiag 1`与`/tacz hitdiag server 1`仍按原方式采样。`[taskdiag] shoot`追加`pump_mode=1|2`。`task_fire ticks`是owner->pumps之差，继续表示**泵次数，非服务器tick数**，两泵模式正常情况下会更大；shoot的tick与tick_gap仍每服务器回调一次。诊断关闭不额外读取pump_mode、格式化或分配。

`python scripts/summarize-task-diag.py <console.txt>`按每chain的pump_mode选择常量：1为2871–2920，2为2050–2099（零间隔模型）；旧日志无字段按1，未知值不比较。中途切换模式会混合链的实际检查点，而字段固定记录shoot时模式，因此A/B应等待旧链完成后再切换、重新开启诊断采样。预算耗尽、取消、不完整链不构成有效完整样本。

## 风险与用户验收

改变所有任务调用频率，不按刀、延迟/周期/即时类型特判。safeAsyncTask延迟普遍变快：katana前摇中位数约缩短50ms，轻击约71ms，重击1的700/4000各段也缩短，trident长嵌套约缩短821ms。已安装只读包中的python_logic（Colt Python）、bamboo_mk1_logic（竹节脚本，实际挂在sfms:emergency_baton）、katana、jumonji_yari等均在影响面。第二泵还可能推进本tick reload/heat hook新建任务，这是Java END式顺序的预期变化。原有256上限和每回调指令预算不变，一tick回调总工作可增加。

1. BDS确认0.4.56，执行`/tacz rdebug taskpump`，默认应为2；开`/tacz rdebug scripttaskdiag 1`和`/tacz hitdiag server 1`。
2. 同一持枪、稳定TPS完成trident重击2完整连段3次，等每链末击完成；核对shoot行pump_mode=2、末击约2.0–2.1s，无tick_gap。保留console日志并汇总；按triggerTs对齐hitdiag发弹/命中，不拿声音当伤害时刻。
3. 等旧链结束，切`/tacz rdebug taskpump 1`，重新开诊断，再完成3次，预期约2.9s；比较完整链，不混入第一次重击/用户按键间隔。
4. 恢复2；检查katana前摇与近战连段手感、Colt Python连发节奏、竹节多段、霰弹burst、普通枪自动连发RPM。再测换弹/疾跑打断、拉栓、过热、蓄力，以及死亡/离线/切枪时剩余回调是否取消或原持枪门禁拒绝。
5. 关闭scripttaskdiag/hitdiag，保留taskpump=2。真实BDS/单人手感、原生发布与网络接收尚未实机验证，不以离线smoke代替验收。

## 离线验证与交付

最终构建、测试、时间戳、微基准与DLL散列见下方完成记录；详细原始证据保存在指定工件根的evidence。新worktree为`C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-task-pump`，分支fix-task-pump；没有部署、启停游戏/BDS、push、合并dev，未碰hi3或存档。

| 检查 | 2026-11-09最终结果（时间为UTC） |
|---|---|
| 显式xmake build -y tacz-tests后直接运行EXE | **707用例 / 13,836,291断言，0失败、0跳过**；基线698 / 13,824,042 |
| 最后C++源码mtime | tests/ShootScriptTests.cpp，13:56:16.097789 |
| 测试EXE mtime | 13:56:23.416087，晚于全部C++源码/头文件 |
| 最终全量测试日志mtime | 13:57:43.680329 |
| Python汇总测试 | 4个通过，含旧日志/混合模式/上下界/未知模式/不完整链 |
| packet audit | 22包，0缺失、0错误，未新增网络包 |
| Java原源码对生产C++ | 10,400行/端，0差异；CSV规范LF后SHA256：4cf21c40d13be932a62d5fb0cbe025b4e12ea75b3f02f66717ac636258502444 |
| client/server Release | 均成功；symbol_missing missing=0 / weak=0 |
| 构建/stage顺序 | client构建→复制client/tacz→server构建→复制server/tacz→恢复client配置 |
| 只读安装包smoke | 六把枪、每把两模式×semi/burst；各模式实际发弹数量相同、无warning；包含Python和实际挂竹节脚本的emergency_baton |
| 其它回归 | 原有普通枪/霰弹/burst/换弹/拉栓/过热/蓄力全量用例通过，原tick处理相对顺序未变 |
| 编码/范围 | 19文件UTF-8无BOM/CRLF；git diff --check通过；CycleTasks.h完全未改，主树干净且dev仍ca2ff14 |
| 工件资源 | 双端各25个BP/RP文件逐文件与项目packs相同，无官方Lua/Java源文件或用户包副本 |

warmed微基准测额外一次生产GunLogic::tickTasks调用，单位µs/持枪玩家/服务器tick：先20,000次调用预热，9批×100,000次，诊断关闭，时钟固定、无到期回调，0任务为已有但清空的scheduler。对应min / median / max：

| 保留任务数 | 第二泵调度器耗时µs |
|---:|---:|
| 0 | 0.005055 / **0.005082** / 0.005834 |
| 1 | 0.032857 / **0.033142** / 0.033363 |
| 8 | 0.098250 / **0.099662** / 0.102256 |

此数字含GunLogic查表、snapshot/float推进；不含游戏原生fetchEntity/生命检查、诊断日志、真正到期Lua回调、shootOnce或NBT成本。原生玩家路径的完整新增耗时需要实机profiling，不能把这个微基准当成其上界。测试期间还有其它进程/构建，数字为本机观察值而非硬性能保证。

DLL SHA256：

```text
client 9582ae8a073f1dbba055d9456451f48e5e5f5ba85b422324bf9d5de0c230cef6
server b6db931ea8585edde434ff1fbabd0cc0112f003e179a9998c59ecd439eb5701c
```

工件根`C:/Users/MRUIAW/AppData/Local/Temp/opencode/fix-task-pump-artifacts`：client/server各自tacz含DLL/PDB/manifest及项目packs，根有本文、汇总脚本、SHA256SUMS。evidence含双端构建/符号、测试、Python、packet audit、全部worktree输出、逐点CSV/原创Java时钟与harness、比较器、时间戳核验与提交记录；Java编译生成类放在工件外的fix-task-pump-java-classes，交付无官方类副本。
