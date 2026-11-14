# ACOG 镜片 V1/V2（0.4.85）

日期：2026-11-14。基线 dev / 0aba0fe；分支 feat-scope-window。遵循 [设计文档](SCOPE-LENS-DESIGN-0.4.84.md) 第 1、2.2、3.3(a3)、3.4、4 节。本文的“源码确定/离线通过”不等于游戏 GPU 验收；未启动或部署游戏，普通/deferred/RTX 的最终画面均待用户实机。

## 实现计划与提交

| 阶段 | 结果 | 提交 |
| --- | --- | --- |
| 第一操作建立隔离 worktree，写计划并立即提交 | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-window`；`git worktree list` 已核对；主树未改动 | b0c286f |
| CPU 齐次投影差/交与表驱动测试 | 实际分割跨窗三角形，插值 UV/法线，处理近裁面、w≤0、退化、空窗/全覆盖 | 49f341b |
| V1/V2 渲染接入与定位 | ACOG ring→body−O→ocular−W→gun−W；scope_pos+scope_view 对中 | 56fcd7d |
| 真模型验证和缓存 | AK47+ACOG p=0/.25/.5/1 离线相交检查；远离窗口组缓存；资源/安装变化失效 | 32f91b6 |
| 版本元数据 | 指定字符串升至 0.4.85，LL 26.60.7 断言不动；CHANGELOG/ROADMAP | f6f2bca |
| 复核修正 | 保持原 FOV reset 行为、异常时恢复矩阵栈、视角变化与 mixed-w 测试、冻结模型沿用捕获投影 | b646500、93fe8c7、23be245 |
| 最终复核、构建与交接 | 全量 902/902、两端符号 0/0、packet 25/0/0；最终提交见 `git log` | `feat: scope lens V1/V2 CPU window for ACOG (0.4.85)` |

## 算法与窗口公式

| 项目 | 源码确定的实现 | 文件:行号 |
| --- | --- | --- |
| 启用范围 | 仅安装槽 0 的 `tacz:scope_acog_ta31`、有效 scope_pos、祖先可见、ocular/scope_body/scope_view 齐全时启用。其他 ID 仍用原 attachmentVisibility 和原烘焙/rigid 路径 | src-client/client/render/GunRenderer.cpp:853、1124 |
| 物理 ocular0 | ACOG 专用可见性恢复 ocular0，按 scope_body 子树处理；frustum_1/2、octagon12、bone7、red_illuminated 原几何均保留，投影跨镜口才切分，镜外片段保留。未改骨骼名、未删除整树 | src/model/ScopeWindow.cpp:214、224；tests/ScopeWindowTests.cpp:139 |
| O 轮廓 | 原 ocular 的 8 个旋转共面 quad 逐一投影，以多凸多边形的并集表示；不取圆或包围盒代替。连续做各凸窗的差运算得到对并集的差，重叠区不会重复恢复 | src/model/ScopeWindow.cpp:133、161；GunRenderer.cpp:926 |
| 真实投影链 | `nativeProjection * nativeView * selectedHandBase * gunTransform * attachmentPlacement(animatedScopePos) * attachmentBone`；gunTransform 含原有模型 FOV correction、camera 动画、转向残差和 ADS placement | GunRenderer.cpp:926、1361 |
| eye-box | `r=80*clamp(p,0,1)`，modifier=1（Java 默认）；取 ocular **骨骼原点**的当前 view-space x/y，圆心 `(x*16*90,y*16*90,-90)`，90 段，使用实际 correction 搬到 view-space 后的投影；W=O∩eye-box。使用 p，不使用 viewProgress；p=0 空窗 | src/model/ScopeWindow.cpp:141；GunRenderer.cpp:939 |
| V1 黑面 | scope_body 在 O 中不提交；原 ocular 的位置/UV/法线不移到 UI，保留原共面灰黑纹理。ring 不裁窗口，先绘制，继续原深度测试 | GunRenderer.cpp:948 |
| V2 开窗 | scope_body−O；ocular−W（即原 O−W 黑面）；gun−W。同帧露出已有世界，不复制屏幕、不新建相机，不改 0.4.83 的倍率/FOV 逻辑 | GunRenderer.cpp:1364；src-client/client/gameplay/ClientAim.cpp（未改） |
| 半平面分割 | quad→两三角形；先以 double clip 坐标裁 `w≥1e-6, z≥0, z≤w`（Bedrock [0,w] 深度）；屏幕边线 `a*x+b*y+c*w=0` 在齐次空间求交，`t=dA/(dA−dB)` 同时线性插值原 local position、UV、normal。依边输出 outside、继续裁 inside，构成真实多边形差；剩余凸多边形扇形三角化 | src/model/ScopeWindow.cpp:30、47、161 |
| 提交格式 | 每个三角形写成 `[a,b,c,c]` 退化 quad，使用已有 QuadList Tessellator/MCAPI Mesh；原矩阵继续用于 GPU 透视插值。负/越界 UV 在原矩形拓扑上预先做 PackedUV 分割，避免截断 repeat/破坏裁后 UV | GunRenderer.cpp:882；src/model/PackedUV.cpp:57（未改） |
| 对中 | ADS 终点为 attachment scope_view 的 positioningInverse × gun scope_pos 的 positioningInverse，各自处理独立 root 的 24 像素偏移；当前 ACOG display 的 idle_scope_height_adjust 同 Java 以剩余 y-path 进度衰减。移除 ACOG 自动回 iron_view | src/model/ScopeWindow.cpp:228；GunRenderer.cpp:1244；tests/ScopeWindowTests.cpp:153 |

原 ACOG 纹理只读核对：参考 PNG 在 `(0,55)` 为 RGBA `(61,62,64,255)`，UV 为 `[0,55] + [0.5,0.5]`，因此这里“黑面”保留 Java 的原纹理而非强制 RGB=0。未修改参考源、SDK 或用户枪包。

## 缓存、身份与成本

| 项目 | 源码确定 | 待实机 |
| --- | --- | --- |
| 帧内捕获 | ScopeFrame 仅含 CPU polygon、矩阵与计数器，局部变量在 drawGun 返回时销毁；不保存 ScreenContext/客户端/材质裸指针到镜片捕获。日志带 world/client/gun/attachment/packGeneration/frame/backend 身份 | 无跨帧 UI 捕获需要验证；原 GPU 命令生命周期仍由引擎管理 |
| 缓存失效 | 原 RenderResourceKey 管 world/client/GPU 服务/后端，原 pack generation 与 sampler 变化释放资源；换枪和配件安装 ID 变化清 windowMeshes。缓存不保存当前 O/W，不会在下一帧用旧窗口 | 切维度、世界、后端、重载资源实机检查 |
| 远离窗口组 | 每个 group 先投影顶点做保守 bounds 检查；无 w/near crossing 且不与任何窗口 bounds 重叠时直接复用原 local geometry。其余才三角形差；未交窗三角形、交窗片段分两个 buffer，逐属性比较后仅变动 buffer 上传 | 半精度顶点打包可能导致极窄缝，需要观察 |
| path0/1 | ACOG 两者共用同一组 CPU 窗口实现，路径 0 跳过原整枪动态 bake/upload；路径 1 保留原 rigid 缓存初始化。其他配件仍依所选 path。path1 不能再宣称镜片零动态顶点上传，已有误导性的 noAnimatedVertexUpload 日志在 ACOG 时禁用 | path0/path1 截图、后坐/换弹/转向一致性 |
| 上传次数 | group 最多两个非空 buffer；仅属性/双面状态变化时重传，空输出不上传。p=0 枪体空窗并仍在近裁面内的组可复用，静止同帧矩阵/窗口重复也复用。初次资源建立仍有纹理和普通 rigid 缓存初始化成本 | `[scope-window]` 每秒记录当前帧 triangles/affectedTriangles/outputTriangles/uploads/reusedBuffers，uploads 为本帧 CPU 提交次数，不是 GPU 帧时 |
| 复杂度 | ACOG 限定 8 个 ocular 多边形、90 段 eye-box；组 bounds 每帧 O(V)，交窗片段按边数裁剪。没有每帧重读模型/PNG/包，也没有第二次世界渲染 | CPU/GPU FPS、RTX AS 更新/阴影成本未测，不提供帧时承诺 |

离线 AK47+ACOG 几何计数如下。受测矩阵是无相机动画的模型空间参考投影，模型 FOV 固定 30°、宽高比 16:9、near=.05；不可冒充实机计数或 GPU 上传次数。p=.25/.5 时该参考姿态的 eye-box 尚未碰到偏轴 ocular，因此 W 为空，这符合公式，不把早期过渡强行居中开窗。

| p | O / W 多边形数 | body 受影响 / 输出三角形 | 黑面输出 | 枪输入 / 受影响 / 输出三角形 |
| --- | --- | --- | --- | --- |
| 0 | 8 / 0 | 286 / 1459 | 16 | 4024 / 0 / 4024 |
| .25 | 8 / 0 | 398 / 1487 | 16 | 4024 / 0 / 4024 |
| .5 | 8 / 0 | 446 / 1538 | 16 | 4024 / 0 / 4024 |
| 1 | 8 / 8 | 573 / 1330 | 0 | 4024 / 118 / 3948 |

“受影响”还包含近裁面裁剪/退化剔除，日志字段 affectedTriangles 不应全部解读为窗口交叉。输出统计忽略退化 quad 的重复末顶点；GPU 顶点上传仍为每输出三角形四顶点（双面再乘二）。

## 三后端与 Java 差距

| 后端 | 源码确定 | 验证状态与风险 |
| --- | --- | --- |
| 普通（lighting=0） | 沿用 held entity cutout/枪体原 blend resolver，不写共享材质状态；CPU 几何在提交前已移除窗口 | 编译/链接可验证；平整黑面、ring、偏轴、后坐、换弹的最终画面待实机 |
| deferred（lighting=2） | 同一 CPU 窗口算法，沿用 moving-block cutout/blend；不走新 native pass | 待实机：TAA 边缘、曝光、深度/模型 correction、动态缓冲是否同帧；不能仅凭构建承诺无花屏 |
| RTX（lighting=1） | 同一 CPU 窗口算法，沿用已有 moving-block 材质；不使用 raster stencil 或新 AS API | 待实机：AS 更新、阴影、DLSS/去噪与边缘；CPU 已不提交窗内几何，但光追提交的最终解释未验证；不能宣称 RTX 视觉通过 |

| 与 Java 的差距/限制 | 当前处理与边界 |
| --- | --- |
| 原生 stencil 与 ring 深度 | CPU O 没有完整模拟 Java “ring 深度先写→ocular 模板深度测试”产生的逐像素遮挡。ring 自身保留且先绘制，ADS 近同轴作为最小验收范围；大偏轴/穿镜、复杂前景遮挡可能过裁镜身。未把所有 ring 投影简单相减（会把环背后的世界误当有效镜片边界）。需用户偏轴截图决定后续精确 depth-aware mask；不将此标为像素等价 |
| alpha/采样 | ACOG 原面小 UV 区 opaque；O 由几何并集，未逐 texel 重建 GPU alpha/filter coverage；边缘过滤可能与 Java 有像素差。其它模型不套用此近似 |
| 动画、特殊 pose | 使用同一帧 gun BoneFrame 和 native 矩阵，附件沿现有静态 frame。极少见空名 animation channel 原 path0 可 bake，但 ACOG 窗口按 rigid group，匿名 helper 的该类动画尚未专门支持；默认 ACOG/AK47 参考测试不覆盖任意包 |
| freezePose 诊断 | eye-box correction 从捕获的 gunTransform × inverse(modelView) 恢复，避免冻结模型与当前 FOV 参数混用；camera/native projection 仍继续变化，冻结不等于冻结整个场景。正式实机验收先关闭 freezePose |
| mount/variant | 现有移植没有 variant mount offset 解析和切档路径；当前实现只组合已有 attachmentPlacement 与首个 scope_view。默认 ACOG 无额外 mount offset；其它枪与覆盖包待验，不扩展成所有 scope 支持 |
| 其它配件/效果/手臂 | 保留旧附件、弹壳/枪焰、手臂绘制顺序；仅主枪体去 W。后续手臂/特效若实际覆盖窗口，本阶段没有按 Java delegate stencil 做通用排除 |
| 分划与实验效果 | 不画 division/division2/illuminated，不做暗角、染色、畸变、色差、夜视、热成像；Java 默认实验镜片效果未完整移植 |
| hook/符号/网络 | 新增 hook=0，新增网络包=0，新增 native API=0。没有发现 V1/V2 必须新增 hook 的点，无需提供新 hook 声明；未写 RVA/修饰名、未调用 MCNAPI、未改 SDK |

## 用户实机步骤（未执行）

| 步骤 | 操作/观察 | 通过条件 |
| --- | --- | --- |
| 准备 | `/tacz give gun tacz:ak47`；`/tacz give attachment tacz:scope_acog_ta31`；主手持 AK47，附件放快捷栏，运行 `/tacz attach <格>`（沿用现有命令格编号） | ACOG 安装成功、倍率仍为既有 2.5 默认档 |
| V1 hip | 不按 ADS，查看目镜面；轻微偏轴、慢转视角；对照相同姿态 Java 图 | 平整暗黑面，frustum/octagon12/bone7/red 内腔不在镜内透出，ocular_ring 完整；镜外本来应见的几何仍见 |
| V2 进出 | 对准远处标靶与镜外地标，慢进/退出 ADS，记录 p≈0/.25/.5/1 视频/截图 | 世界原倍率连续；硬 eye-box 从零打开，窗口露当前帧放大世界；无残留黑面或枪体穿窗；ADS 终点同轴 |
| 动作 | 连射后坐、移动、换弹、收枪、快速转视角、camera 动画 | 窗口随当前矩阵移动，无延迟旧窗、无内腔泄漏；换弹手臂/效果若遮窗单独记录 |
| path | 集成客户端用 `/tacz rdebug freeze 0`，分别 `/tacz rdebug path 0` 和 `/tacz rdebug path 1`，同姿态截图与 `[scope-window]` 日志（现有命令：src-server/server/ServerProbe.cpp:231、262） | 两路径形状/对中一致；记录每帧 affectedTriangles、uploads、reusedBuffers；不是只看 FPS |
| 三后端 | 普通/deferred/RTX 分别进入上述步骤；切后端后再测；对照 Java 同分辨率、FOV、姿态截图 | 不崩、不严重花屏，ring 与窗边无明显裂缝；RTX 特别观察阴影与帧时；分别记结果 |
| 回归 | 无瞄具；拆 ACOG 后机瞄；红点 sight_552/sight_t1；其它普通 scope、组合镜、热镜 | 非 ACOG 与 0.4.83 画面一致；红点不被黑面封住；未额外画分划 |
| 生命周期 | 换枪、拆装、资源重载、切维度/世界、切后端、死亡/第三人称、HideHud、分辨率变化 | 不出现前一枪/前一世界的窗口；无 GPU 资源崩溃或明显跨帧残影 |

## 构建、测试与交付证据

构建使用 merge-build 的 `.xmake` 与 symbol_missing.exe 的只读副本；worktree `_reference` junction 指向主树只读参考目录。脚本 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-window-full.ps1` 从 merge-full42.ps1 复制并更换 w/out/log，顺序 client→tests→packet→server→恢复 client→stage；启动前检查 xmake/tacz-tests。只 stage 至 Temp/opencode，未部署/启停游戏/BDS、push、合并 dev 或操作 IDA。

| 检查 | 结果 |
| --- | --- |
| 首轮 client 编译/链接 | 通过，symbol_missing=0、weak=0；仅作早期接入验证 |
| 初期 scope 相关测试 | 17/17，78,646 assertions，通过；后续 group rejection 测试计入最终全量 |
| 最终 client | release x64 编译/链接成功；client→tests→server→恢复 client 配置→stage 全流程退出 0 |
| 最终 tests | **902/902 用例，16,699,930/16,699,930 assertions，0 failed、0 skipped**；基线 885 + 新增 17 |
| 时间戳 | 最后源码 tests/ScopeWindowTests.cpp：`2026-11-14T12:23:05.1484924Z`；测试 EXE：`2026-11-14T12:24:02.2919615Z`，后者更晚；该轮之后仅修改本文 |
| 最终 server | release x64 编译/链接成功；无客户端渲染代码参与服务器执行；共享纯算法正常链接 |
| symbol_missing / weak | client **0 / 0**；server **0 / 0**；分别保存 JSON/TXT 于 artifacts/client 和 artifacts/server |
| packet | `python scripts/check-packet-handlers.py`：**25 packets; 0 missing required receiving handlers; 0 error(s).** |
| client DLL SHA256 | `D16172166CB0B069EC9F579E07F270A86CD4921B78388A70A7D95307F216DE7D` |
| server DLL SHA256 | `34608DA1AC053E7C949038F6BA5B758E98F3B7CF2041E7863307F19F93A028C9` |
| stage | `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-scope-window-artifacts`，包含 client/server DLL/PDB/manifest、packs、测试 EXE、SHA256SUMS、VALIDATION.txt、build.log；未部署 |
| 首轮构建说明 | 首轮 client 与全量 900/900 测试、packet 已通过，但执行期间修改源码导致时间戳关卡退出；该轮不算最终验证。上述最终第二轮涵盖全部源码并通过时间戳检查 |
| 字节检查 | 13 个改动文件均 UTF-8 无 BOM、CRLF；git diff --check 通过；BP/RP modules/dependencies 均 0.4.85；LL 26.60.7 断言及 ROADMAP 阶段状态符号保持 |

改动文件清单（13 个）：

| 类型 | 文件 |
| --- | --- |
| 实现 | src/model/ScopeWindow.h、src/model/ScopeWindow.cpp、src-client/client/render/GunRenderer.cpp |
| 测试 | tests/ScopeWindowTests.cpp（17 个新增用例）、tests/ItemTooltipTests.cpp（版本字符串） |
| 版本 | xmake.lua、tooth.json、packs/behavior_packs/tacz_bp/manifest.json、packs/resource_packs/tacz_rp/manifest.json |
| 文档 | README.md（仅版本句）、CHANGELOG.md、docs/ROADMAP.md、docs/SCOPE-LENS-V1V2-0.4.85.md |

`src/model/AttachmentPlacement.h` 保持不变，以 ACOG 专用访问函数修复 ocular0；ClientAim/AttachmentEffects 的 FOV 倍率路径未改。Java 参考、SDK、用户枪包、存档、主树未提交内容均未修改。

未实机的项目均不能由源码推断为通过。特别是用户要求的 deferred/RTX 不崩/无严重花屏，只能在上述游戏验证完成后确认。
