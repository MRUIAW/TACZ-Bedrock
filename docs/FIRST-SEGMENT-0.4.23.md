# 0.4.23：named尾迹首段恢复（待实测）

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

## 有界状态机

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
- 实际每候选先在既有campfire 200汇总预算占位，再提交；不足即永久丢余下候选。
  已提交/未知请求保持原占位策略，不重试、不回退enum、不挤掉旧粒子。
  捕获/补发/丢弃原因只在`[ammo-first-segment]`每20tick且≥1秒汇总，无新增breadcrumb。

## 与Java差异与未验边界

Java在真实entity tick当场生成；本方案最多晚一个client tick，期限内才补。
剩余寿命为`life_time*.05 - .05*(replayTick-captureTick)`，≤0不提交；
补发参数额外传age_offset=.05，使alpha使用名义age与总寿命，不因扣寿命重开淡出。
正常段offset=0，原尺寸/材质/随机微扰/重力/collision-off不变。
**位置保持历史采样位置，速度保持捕获值，不积分、不调用tick伪造历史运动**；粒子运动少一tick，
原生API自身可能延迟初始化，非Java逐tick/逐像素等价。owner三格内排除仍在，
所以不保证紧贴枪口每个点都有烟，也不保证随机稀疏段没有空隙。

AWP mycelium、smoke、物理/驱动/校正语义、actor guard、8/64探针预算及袖层不改。
没有新hook/E/P getter/RVA。0.4.23尚未部署或视觉验收；RTX之外后端未验。
曳光弹顺延0.4.24+。

## 验证与最少复测

Synthetic直接使用生产同一CaptureGate/Machine/freeze/dispatch/Budget，覆盖age0/1/2、
100ms含边界、重复/迟到、取消/校正优先、scope/identity、50/64上限、owner恰9、count0、
容量不足与提交前占位，以及先Consumed/补首段再age1、正常age0获胜和终态清理后不重捕。
全量**473用例/1,254,674断言，0失败/跳过**（其中9组首段测试）。
Windows x64 Release按server先stage、client最终构建；完整BP/RP版本均0.4.23，
DLL/PDB GUID+age、双端pack一致性、全部文件SHA256由产物校验器核对。
独立产物位于工作树同级`trail-campfire-0.4.23-artifacts`，含构建/测试日志、
`SHA256SUMS.txt`和`verify-artifacts.py`。改动/新增文件CRLF，`git diff --check`通过。

由用户/主代理部署0.4.23 client及完整RP后，hi2/RTX开阔地**RPG只开一发**，
看枪口前约0–8格是否补上烟、是否重复首段/穿墙补影；原owner三格排除不取消。
无需先跑trailtest。异常附`[ammo-first-segment]`和`[campfire-trail]`汇总及短视频。
本分支不部署、不启停游戏、不push/合dev，不触碰hi3/他人IDA/用户存档。
