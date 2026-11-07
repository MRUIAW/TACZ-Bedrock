# 第一人称持枪“更远”只读诊断

## 结论（先看这里）

1. **已定位一个确定的兼容缺口，也是 PKM 对比的首要根因：没有应用 1.2.0 的腰射 `model_fov`。证据强。** Java PKM 的模型投影是腰射 **60°** → 机瞄 **45°**；我们没有解析 `model_fov`，腰射直接使用原生手部 pass 投影。hi2 历史日志实读的常态值是 **70°**，不是用户设置的世界 FOV 110°。相同视空间点/相同宽高比下，60° 相比 70° 的离中心距离、线性尺寸为 **1.212795 倍（+21.28%）**。这会把右下方机匣/弹鼓推向屏外，而接近中心的枪口只移动较少像素，方向与用户描述一致；不需要先把枪物理移近相机。
2. **未发现 PKM 静态腰射 placement 的第二个确定错误。** 两边均由 `idle_view` 静态逆变换定位，模型 pixel÷16，并有相同的 `T(0,1.5,0) / Rz(180°)` 坐标转换。PKM display 的 `transform.scale` **只有第三人称、掉落、展示框**，没有 `first_person` 缩放/偏移；不能把其中 0.6 或 1.2 用到腰射。
3. **renew/legacy 不是稳定腰射位置/FOV 差异的原因。** 原始及平滑进度都稳定为 0、无瞄具高度调整/改装界面时，两种 preset 的全部路径/FOV 曲线端点均为 0：位置同为 idle，FOV 同为 `model_fov`。它们影响过渡过程；我们目前没实现这些 preset，是独立的 ADS 动态差异。
4. **“Bedrock 手部 FOV 永远固定 70°”尚不能下此结论。** 只读扫描 hi2 全部 15 个 `.log/.log.gz`，12 个文件有 83 条 `[ads-projection]`，**82 条 70.000，1 条 23.333**（ADS 途中，原因未定位）。未找到可把每条样本可靠标为“设置110/设置30”的受控配对。现有证据充分支持常态独立手部投影为70，而不是世界110；仍需用户对设置30/110各取一次日志。不能把 `camera.mFov=0` 当投影 FOV，也不能把那条23.333隐藏掉。
5. **方案仅建议、未实施：解析并传递 `model_fov`，把目标起点从 nativeFov 改为 display.modelFov，腰射也用现有投影校正。** nativeFov继续用于构造校正、诊断，不充当作者模型FOV。原生70的假设下默认1.2.0包 **68/70** 把腰射受影响（67把60°，M1897为62.5°）；旧1.1.8包 **0/54** 把稳定腰射变化。保留0.4.36的局部重基/half精度修复，不改几何、深度状态或新加hook。

**未完成/不能据此宣称：** 没有像素级对齐、没有修改后实机验证；截图俯仰不同，动画时刻/附件/实际包覆盖未核实。日志中的70°常态值不是PKM截图同帧的测量。原生异常23.333的产生点、各后端最终GPU投影、110/30受控样本、第三方包字段分布仍未核实。

## 范围、基线与复跑

- Bedrock只读基线 `dev@8ea92de`；Java参考 `_reference/TACZ-1.1.8@b482eff8c94a733ac8d0910193fca3893954027c`、`TACZ-1.2.0@618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`。下述Java行号指后者，不是任意网上同名版本。
- Java路径缩写 **J/** = `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`；默认包 **P/** = `_reference/TACZ-1.2.0/src/main/resources/assets/tacz/custom/tacz_default_gun/`；**S/** = `_reference/SimpleBedrockModel-2.6.2/src/main/java/com/github/mcmodderanchor/simplebedrockmodel/v1/`。
- 新增 `scripts/diagnose-gundist.py`：标准库、只读JSONC/指定日志目录，不执行Lua、不访问其它游戏目录、不写包。stdout输出派生统计/数值，不提交官方资源或完整日志。工作树默认没有 `_reference`，应显式指向主树只读参考。

```powershell
python scripts/diagnose-gundist.py --reference-root F:/MyProject/Minecraft/TaCZ-Bedrock/_reference
# 可选：只读 hi2 历史日志（包括 gzip，不解压回原目录）
python scripts/diagnose-gundist.py --reference-root F:/MyProject/Minecraft/TaCZ-Bedrock/_reference --logs-dir F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/logs
```

本任务只增加文档、离线脚本及ROADMAP链接；未改渲染代码/版本、未部署/启停游戏或BDS、未push、未碰hi3或存档，也未修改主树。

## Java：投影与第一人称调用链

### 模型FOV不是玩家世界FOV

1. `GameRenderer.renderItemInHand` 使用 `getProjectionMatrix(getFov(camera, partialTick, false))`；世界pass使用配置FOV的分支。**FOV的改变点是Forge的 `ViewportEvent.ComputeFov`，不是TACZ替换 `getProjectionMatrix`。** Forge 1.20.1 `patches/minecraft/net/minecraft/client/renderer/GameRenderer.java.patch` 的原文件 `@@ -772`：`getFov` 的 `return d0` 被替换为 `ForgeHooksClient.getFieldOfView(..., pUseFOVSetting)`；`src/main/java/net/minecraftforge/client/ForgeHooksClient.java` 的同名方法构造/发布 `ComputeFov` 并返回 `event.getFOV()`。外部证据链接见文末；本地参考不含完整Mojang GameRenderer，故不伪造其文件行号。
2. **J/client/event/CameraSetupEvent.java:122–168**：`usedConfiguredFov()==true`直接返回；手部事件读取当前保留枪，139–142取得 `GunDisplayInstance.getModelFov`，147–162按variant瞄具→普通/内置瞄具→枪的 `zoom_model_fov` 选择ADS端点；163–167计算 `lerp(fovProgress, modelFov, modifiedFov)`，按通道 `smooth` 决定是否使用二阶平滑器。58–59的世界/模型平滑器互相独立。
3. **J/client/resource/pojo/display/gun/GunDisplay.java:24–38**：`model_fov` 和 `zoom_model_fov` 默认均70；**J/client/resource/GunDisplayInstance.java:439–450**：≤0回落70。PKM **P/assets/tacz/display/guns/pkm_display.json:30–32**：`iron_zoom=1.33 / model_fov=60 / zoom_model_fov=45`。
4. **J/client/event/CameraSetupEvent.java:99–119**只处理世界事件，以玩家原世界FOV和zoom计算世界放大；171–179从原始aiming进度取FOV曲线，缺通道时回落 `easeInExpo`。renew的模型曲线是窗口0.2→1上的ease_in_out_cubic，再走默认smooth；不是位置平滑进度直接线性插值。
5. **J/mixin/client/GameRendererMixin.java:104–112**只记录 `getFov` 的 `pUseFOVSetting`，用于区分世界/手部bob事件，**不是将model_fov注入投影的mixin**。**J/mixin/client/ItemInHandRendererMixin.java:37–40**发布BeforeRenderHandEvent，调用模型相机动画；同样不是FOV写入点。

**源码回答110→30：** 有效PKM display、稳定腰射/相同相机姿态和窗口下，TACZ手部事件将目标固定为60°，不读取玩家配置FOV，所以Java的枪体和同pass枪焰位置/大小不会仅因世界110→30改变；背景会变。平滑尚未收敛、其它mod再改FOV、镜头额外zoom/光影pass等需另论。世界弹道/粒子的投影补偿会随世界FOV改变，不等于改变枪体placement。

### 谁替换原版手部渲染

- **J/client/renderer/item/AnimateGeoItemRenderer.java:47–48**实现SBM的 `IFPGeoItemRenderer`；**S/client/handler/FirstPersonRenderHandler.java:347–407**在Forge `RenderHandEvent` 中选择renderer，398–406调用 `renderFirstPerson`，407取消原版手部事件。Forge 1.20.1 `ItemInHandRenderer.java.patch` 的原文件 `@@ -313` 在调用单物品 `renderArmWithItem` 前插入可取消事件，因此不能再套一份原版 `translate(±.56,-.52,-.72)`。
- 容易读错：**J/client/event/FirstPersonRenderEvent.java:23**的 `@SubscribeEvent` 已注释，这个旧TACZ handler不是1.2.0活动入口；不能用它代替SBM的证据。
- **J/client/renderer/item/GunItemRendererWrapper.java:154–168**应用camera骨旋转（按zoom缩放）；173–219先更新动画，再撤销原版手部转视延滞（199–212还向root写入有限幅度的惯性），然后 `T(0,1.5,0)*Rz(180°)`，调用定位和constraint；253–260绘枪并缓存枪口。没有 `display.transform.scale` 的第一人称乘法。

### placement、idle_view、iron_view与缩放

**J/client/event/FirstPersonRenderGunEvent.java:130–142**：位置用AIMING_DYNAMICS平滑后的进度；153–252选择idle/iron（或瞄具视图、改装视图）并插值；264–285沿定位骨路径反序执行 `Rx(-x)*Ry(-y)*Rz(-z)*T(-pivot/16)`，root的Y额外补1.5；定位嵌于 `T(0,1.5,0)*Iview*T(0,-1.5,0)`。此处用rest定位骨，不将骨动画/缩放作为相机逆矩阵。443–476的动画约束权重为aimingProgress，稳定腰射权重0。

模型坐标转换见 **J/client/model/bedrock/BedrockModel.java:279–340**：root pivot=(x,24-y,z)，child pivot=(x-px,py-y,z-pz)，cube按相对pivot且Y反号转换，绘制单位pixel÷16。不要把1.5方块的坐标原点转换解释成“枪离眼睛1.5米”。

PKM **P/assets/tacz/geo_models/gun/pkm_geo.json:11105–11116**：`views` pivot=(0,0,0)，`iron_view`=(0,10.475,17.375)，`idle_view`=(4,11.5,21)，这些路径无rest旋转。稳定腰射静态逆矩阵 `Iidle=T(-.25,.71875,-1.3125)`；外层转换后的placement为 `T(.25,.78125,-1.3125)*Rz(π)`。在完全rest、无动态时，源几何绝对点(x,y,z)映为视空间 **((4-x)/16,(y-11.5)/16,(z-21)/16)**。机瞄使用iron端点，placement为 `T(0,.8453125,-1.0859375)*Rz(π)`。这两个端点均非display中独立的first_person偏移。

PKM display **15–21** 的scale为thirdperson=.6、ground=.6、fixed=1.2；**J/client/resource/pojo/TransformScale.java:8–17**也只声明这三种。**GunItemRendererWrapper.java:324–327,366**在非第一人称分支才调用 `GunItemTransforms.apply`。所以第一人称不读取这段scale恰与Java一致，而不是漏乘了1.2。

### 1.1.8 → 1.2.0的相关变化

已实读 `git diff b482eff8 618c927f --` 用户指定的五个文件，不用版本号猜变化：

| 文件 | 与本问题有关的差异 |
| --- | --- |
| GunDisplay / GunDisplayInstance | 新增model_fov（默认70及≤0回落）、ads_preset/path/fov；zoom旧的>70回70改为≤0回70。preset缺省/丢失回legacy，单枪整组优先（Instance:398–407,900–912） |
| CameraSetupEvent | 腰射起点由事件原FOV改为display.modelFov；新增模型/世界FOV曲线和smooth开关、variant视野；旧版FOV目标直接用raw progress，1.2.0 fallback/preset会再经过曲线 |
| FirstPersonRenderGunEvent | 新增分轴ads_path、瞄具/转接座mount offset、idleScopeHeightAdjust；无配件稳定腰射idle逆定位和基础1.5/Rz转换未变 |
| GunItemRendererWrapper | 第一人称基础位移/翻转/视图定位未变；新增粒子窗口/光照等。枪口缓存从“改z”改为“改xy保持z”；非第一人称定位/scale提取到GunItemTransforms，不是第一人称缩放变化 |

PKM是1.2.0新加的display/geometry（这两路径在b482eff8不存在），所以不能声称做过“同一PKM资源在1.1.8与1.2.0的placement差分”。

### renew / legacy 的腰射端点

**P/assets/tacz/ads_presets/renew.json:16–49**：x=out_cubic(0→1)、y=smoothstep(0→.85)、z=in_out_cubic(.2→1)、rotation=out_sine(0→1)；modelFov=in_out_cubic(.2→1)、worldFov=in_out_cubic(0→1)。**legacy.json:2–10**：定位linear(0→1,clamp=false)，模型/世界FOV=in_expo(0→1,smooth=true)。**J/.../AdsCurve.java:19–60**是具体计算，PKM display第2行引用renew。

稳定p=0时二者x/y/z/rotation/model/world都为0；**FirstPersonRenderGunEvent.java:221–235**得到相同idle矩阵，**CameraSetupEvent.java:165**得到同一modelFov。稳定p=1时终点也相同。差异仅过渡轨迹/速度及clamp越界处理，不会把腰射永久移远。刚退出ADS或切枪时，平滑器仍有历史状态，不能把“原始progress刚到0”误作“平滑也已稳定0”。瞄具idleScopeHeightAdjust（247–248）确能影响装镜腰射高度，但这是配件数据，不是preset替换idle端点。

## Bedrock：当前完整公共变换链

1. **src-client/client/render/GunRenderer.cpp:1174–1196**在 `ItemInHandRenderer::renderFirstPerson`入口替换原生手和物品；`previousProjection`未参与modelFov计算。**938,1011**的nativeProjection来自当前 **ScreenContext.camera.projectionMatrixStack->top()._m**，不是世界FOV设置、也不是camera.mFov。
2. **465–495**直接读display主模型，用 `positioningInverse`预计算idle/iron。**src/model/GeoModel.cpp:202–210,258–289**负责同Java的pivot坐标转换、骨动画/缩放与rest定位逆变换；没有对枪几何整体额外乘display.scale。display原JSON仍存于 `GunDisplay.raw`，不是用于第一人称缩放。**src/pack/GunPackParser.cpp:483–493,538 / GunDisplay.h:44–64**只将zoomModelFov解析为typed字段，没有modelFov/preset字段。
3. **GunRenderer.cpp:872–884**先取转视惯性，生成effectivePose及residual；selectedBase为已验证的pre-turn手矩阵，否则取当前world栈顶。**src-client/client/render/HandTurnCapture.cpp:14–42**按world/client/player/camera/stack/top/depth校验且仅消费一次；**GunRenderer.cpp:1199–1222**阻止手部bob并捕获这个基准。**src/model/ViewTurnInertia.cpp:47–67**：residual=`Rx(a)Ry(b)Rx(-a)Ry(-b)`，root惯性另写effectivePose。静止收敛时二者分别为单位矩阵/零，不构成固定离屏距离。
4. **1002–1007**从同world/gun的aim快照取得raw progress和viewProgress，`placement=firstPersonAimTransform(idle,iron,viewProgress)`再`applyConstraint`。**src/model/Aiming.cpp:72–86**是四元数slerp+位移mix和同Java的两段1.5/Rz转换；**FunctionalBones.cpp:86–110,125–137**为constraint；weight=0立即不改placement。
5. **1008–1027**按camera shake开关应用camera骨旋转H，然后 `modelView=H*residual*placement`；`baseModelFov=projectionFov(nativeProjection)`，目前目标=`lerp(baseModelFov, aiming.zoomModelFov, rawProgress)`，经模型二阶平滑器；**不是1.2.0的renew曲线**。**ClientAim.cpp:296–308**位置另走viewDynamics并发布ironZoom/zoomModelFov；**86–114**世界getFov hook只修改variable=true的世界分支。
6. **Aiming.cpp:88–99 / FunctionalBones.cpp:59–72**：`F=2*atan(1/P[1][1])`，`withModelFov`仅重设P00/P11；校正 `Q=inverse(Pnative)*Pdesired`。depth0且稳定腰射fov=native时Q为单位（浮点误差除外）；depth1/2则还改深度项，不是单位。
7. **GunRenderer.cpp:1096–1115**公共绘制栈为 **selectedBase*Q*H*residual*placement**，刚体组再乘 `boneWorld*T(origin)`，顶点上传p-origin；path0为已烘焙骨动画顶点。屏幕链为 `Pnative*V*selectedBase*Q*H*C*placement*bone*point`；V和selectedBase在通常相机旋转pass中相消，不能无条件跨任意父矩阵交换Q。日志已有basis一致证据，但GPU最终状态仍须实机。
8. **1034–1038**用未校正modelView的muzzle骨和实际fov/worldFov发布Offset；**1131–1136**弹壳、枪焰使用同Q，手臂继承同公共栈。不能只放大枪而漏掉手/焰/壳。

### nativeFov 实际日志与“固定”证据边界

只读目录：`F:/Games/Minecraft/LeviLauncher/versions/1.26.60.05-LeviLamina-hi2/logs`。gzip行号指解压文本；不写回、不读取游戏options或存档。

| 日志 | `[ads-projection]`条数 | nativeFov | nativeP22 / nativeP32（样本） |
| --- | ---: | --- | --- |
| 2026-11-06.2.log.gz | 9 | 8×70；1×23.333（1844行） | -1.00006521 / -.0500016324 |
| 2026-11-06.3.log.gz / .4.log.gz / .5.log.gz | 2 / 14 / 4 | 全70 | -1.00013018 / -.0500032566 |
| 2026-11-07.2.log.gz | 30 | 全70 | 前段-1.00013018 / -.0500032566，后段-1.00006521 / -.0500016324 |
| 2026-11-07.3.log.gz / .4.log.gz | 7 / 2 | 全70 | -1.00009775 / -.0500024408 |
| 2026-11-07.5.log / .6.log / .7.log | 1 / 10 / 1 | 全70 | -1.00009775 / -.0500024408 |
| 2026-11-07.log.gz / latest.log | 2 / 1 | 全70 | 前者-1.00013018 / -.0500032566；后者-1.00009775 / -.0500024408 |

最近的直接证据是 **latest.log:294–308（2026-11-07 19:49:26.048）**：当时是**taurus943**，非PKM；firstPerson=true，viewProgress=0，native/target/modelFov均70。302行P11≈1.428，对应cot(35°)=1.428148；299行camera.mFov=0、306行cameraNear/Far=0，说明这些Camera元数据不可替代实际矩阵。P22/P32符合D3D型近面约.05的透视深度项；P22变化反映深度范围变化，不证明视场变化。

异常 **2026-11-06.2.log.gz:1844**：native=23.333、target=45、model=39.420、viewProgress=.9131、depth0、freeze=false；1845行世界 `[ads-fov] base=119.34 target=104.22 variable=true`。这证明不能宣布原生投影在所有状态恒定；没有证据把它直接归因为用户设置30、光影、望远镜、别的mod或坏矩阵。常态70与用户“世界110调30枪不动”相容，但历史日志没有设置变更标记；**受控110/30独立性测试仍欠缺**。

现有docs搜索没有找到一条可充当“Bedrock手部pass永远固定70”的引擎契约。`docs/ADS-CAMERA-0.3.15.md:49,72`与`CAMERA-RENDER-0.3.16.md:359–362,470–481`主要记录ADS投影与freeze/depth实验、不是110/30实测。此次没有反编译原生投影生成函数，也不增加hook。

## 数值估算：为什么后半部差异大、枪口接近

假设相同模型/动画/placement/窗口宽高比a、对称透视、视空间点(x,y,z)，朝前z<0：

```text
x_ndc(F) = x / (-z * a * tan(F/2))
y_ndc(F) = y / (-z * tan(F/2))
Java60 / BedrockX = tan(X/2) / tan(30°)
pixel = (W*(1+x_ndc)/2, H*(1-y_ndc)/2)
```

注意倍数指**相对画面中心**的距离及线性尺寸，不是整个屏幕绝对坐标乘1.21，也不证明模型实际深度改变。若X=65/70/75/90/110，则比值分别约 **1.1034 / 1.2128 / 1.3290 / 1.7321 / 2.4736**；X>60才符合“我们的更小/收得更早”，X=70与现有日志及轻度差异一致。凭当前非受控截图不能反推唯一X，尤其不能把世界110代入手部X。

脚本用**实际PKM rest资源**、无动画/惯性/配件、a=16:9推导以下点（不是截图面标定；cube从0计数）：

| 点 | 视空间方块(x,y,z) | native70 NDC(x,y) | Java60 NDC(x,y) |
| --- | --- | --- | --- |
| 标准弹鼓box cube18中心 | (.25,-.525391,-1.195313) | (.168017,-.627732) | (.203771,-.761310) |
| 同cube右下近角（源origin.x,origin.y,origin.z+size.z） | (.515625,-.570313,-1.03125) | (.401667,-.789809) | (.487139,-.957877) |
| muzzle_flash rest pivot | (.25,-.253906,-3.03125) | (.066254,-.119626) | (.080353,-.145082) |

1080p等高假设下，弹鼓角向下约**90.76px**，枪口只向下**13.75px**；1920等宽时向右约82.05px与13.53px。更靠后/更下的点容易越过NDC y=-1；但表中这个rest角在60°仍未越界，不宣称它就是用户截图的屏外弹鼓角。脚本另含明确虚构的receiver/drum/muzzle点，展示边界从y=-.87886变为-1.06588的可能性。二者都只是解析估算，真实idle动画/附加弹匣会改坐标。

## 对齐方案（仅设计，不改实现）

### 最小静态对齐

1. GunDisplay增加typed `modelFov=70`，parser读取model_fov，匹配Java≤0回70；另对NaN/Inf/≥180提供明确无效处理和诊断，避免奇异矩阵（这部分是健壮性约束，不谎称Java也完整拒绝了它们）。不硬编码全枪60，不按包文件名猜版本。
2. 从当前实际display把modelFov传入GunVisual或一致aim/render快照，覆盖同枪资源reload/缓存代际、收枪保留旧枪、换枪、首次draw、长帧间隔reset。`nativeFov`只用于构造 `inverse(Pnative)*Pdesired` 与日志；当前的 `baseModelFov` **语义应改为作者腰射modelFov**，最好将native与display变量分名，避免又混用。
3. 最小阶段 `desired=lerp(display.modelFov, selectedZoomModelFov, rawProgress)`，平滑初值/reset也用display起点；稳定腰射直接得到PKM60并调用既有modelProjectionTransform。这能修静态端点，**不能声称ADS全过程已对齐1.2.0**。非匹配aim/put-away仍应保持所绘旧枪的腰射FOV，不回原生70。
4. 完整动态对齐再实现preset解析/优先级/无效回退：位置的分轴曲线作用于平滑viewProgress，model/world FOV曲线作用于raw progress，各自smooth；PKM renew模型为 `.2→1 ease_in_out_cubic`。配件variant/内置镜viewsFov选择、mount offset/idleScopeHeightAdjust须随配件系统接上，不能把world ironZoom当model FOV。建议与静态修复分清验收范围。

### 默认包影响面（按index解析display，不把display文件数量当枪数）

| 包 | model_fov原值 | 缺省后的腰射值 | 原生70下腰射变化 |
| --- | --- | --- | ---: |
| 1.1.8，54把 | 缺54 | 70×54 | 0/54 |
| 1.2.0，70把 | 60×67、62.5×1、缺2 | 60×67、62.5×1、70×2 | 68/70 |

62.5是 `tacz:m1897`；缺省70是 `tacz:hk_mp7a1 / tacz:hm50b`。M320/RPG7/Minigun虽走legacy，仍显式model_fov=60，也会受影响；**不能把67把renew数当68把腰射变化数**。60组放大21.28%，62.5组约15.4%；稳定ADS终点未变，若只改腰射起点则中途轨迹和平滑响应会变。

| zoom_model_fov | 1.1.8（缺省70后） | 1.2.0 |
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
| 70 | 24（全为缺字段） | 0 |

两包统计没有非正/高于70的异常值；默认值及旧Java的>70上限规则在这些样本中不改变分布。缺model_fov的旧/第三方包按Java1.2.0默认70：若native恰70，稳定腰射不变；若native受额外镜头影响不为70，新方案会主动固定到作者/默认70，这也是行为变化，需测。

第三方线索仅用 `docs/GUNS-0.3.19.md:6,13–19`：历史总325（含旧默认54），第三方271=35+164+14+58，涉及Cyber Armorer、ClassicRCCRP、TWX、MS-Mobius。该文没有model_fov分布，本任务**没有读取其用户安装目录**，因此不报第三方精确受影响数，也不保证这些旧包都没写自定义model_fov。后续可在获授权的资源副本上只读审计，不能直接套67/70比例。

### 枪焰、弹壳、曳光弹、精度修复的联动

- **枪焰/弹壳/双臂：** GunRenderer:1131–1136与797、弹壳draw使用同一projectionCorrection；改腰射FOV必须同步经过这一公共链，不要再给效果乘一次tan或物理scale。第一人称枪焰quad和壳的屏幕尺寸会一起变大，这是对齐而非副作用bug；renew粒子渲染本身的兼容性仍是独立工作。
- **枪口Offset：** GunRenderer:1036–1038必须继续publish **实际平滑后的模型FOV** 和实际世界FOV。`src/model/MuzzleFlash.h:76–99`当前保持xy、将z乘 `tan(item/2)/tan(world/2)`，是旧Java的补偿方式；J/GunItemRendererWrapper:283–304的1.2.0改为xy乘反比、保持z。二者纯透视NDC投影等价，但物理深度、遮挡、插值/粒子大小并不相同。不要将投影Q后的伪model坐标再传入Offset而重复补偿。当前全树搜索只有publish/accessor和测试，没有实际曳光弹消费端，不能声称已完成世界曳光弹视觉对齐；后续消费端应单独适配Java1.2.0的保z方案。
- **0.4.36不是改near/far的修复。** `docs/ZFIGHT-FIX-0.4.36.md:7,17–35`是骨局部 `p'=p-origin / bone'=bone*T(origin)` 加精度域拆分。前乘任意共同投影仍有 `P*bone*T(origin)*(p-origin)=P*bone*p`，局部half恢复间距不依赖FOV，故修复成立、不能撤回。depth0改FOV只改P00/P11，clip z/w不变，不改变同一点的解析深度映射。像素覆盖、导数、采样/PSO及最终浮点误差仍可能改变可见闪烁，必须继续AK-12/PKM/HK416D验证。
- **保留depthMode：** FunctionalBones:62–68中depth1/2是历史诊断；新FOV应复用同函数而不是重建另一套near/far。默认depth0不清共享深度、不加bias、不改几何、无新增hook；不以depth1/2掩盖持枪尺寸差异。

## 离线能证明什么，实机需要什么

本次脚本已运行成功：两包按index统计54/70；实际PKM无rest旋转路径断言通过；synthetic断言 `P70*Q=P60`（误差<1e-12）、clip z/w不变、相对中心tan比、旧z与新xy枪口补偿的NDC等价。它用Python double复刻简化数学，**不是生产C++ parser/平滑器/GPU回归**，也不证明骨动画、材质、后端或原生pass被正确消费。现有生产数学测试可复用 `tests/AimingTests.cpp:85–92 / FunctionalBonesTests.cpp:165–168 / GeoModelTests.cpp:126`；本任务没有执行或改这些测试。未为纯文档任务构建/运行游戏或BDS。

后续实现应添加生产单测：缺省/≤0 modelFov解析、各FOV/宽高比/depth0/1/2投影等式，腰射/ADS端点与preset各曲线、换枪/reload/put-away/长间隔reset、不同nativeFov仍收敛到同一作者FOV；骨重基half间距与公共投影串联、枪/手/焰/壳使用同Q、Offset只补偿一次。Synthetic可证明代数/数据流，不能替代下列用户实机验收。

### 请用户提供（不用先改枪位置）

1. 两边同一 **1.2.0默认包PKM、同样标准弹鼓/无配件、右手、站立、稳定腰射**；等切入/开镜/开火/换弹动作完全结束。保存原图，不裁切缩放；同分辨率/窗口宽高比、相同HUD状态，记普通/deferred/RTX与Java是否有光影/OptiFine/Oculus等镜头mod。提供包版本/覆盖顺序/必要文件hash，不要求上传官方资源。
2. 在用户自选测试位置，双方用固定角度例如 `/tp @s ~ ~ ~ 0 0`（yaw0/pitch0），不要用不同俯仰截图做像素标定；此命令只是建议由用户在可用测试世界操作，本任务未执行或读取存档。静止等惯性收敛，标出机匣后端、弹鼓下缘、枪口三个点。
3. **当前未修版**分别设世界FOV110、30，每次回到同角度/窗口、等待稳定并截图，明确每组时间。集成单人可用已有 `/tacz rdebug freeze 0`、`/tacz rdebug depth 0`，然后 `/tacz rdebug 6 0`触发新revision日志；若本来就是默认材质，这仅重申默认并打印。保存邻近的 `[ads-projection]`、Proj/View/World、Gun transform、Gun model与`[gun-render]`；普通FOV快照不需要mesh1的重型诊断。命令实现 `src-server/server/ServerProbe.cpp:189–223`；是集成client共享调试开关，**远端BDS执行不等于切换客户端诊断**。
4. 再各取一张稳定机瞄ADS，需含 `[ads] / [ads-fov] / [ads-projection]`，确认最终model接近45、而不是把viewProgress≈.9当完全稳定。若出现native=23.333，再给该时刻前后日志和手持物/原生放大操作/后端信息，先记录，勿猜原因。
5. 修改方案后重复同组；应看到腰射display/modelFov=60、native仍实测、Q非单位；旧包54把腰射不应普遍放大。至少回归PKM、AK-12、M1897、MP7A1/HM50B（70默认）、一把旧包AK47，并测ADS进退/切枪/收枪、开火焰/弹壳/双臂和袖口，以及0.4.36的细间距面。

诊断结束恢复 `/tacz rdebug freeze 0`、`/tacz rdebug depth 0`；仅在启用过时恢复 `mesh 0`，保持默认 `path 1 / rdebug 6 0`。本次没有实际执行这些命令。

## 外部Forge证据（只读，不复制资源入提交）

- [Forge 1.20.1 GameRenderer补丁](https://github.com/MinecraftForge/MinecraftForge/blob/1.20.1/patches/minecraft/net/minecraft/client/renderer/GameRenderer.java.patch)：`@@ -772`的getFov返回路径。
- [Forge 1.20.1 ForgeHooksClient](https://github.com/MinecraftForge/MinecraftForge/blob/1.20.1/src/main/java/net/minecraftforge/client/ForgeHooksClient.java)：getFieldOfView / renderSpecificFirstPersonHand。
- [Forge 1.20.1 ItemInHandRenderer补丁](https://github.com/MinecraftForge/MinecraftForge/blob/1.20.1/patches/minecraft/net/minecraft/client/renderer/ItemInHandRenderer.java.patch)：`@@ -313`的主/副手渲染事件替换点。
- [1.20.1方法映射](https://mappings.dev/1.20.1/net/minecraft/client/renderer/GameRenderer.html)：getFov、renderItemInHand、getProjectionMatrix签名。网上其它版本的完整GameRenderer不能替代本地1.20.1补丁的版本证据。
