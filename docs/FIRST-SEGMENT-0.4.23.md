# 0.4.23：named尾迹首段恢复（c首发/卡顿已验，d长尾迹容量待复测）

## 当前状态：0.4.23d容量修正（同版本，未整体验收）

用户已确认0.4.23c hi2/RTX：开枪不卡，首段从枪口第3格起有烟；下文b/c待测结论为历史。
安装用户自己的UtilityRenderDistanceExpansion 0.1.6（服务端`actor_interest_chunks=32`、
客户端`entity_range=512`）后烟距延长，但本地200请求软限截断：
hi2 latest.log 2026-11-04 20:30:52–55（行76935/76943/76949/76958），
第一发named129+71=200，capDropped139+200+50=389；20:31:03–05
（行76999/77007/77013）第二发177+23=200，capDropped187+200=387，fallback=false。
这些是多个限频窗口的累计，不是同一tick成本；是容量拒绝证据，不是远粒子不可见的推断。

- `src/model/CampfireTrail.h::Maximum=6000`集中调整（改后重建client），不删除上限。
  约10候选/tick×60ticks≈600请求/发，允许约10发重叠；不是native容量或性能承诺。
  读不到native真实占用/回收，有限leases防止连发枪/多人无限堆积。满额仍丢新候选、不挤旧粒子。
- 普通提交、首段reserveReplay、native回退共享该常量；探针/trailtest8/64预算不变。
  新增`peakLive`为报告窗口本地估算峰值，重置时以尚存leases为基线；原softCap/submit计时保留。
  它不是native live数；100ms/age1、actor/身份/取消/寿命/预算先占不变。
- 保留vector线性扫描；6000条纯CPU基准及最终测试结果见CHANGELOG/产物测试日志。
  单独量advance+10ack，以及更保守的20次pending/10次pendingToken组合和半数过期压缩；
  fixture复制在计时外、直接调用生产Budget、不以机器耗时作为测试通过阈值。
  无游戏、mutex竞争、Molang/API、GPU负载测量，不能据此保证6000原生粒子不卡。
  本机Windows x64 Release每组1000样本：200→6000条时，advance+10ack均值
  0.906→19.362µs（6000 p95=23µs）；再加20次pending和10次pendingToken的保守组合
  3.525→83.305µs（median78.6/p95=129.5/max280.7µs）；半数交错过期压缩
  0.175→5.903µs。分别约20µs/0.083ms量级，非帧预算主项，保留原扫描/稳定压缩语义，
  不为此添加token索引。组合刻意将10个待应答token放在尾端，使线性查找接近全表；
  满6000时生产不再接受新请求，此组合是保守扫描成本，而非承诺持续每tick再发10个。
  OS调度/频率/缓存影响尾部样本；这是CPU样本而非最坏时间上界。
- d全量482用例/1,297,053断言通过，0失败/跳过；6000满额丢新/不挤旧、双时钟过期后
  恢复、native共享容量、首段预占、peakLive窗口/取消边界均使用生产Budget验证。
  Windows x64 Release server30.594s先stage，最终client33.750s；只有既有hook宏警告。
- 远距长尾迹依赖上述用户独立扩距mod，本项目不内置、不强依赖、不修改该项目；
  未装时仍在原生追踪范围约80格失驻留后停止新烟。Java客户端实体tracking80格，
  超过80格属于比Java更远的扩展，不称Java一致；提高容量不会自己延长实体追踪范围。
- 用户最小复测：RPG向开阔远处单发，再多连发几发，看烟延伸距离和卡顿；
  主代理读`[campfire-trail] capDropped/peakLive/submitTotalUs/submitMaxUs/peakTickSubmitUs`。
  6000高负载及整轮0.4.23仍未验收；碰撞仍关闭，AWP/smoke/mycelium/物理/driver/袖层不改。

## 方案与依据

基线dev `5d8cc56`，在独立trail-campfire工作树clean fast-forward，不修改主树。
0.4.22c已获用户hi2/RTX/RPG轨迹连续与Java式淡出验收，但枪口前约8格仍无烟。
已知日志：metadata/driver age0已到，actor缺失，`particles.named.enter serial=1 age=1`。
RPG约8.17格/tick，漏掉的正好是首次前移段。AWP同一时序问题仍存在，但mycelium未迁移，
本修复不触及其原生enum路线。

有限静态检查：`GunSound`现有post-subTick→`BulletExperiment::tick`依次begin/driver/end，
beforeDrive与end之间没有原生出生处理；end拿当前位置也不是原age0输入。
SDK有`Level::addListener/removeListener`和`LevelListener::onEntityAdded`声明，但没有
证明回调在runtime索引可查后、driver前移前，或能安全提交粒子。没有现成可证明的更早
边界，故不加listener/hook，采用已获本轮授权的**首段缓存→下一tick补发**。

## 首发实测与同版本修正（0.4.23b产物，非版本bump）

用户/主代理已将`d63b9b5`合dev并部署hi2：RTX/RPG第一发无首段，
`captured=1 replayed=1 dropped=submit-rejected:1`；同次游戏第二发起有烟，
`captured=1 replayed=1 namedRequests=8`且无丢弃，约第三格起符合owner排除。
用户提供的breadcrumb核对：首次`submit.enter`到`addParticleEffect.before`约75ms
（utcMs尾数052155→052230），含JSON/texture检查（<25ms）及Molang准备；
capture起算已超100ms，末道deadline拦截。12次before/11次after并非12次原生API调用。
**这不是0.4.23验收；首发冷启动仍失败。** 本轮基线dev=`d63b9b5`，clean ff，保持0.4.23。

- 在既有`AmmoEffects::beginTick → CampfireTrail::tick`首个owning tick中，
  inbox应用/age0捕获之前做资源结构/存在性检查，并执行一次真实提交共用的
  deserialize→sentinel→copy→clear→各变量set/读回→token set→销毁。
  临时map不保留、不复用；不占token/lease，不调用任何粒子API、不生成粒子。
  两类冷启动准备已移到捕获期限之外；真实提交仍逐次构造相同map，仅资源检查走缓存。
- 预热状态机Idle→Preparing→Ready/Failed；只在拥有world/player/level的client tick运行。
  scope冻结world/pack/client/level/dimension，epoch及scope匹配才发布checked；
  clear使旧结果失效并保留reload排他，重载中不做，结束后下个owning tick重新准备。
  失败沿现有scope fail/正常enum回退；补发仍不回退。成功/失败的旧epoch均不能污染新scope。
- `warmup.complete` breadcrumb每epoch一行，utcMs为完成时刻，含resourcesMs/mapMs/totalMs、
  `particleAPICalls=0`，不消耗首12次提交窗口。mapMs是无逐步同步breadcrumb的准备耗时。
  汇总区分`late`（进入补发/候选前已迟）、`submit-rejected-deadline`（提交准备后超期）、
  `submit-rejected-other`（其他拒绝）。
- **期限不改**：仍只下一client tick内、age1、capture起算≤100ms，原生调用前再检查。
  不从dispatch重新计时、不给冷路径额外宽限、不放大100ms，避免迟到补影。
  第二发成功支持热路径可行，但不能据此保证首发：逐次map分配/同步breadcrumb磁盘I/O、
  OS停顿仍可能耗尽剩余时间。若复测仍超期，先对照warmup.mapMs及真实提交时间定位；
  后续可单独评估降低逐提交同步诊断开销，不以延长期限或挪动captureMs掩盖。
  首个owning tick可能出现一次准备停顿；准备成功也不证明native registry/Molang编译成功。

## 有界状态机

### 0.4.23c：预热后首发复测与热路径诊断修正（同版本，待复测）

本轮基线dev=`4a6ca94`，clean ff，不动主树。用户已部署b后重启hi2：RTX/RPG第一发
约6格才出烟、开枪瞬间卡顿；`warmup.complete resourcesMs=1 mapMs=0 totalMs=1`
且`particleAPICalls=0`、补发走`checkResources.cached`，说明预热有效。
但`captured=1 replayed=1 namedRequests=1 dropped=late:1`，仍只补出一候选。
用户核对breadcrumb：sample1 enter→return57ms、enter→API前49ms；约30条逐步同步
WriteFile+FlushFileBuffers，每条约1–1.5ms，约40ms是诊断自身成本。
多个候选及route/initializer/observed同样同步落盘，足以形成数百毫秒量级tick负担。
用户给定首秒frames=70（平时200+），旧0.4.21前首发241–246；与首发卡顿相符，
但非隔离性能实验，不能断言所有卡顿均由此造成。**本轮不宣称实机已修或验收。**

- `src/model/TrailBreadcrumb.h::Detailed=false`集中开关；所有生产逐步writer调用用
  `TACZ_TRAIL_WRITE`惰性lambda+`if constexpr`，默认不求值参数、不拼字符串、不锁、不写盘。
  route/submit/captureAttempt/bind/claim/effectName采样入口也内联编译期关闭；初始化器身份/
  token读取与ack预算语义不变。仅保留session.begin、每epoch一次warmup.complete、
  每epoch最多一次scope.failure（异常/回退或deadline首次失败）同步记录。
  手动trailtest原有受限实验记录保持不变，非生产逐候选路径，不改8/64预算。
- 如需重新定位崩溃，将Detailed改true重建client，恢复首12次细步取证；
  **该取证构建不能用于性能/100ms首段验收**。正常运行只看既有限频汇总。
- `[campfire-trail]`增加submitCalls、submitTotalUs、submitMaxUs、peakTickSubmitUs；
  前两耗时分别为整个submit窗口累计/单次最大，后者为窗口内单tick累计最大。
  与现有每≥20tick且≥1s汇总一起重置，非固定1秒平均，也不是帧时间。
  RAII覆盖所有返回、异常清理、map析构与同步initializer回调，排除最后自身聚合；
  apiTotalUs/apiMaxUs仍只量原生API。延迟异步initializer开销不算入submit。
- 不凭估算删逐候选Molang deserialize/copy/clear、sentinel/roundtrip或HashedString：
  预热mapMs=0是毫秒分辨率下的结果，不能证明零成本或得出每次校验耗时。
  保留已验证map生命周期/隔离及逐值读回安全性，新增整函数测量后再决定是否另案优化。
  无预热后游戏API微基准（本轮禁止运行游戏）。
- 改前估算：30×1–1.5ms≈30–45ms写盘/候选，与49ms准备/57ms整提交吻合；
  10候选外推仅写盘≈300–450ms，另有route/initializer记录；首12次窗口耗完后不持续。
  改后正常候选**同步诊断写盘次数=0**，消除这项成本；不把57−40ms残差当作原生map实测，
  它还混有API/回调/调度等。预计显著低于原57ms，但具体微秒值由下一次汇总实测确认。
  100ms、next-tick/age1及captureMs不变；慢帧/OS停顿/原生API仍可超限，继续丢弃并区分
  late与submit-rejected-deadline，绝不以宽限换迟到补影。

- 只看实际named路由；目前仅campfire，未来kind迁移到同一路由后自动适用。
  metadata已应用、首次beforeDrive age0、metadata age0、原始driver age0、actor缺失，
  且未校正/取消时才捕获。正常actor已存在则沿原流程，不缓存。晚跟踪/晚metadata不追溯。
- 保存精确pos0/vel0/age0、captureTick/steady ms、world/dimension/pack、
  serial/runtime/unique、owner ID与当时位置/缺失状态，不保存native指针。
- 捕获时沿现有通用采样冻结候选：每候选1 uniform+6 Gaussian；owner距离平方严格>9，
  缺owner放行；count0不取随机数、不排owner。仅count≤50参与首段恢复，正常段count不改。
  一弹丸最多一次捕获，全client最多64条/3200候选；Visual的first-callback门保留至visual消失，
  cache终态条目下一begin清除，重复metadata/回调不能重建首段。仍使用现有全局RNG，
  捕获提前消耗随机序列，不承诺Java seed或跨弹丸序列一致。
- 仅下一client tick、当前driver age1且实时时差≤100ms；不是“两条件都超限才丢”。
  age0同tick不补，age2或超时不补；该tick仍无actor/driver则丢弃，永不排到以后。
  判定先终态Consumed，再按历史候选提交，最后处理正常age1。
- 完整身份、未removed actor、runtime索引驻留、同client level/world/dimension/pack必须有效。
  remove/命中移除、local expiry、actor.mRemoved、失驻留、scope/资源变化优先取消；
  现有absolute/delta位置观察器传纯标量取消（包括无年龄校正），原包/物理不变。
  若校正先于driver spawn，用≤64条/100ms标量记录阻止捕获，溢出短暂fail-closed。
  未知未来命中不能预知，已提交粒子不撤销。
- 实际每候选先在campfire 6000汇总预算（d提高，原200）占位，再提交；不足即永久丢余下候选。
  已提交/未知请求保持原占位策略，不重试、不回退enum、不挤掉旧粒子。
  捕获/补发/丢弃原因只在`[ammo-first-segment]`每20tick且≥1秒汇总；预热仅新增每epoch一行。

## 与Java差异与未验边界

Java在真实entity tick当场生成；本方案最多晚一个client tick，期限内才补。
剩余寿命为`life_time*.05 - .05*(replayTick-captureTick)`，≤0不提交；
补发参数额外传age_offset=.05，使alpha使用名义age与总寿命，不因扣寿命重开淡出。
正常段offset=0，原尺寸/材质/随机微扰/重力/collision-off不变。
**位置保持历史采样位置，速度保持捕获值，不积分、不调用tick伪造历史运动**；粒子运动少一tick，
原生API自身可能延迟初始化，非Java逐tick/逐像素等价。owner三格内排除仍在，
所以不保证紧贴枪口每个点都有烟，也不保证随机稀疏段没有空隙。

AWP mycelium、smoke、物理/驱动/校正语义、actor guard、8/64探针预算及袖层不改。
没有新hook/E/P getter/RVA。原0.4.23首发失败/第二发正常为历史；c首发/不卡已获用户确认，
d容量修正未部署、待复测，非整体验收；RTX之外后端未验。
曳光弹顺延0.4.24+。

## 验证与最少复测

Synthetic直接使用生产同一CaptureGate/Machine/freeze/dispatch/Budget，覆盖age0/1/2、
100ms含边界、重复/迟到、取消/校正优先、scope/identity、50/64上限、owner恰9、count0、
容量不足与提交前占位，以及先Consumed/补首段再age1、正常age0获胜和终态清理后不重捕。
原0.4.23全量473用例/1,254,674断言通过；本轮新增预热同scope只做一次、reload/clear/epoch、
scope五字段匹配、失败锁存、无粒子占位以及冷准备先于捕获且100ms不变测试。
本轮全量**478用例/1,254,894断言通过，0失败/跳过**；5组纯预热状态测试与breadcrumb限频写入验证。
Windows x64 Release按server先stage、client最终构建；完整BP/RP版本均0.4.23，
DLL/PDB GUID+age、双端pack一致性、全部文件SHA256由产物校验器核对。
上述478用例为b轮；c轮额外验证默认关闭不构造参数、不改文件/不耗采样窗口，
显式开启writer仍可取证，首失败限频及整submit计时/析构/每tick峰值。
c轮全量**480用例/1,255,324断言通过，0失败/跳过**；server Release30.984s先stage，
最终client Release34.421s，只有既有hook宏unused-variable警告。未部署、待重启首发复测。
上述为c验证；d最终结果见CHANGELOG。本轮独立产物位于工作树同级`trail-campfire-0.4.23d-artifacts`，含构建/测试日志、
`SHA256SUMS.txt`和`verify-artifacts.py`。改动/新增文件CRLF，`git diff --check`通过。

首发检查已由c完成；d由用户/主代理部署0.4.23 client后，hi2/RTX开阔地RPG远射单发及多连发，
看烟延伸到多远、有无卡顿、是否重复首段/穿墙补影；原owner三格排除不取消。
无需先跑trailtest。由主代理读`[campfire-trail]`的capDropped/peakLive/submitTotalUs/submitMaxUs/peakTickSubmitUs
及`[ammo-first-segment]`丢弃原因；异常附汇总及短视频。
本分支不部署、不启停游戏、不push/合dev，不触碰hi3/他人IDA/用户存档。
