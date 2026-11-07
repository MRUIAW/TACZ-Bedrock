# 0.4.37 — 腰射模型 FOV 与 ADS 预设（已实现待验收）

基线 `dev@517a773`；实现分支 `feat-ads-preset`。只改客户端表现及公共配置/数学，
无新增 hook、RVA、LL 符号或网络协议。未部署、未启停游戏/BDS、未修改源模型或枪包。
此前根因诊断见 [GUNDIST-DIAG](GUNDIST-DIAG.md)。

## Java 对照

以下 J/ 均指只读 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`。
Java commit `618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`。

| Java 文件:行 | 本实现位置 | 对应规则 |
| --- | --- | --- |
| J/client/resource/pojo/display/gun/GunDisplay.java:24–38 | `src/pack/GunDisplay.h:53–58`，`GunPackParser.cpp:530–538` | model/zoom FOV 默认70，预设ID、内联组 |
| J/client/resource/GunDisplayInstance.java:439–450 | `src/pack/GunPackParser.cpp:532–535` | 非正 FOV 回70；本端额外拒绝非有限值及≥180，防止奇异投影 |
| J/client/resource/pojo/display/gun/AdsCurve.java:9–60,63–89 | `src/pack/AdsPreset.h`、`AdsPreset.cpp:9–76` | 窗口、26 easing、camelCase 别名、clamp |
| J/client/resource/pojo/display/gun/AdsPath.java:7–30 | `src/pack/GunPackParser.cpp:475–485`、`AdsPreset.cpp` | 缺轴默认linear/clamp=true；任意无效轴令整组无效 |
| J/client/resource/pojo/display/gun/AdsFov.java:6–24 | `src/pack/AdsPreset.cpp:86–92` | 模型/世界通道独立校验，smooth默认true，无效通道Expo回落 |
| J/client/resource/ClientAssetsManager.java:102,132–134 | `src/pack/GunPackLoader.cpp:282–294` | `assets/<ns>/ads_presets/<path>.json`，JSONC，Listed覆盖规则 |
| J/client/resource/GunDisplayInstance.java:401–407,900–910 | `src/pack/GunPackLoader.cpp:283–294`、`AdsPreset.cpp:92–99` | 缺省/丢失legacy，内联path/FOV整组覆盖、不深合并，对齐Java |
| J/client/event/FirstPersonRenderGunEvent.java:130–142,221–235 | `src/model/Aiming.cpp:88–111`、`src-client/client/render/GunRenderer.cpp:1011–1018` | 平滑位置进度，旋转slerp，XYZ各自插值同一端点 |
| J/client/event/CameraSetupEvent.java:139–167,171–179 | `src/model/Aiming.cpp:112–115`、`src-client/client/render/GunRenderer.cpp:1023–1046` | 作者腰射FOV→枪机瞄FOV，raw进度曲线，独立模型平滑器 |
| J/client/event/CameraSetupEvent.java:99–119 | `src-client/client/gameplay/ClientAim.cpp:88–128` | 复用现有variable=true世界FOV hook，world曲线→ironZoom→独立平滑器 |
| J/client/event/FirstPersonRenderGunEvent.java:443–476 | `GunRenderer.cpp:1018`及现有`FunctionalBones.cpp` | 动画constraint继续使用平滑aim进度，不改约束权重/绝对值规则 |

## 解析、优先级和回落

- `model_fov`、`zoom_model_fov` 缺省/非正都为70，保留有效的>70值（1.2.0不再封顶70）。
  另外 NaN、Infinity、≥180回70是本端安全策略，不声称Java也执行了这些校验。
- `ads_preset` 不写即 `tacz:legacy`。资源丢失每个ID每次registry加载警告一次后回legacy；
  malformed文件由现有`parseAll`警告并跳过。不存在有效legacy资源时使用代码内置值：
  x/y/z/rotation窗口0→1、linear、clamp=false；模型/世界FOV窗口0→1、ease_in_expo、smooth=true。
  不依赖部署目录里的参考树，也不复制参考资源到枪包。
- 预设和display均使用现有宽松JSON解析`parseJsonText`；资源ID可含子目录。
  使用现有 `collect` / `ResourceLookup::Listed`：同一路径最后一个delegate覆盖前者，
  不按包名称重新排序，不因已有namespace隐藏后续资源；坏的最高优先级文件不会复活较低优先级版本。
- 单枪 `ads_path` 整组覆盖；只写x时其它轴取默认linear/clamp=true，**不继承预设各轴**。
  有组但任一轴无效时不重新继承预设，按Java getter回落原始线性位置。
- FOV model/world各自可缺省；无效或缺失通道用Expo/smooth=true。
  内联 `ads_fov` 整组覆盖预设，**不合并model/world通道**，对齐Java `GunDisplayInstance:908–910`。
  单枪只写model时world缺失，**不继承预设world**；调用方按 `CameraSetupEvent:171–179`
  使用 `easeInExpo(rawProgress)`，并按`:117–118`保留世界FOV独立平滑器输出。
  单枪写完整组则两通道均用单枪配置；未写组才使用预设。内联model只写ease不会保留预设model.start。
- `0 <= start < end <= 1`且端点有限，ease必须已知。缺参数使用默认值。
  未知ease、null ease、start>=end等使该曲线无效，而不是把整个display拒绝；
  错误JSON结构/字段类型按现有Gson兼容reader拒绝文件。Java对此类无效曲线不单独警告，本端相同。
- 26曲线为linear、smoothstep以及sine/quad/cubic/quart/quint/expo/circ/back的in/out/in_out。
  camelCase仅接受Java声明的别名。clamp默认true，**限制输入而非输出**；Back仍可回拉/过冲。
  Circ始终限制输入到单位区间；Expo固定起终点；Back常数1.70158/2.70158和in_out的1.525与Java一致。

## 客户端数据流、安全与边界

1. 位置用现有`view.update(rawProgress)`得到的平滑进度。`ads_path.rotation`驱动最短弧刚体旋转，
   XYZ各曲线驱动观察点逆矩阵的对应平移，不改idle/iron端点、动画、ADS时间或constraint。
   保留外层1.5/Rz(π)坐标转换。legacy在0～1保留旧函数操作顺序，实现逐点完全相同；
   对区间外进度按Java legacy `clamp=false`允许过冲，旧端原本会钳制，这是额外动态边界差异。
2. 模型目标为`lerp(model_fov, selectedZoomFov, modelCurve(rawProgress))`。
   当前selectedZoomFov是枪的`zoom_model_fov`；scope variant→普通/内置瞄具viewsFov的选择
   在`GunRenderer.cpp`保留注释接入点，**配件系统未实现**，不能声称scope FOV已支持。
3. 模型与世界FOV均始终更新原有(.5,1.2,.5)二阶平滑器；smooth=false只绕过输出，
   因而再次启用不会使用停止追踪的旧目标。模型最终限制1～179°防奇异，world沿用现有安全范围。
   内部FOV曲线的Back输出不被progressValue提前截断；灵敏度仍用原有同步进度与MDV逻辑，不随本次曲线改动。
4. 模型平滑器首次/间隔>1s/切枪/保留旧枪收枪/选择或焦点重置用**所绘枪的model_fov**初始化，
   不再用native70。GunVisual随已有resource generation失效；aim快照也带generation和reset serial，
   reload后不把旧进度配上新资源。世界平滑器按world/gun/generation/reset serial重置。
5. nativeFov只用于`inverse(nativeProjection)*desiredProjection`和诊断。无效native投影保持单位校正，
   丢弃模型平滑时间戳且不发布无法确认的muzzle FOV。`[ads-projection] targetFov`现在是实际曲线目标，
   不再总打印开镜终点。`muzzleOffsetCache.publish`继续拿实际平滑后模型FOV和实际世界FOV，
   不拿target、native或已校正伪坐标再补偿一次。
6. 枪、手臂、枪焰、弹壳复用既有公共projectionCorrection；未改`FunctionalBones.cpp`、深度模式、材质、
   depth func/bias或near/far。局部重基仍满足`P * bone * T(origin) * (p-origin) = P * bone * p`，
   模型空间half间距修复与投影无关；depth0只改P00/P11，同一点clip z/w不变。
   像素覆盖和实际GPU浮点仍需实机回归。

## legacy 数值证明与不可混淆的变化

`tests/AdsPresetTests.cpp`保留0.4.36位置参考实现（不调用新函数），对非平凡旋转/平移的
idle/iron在11个点比较所有16矩阵元素，绝对容差1e-5；同时断言实际最大差为0。
无预设、显式legacy及缺预设回落的资源均解析成相同legacy值。区间外过冲规则如上，不在“完全不变”范围。

以腰射70→机瞄45为例（下面是平滑前目标，不冒充每帧最终FOV）：

| raw p | 0.4.36线性目标 | 1.2.0 legacy Expo目标 | 位置最大差 |
| ---: | ---: | ---: | ---: |
| 0 | 70 | 70 | 0 |
| .1 | 67.5 | 69.951172 | 0 |
| .2 | 65 | 69.902344 | 0 |
| .3 | 62.5 | 69.804688 | 0 |
| .4 | 60 | 69.609375 | 0 |
| .5 | 57.5 | 69.218750 | 0 |
| .6 | 55 | 68.437500 | 0 |
| .7 | 52.5 | 66.875000 | 0 |
| .8 | 50 | 63.750000 | 0 |
| .9 | 47.5 | 57.500000 | 0 |
| 1 | 45 | 45 | 0 |

另以201步进出ADS轨迹，把独立Java Expo目标喂入未改二阶平滑器，与生产`modelAimFov`逐步比较≤1e-5；
并确认旧线性目标平滑轨迹确实不同。**不能同时要求FOV全程与0.4.36相同和对齐Java1.2.0 legacy**。
1.1.8旧包在Java1.2.0同样走legacy，故本次有意改变旧包过渡节奏，不按包版本猜分支。
需要恢复旧节奏时，可由包作者显式配置linear模型/世界FOV；本任务未改任何枪包。

native70下旧默认54把腰射仍70，投影校正单位矩阵；新PKM腰射60相对70的线性尺寸为
`tan(35°)/tan(30°)=1.212795032`（+21.28%，指距屏幕中心而非绝对像素坐标）。
新增生产投影测试遍历native30/70/110、aspect1/16:9/21:9、author60/62.5/70、depth0/1/2，
确认作者FOV独立、宽高比和默认depth0 clip z/w保留。

## 官方包影响统计（按gun index解析display，不按display文件数）

| 项目 | 1.1.8（54枪） | 1.2.0（70枪） |
| --- | --- | --- |
| model_fov原值 | 缺54 | 60×67、62.5×1、缺2 |
| 生效腰射值 | 70×54 | 60×67、62.5×1、70×2 |
| native70时稳定腰射变化 | 0/54 | 68/70 |
| ads_preset原值 | 缺54 | renew×67、缺3 |
| 生效预设 | legacy×54 | renew×67、legacy×3 |

62.5为M1897；缺model_fov的是HK MP7A1/HM50B。M320/RPG7/Minigun在该参考包是**缺省legacy**，
不是显式写了`tacz:legacy`；加载测试另外覆盖显式ID。三者仍显式model_fov=60，因此腰射也变大。

| zoom_model_fov（默认70后） | 1.1.8 | 1.2.0 |
| ---: | ---: | ---: |
| 25 | 2 | 2 |
| 30 | 0 | 1 |
| 33 | 2 | 2 |
| 35 | 2 | 5 |
| 36 | 0 | 3 |
| 38 | 0 | 3 |
| 40 | 0 | 12 |
| 42 | 0 | 1 |
| 45 | 7 | 25 |
| 48 | 3 | 8 |
| 50 | 4 | 3 |
| 55 | 6 | 1 |
| 60 | 4 | 4 |
| 70 | 24（均缺省） | 0 |

生产loader测试读取两官方包并校验model/preset分布；`scripts/diagnose-gundist.py`只读统计交叉核对zoom分布。
第三方用户安装目录未授权读取，未报告其精确model_fov分布；旧包缺字段按70/legacy处理，
native不等于70时会主动纠正到70，这也是预期兼容变化。

## easing 验证与离线验收

`scripts/ads-java-fixture.py`只读提取Java AdsCurve的**原switch代码**，仅替换Mth.clamp依赖和Expo helper引用，
在Java17执行生成`tests/fixtures/AdsJavaValues.h`。26×7个输入为-.25、0、.25、.5、.75、1、1.25，
clamp=false；C++与这些真实Java输出比较绝对差<2e-6，另逐曲线测clamp=true边界、camelCase、Back输出过冲。
因此不是把同一C++公式复制到测试自证。重跑命令：

```powershell
python scripts/ads-java-fixture.py --reference-root _reference --output tests/fixtures/AdsJavaValues.h
xmake build -y tacz-tests
.\build\windows\x64\release\tacz-tests.exe
```

构建/最终测试与SHA256记录见制品目录的`evidence/`、`SHA256SUMS`。
server先行构建、client构建均成功；最终制品另按client→server顺序分别复制，最终配置恢复client。
最终测试为 **573用例 / 13,611,857断言全部通过**（基线560 / 13,610,262，新增13用例/1,595断言）。
所有既有half gap/重基/模型回归测试继续执行，不减少基线。
离线测试不能证明引擎实帧缓存时序、截图对齐、切枪/收枪/焦点实机手感或最终GPU后端正确性。

## 用户实机验收清单（本任务未执行）

- [ ] PKM、同一1.2.0资源/无配件/标准弹鼓，双方窗口和宽高比一致；固定角度例如
  `/tp @s ~ ~ ~ 0 0`，等待所有切入/开火/换弹/惯性收敛，保存未裁切腰射截图，对比枪体大小和位置。
- [ ] 世界FOV设置30与110分别取同角度截图：枪体腰射尺寸保持一致，世界背景变化。
  `[ads-projection]`记native实读值，不假设永远70；PKM稳定腰射targetFov/modelFov应为60。
- [ ] renew PKM/AK-12与legacy M320/RPG7/Minigun的腰射→开镜→腰射手感；
  旧1.1.8 AK47也测，注意新legacy Expo目标节奏不同是预期；ADS到位后准星/瞄准轴仍对齐。
- [ ] 切枪、快速换回、收枪保留旧枪、菜单/失焦再进、停顿>1秒、资源reload，
  确认不会闪回native70、旧镜倍率或上一把枪的作者FOV。
- [ ] 枪口火焰、弹壳、双臂和袖口跟随同一投影；枪焰仍在枪口，world FOV放大时不二次错位。
- [ ] AK-12枪侧、PKM弹鼓、HK416D细间距面继续检查0.4.36 z-fighting修复，普通/deferred/RTX各自验证。
- [ ] 另测M1897（62.5）、MP7A1/HM50B（默认70），兼顾腰射与机瞄终点。
- [ ] 如需日志，用已有 `/tacz rdebug freeze 0`、`/tacz rdebug depth 0`、`/tacz rdebug 6 0`
  触发revision；不使用depth1/2掩盖尺寸或闪烁。结束保持freeze0/depth0，未开启mesh诊断无需改mesh。

## 合并影响面与未完成项

- `src/pack/GunDisplay.h` FOV附近新增typed字段；`GunPackParser.h/.cpp`新增预设解析和FOV读取；
  `GunPackLoader.cpp`原display加载循环前后新增预设收集与解析优先级。
- `src/model/Aiming.h/.cpp`保留旧API，新增path重载和modelAimFov；新增`src/pack/AdsPreset.h/.cpp`。
- `src-client/client/gameplay/ClientAim.h/.cpp`快照、已有世界FOV hook和frame重置/发布；
  `src-client/client/render/GunRenderer.cpp`GunVisual、visualFor、FOV初始化/目标/日志及muzzle发布安全门。
  不触碰PlayerArms、FunctionalBones、局部重基、shell/muzzle模型空间算法或server源码。
- 版本文件：xmake/tooth、BP/RP manifest全部module/dependency版本、README版本句、ItemTooltipTests；
  文档：CHANGELOG、ROADMAP、新本文；测试/工具：AdsPresetTests、Java数值fixture及生成器。
- 世界FOV曲线**已接入**现有iron_zoom hook；配件scope variant/内置镜viewsFov选择、mount offset、
  idleScopeHeightAdjust、改装界面不在本轮范围。GPU/截图/后端及完整实帧生命周期仍待用户实测。
- 原muzzle offset的“改z保持xy”与Java1.2“改xy保持z”未重做；解析NDC等价但深度/遮挡不保证相同，
  本轮只确保发布实际FOV，不宣称世界曳光弹消费链已补齐。
