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
