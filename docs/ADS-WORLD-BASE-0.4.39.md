# 0.4.39 — ADS 世界基准与灵敏度修复

基线 `dev@ff4fefc25bac2ae244bccdeeb724638eff4060ad`（0.4.38），2026-11-07。
背景见 [ADS-ZOOM-DIAG](ADS-ZOOM-DIAG.md)、[0.4.38 诊断说明](ADS-FOV-DIAG-0.4.38.md)。
复用现有 `LevelRendererPlayer::getFov` 和鼠标 hook；不新增 hook、RVA、LL 符号或网络包。
不修改实际移动减速、枪包、模型 FOV、动画、模型位置、深度或服务端玩法。
本次仅离线构建/测试和 stage，未部署、启停游戏/BDS、push 或合并 dev。

## 根因与实机数据

用户提供的 0.4.38 PKM（`iron_zoom=1.33`）日志确认：

| 状态 | 原生 base | hook 返回 | 世界投影 P11 | 投影垂直 FOV |
| --- | ---: | ---: | ---: | ---: |
| 腰射 | 107.80° | 107.80° | 0.7292 | 107.80° |
| ADS 稳态 | 90.16° | 74.03° | 1.3263 | 74.03° |

返回值与世界 effects pass 投影一致。在这次样本中，没有 getFov 后再叠加倍率的证据。
放大倍率 `tan(107.8°/2)/tan(74.03°/2)≈1.8186`，是
`iron_zoom 1.33 × tan(53.9°)/tan(45.08°)≈1.33×1.3685`。
截图基岩约 1.80、Java 约 1.32 与此吻合；不应修改 `iron_zoom` 补偿。

服务端按瞄准布尔值立即施加减速；Bedrock 将其折入原生动态 FOV，再送入 ADS 倍率公式。
这也使 RPG-7 在 Expo 早期倍率几乎没变化时，先因原生 base 降低而收窄世界视野。
诊断旧文中的“尚未实机确认”是当时的证据边界；本修复依据上述后续用户实机数据。

## Java 源码对照

`J/` 为只读 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；
版本和此前 ADS 预设文档一致（commit `618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`）。

| Java 定位 | 规则 | 本版处理 |
| --- | --- | --- |
| `client/event/CameraSetupEvent.java:260–273`，`config/client/RenderConfig.java:103–104` | 默认禁用持枪移动属性 FOV；普通 1，疾跑 1.15，飞行再乘 1.1 | 只在 ADS 冻结最近腰射基准，稳定腰射仍保留 Bedrock 原生动态行为 |
| `client/event/CameraSetupEvent.java:99–119,171–179` | raw 插值进度→world 曲线→倍率→FOV→可选二阶平滑 | 保留该链，只替换输入基准 |
| `mixin/client/MouseHandlerMixin.java:60–70` | 同步 p；倍率进度 Expo；额外灵敏度乘数仍按 raw p；基准是 `options.fov()` | 使用同一冻结腰射基准，倍率进度改 Expo，不使用 world/model 预设或位置平滑进度 |
| `util/math/Easing.java:4–11` | p≤0 为 0，p≥1 为 1，其余 `2^(10p-10)` | 生产函数同端点/形态；有效输入逐点比较 |
| `util/math/MathUtil.java:19–22,29–31` | 正切倍率 FOV 与 MDV 灵敏度比值 | 保留相同公式 |

Java **1.1.8** `MouseHandlerMixin.java:57–66` 的倍率进度直接用 raw 同步 p，
与移植版 0.4.38 一致；1.2.0 有意改为 Expo。额外乘数仍线性，满 ADS 端点不变。
例如 p=0/.1/.2/.3/.4/.5/.6/.7/.8/.9/1 时，Expo 为
0/.001953125/.00390625/.0078125/.015625/.03125/.0625/.125/.25/.5/1。
灵敏度不会因 PKM renew 使用 InOutCubic 而改用 Cubic；这是 Java 的独立逻辑。

令 B 为修正后的腰射基准，z 为 iron_zoom，p 为同步进度，c 为 MDV（默认 1.33），s 为用户额外乘数：

```text
q = easeInExpo(p)
m = 1 + (z - 1) * q
F = degrees(2 * atan(tan(radians(B)/2) / m))
sensitivity = atan(tan(radians(F)/2) * c)
            / atan(tan(radians(B)/2) * c) * (1 + (s - 1) * p)
```

与 Java 的明确边界：Java 使用设置角，本端使用观测到的 Bedrock 腰射有效世界角；
例如设置 110°时本次实测 B=107.80°。为保留腰射原生行为，没有把 Bedrock 世界角强制改为设置角。
两者的基准来源有此差别；相同 B/z/p/c/s 下公式与曲线对齐。未实现配件倍率和 Java 趴姿限角。

## 生产状态机与连续交还

公共可测实现：`src/model/Aiming.h/.cpp` 的 `WorldAimFov`；客户端只负责身份、时钟与 hook 接线。

| 状态 | 有效基准/输出 | 转移 |
| --- | --- | --- |
| Hip | 每次记录原生 base；直接返回完全相同的 float，重置世界平滑器到原生值 | `aiming || progress>0` → Aiming |
| Aiming | 冻结最后腰射 base；现有 world 曲线与二阶平滑仍处理 ADS 进退 | target=false 且 progress=0 → Recovering |
| Recovering | 继续保持冻结 base，让 ADS 平滑尾差收敛 | 原生 base 距冻结值≤0.1°，或累计 1.0 秒 → Handoff |
| Handoff | 0.5 秒 smoothstep 同时混合有效基准与实际返回值到实时 base | 完成 → Hip；再次开镜 → 从当前有效基准/已显示输出开始 Aiming |

保持恢复期是为了避免 progress 刚归零时，原生 base 尚低而造成十几度单帧跳变。
超时后的交还仍平滑，避免 ADS 中修改 FOV 设置导致永久等待旧值。
动态输入一直按当前原生值参与交还，结束后精确透传；无需猜测 Bedrock 速度属性公式。
恢复计时与现有 dynamics 一样使用有限、非负、单次≤0.25 秒 elapsed；正常逐帧最多 1.5 秒交还，
暂停/长帧不会一次跳过整个交还过程。smooth=false 仍尊重枪包的 ADS 曲线，但基准交还独立平滑。

`cameraWorld/resources/resetSerial/gun/client` 变化或 FOV 调用间隔>1秒重置；
`frame()` 的无效 gameplay、死亡、菜单、收枪以及 `clear()` 同样清空状态。
切枪/资源/焦点重置沿用既有 serial；世界退出沿用既有 world token。
鼠标只使用同身份且 1 秒内有效 FOV 调用发布的基准，缺读数时透传输入，避免上一世界/枪的灵敏度残留。
不持有原生对象或设置指针，不增加配置查询/符号。

诊断保持原意：`base` 仍是本次 origin 的真实原生值，world/returned/smoothed 仍为真实返回。
`[ads-fov]` 与 `[ads-fov-steady]` 新增 `frozenBase`，target 从修正基准计算；
`magnification` 仍用观测的稳定腰射返回值与 ADS 返回值相除。
诊断重新武装不会重置运行状态机。设置/窗口变化后的倍率对照仍应重新采集腰射。

## Synthetic 测试与构建

新增 `tests/AdsWorldBaseTests.cpp` 直接执行生产状态机：

- 30/60/144 FPS 完整腰射→ADS→保持→松镜→原生恢复时间线，使用真实 107.80/90.16/1.33；
  稳态倍率断言≈1.33，旧实时 base 目标重算≈1.8186；稳定腰射 float 原样透传。
- 原生恢复比 ADS 进度晚半秒，完整正常松镜单帧变化<4°（包括 30 FPS）；
  设置从旧基准变到65°，100 FPS 超时交还单帧<1.4°，最后精确65°，smooth=true/false均覆盖。
- target=true/progress=0 提前冻结、Handoff 反向、显式生命周期 reset、无效时间/角度；
  客户端各身份条件复用同一 reset，接线另经源码审查及 client 编译确认。
- RPG-7 legacy 的 p=.1 背景 FOV 变化<.03°，不再被17.6°原生下降绕过 Expo。
- 灵敏度在多组基准/倍率/MDV/额外乘数、101个进度点与独立 double oracle 比较；
  另对照直接执行 Java 源码生成的264个数值（11个进度点，覆盖额外乘数0/1/2）。

Java 夹具生成器提取原 `MouseHandlerMixin` 计算段、`MathUtil` 方法和 `Easing` 类；
仅用函数参数替换 Minecraft/config 读取，公式保持原样，用本机 Java 编译运行。

```powershell
python scripts/ads-sensitivity-java-fixture.py --reference-root _reference --output tests/fixtures/AdsSensitivityJavaValues.h
xmake f -y -p windows -a x64 -m release --target_type=server
xmake build -y
xmake f -y -p windows -a x64 -m release --target_type=client
xmake build -y
xmake build -y tacz-tests
.\build\windows\x64\release\tacz-tests.exe --no-colors
```

最终显式重编译并直接运行测试 EXE：**582 用例 / 13,661,749 断言全部通过，0 跳过**；
基线577 / 13,612,204，新增5 / 49,545。既有 `FunctionalBonesTests` 的 MDV 用例保留，
仅将旧线性倍率预期更新为 Java 1.2.0 Expo，系数/额外乘数/钳制覆盖不减。
测试 EXE 时间戳 `2026-11-07T14:58:05.5505388Z`，晚于最后源码修改
`2026-11-07T14:57:57.5538072Z`（`tests/FunctionalBonesTests.cpp`）。
双端 release 构建成功，symbol_missing均为0；stage顺序client→server，最后恢复client配置。
EXE/SHA256/源码时间戳、DLL/PDB/manifest/packs 与构建日志见外部
`fix-ads-base-artifacts/evidence` 和 `SHA256SUMS`；所有本次文本为CRLF、UTF-8无BOM。

## 风险与未核实项

- 冻结是基于最近观测的视觉基准，不是逆解 Bedrock 速度属性。ADS 中的飞行、药水、其它相机缩放、
  窗口或设置变化会延后到松镜后交还；它不等同 Java 逐帧读取设置值。
- 疾跑后立刻开镜可能冻结尚未收敛的疾跑 FOV；倍率相对捕获基准仍为 iron_zoom，
  但不保证与 Java 固定1.15的持枪疾跑过滤完全相同，需实机检查手感。
- 若首次有效世界 FOV 调用已经处于 ADS，或切枪/世界/菜单重置后立即 ADS，
  没有可靠腰射样本，只能用当前 base 初始化；不能凭当前信息重建未观测腰射角。
- 正常松镜基准交还被平滑；smooth=false 包作者仍可通过曲线/零 ADS 时间要求快速切换倍率，
  本版不抹除作者设定。原生设置在稳定 Hip 中突变也继续透传。
- 游戏最终投影、截图倍率、RPG 动态起变时机、鼠标手感与普通/deferred/RTX 后端尚待实机；
  synthetic 只能验证生产数学与状态机，不代表引擎逐帧/外部模组组合已验收。

## 用户验收步骤

1. 使用0.4.39、同一包/窗口/设置，持无配件 PKM，在固定位置朝向站定。
   `/tacz rdebug adsfov 1` 后腰射至少3秒、保持 ADS 至少3秒，各截一张完整窗口截图。
2. 对照 `[ads-fov-steady]` 的真实 base、frozenBase、world、hipWorld 和 magnification，
   预期 frozenBase 接近腰射值，magnification≈1.33，而非1.8186；按本次腰射107.80°，
   新稳态世界目标约91.75°（应以实际日志为准）。用世界条纹周期比或中心标记距离比交叉检查截图。
3. RPG-7 录制按右键前后全过程，观察早期 Expo 阶段背景不再先被原生减速明显收窄；
   保持后倍率约1.2，松镜连续恢复。
4. 测正常疾跑、冲刺后立即开镜、快速松按、松镜未恢复时再开镜、开镜中改 FOV设置后松镜，
   确认没有尾部跳变、永远卡旧基准或灵敏度残留。
5. 测切枪、死亡重生、退出重进世界、菜单/失焦、资源重载及不同帧率/渲染后端。
   记录异常的完整日志和前后录屏；结束 `/tacz rdebug adsfov 0`。
