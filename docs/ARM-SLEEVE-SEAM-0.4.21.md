# 右手肤色细线调查（0.4.21，2026-11-04）

后续用户补充：普通、灵动视效、RTX 下均会出现细线。该反馈支持问题跨三种后端存在，不能仅归因于某一种后端；尚未据此确认具体采样器、袖层面或根因，也不是粒子三后端验收记录。

结论：**尚无足够证据实施不改变袖层语义的局部修复**。已用安装版原始像素及生产顶点复现两种边界串色机制；过滤采入相邻肤色是强候选，未证明就是用户截图的根因。此提交只有调查文档，版本保持 0.4.21，未占用 0.4.22，也不改变曳光弹排期。

从 clean `dev` / `2afe48d87ea81c4fe71ad575dddbcbc67c19287d` 创建分支 `arm-sleeve-seam`，独立 worktree 为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/arm-sleeve-seam`。主树只执行状态/引用核对和创建 worktree，未编辑。用户说 0.4.21 蹲下斜握“看起来没问题”，且已部署；这不等于三后端或重进世界全验收。经典皮肤仍落到 Steve 的绑定问题独立保留，不作为细线原因。

## 输入和证据边界

本调查没有原截图文件，不能声称做过截图裁剪、像素比对或投影拟合。收到的描述：蓝天背景，右下大块手臂肤色，断续细线约从 (135,308) 经 (160,196) 到 (655,55)，主臂上缘约 (212,245) 到 (661,116)。这种与主轮廓分离、带折点的形状**与外扩袖层边界相容**；没有相机、动画时刻、FOV 和截图文件，不能确定具体面或证明该线属于袖层。0.25 外扩只解释可能存在的轮廓间距，本身不是错误。

检查了 `src-client/client/render/PlayerArms.{cpp,h}`、`SkinTextureSource.{cpp,h}`、`GunRenderer.cpp`、`src/model/PlayerArms.{cpp,h}`、`GeoModel.{cpp,h}`、`PackedUV.{cpp,h}`、`HeldLighting.h` 和现有 arm/packing 测试。以下行号均基于上述基线。

## 几何、UV 与 Java 对照

本地只读 Java 来源为 `_reference/TACZ/build/fg_cache/mcp/1.20.1-20230612.114412/joined/6b07c7138bcd6c3ff55ac2d5f611186abcf6abc0/decompile/output.jar`：

- `PlayerModel.java:55–75`：wide/slim 宽 4/3、高 12、深 4；袖层 `CubeDeformation.extend(0.25)`。右袖 UV (40,32)，左袖 (48,48)。
- `ModelPart.java:212–275`：inflate 只改几何边界，六面盒式 UV 由未 inflate 的尺寸生成；`306–313` 的 UV inset 实际为零。逐角比较本端 `GeoModel.cpp:103–116` 的面和四角次序相同。
- `PlayerRenderer.java:177–187`：手臂 `entity_solid`，袖层 `entity_translucent`。`RenderType.java:40–65` 两者使用 texture state `(false,false)`（blur/mipmap），后者明确关闭 cull；这与本端借用材质并非同一 pipeline，不能从 Java 状态推断当前 GPU 状态。

将当前生产 `GeoModel.cpp`、`PlayerArms.cpp`、`PackedUV.cpp` 编入外部 Release 离线程序，直接导出 `playerArmVertices` 和 `packUV16` 结果；另用 Java cube 公式逐角验证。**8 网格 / 48 面 / 864 检查通过**：坐标、UV、法线、编码范围、非零面积、绕序均通过。基础几何与 0.25 袖层坐标都是二进制精确分数，half 位置表示也不会把本地外扩量压没；任意后续矩阵或栅格深度行为仍不由此证明。

右袖 wide 的六面 UV（64 单位）为：

| 几何面 | (u1,v1) 到 (u2,v2) |
| --- | --- |
| +X / east | (48,36) 到 (52,48) |
| -X / west | (40,36) 到 (44,48) |
| -Y / down | (44,32) 到 (48,36) |
| +Y / up | (48,36) 到 (52,32) |
| -Z / north | (44,36) 到 (48,48) |
| +Z / south | (52,36) 到 (56,48) |

slim 由同一公式把 width 改为 3；没有左右镜像或 UV island 错位证据。四个 mesh 各 24 顶点，原生 QuadList 上传和 draw count 均为 24，未发现额外 line primitive、重复袖层或退化三角的 CPU 来源。基础和袖层使用同一个手臂矩阵，CPU 路径还拒绝非有限/奇异矩阵。

## 原始纹理像素

只读安装路径 `F:/Games/Minecraft/LeviLauncher/versions/1.26.51.01-LeviLamina/data/skin_packs/vanilla/`，不读取用户存档或修改贴图。两图均 64×64：

| 文件 | SHA-256 |
| --- | --- |
| steve.png | `d876e0c88f4b3de71040966ed94a614f315b888592b520b993399fd2738418d0` |
| alex.png | `99391ed9dff9581ec88daf23b9b028adc9ac91f52889edcff1c982d0923c0cff` |

重要纠正：袖区不是完全透明。Steve 右袖各侧面在 y=39 保留一行青色，左袖 y=55 一行青色；Alex 对应行是绿色。wide 每侧面 48 像素中 44 个 alpha=0、4 个 alpha=255；slim 3×12 面为 33/3，4×12 面为 44/4。两种皮肤上下盖的所有像素 alpha=0。**不能把这些真实衣服边缘删掉，且它们的颜色不能解释肤色细线。**

肤色相邻区是真实存在的：Steve (44,31)=(155,99,73,255)，而 (44,32) 透明；右袖 -Y 盖 v=32 外侧就是基础右臂的 y=31。右袖 -X 侧的 v=48 外侧 x=40..43 同样为肤色，来自左臂岛顶部，例如 (43,48)=(155,99,73,255)。left/wide 的 u=48 外侧 x=47 也有基础左臂像素。只使用整张 atlas 的 Clamp 无法隔离这些内部边界。

`prepareDefault` 原样解码安装图片后，`makeArmSkinBaseOpaque` 仅强制基础右臂 [40,56)×[16,32) 和基础左臂 [32,48)×[48,64) 的 alpha；这不覆盖任何袖区。原图对应肤色本来已不透明，未发现 fallback 处理额外制造袖层不透明肤色的证据。native 路径不复制/涂改像素；两路径共用完全相同的四个 arm mesh、UV 和材质选择。当前 owner 门禁使 native 未绑定，未拿到 native GPU 图像，不将 fallback 数值当作 native 实测。

## 两种离线复现及其区别

1. **线性过滤 footprint**。取右袖透明盖内 u=45.5，v=32+0.01（64 单位），最近邻 alpha=0；level-zero bilinear 的 Steve RGBA=(83,56,44,125)，Alex=(117,107,94,125)。它们从 y=31 采入肤色，原始 UV 和打包 UV 都会发生。向内 0.25 texel 时 alpha 仍为 64，0.5 texel 才为零。这证明相邻肤色可以在透明外扩盖的边缘形成带状像素，但不证明当前运行时用了 bilinear。
2. **原生 UNORM16 向上取整**。沿已记录的 `ceil(float32(uv*65535))` → uint16 → /65535 路径，v=48/64 编码为 49152，解码到 48.000732433 texel；u=52/64 编码为 53248，解码到 52.000793469 texel（64 图）。极靠最大边的最近邻样本也可能越出源面。用每个袖面透明、面外不透明的 synthetic atlas，覆盖 64/128、left/right、wide/slim 共 **6,144 个严格位于面内的边缘样本**：原始 UV 全透明，打包后 960 个采到不透明外部。这个测试故意将内距设为面参数 1e-6，**不是屏幕像素统计或 960 个实际错误像素**。该机制的边带宽不到 0.002 texel（64/128 图）；不能用它直接解释几十屏幕像素的轮廓间距或宣称所有可见断续细线都来自量化。

原生 UV 编码来自仓库 `UV-PACKING-0.3.22.md` 已有 Windows 二进制证据；本轮生产 `packUV16` 导出与控制一致，没有打开/使用任何 IDA 会话。手臂 UV 都在 [0,1]，故不是枪贴花旧的 repeat 溢出问题；`GunRenderer` 的 repeat 分面和单 mip 调试只在枪的上传边界，手臂独立上传，没有经过那条处理。

普通材质来自 `ItemInHandRenderer::mMatAlphaBlock/mMatBlendBlock`；已记录初始化为 `entity_alphatest/entity_alphablend`，本地 vanilla `entity.material` 继承的 slot0 为 Point。deferred/RTX 借用 moving-block alpha/blend；其源材质 slot0 标 TexelAA、slot1 Bilinear。以上是**材质来源静态证据**，普通路径反而提供了不能无条件认定 bilinear 的理由。RenderDragon 翻译/实际绑定可能不同，不能把源 JSON 当三后端 GPU sampler capture。只读解析当前安装的 MeshFallbackPosUVNormalColor、MeshFallbackPrepass/ForwardPBR、SingleBlock 系列 material.bin，相关 buffer 未给出显式 sampler state；没有从空字段推导默认过滤模式。

深度、cull 和 alpha/采样的区分：CPU 几何有效且外扩不共面，不支持“全臂袖层 z-fighting”或退化线解释；普通 blend 源材质与 Java 的 culling 也有区别。cull/depth 影响哪些面可见，但要使已知透明像素成为肤色仍需要采到非透明数据或另一面/渲染路径。没有该帧 buffer/材质及截图，不能排除透视重叠、背面或其他绘制贡献，也不通过改 cull/depth 假装确认。

## 可复核产物及验证

外部目录 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/arm-sleeve-seam-evidence/` 保存：

- `steve-right-rgba.png` / `steve-right-alpha.png`（以及 alex、left）：真实 atlas 局部的 16 倍最近邻放大。RGBA 图用蓝色棋盘显示透明区；它们不是游戏截图。right 裁剪 x38..57、y30..49，包含袖区外肤色和真实青/绿色袖口。
- `atlas-report.json`：24 个 sleeve face 的逐色/alpha 计数、不透明邻居及 RGBA、打包端点、过滤控制和全部 synthetic 组合统计。
- `production-arm-vertices.json`：直接由当前生产函数导出的 8 个网格；`probe-arm-vertices.cpp`、独立 `xmake.lua` 和 `verify-vertices.py` 为外部可重跑离线工具。
- `compiled-sampler-metadata.json`：安装材质的只读 buffer 元数据；本地 Java 源摘出文件仅供调查，未纳入发行物。
- `analyze-arm-sleeve.py` 为离线像素控制脚本，复用仓库现有标准库 PNG decoder/sampler，不依赖 Pillow、不修改 source。

重跑：在 evidence 目录 `xmake f -a x64 -m release -p windows -y`、`xmake build -y`、`xmake run probe-arm-vertices <evidence>/production-arm-vertices.json`，再 `python verify-vertices.py <worktree>`；像素控制为 `python analyze-arm-sleeve.py <worktree> <installed-vanilla-skin-directory> <evidence>`。独立 Release 程序构建、导出、864 检查及像素控制均实际完成。首次尝试通过目标 compiler driver 编译离线 probe 时未继承 C++20 标志，失败；改为外部独立 xmake target 后通过，没有修改模组构建文件或把失败当验证。

本提交没有生产代码修改，未重新构建/暂存两端模组，也没有新 DLL 可部署；双端 Release/445 测试的 0.4.21 历史结果不冒充本次验证。worktree 最终配置设回 client x64 Release。文档保持 CRLF，`git diff --check` 通过。无新 hook、游戏启动/关闭、部署、push、合 dev、用户存档 zip、hi3 或其他人的 IDA 操作。

## 修复选择及下一步

不能在当前证据下选一个“无行为分歧”的确定修复：

| 选择 | 能处理 | 代价/不足 |
| --- | --- | --- |
| 仅编码精度量级的逐面 inward UV | 极薄的 UNORM 越界 | 不能处理半 texel 的过滤 footprint，仍改变靠边采样；需先确认截图指向的面/边 |
| half-texel 逐面缩 UV | level-zero bilinear 串色 | 改变整面 texel 映射、可能拉伸或损失袖口/自定义皮肤边像素；128 分辨率需不同 inset，也不保证 mip/TexelAA；不能冒充 Java 修复 |
| 手臂专用采样或带逐面 gutter 的自有 atlas | 可隔离 atlas 内部邻区 | 需要已验证的局部 sampler/材质能力，或 native 纹理合法像素来源；当前未证明，不能改共享 sampler 或新增 hook |

因此不删除袖层、不改用户图、不全局关闭过滤、不按枪包特判，也不将 native skin owner 问题捆入修复。下一步先由持有原截图的主代理比对 -Y 盖 v=32、-X 侧 v=48 边与画面折线；若仍不能对应，再取得同姿态、注明 normal/deferred/RTX 的近图及该帧已知材质/实际 sampler 证据。新 hook 若确实需要，必须另行询问，不在本次安装。

用户最小复核：保持当前 0.4.21 和原皮肤，在同一持枪/检视姿态对蓝天拍右手近图；注明后端，站立/蹲下各一张，记录细线是肤色还是青/绿色、是否跟随袖层外轮廓。若本来就在切换后端，再比较同姿态是否只在 deferred/RTX 出现；不要把此步骤当作已有三后端验收。无需换皮肤来绕过绑定问题，也无需先部署调查分支。
