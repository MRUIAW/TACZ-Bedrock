# 0.4.80 第一人称已安装配件模型

## 阶段 1：只读核对与设计（2026-11-14）

结论：复用现有客户端更新、物品库存同步、第一人称绘制入口即可，**不需要新增 hook、RVA、LL 符号或网络包**。阶段 1 已核对以下源码；行号以 6c628d9 为基线，后续实现行号另列。

| 环节 | 源码位置 | 现状 / 设计 |
|---|---|---|
| 模型读取 | src-client/client/render/GunRenderer.cpp:472；src/model/GeoModel.cpp:153 | gun display → geo_models/*.json / textures/*.png（Direct 查找）；复用 parseGeoModel、uploadTexture、uploadMesh |
| 骨骼树 | src/model/GeoModel.cpp:177、202、258 | 两遍解析命名骨骼/父子关系；根 pivot=(x,24-y,z)，子 pivot=(x-px,py-y,z-pz)；partTransform 将 pivot 除以 16 并应用动画 |
| 当前骨骼矩阵 | src/model/RigidGunModel.cpp:132；GunRenderer.cpp:901 | evaluateBoneFrame 按 DFS 算 world[parent]*local；包含被隐藏 locator 的矩阵，并保留 parentVisible |
| 参照 locator | GunRenderer.cpp:650、744、1060；src-client/client/render/CameraBones.cpp | muzzle/shell 已用 frame.world[bone]；配件也按 find(type_pos) 获取并检查父级显隐，不用 locator 自己被人为隐藏的 visible |
| 绘制路径 | GunRenderer.cpp:908、1120、1129 | path 0 动态烘焙/缓存整枪，path 1 静态骨骼分组；均用 Mesh::renderMesh。配件复用同一上传与材质选择，以静态配件网格追加 locator 变换 |
| 普通后端 | src/model/HeldLighting.h:8、17；GunRenderer.cpp:558、1008 | vanilla held entity 材质，使用玩家局部光照 |
| deferred / RTX | HeldLighting.h:19；GunRenderer.cpp:842、584 | moving-block alphatest/blend，沿用同一投影修正、纹理 cutout、双面/诊断选项；三后端画面仍需实机验证 |
| 物品读取 | src/nbt/GunItem.cpp:83、106；src-client/client/animation/GunAnimation.cpp:132、154 | readGun 不包含配件，但动画已读取 SelectedItem.mUserData 并 clone 全部 NBT；可从这个快照提取配件，不能从 GunItemState 推断 |
| NBT 路径 | src/gun/AttachmentRules.h:44；GunAnimation.cpp:119 | Attachment<TYPE> → tag → AttachmentId；另校验完整栈 Count/id，空栈或未知资源回退为空；不新增同步 |
| 缓存与失效 | GunAnimation.cpp:241、304、394；GunRenderer.cpp:280、858 | 在已有客户端更新阶段比较六个槽位的值，改变时才解析/解析资源信息并发布 ID；沿用 session 切换和资源 generation，put-away 保留旧枪快照；渲染帧不遍历 NBT |
| GPU 缓存 | GunRenderer.cpp:233、265、280 | 配件单独按 ID 缓存 GunVisual，复用 world/pipeline/texture owner/pack generation 的清理；加载失败只记一次并不显示，不画紫黑替代模型 |

### Java 矩阵约定

| Java 参考（_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/） | Bedrock 对照 |
|---|---|
| client/model/BedrockGunModel.java:323-328 累乘 scope_pos 全路径 | gun.frame.world[scope_pos]（含动画） |
| client/model/functional/AttachmentRender.java:60 translate(0,-1.5,0) | locator 后乘 T(0,-1.5,0)，抵消独立配件 GeoModel 根节点的 24/16 原点 |
| AttachmentRender.java:92-102 配件模型自身根/子骨骼 | 配件 parseGeoModel 后烘焙自身 rest 树，不加枪的 idle/iron 定位 |
| 枪与配件共用父 PoseStack | base * projectionCorrection * modelView * locatorWorld * T(0,-1.5,0) * attachmentRest |

### 显隐与接口

GunRenderState 增加六槽已安装标志及 muzzle show_muzzle、scope show_mount；渲染快照另存六个配件 ID。附加字段为默认空值，空配件执行原有 gunVisibility 分支，且不进入配件 GPU 加载或绘制，确保无配件时保持 0.4.78 外观。保留旧有无配件 scope_pos 处理，避免引入默认模型差异。

| 条件 | 规则（Java BedrockGunModel.java:173-223、297-303） |
|---|---|
| 无配件 | 原有所有骨骼显隐与矩阵完全不变；mag_standard 显示 |
| 安装 muzzle/stock/grip/laser/extended_mag | 隐藏对应 *_default，*_pos 自身不绘制，父级可见时画配件 |
| MUZZLE show_muzzle=true | 保留 muzzle_default；不涉及火焰抑制 |
| SCOPE | scope_pos 上画模型；mount 按 show_mount；折叠/默认机械瞄具按 Java 切换；不做镜头、ADS 视角替换 |
| GRIP 或 LASER | handguard_tactical 显示，handguard_default 隐藏 |
| EXTENDED_MAG | extended_mag_level 0..3 只选择 mag_standard / mag_extended_N；越界回退 0，不改容量或 Lua 弹量计算 |

### 已安装默认包只读核对

实际目录为 assets/tacz/geo_models/attachment，非 models/attachment。display/attachments 共 130 个 JSON，其中 102 个声明 model/texture，102 个 model 均为 tacz:attachment/*（其余允许只有图标/槽位，比如扩容弹匣由枪体骨骼表现）。

| 样例 | model | texture |
|---|---|---|
| scope_acog_ta31 | tacz:attachment/scope_acog_ta31_geo | tacz:attachment/uv/scope_acog_ta31 |
| muzzle_brake_pioneer | tacz:attachment/muzzle_brake_pioneer_geo | tacz:attachment/uv/muzzle_brake_pioneer |
| grip_vertical_military | tacz:attachment/grip_vertical_military_geo | tacz:attachment/uv/grip_vertical_military |

### 本次边界与后续项

仅本地第一人称六槽模型与默认骨骼、弹匣模型显隐；不做模板/放大镜头、scope_view/views/fov、ADS 视角替换、variant、slot adapter、虚拟 OEM、LOD、激光束、第三人称/掉落物/他人手持、消音器火焰抑制、属性求值、容量/退弹。缺文件/坏模型/坏贴图静默不显示并一次性告警，不用缺失材质。

阶段 1 为源码核对与安装包统计，尚未执行游戏。客户端 NBT 到达顺序、三后端实际图像、矩阵最终方向必须在后续用户实机步骤确认。

## 阶段 2：实现说明

| 文件 / 接口 | 实现 |
|---|---|
| src/gun/InstalledAttachments.h | 独立完整栈读取；Count 必须为正 byte，id 必须为非空非 air 字符串，AttachmentId 必须合法；六槽严格匹配 allow-list |
| src/pack/AttachmentAssets.cpp | 已安装 ID 校验 index 类型，解析 index.display → display.model / texture；复用 Direct 资源优先级与 GeoModel 解析器；未知/错误槽位不遮掉默认几何 |
| src-client/client/animation/GunAnimation.cpp | 用已有 itemNbt 快照比较六个 CompoundTag 的值，避免只比较会复用的地址；只有内容/资源 generation 改变时才读字段和解析 ID；put-away 保留旧枪配件；快照 ID 改变也增加 revision |
| src/model/AttachmentRenderState.h / GunModelRules.h | 六槽安装标志、show_muzzle/show_mount、机械瞄具/护木/默认配件骨骼、弹匣等级 0..3 显隐；只改渲染输入，不改 context.magExtent、容量或退弹 |
| src-client/client/render/GunRenderer.cpp | 独立 attachmentCache<Id,GunVisual> 随现有资源 scope 清理；path 0 用静态烘焙配件网格，path 1 用相同刚体分组/局部原点网格；沿用普通/deferred/RTX held 材质、PNG 上传、UV/半精度修正、cutout、双面选项与光照 |
| src/model/AttachmentPlacement.h | 实际绘制乘 gun locator 当前 world * T(0,-1.5,0)；不把枪的 idle 定位重复加到配件上 |

实现定位：GunAnimation.cpp:160-182 比较库存 NBT / 更新缓存，:419-428 发布已安装配件；GunAnimation.h:53 快照 ID；InstalledAttachments.h:8 完整栈读取；AttachmentAssets.cpp:5 ID 解析、:15 加载模型/贴图；AttachmentRenderState.h:6 输入组装；GunModelRules.h:53 条件显隐；GunRenderer.cpp:242 配件 GPU 缓存、:294 清理、:832 资产负缓存、:855 绘制、:894 locator 乘矩阵、:1247 主绘制接入。矩阵链中枪体原有骨骼求值见 :995、world 栈基准见 :1216；这些行为均在旧 FirstPersonGunHook 内执行。最终小修后的准确行号可用对应函数名定位。

配件绘制发生在枪体之后、shell/muzzle/手臂之前，所以不会继承 muzzle fullbright 常量。Java 的配件固定 entityCutout，故即使枪体启用透明 blend，配件也走现有 held alphatest；其余后端路由及纹理策略和枪体一致。当前枪体绘制并未单独实现 `_illuminated` 的额外全亮 pass，配件沿用这一实际路径，没有新增发光处理；RTX 是否呈现高亮只能实机确认。

scope 的物理 scope_body、普通骨骼与 ocular_ring 保留；scope_view、ocular 镜片、division 分划和 laser_beam 的功能几何不绘制（包括子树），避免未实现模板时出现远距离分划平面。默认包共有 147 个配件模型（含 lod），全部是标准 JSON；51 个 scope_view、44 个 scope_body、25 个 ocular_ring，根节点并不统一为 root。ACOG 的 scope_body 根 pivot=[0,8,0]、ocular/分划为单独根；枪口 pioneer 根=[0,0,-0.25]，military 握把根=[-0.75,-0.25,0.25]。因此完整保留各模型自己的根 pivot，而不是强制归零。

### 无配件回归底线

六槽默认全空；不满足 any_of 时不调用 drawAttachments、也不创建配件 GPU 缓存。GunModelRules 的新增规则只在存在已识别安装配件时进入，原有规则和顺序保留（包括无配件 scope_pos 旧行为）。离线测试固定 0.4.78 所有功能骨骼的空槽显隐，并比较同一骨骼树 bake/rigid 物理几何。**逐像素一致是实机验收要求；离线显隐和源码分支核对不能冒充 GPU 像素对比。**

## 用户实机验收（待执行）

1. 使用 0.4.80 客户端与服务器、匹配的 BP/RP 和默认枪包。在普通后端进入世界，执行 `/tacz give gun tacz:ak47`，选中枪；与 0.4.78 空槽画面在相同位置/动画帧/光照对比。
2. `/tacz give attachment tacz:scope_acog_ta31`，把瞄具放到背包空格，执行 `/tacz attach <格>`（按现有命令的背包格编号）；保持枪在手，确认模型上出现 ACOG、导轨与机械瞄具按骨骼切换。这里只验收实体外形，镜内放大/视角不在本版。
3. `/tacz give attachment tacz:muzzle_brake_pioneer`、`/tacz give attachment tacz:grip_vertical_military`，分别 `/tacz attach <格>`；确认枪口和握把出现在正确位置，动画、换弹、开火及转头时跟随枪的骨骼。若枪规则不支持某配件，用提示列出的支持枪型再测。
4. `/tacz detach scope`、`/tacz detach muzzle`、`/tacz detach grip`（类型使用现有命令允许的名字），确认外接配件消失且默认骨骼恢复；重复同 ID 两把枪切换，排除共享缓存串配件。
5. 给支持扩容的枪安装 level 1 / 2 / 3 的 EXTENDED_MAG，观察 mag_standard / mag_extended_N 切换，卸下恢复 standard；弹容量应保持原值。
6. 换枪、切普通物品、切回、退出重进世界后确认配件保留；收枪期间旧枪不得套上新槽的配件。测试安装/卸载后立即重复相同枪的持握动画。
7. 普通、deferred（灵动视效）、RTX 三后端分别重复；检查缺面、错误缩放、方向、贴图、透明边缘和光照。用相同姿态的 `[gun-perf]` 日志对比无配件/装满后 CPU mean/max 与 draw calls；首次上传不计稳态性能。并检查 `[attachment-unavailable]` 是否只告警一次。

### 不确定性

- 客户端从 getSelectedItem().mUserData 读取的路径、服务器库存包携带完整 CompoundTag，均已按本项目源码核对；尚未通过实机库存到达顺序验证。
- `T(0,-1.5,0)` 与 Java 原点对消有离线矩阵测试；没有在游戏中确认所有枪包作者的 locator 旋转/缩放和屏幕位置。
- 三后端共享现有材质/光照/投影路径是代码保证；实际 RenderDragon GPU 行为、RTX 材质接受情况、发光外观、逐像素空槽回归及性能感受均未实机验证。
- 离线 fixture PNG 只验证资源存在/传递；PNG 解码失败的 GPU 路径复用现有 stbi 上传并缓存失败，不用假 PNG 作为贴图正确性的证据。
