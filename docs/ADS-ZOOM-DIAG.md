# ADS 世界放大与 RPG-7 FOV 时序诊断

诊断日期：2026-11-07；移植版基线 `dev@4046d7d`（0.4.37），诊断分支 `diag-ads-zoom`。
对照本机只读 Java TACZ 1.2.0 源码与官方默认包；Java 1.1.8 用于判断旧逻辑来源。
本提交只含文档、离线分析脚本；未修复运行代码，未新增 hook，未改版本或枪包，未部署、启停游戏/BDS或 push。

## 结论与证据强度

**最值得优先验证的共同因素，是 TACZ 的 ADS 移动减速进入 Bedrock 原生世界 FOV 基准，再与 `iron_zoom` 叠加。**
Java 默认持枪时过滤移动属性 FOV；移植版直接使用 `origin(alpha, true)`，没有对应过滤。
这一源码差异已确认；它是否完整解释用户看到的 A/B，仍需腰射、早期开镜和稳态世界投影取证。
不能把现有满进度单次日志写成“实机根因已证实”。

| 问题/判断 | 结论 | 证据强度与边界 |
| --- | --- | --- |
| A：RPG-7 背景 FOV 一开始就变 | 首选假说：按瞄准布尔值立即生效的移动减速，先改变世界 base，绕开 Expo 对 ADS 倍率的延迟节奏；原生及本端平滑仍可能使它渐变，并非源码证明“瞬跳” | **中：机制链有源码支持，缺早期逐帧 base/投影** |
| B：PKM/RPG-7 背景放大大于 Java | 两端倍率公式一致；日志 world base 已分别约为 101.80°/106.49°，若腰射为 110°，更低 base 足以解释额外放大 | **强：公式与日志重算；中：110°腰射及最终实机归因是条件** |
| RPG-7 模型 FOV | 官方/部署资源都是 60°→60°，模型 FOV 全程不变；枪仍因 ADS 位置/旋转动画移动 | **强：资源、源码与数学** |
| FOV 进度是否被位置平滑两次 | 没有；两端 FOV 都用 raw tick 插值进度，位置才用独立二阶平滑进度 | **强：两端调用链** |
| 灵敏度 | 本端仍用 1.1.8 线性同步进度；Java 1.2.0 改用 Expo，且本端基准是动态 world base，Java 用设置 FOV | **强：独立移植差异；它不改变世界投影倍率** |
| 水平/垂直角命名 | 单纯轴名不同无法解释相对中心倍率额外变大；实际设置→角度→投影的消费语义还需核实 | **强：解析证明；原生完整消费链未确认** |
| 模型投影/cameraZoom 再放大世界 | 已查代码未发现第二次世界 `iron_zoom`；模型投影只作用枪/手等绘制，cameraZoom 仅缩放相机骨骼旋转 | **强：已查源码范围；外部 hook 组合未排除** |

## 证据范围与定位

下文 `J/` = `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`，
`R/` = 同版本 `src/main/resources/assets/tacz/custom/tacz_default_gun/`，
`D/` = hi2 `mods/tacz/gunpacks/tacz_default_gun/`。
引用行号对应上述基线；官方资源只读取，未复制进本提交。

| 链路 | 移植版定位 | Java 1.2.0 定位 |
| --- | --- | --- |
| raw ADS 进度 | [ClientAim.cpp](../src-client/client/gameplay/ClientAim.cpp):309–335；[Aiming.cpp](../src/model/Aiming.cpp):18–24 | `J/client/gameplay/LocalPlayerAim.java`:46–47、79–94、106–113 |
| 世界曲线/倍率/输出 | `ClientAim.cpp`:90–123；`Aiming.cpp`:27–29、116–118 | `J/client/event/CameraSetupEvent.java`:99–119、171–179；`J/util/math/MathUtil.java` 的 `magnificationToFov` |
| 模型曲线/位置 | [GunRenderer.cpp](../src-client/client/render/GunRenderer.cpp):1012–1048；`Aiming.cpp`:112–114 | `J/client/event/CameraSetupEvent.java`:123–179；`J/client/event/FirstPersonRenderGunEvent.java`:56、130–142、221–235 |
| 二阶平滑 | `Aiming.cpp`:48–70；世界实例 `ClientAim.cpp`:71 | `J/util/math/SecondOrderDynamics.java`:37–47、53–66、73–98；`CameraSetupEvent.java`:58–59 |
| 预设与覆盖 | [AdsPreset.cpp](../src/pack/AdsPreset.cpp):78–98；[GunPackLoader.cpp](../src/pack/GunPackLoader.cpp):282–294 | `J/client/resource/GunDisplayInstance.java`:401–407、900–910 |
| 移动属性 | [Shooter.cpp](../src-server/server/Shooter.cpp):735–766；`Aiming.cpp`:44–46 | `J/client/event/CameraSetupEvent.java`:260–273；`J/config/client/RenderConfig.java`:103–104 |
| 灵敏度 | `ClientAim.cpp`:125–139；`Aiming.cpp`:35–42 | `J/mixin/client/MouseHandlerMixin.java`:60–70 |

hi2 的 `logs/latest.log` 首次只读取得 37 条 `[ads-fov]`，该次整文件SHA256：
`bece19aa88a2140a00e7e61f4d62d252c3b8f79248fa4398d185980ff53ad819`。
复核时整文件哈希已变化；最终单次字节快照的SHA256为
`914cbc808d525551ebefba39a11cd500c9fbd2e2105a62db3d640de2147ca002`。
各次提取的37条FOV样本、行号及读出的FOV设置完全一致；脚本用同次字节快照解析/计算哈希，
不会把追加中的日志当成固定文件。
所读用户 options 中 `gfx_field_of_view:110`、`gfx_field_of_view_toggle:1`；文件修改时间
2026-11-07 21:18:40。**这不证明日志整个时段设置一致，也不证明静止腰射世界 base 为 110°。**
未读取用户存档或 hi3；未取得 Java 运行配置、双端同机位录屏或两端稳态投影矩阵。

## 两端完整数据流

Java 本地输入→`clientIsAiming`→tick 按 `(elapsedMs+1)/(aimTime*1000)` 增减并限制 0～1→
`getClientAimingProgress(partialTick)` 对 old/current 线性插值。
位置链把 raw p 送入 `AIMING_DYNAMICS(1.2,1.2,.5)` 后再应用 ADS path；
世界和模型 FOV 则直接对 raw p 计算各自 curve，再进入各自 `(.5,1.2,.5)` 平滑器。
`usedConfiguredFov=true` 是世界，false 是手部；两者不能互当基准。

移植版 `frame()` 发布 `progress=lerp(previous,current,frameAlpha)` 与
`viewProgress=view.update(progress,elapsed)`；世界 hook 使用前者，模型 FOV 也使用前者，
只有 `firstPersonAimTransform`/constraint 使用后者。
故 `progress` 与 Java FOV 的 raw p 同义；“把 FOV 改接 viewProgress”会引入原版没有的额外延迟。
无配件时 ADS 时间来自枪数据；两端缓存/配件修正支持范围不同，不能把裸枪结论推广到配件枪。

世界输出链为 `base → curve(raw p) → magnification → target degrees → world dynamics → returned FOV`。
本端 `base=origin(alpha,variable)`，仅 variable=true 且当前客户端/枪/世界匹配时处理；
模型输出链为 `lerp(model_fov,zoom_model_fov,modelCurve(raw p)) → model dynamics → draw correction`。
模型 correction 通过每次绘制的变换实现，未全局改世界投影栈。
`[ads-projection] nativeFov=70` 是手部原生投影读数，**不能作为 `[ads-fov] base` 的世界基准**。

## 实际资源、预设和覆盖

对照 `R/`、`D/` 的以下五枪 display 与其预设文件，SHA256 均一致。
RPG-7/M320/Minigun 的 display **没写** `ads_preset`，按缺省规则选择 `tacz:legacy`；
PKM/M1014 显式选择 `tacz:renew`。未发现另一份 loose RPG display；
本次没有用生产 registry 重放所有 zip/资源覆盖，故哈希一致不能证明最终运行 registry 无覆盖。

| 枪 | 有效预设 | 世界曲线 | 模型曲线 | 模型 FOV | iron_zoom | aim_time(s) | movement aim |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: |
| RPG-7 | legacy（缺省） | Expo，0→1，smooth=true | 同左 | 60→60 | 1.20 | .20 | -.25 |
| PKM | renew | InOutCubic，0→1 | InOutCubic，.2→1 | 60→45 | 1.33 | .30 | -.30 |
| M320 | legacy（缺省） | Expo，0→1，smooth=true | 同左 | 60→60 | 1.20 | .10 | -.10 |
| M1014 | renew | InOutCubic，0→1 | InOutCubic，.2→1 | 60→45 | 1.50 | .18 | -.20 |
| Minigun | legacy（缺省） | Expo，0→1，smooth=true | 同左 | 60→55 | 2.00 | .25 | -.50 |

renew 没写 smooth，getter 默认 true。通道先按窗口映射进度，再做 easing；缺失/无效通道按 Expo、smooth=true 回落。
本端已有内置 legacy，无需靠部署目录补默认文件。
内联 `ads_fov` 替换整组，缺少的 world 不深合并预设 world，而回落 Expo；不要只看预设文件就推断最终通道。
本次五枪资源检查未见导致上述差异的内联覆盖；完整优先级规则见 [ADS-PRESET-0.4.37](ADS-PRESET-0.4.37.md)。

用于复核的关键 SHA256：

| 资源（两目录相同） | SHA256 |
| --- | --- |
| `assets/tacz/display/guns/rpg7_display.json` | `0b5d1f966938b8f7a9a32bb241ab39831c966744d34fabe1c5f909f24483f0a7` |
| `assets/tacz/ads_presets/legacy.json` | `39911a9ac19801e538530d59acd0e24ee88bfe647d6c8030ab5ead944e8c2de0` |
| `assets/tacz/display/guns/pkm_display.json` | `606a70e650dbb57c256750f8cf0a34d6a711de5e9848d79c37fc8fda175f9acf` |
| `assets/tacz/ads_presets/renew.json` | `878ae2c0be302a8bcfd6f0331b8a6755a84b7bdf9a9e85fba1476f66842377ec` |

## 公式、曲线与数值复算

角度输入/输出均为度，三角函数内部转弧度。令 `B` 为世界基准角、`z` 为满 ADS 倍率：

```text
q = curve(raw p)
m = 1 + (z - 1) * q
F(B,m) = degrees(2 * atan(tan(radians(B)/2) / m))
模型目标 = idleModelFov + (zoomModelFov - idleModelFov) * modelCurve(raw p)
中心线性倍率 M(B,F) = tan(B/2) / tan(F/2)   （此行角度按弧度）
```

Java `MathUtil` 的参数顺序为倍率/base，本端为 base/倍率；调用顺序正确，没有把角度线性除以倍率，
也没有度/弧度重复转换。下表是**平滑前目标**，固定 base；Java/本端相同输入时结果相同。
RPG Expo 在 p=0 为0、p=1为1，其余为 `2^(10p-10)`。

| raw p | RPG q | RPG 世界 B=110°（两端） | RPG 世界 B=106.49°（两端） | RPG 模型（两端） | PKM 世界 B=110°（两端） | PKM 模型（两端） |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 0 | 110.00000 | 106.49000 | 60 | 110.00000 | 60.00000 |
| .1 | .001953125 | 109.97897 | 106.46854 | 60 | 109.92896 | 60.00000 |
| .2 | .00390625 | 109.95795 | 106.44709 | 60 | 109.43342 | 60.00000 |
| .3 | .0078125 | 109.91592 | 106.40421 | 60 | 108.10354 | 59.88281 |
| .4 | .015625 | 109.83192 | 106.31851 | 60 | 105.57676 | 59.06250 |
| .5 | .03125 | 109.66419 | 106.14740 | 60 | 101.58887 | 56.83594 |
| .6 | .0625 | 109.32976 | 105.80633 | 60 | 97.81517 | 52.50000 |
| .7 | .125 | 108.66503 | 105.12877 | 60 | 95.62667 | 48.16406 |
| .8 | .25 | 107.35202 | 103.79186 | 60 | 94.53144 | 45.93750 |
| .9 | .5 | 104.79104 | 101.18979 | 60 | 94.13274 | 45.11719 |
| 1 | 1 | 99.92275 | 96.26371 | 60 | 94.07599 | 45.00000 |

RPG p=.1 时固定110°基准仅变 .02103°，p=.5 也只变 .33581°。
若 base 在此阶段先从110°往106.49°下降，其影响可以远大于早期 Expo 倍率影响。
这能解释 A 的方向，但表中固定 base 的两列并不是一次实际开镜轨迹。

### 二阶响应与真实时标

两端世界/模型平滑参数同为 `(f=.5,z=1.2,r=.5)`：
`k1=z/(πf)`、`k2=1/(2πf)^2`、`k3=rz/(2πf)`。
每次递推内部 `t=.05`，Java 后台 `Thread.sleep(6)`，本端按 elapsed 累积每 .006 秒追赶；
返回均为 `y+.05*v`。**不能把 f=.5 直接说成真实时间要两秒完成。**

固定初始状态、单位阶跃、理想每6ms推进一次时，离散极点为 .91569928/.70730960，
对应真实时间常数约68.13ms/17.33ms；50%/63.2%/90%/98%分别在48/66/156/264ms达到。
这是固定目标的响应；持续变化的 ADS 目标应逐帧输入，不能直接把这些时间加到 aim_time 上当实机完成时间。

Java 初始值0、后台调度/暂停与本端按 base 初始化、切枪/世界/资源/焦点重置、elapsed上限.25秒不同。
低帧率时本端用本帧目标补多步，不能声称与后台线程逐帧完全一致；这是 A 的次级时序检查项，
但它不改变固定输入的稳态倍率。
脚本附带“50ms时把 base 从110阶跃到106.49”的示意轨迹，60/120ms输出约109.35/107.42°，
固定110基准则约109.97/109.77°。**阶跃是假设输入，不是从日志还原的原生变化。**

## 日志能确认什么

`ClientAim.cpp`:115–119 只在 `progress>=1` 首次打印，退出后才允许下一次打印。
字段 `smoothed` 实际是 smooth 选择后的最终返回值，smooth=false时也是这个字段名。
进度满不等于二阶输出已经收敛；目前没有保持 ADS 后的连续稳态样本。

| latest.log 行 | 枪 | 世界 base | target | 返回值（smoothed字段） | 相对当帧base的倍率 |
| ---: | --- | ---: | ---: | ---: | ---: |
| 910 | PKM | 101.80 | 85.55 | 89.20 | 1.24780× |
| 1885 | PKM | 101.79 | 85.54 | 89.08 | 1.25020× |
| 3460 | PKM | 101.80 | 85.54 | 89.40 | 1.24345× |
| 1150 | RPG-7 | 106.49 | 96.26 | 106.22 | 1.00492× |
| 1604 | RPG-7 | 106.49 | 96.26 | 106.49 | 1.00000× |

37条 target 均按日志 base/ironZoom 重算，误差<.02°，与两位小数日志量化一致。
它们证实目标公式执行结果，不能把 target 当该帧画面，也不能把 smoothed 当最终目标。
例如 RPG 行1604返回值仍等于base，不能据此写“ADS稳态没有倍率”。
同一枪其它样本base还有变化；M320出现约117.55°，不支持将所有日志统一视为静止、无效果的110°环境。
脚本中的 gun_context 是周围 reveal/full 日志归属辅助，不是每条 `[ads-fov]` 自带的枪ID。

### B 的条件量化

**假设**两端静止腰射世界有效基准均110°、相同投影轴与宽高比、无外部缩放，
并且日志base在保持ADS后不再变，则：

| 枪 | Java稳态目标 | 本端base | 本端稳态目标 | Java相对腰射 | 本端相对110°腰射 | 相对Java多放大 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| PKM | 94.07599° | 101.80° | 85.54924° | 1.33000× | 1.54363× | 16.0624% |
| RPG-7 | 99.92275° | 106.49° | 96.26371° | 1.20000× | 1.27997× | 6.6643% |
| M1014（对照） | 87.18867° | 109.39° | 86.54174° | 1.50000× | 1.51706× | 1.1372% |

本端相对**当帧base**的稳态倍率仍分别为1.33/1.2/1.5，没有公式多乘一次。
额外倍率因子为 `tan(110°/2)/tan(loggedBase/2)`；未取得腰射值前，上表只是解释能力计算，
不是测量结果。不能根据此表把 PKM iron_zoom 改成某个补偿值。

## 最可能机制、原生旁证与竞争解释

Java `DisableMovementAttributeFov` 默认true：持枪时把 movement modifier 设为普通1、疾跑1.15，
飞行再乘1.1，从而隔离移动属性对FOV的影响。此实现还会一并过滤该事件中其它移动属性贡献；
不是已验证只过滤 TACZ 自己的modifier。用户 Java 实际是否关闭过此选项尚未取得。

本端服务端 `tickAim()` 按 `s.isAiming`（非平滑进度）选择 aim 减速，reload优先，
用固定 UUID 的 `OperationMultiplyTotal` 修改原生 MOVEMENT_SPEED；客户端世界FOV直接接 origin。
因此早期原生base变化无需等 Expo 增大，且稳态可能与iron_zoom叠加。
**已确认缺过滤及布尔值减速链；尚未证明日志每次base下降都由这一属性独立造成。**

离线检查 hi2 的 `Minecraft.Windows.exe`，未启动进程、注入或加载DLL。
文件SHA256 `8c66cb3a17a487513c9d450c3f96b0829dd0a8d55cf7a5f070e70ad7da6d4521`，imagebase `0x140000000`。
行为匹配的候选片段如下；**尚无准确符号→RVA映射，以下不是可用于实现hook的符号证明**：

| 候选RVA | 观察 | 推断边界 |
| --- | --- | --- |
| `0x5309b40..0x5309e3b` | bool=false读70；true读选项0x2f并乘 `lerp([this+f0c],[this+f08],alpha)`；含5～130限制及视口尺寸比因子 | 高度吻合getFov行为；视口字段语义和最终投影轴未完整确认 |
| `0x53589f5..0x5358a25` | f08保存到f0c，调用 `0x6da59a0`，按.5更新f08 | 支持原生还有独立动态FOV平滑 |
| `0x6da5b4d..0x6da5c04` | 属性读数、与能力值相除，随后 `*1.2,+1,*.5`，有其它效果分支 | 支持速度/能力参与动态因子；未全符号命名，不能精确预测101.80/106.49 |
| `0x6f2be80` 的调用链 | 调用上述getFov候选，后续乘π/180 | 支持候选输出是角度；这条调用本身不证明世界渲染最终使用的投影轴 |

现有 [inspect-ads-native.py](../scripts/inspect-ads-native.py) 可复查这些离线片段；
字节搜索的caller/owner仅是候选，需看指令边界与调用上下文。
未破解/完整解析 `bedrock_runtime_data`；没有借候选地址执行任何原生调用。

还需隔离：疾跑退出、飞行/水下/药水效果、FOV动态开关、Java配置差异、实际viewport/设置映射、
帧率与切枪重置、其它相机模组的hook顺序。
Lamium已安装且可组合相同FOV入口；只读配置 `zoomToggle=false`、`magnification=3`、`zoomWideAngle=false`
不能证明运行时zoom没有激活。需取实际开关状态或由用户在独立验证环境隔离；本次未改配置/停用模组。

### 为什么只改水平/垂直命名不能解释倍率

标准透视、固定宽高比a时 `H=2 atan(a*tan(V/2))`。
先在H上除正切倍率m，再转回V：

```text
V' = 2 atan(tan(F(H,m)/2)/a)
   = 2 atan(tan(H/2)/(m*a))
   = 2 atan(tan(V/2)/m) = F(V,m)
```

因此轴转换与正切缩放可交换，相对中心倍率始终m；V=110°、16:9时H≈137.00434°，
无论在哪轴缩放，1.2/1.33×相对倍率保持相同。
不同设置对应的**绝对**世界FOV、原生非标准轴处理或下游再次限制仍可能改变画面，
所以不把Bedrock world输出直接标成已确认的垂直角；需要实际矩阵/背景标记核对。

## 独立的灵敏度差异

Java 1.2.0 读取同步p后先做 Expo；本端 `aimingSensitivity` 把同步p直接传给线性 `aimingFov`，
与1.1.8旧逻辑一致。两端都不是用位置平滑进度；MDV默认1.33，额外倍率插值仍用同步raw p。
Java基准是 `options.fov()`，本端是 `lastBaseFov`，会受原生动态FOV/入口调用时序影响。
默认MDV、额外倍率1时：

| 枪/同步p | Java1.2（base110） | 本端同base110 | 本端日志base（PKM101.8/RPG106.49） |
| --- | ---: | ---: | ---: |
| PKM .1 | .999755 | .987566 | .985767 |
| PKM .5 | .996095 | .939633 | .931386 |
| PKM 1 | .883755 | .883755 | .868993 |
| RPG .1 | .999852 | .992443 | .991977 |
| RPG .5 | .997631 | .962876 | .960657 |
| RPG 1 | .927407 | .927407 | .923239 |

该差异会使开镜过程更早变慢、改变转视角手感，不能用作背景静态放大的根因。
`cameraZoom`/`scaledCameraRotation` 位于 [FunctionalBones.cpp](../src/model/FunctionalBones.cpp):33，
只以 `1-p+p/sqrt(zoom)` 缩减四元数旋转；[CameraBones.cpp](../src-client/client/render/CameraBones.cpp)
的相机骨骼链只改orientation，不是第二次投影倍率。

## 建议的最小修复与影响面（未实施）

1. **先取证world base，再隔离TACZ减速的视觉FOV贡献。** 优先在现有客户端世界FOV适配处，
   用原生动态因子计算中排除TACZ自己modifier后的值计算视觉基准；保留服务端真实减速、疾跑、飞行、
   药水和其它模组效果。需要确认属性同步、原生因子/插值层和API是否足够，当前未得到可直接落地的安全实现。
   不要简单对最终角度除以 `.75/.70`，也不要每帧常量覆盖origin或每次冻结腰射base；
   原生公式、动态状态与平滑不保证可这样反解。若选择严格复制Java“全部移动属性过滤”，
   应明确这会连带改变速度药水/其它速度modifier的视觉表现，由后续需求决定。
2. **单独对齐1.2.0灵敏度。** 在 `aimingSensitivity` 的倍率进度应用Expo，
   设置倍率插值保留同步raw p；取得与Java设置语义对应的基准，不再直接拿动态lastBaseFov。
   影响所有ADS鼠标过渡及MDV比率；不能把灵敏度Expo改动混入world/model曲线解析。
3. **保留资源和已正确的raw进度链。** 不改RPG legacy、60→60或iron_zoom；
   不把RPG模型FOV强改成60→45来“制造开镜感”，不盲目延迟world.start补偿base。
   平滑初始化/调用节奏仅在实测差异后独立调整，避免全枪时序回归。

| 可能改动 | 预计影响 | 必测回归/风险 |
| --- | --- | --- |
| world base过滤 | 所有枪的base/aim/reload速度对应视觉FOV，可能同时改善A与B | 疾跑退出、飞行/水下/药水、属性叠加/同步延迟、外部FOV hook；不能改变真实移动速度 |
| sensitivity Expo/设置基准 | 全部裸枪ADS转向过渡和满ADS MDV | 鼠标输入与后坐力分离、同步延迟、额外倍率0/1/2、非默认MDV；配件支持另议 |
| 二阶重置/调度（若证实需改） | legacy/renew及所有切入切出节奏 | 30/60/144FPS、长帧、失焦/菜单、切枪、资源reload、重进世界 |
| model projection若被误改 | 枪/手、枪焰/弹壳投影及枪口偏移 | 本案无证据要求改它；误动会影响所有绘制后端和枪口对齐 |

## 验证边界、复算和后续验收

新增 [diagnose-ads-zoom.py](../scripts/diagnose-ads-zoom.py) 只用Python标准库，输出JSON，
包括0～1曲线表、目标稳态、二阶响应、灵敏度、轴转换恒等式，以及可选日志/loose资源/设置证据。
断言检查光学公式的另一代数表达式、恒目标收敛、轴转换误差与日志target误差。
**这是独立数学参考，未执行生产C++、未运行Java后台线程，也不是生产loader覆盖测试。**
资源提取不等于生产zip/registry解析；`declared_preset=null`表示缺省，`preset`表示按缺省选择。

```powershell
python scripts/diagnose-ads-zoom.py
python scripts/diagnose-ads-zoom.py --log '<hi2>/logs/latest.log' --pack-root '<R目录>' --pack-root '<D目录>' --options '<用户options.txt>'
python scripts/inspect-ads-native.py '<hi2>/Minecraft.Windows.exe' --rva 0x5309b40 --size 0x2fc
```

`inspect-ads-native.py` 的PE头/import library读取为标准库，反汇编/候选扫描另外需要 `capstone`；
只读磁盘文件，不连接游戏，不写游戏目录。示例RVA只适用于上述EXE哈希，不能跨版本复用。
本次复算结果保存在worktree外的 `diag-ads-zoom-evidence/math.json`、`math-final.json`，
未将运行日志、官方资源或EXE纳入提交。

本次运行既有 `feat-ads-preset/build/windows/x64/release/tacz-tests.exe`
的 `--test-case=*ADS presets* --no-colors`：**13用例、1595断言通过**。
这是已有制品，不是本次重新编译，也不证明新的world base/sensitivity修复；
主树旧二进制过滤匹配0项，不计为通过。本次新增脚本语法、数学断言与资源/日志复算另行核验。

后续实施时，应将synthetic输入送入**生产函数**并与独立oracle比较：

- 给 `worldAimFov/modelAimFov/AimDynamics` 输入固定base与日志形式的变化base，覆盖p=0/.1/…/1、进出ADS；
  验证RPG模型恒60、同base两端目标相同、不同base的额外倍率，以及平滑输出与target分离。
- world基准适配应覆盖只有TACZ modifier、叠加外部modifier、reload优先、移除/重加、网络迟到，
  验证视觉过滤只去掉选定贡献且真实属性不变；不能仅测复制公式的辅助函数。
- 灵敏度生产函数对比1.2.0 Expo oracle，分别覆盖同步p与本地p不同、设置base与动态base不同、非默认MDV和额外倍率。
- 若改调度，使用可控时钟覆盖不同帧率、长帧限制、reset与smooth=false；既有ADS预设测试继续通过。

### 所需实机材料与判定标准（本次未执行）

- 双端版本、实际加载包/覆盖顺序、无配件裸枪ID、Java `DisableMovementAttributeFov` 实际值、
  两端FOV/动态FOV/灵敏度设置、窗口像素及viewport宽高比、FPS、相机模组实际开关状态。
- PKM、RPG-7为主，M320/M1014/Minigun作对照。同一静止机位、朝向、无射击/换弹/疾跑/药水，
  先等待腰射收敛，再按住ADS至少1秒，松开再等1秒；各取未裁切腰射/稳态ADS截图并录制开镜前后全过程。
  用远处静止标记相对屏幕中心的距离比量倍率，避免用移动枪模尺寸代替背景倍率；保证两帧相机位置/朝向不变。
- 为区分A，应记录输入时刻、raw/synced/view p、原生base、world target/returned FOV、
  真实世界projection的P00/P11、aim/sprint/reload状态及速度属性，覆盖p约0/.1/.5/.9/1和保持后的稳态。
  现有单次日志不够；新增临时诊断必须另行实现/授权，本次没有加hook或日志运行代码。
- 确认A：在q仍很小时base确实下降，隔离TACZ视觉速度贡献后早期背景变化消失而真实减速保留。
  确认B：实测 `tan(Bhip/2)/tan(Fads/2)` 或背景标记比符合目标倍率，
  并验证世界投影轴/角度消费链；若base稳定而画面仍额外放大，转查下游投影或外部hook。
- 同场景分别验证动态FOV开/关、普通/疾跑退出、速度效果与Lamium缩放隔离，
  然后回归普通/deferred/RTX、切枪/焦点/reload。不得用更改iron_zoom或模型深度掩盖问题。

当前未核实项：实测静止腰射base、最终稳态FOV、早期base时序及其属性来源、原生函数精确符号和最终投影轴、
Java用户实际配置、完整资源覆盖、外部hook运行状态、帧调度差异的可见影响，以及配件枪倍率链。
