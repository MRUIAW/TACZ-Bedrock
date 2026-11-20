# 提示框样式读取调研（只读，无代码改动）

目标：自绘配件提示框的底色、边框、内边距、文字色、行距、光标偏移，改为读取游戏当前提示框样式，而不是写死常量。
基线 dev `03758ce`（0.4.110）。本文只有调研，没有改源码、版本号、CHANGELOG、ROADMAP，也没有构建或启动游戏。
证据标签：**源码确定**（本仓库源码、本机游戏文件、实机日志原文）、**SDK 声明**（LL 26.60.7 头文件，只说明字段存在，不说明运行时的值）、**设计建议**、**待实机**。
用户的两张对比截图我没有看到，下面的“我们 vs 原生”只依据代码常量和游戏文件。

## 结论摘要

1. 原生提示框的外观**不在 UI JSON 里**。`hover_text` 控件只有渲染器名、最大宽度和层级，没有背景、边框、内边距、文字色、行距、偏移。这些值不在磁盘上的 JSON 中，推断由程序内部决定（没有在二进制里直接确认）。【源码确定（JSON）/ 待实机】
2. 能随资源包变化的只有九宫格贴图。`textures/ui/purpleBorder.png` 与 `purpleBorder.json` 是原版 UI 里最像提示框皮肤的资源，但“原生 `HoverTextRenderer` 用的就是它”还没有证据。【待实机】
3. 不加新 hook 也有三条读取路径：已有 `$render` hook 里读渲染器字段，已有 `Font::$drawCached` hook 里读原生每行的绘制参数，用已使用过的 `packs.load` 和 `context.getTexture/drawImage` 读贴图并画九宫格。这些路径在编译层面都可行，字段的值和含义需要一次实机诊断确认。【SDK 声明 / 待实机】
4. 当前自绘的底色、边框色、边框位置与 `purpleBorder` 贴图的颜色和结构对不上（§3）。内边距和偏移的原生值没有读到，只能实机采样。【源码确定 / 待实机】

## 1. 原版提示框样式在哪里

### 1.1 游戏文件格式【源码确定】

- 客户端 `F:\Games\Minecraft\LeviLauncher\versions\1.26.60.05-LeviLamina-hi2\data\resource_packs\vanilla` 下没有明文 `ui\*.json`，UI JSON 与 UI 贴图都在 `.brarchive` 容器里：
  - `__brarchive\ui.brarchive`（3196250 字节，183 个文件，含 `_global_variables.json`、`ui_common.json`）。
  - `__brarchive\textures\ui.brarchive`（1831 个文件，含 `purpleBorder.json/.png`）。
- 容器格式（我用只读脚本解析验证，输出是可读 JSON/PNG，脚本放在工作树之外）：文件头 16 字节，`u64 magic=0x267052a0b125277d`、`u32 count`、`u32 version=1`；其后 `count` 条 256 字节目录项（`u8 名称长度`、名称，目录项偏移 248 处 `u32 偏移` 与 `u32 大小`）；数据区从 `16+count*256` 开始，偏移相对于数据区起点。
- `data\gui\dist\hbui` 是网页式 UI（html/css/js/atlas），与 `hover_text_renderer` 无关，未发现提示框相关内容。
- 旧版本目录（如 `1.26.10.04 - LeviLamina\data\resource_packs\vanilla\textures\ui`）有明文 PNG/JSON，`purpleBorder.png` 的 SHA256 与 1.26.60 容器内文件及 1.26.40 明文文件相同：`0F75FAFA1E465F5DEE14F26C31D046CC23D0A8A603B58D04E32F71CAD2409E39`。

### 1.2 `hover_text` 控件【源码确定】

`ui\ui_common.json`（容器内，约偏移 85686）：

```json
"hover_text": {"$hover_text_max_width|default": 0, "type": "custom", "renderer": "hover_text_renderer",
  "hover_text_max_width": "$hover_text_max_width", "layer": 5, "allow_clipping": false}
```

各屏幕只覆盖层级和最大宽度，例如 `stonecutter_screen.json` 的 `"hover_text@common.hover_text":{"layer":100,...}`、`crafter_screen_pocket.json` 的 `"layer":29`、`smithing_table_2_screen.json` 的 `"$hover_text_max_width":500`。**全部 183 个 UI JSON 中没有名为 `hover_text_panel` 的键，也没有 `hover_text` 的背景子控件**（唯一含 `hover_text_background` 子串的是 `store_common.json` 里无关的 `ribbon_bar_red_hover_text_background`）。JSON 里能读到的 `HoverTextRenderer` 输入只有 `hover_text_max_width`（游戏主程序字符串里有这个键，偏移 257607935 附近，对应 `mMaxWidth`，`HoverTextRenderer.h:22`）。主程序里扫不到 `hover_text_renderer` 明文，渲染器名如何映射到类这里没有查明，所以“尺寸与颜色写死在程序里”是由“JSON 里没有这些键”推出的，不是在二进制里直接看到的。【源码确定（JSON 无此键）/ 待实机】

### 1.3 JSON 里与提示框外观相关的键（都不属于 `HoverTextRenderer`）【源码确定】

| 位置 | 键与值 | 说明 |
| --- | --- | --- |
| `ui\_global_variables.json` | `"$item_hover_text_color":[1.0,1.0,1.0]` | 被 JSON 标签（`item_text_label`、`pause_screen.json` 的 tooltip 标签）使用，`hover_text` 控件不引用它 |
| `ui\ui_common.json` | `item_panel_image`：`"texture":"textures/ui/purpleBorder"`、`"size":["100%c + 8px","100%c + 8px"]`、`"layer":30` | 触屏/选中物品详情面板，四周各 4px |
| `ui\pause_screen.json` | `icon_button_hover_text`：`"texture":"textures/ui/purpleBorder"`、`"size":["100%cm + 8px","100%cm + 8px"]`、`"offset":[0,2]` | 暂停菜单按钮提示，四周各 4px |
| `ui\gameplay_common.json` | `bundle_tooltip` 的 `background`：`"texture":"textures/ui/purpleBorder"`、`"size":["100%sm + 10px","100%sm + 10px"]` | 收纳袋提示 |
| `textures\ui\purpleBorder.json` | `{"nineslice_size":4,"base_size":[16,16]}` | 九宫格边距 4，贴图 16×16 |

另外 `textures/ui/purpleBorder` 字符串在 `Minecraft.Windows.exe` 里只出现一次（偏移 257348249，位于一串属性名中），这不能证明 `HoverTextRenderer` 使用它。【源码确定（字符串存在）/ 待实机（是否被渲染器使用）】

### 1.4 `purpleBorder.png` 像素（我解码 1.26.10.04 的同哈希明文文件，16×16，ARGB）【源码确定】

- 第 0 行与第 0 列最外圈：`ff1b0c1b`（0.106, 0.047, 0.106），四角各切掉约 2 像素（`00ffffff` 透明）。
- 第 1 行/列：`ff2c0863`（0.173, 0.031, 0.388），这是可见的紫色细线。
- 第 2–3 行/列到中心：`ff1b0c1b`，中心区域整块不透明 `1b0c1b`。
- 因此原生贴图的结构是：1px 深色外圈、1px 紫线、其后为同一深色填充，整体 4px 九宫格边，Alpha 全为 255。贴图本身没有透明度，若游戏对提示框整体加 Alpha，来源不在贴图里。【待实机】

## 2. 运行时不通过 hook、不调 MCNAPI 能读到什么

### 2.1 渲染器字段（已有 `$render` hook 内，`this` 即 `HoverTextRenderer`）

仓库已经在同一函数里读写 `mContent`、`mFormattedContent`、`mBoxDimensions`、`mCursorPosition`（`src-client/client/ui/GunHud.cpp:595,600,607,636`），所以读取 `TypedStorage` 字段的写法已经在用。

| 字段 | SDK 位置 | 可读内容 | 备注 |
| --- | --- | --- | --- |
| `mMaxWidth` (int) | `mc/client/gui/controls/renderers/HoverTextRenderer.h:22` | 来自 JSON 的 `hover_text_max_width` | SDK 声明；0 的含义（不限宽）待实机 |
| `mContent`/`mFormattedContent` (string) | `HoverRenderer.h:20-21` | 原文与排版后文本 | SDK 声明 |
| `mCursorPosition` (vec2) | `HoverRenderer.h:22` | 光标位置 | 已在自绘分支使用 |
| `mOffset` (vec2) | `HoverRenderer.h:23` | 很可能是光标到框的偏移 | SDK 声明；含义与数值待实机，不能假定就是 (12,8) |
| `mBoxDimensions` (vec2) | `HoverRenderer.h:24` | 排版后框尺寸 | 是否含内边距待实机 |
| `mLayer` (`unique_ptr<NinePatchLayer>`) | `HoverRenderer.h:25` | 原生九宫格层 | 可能为空，创建时机待实机 |
| `NinePatchLayer::w/h/desc/texture/excluded/quads` | `mc/client/gui/components/NinePatchLayer.h:47-52` | 最终框宽高、九宫格描述、贴图、9 个已计算的四边形 `x0,x1,y0,y1,u0..v1`（`CachedQuad`，`:24-36`） | `quads[0].x0/y0` 在原生 `draw` 后即框左上角，可与 `mCursorPosition` 相减得偏移 |
| `NinePatchDescription` | `mc/client/gui/components/NinePatchDescription.h:9-22` | `u0..u3,v0..v3`、`w,e,n,s`（四边宽度）、`imgW,imgH` | 能直接给出边框厚度 |
| `texture.mResourceLocationPtr` | `mc/deps/minecraft_renderer/renderer/TexturePtr.h:24-25` | 层所用贴图的资源路径 | 可回答“原生到底用哪张贴图” |

`NinePatchLayer::draw` 是 MCNAPI（`NinePatchLayer.h:64`），不能直接调用，所以不能“让原生层替我们画”。

### 2.2 `Font::$drawCached` hook（已有，`GunHud.cpp:567-583`）

原生每画一行文字，这个 hook 就收到 `x,y,color,shadow,padding,reset,dark`（`GunHud.cpp:567-570`）。在 `tooltipRendering` 内（枪/弹药/原版物品走原生时）记录第一行与第二行的这些参数，即得到：

- 文字颜色（`color`）、是否带阴影（`shadow`，我们自绘分支是 `shadow=false`，`GunHud.cpp:646`）；
- 行距（相邻两行 `y` 差，或 `getWrapHeight()+padding`）；
- 框左上角与第一行文字原点之差即内边距。

实机已有数据：`C:\...\1.26.60.05-LeviLamina-hi2\logs\2026-11-19.log:42667`：`[item-tooltip] native wrapHeight=10 padding=0 (unchanged: background measurement must match text)`，即原生行距为 10 加 0。【源码确定（实机日志）】

### 2.3 资源包读取与贴图绘制

- 读 JSON：`IClientInstance::getResourcePackManager()`（`mc/client/game/IClientInstance.h:403`）加 `packs.load(ResourceLocation, std::string&)`，做法已在 `src-client/client/render/ParticleProbe.cpp:86-94` 使用（`ResourceLocation(Core::PathView(path), ResourceFileSystem::UserPackage)`）。构造函数 `ResourceLocation.h:68` 是 MCAPI，但该文件已经这样用。是否能取到原版包里的 `textures/ui/purpleBorder.json` 待实机，该调用目前只有 TACZ 自己资源包里的粒子文件的使用记录。【SDK 声明 / 待实机】
- 画贴图：`MinecraftUIRenderContext::getTexture(ResourceLocation, bool)`（`mc/client/renderer/screen/MinecraftUIRenderContext.h:177`）与 `drawImage(ClientTexture, pos, size, uv, uvSize, colorCorrected)`（`:163`）都是虚函数，仓库已经通过虚调用使用 `drawImage`（`GunHud.cpp:253`、取 `mClientTexture` 的写法同 `:251`）。因此用 9 次 `drawImage` 画九宫格可以直接用游戏自己的（含资源包替换后的）`purpleBorder`，不必自己解码 PNG。`drawNineslice`（`:172`）需要构造 `NinesliceInfo`（`mc/client/gui/controls/NinesliceInfo.h:17-26`，成员含 `small_vector`），构造方式未核实，不推荐。【设计建议】
- 原生像素无法读：`NinePatchLayer.texture` 持有的只是 `BedrockTextureData` 的 GPU 句柄（`TexturePtr.h:24`），回读像素没有已知的无 hook 路径。需要像素色时，改为依靠 1.1 节的明文文件或自己通过 `packs.load` 取 PNG 字节再用已有 `stbi_load_from_memory`（`GunHud.cpp:232`）解码。【设计建议】

### 2.4 能否直接复用原生框画配件？实机结论

- 现有逻辑：`nativeAttachmentTooltip`（`GunHud.cpp:185`，默认 true）为真时，把 Shift 变体写入 `mContent`、清空 `mFormattedContent` 与 `mBoxDimensions`，再 `origin()`；若 `changed && mFormattedContent->empty()` 则置假并打印 `"[item-tooltip] native renderer did not re-layout swapped text; falling back to self-drawn attachment tooltip"`（`:602-617`）。`/tacztooltip mode 1|0` 切换（`:801-804`）。
- 已记录的实机结果：
  - `docs/ROADMAP.md:180`：“配件原生框未通过实机”。
  - `docs/TOOLTIP-NATIVE-0.4.88.md:20`：“用户实机事实：枪/配件/弹药全部退自绘，diag update=0；这尚不能单独证明 hook 函数体从未进入。”（该条针对已被 revert 的 0.4.84/0.4.88 首轮实现，不是当前代码。）
  - `docs/ROADMAP.md:289`：原生版本“依赖……`HoverTextRenderer::$update` 等 LL 符号……LL 开发者回复前不动”。
  - 本机日志 `1.26.60.05-LeviLamina-hi2\logs\latest.log:280`（2026-11-18 22:30:16）：`[tooltip] hooks update=false calls=0 code=-1 observeOnly=true`，即 `HoverTextRenderer::$update`（`HoverTextRenderer.h:57`，MCNAPI）的 hook 安装失败（`code=-1` 为异常分支，`GunHud.cpp:815-816`）。【源码确定（实机日志）】
- 我在本机现存日志里**没有找到** `native renderer did not re-layout` 或 `[tooltip-diag]` 的行，0.4.82 当时的日志已不在。所以“失败具体表现”的一手证据缺失，只能引用上面的文档结论。
- 原因推断：`HoverRenderer::update` 是纯虚函数（`HoverRenderer.h:31`），排版与更新属于 `$update` 阶段；`$render` 阶段换文本、清缓存后，渲染器未必重新排版。`$update` 又不可 hook。这符合上面的失败表现，但没有被直接证明。【设计建议（推断）】
- 结论：配件提示在没有 `$update` 入口时不能指望原生框重排，自绘仍是当前唯一可行路线。要“像原生”，只能读样式并模仿。

## 3. 我们现在画的 vs 原生

| 项 | 我们（`GunHud.cpp`） | 原生依据 | 判断 |
| --- | --- | --- | --- |
| 底色 | `{.06,.02,.09}`，alpha `.95`（`:639`） | `purpleBorder` 中心 `1b0c1b` = (0.106,0.047,0.106)，贴图 Alpha 255（§1.4） | 偏暗偏紫，且我们的 0.95 Alpha 没有依据。【源码确定】 |
| 边框色 | `{.31,0,1}`，alpha `.55`（`:640`） | 紫线 `2c0863` = (0.173,0.031,0.388)，Alpha 255 | 我们更蓝更亮。按 55% 叠在我们的底色上约为 (0.20,0.01,0.59)，蓝分量比原生高约 0.2。【源码确定（计算）】 |
| 边框位置/厚度 | 1 个 UI 像素，距文字 4（`:641-644`） | 贴图带宽 4：外 1px 深 + 1px 紫 + 内 2px 深 | 视觉线条相近，但位置在整张框的 1px 处而非 4px 处，所以我们看起来“更靠里更粗”。【源码确定】 |
| 内边距 | 5（GunHud，`:639`）；4（RefitScreen，`src/model/RefitScreenModel.h:125`） | 未知。JSON 里同类面板是 4（`"100%c + 8px"`），但不是 `HoverTextRenderer` | 两处自绘本身就不一致。原生值待诊断。【源码确定 / 待实机】 |
| 光标偏移 | (+12,+8)，并夹到 [4, viewport−w−8]（`:637-638`；Refit 为 12/8，`RefitScreenModel.h:125`） | 未知，`mOffset` 可能给出 | 待实机 |
| 文字色/阴影 | 白，无阴影（`:646-649`） | 原生每行色/阴影可在 `Font::$drawCached` hook 取到 | 待实机 |
| 行距 | `font->getWrapHeight()`（`:632`），用 `bitmapFont()` | 原生 `wrapHeight=10 padding=0`（日志） | 我们的字体是否同为 10 待实机 |

另外 `src-client/client/ui/RefitScreen.cpp:583-588` 里另有一份同色常量，边框内移 1px、alpha 分别为 .95 与 .55，两处样式应统一读同一份样式。【源码确定】

## 4. 最小设计

### 4.1 三层取值，逐层降级到现有常量【设计建议】

1. **原生采样**（优先）：在 `PackTooltipPaint` 的原生分支（`GunHud.cpp:657-659`，`origin()` 之后）以及 `PackTooltipFont` 记录，缓存一份 `NativeTooltipSample`：框尺寸（`mBoxDimensions`）、`mOffset`、`mMaxWidth`、`mLayer` 的 `w/h`、`desc`（`w,e,n,s`、`imgW/H`）、贴图路径、第一行 `x/y/color/shadow`、行距，以及框左上角（`quads[0].x0/y0`）。样本与 `worldToken` 绑定。只拷贝数值和路径字符串，不保存任何指针。
2. **资源包 JSON**（第二）：纯头文件 `src/model/TooltipStyle.h`，只做解析与合并，便于离线测试，不依赖 SDK：
   - `textures/ui/purpleBorder.json`：`nineslice_size`（缺省 4）、`base_size`（缺省 [16,16]）。
   - 贴图路径：原生采样的 `mResourceLocationPtr`，缺省 `textures/ui/purpleBorder`。
   - `ui/_global_variables.json`：`"$item_hover_text_color"`（缺省 [1,1,1]）。此值不是 `HoverTextRenderer` 的数据，只作文字色缺省的参考。
   - 不解析 `item_panel_image` 等的 `"100%c + 8px"`，那是别的控件。
3. **现有常量**（兜底）：当前 `{.06,.02,.09,.95}`、`{.31,0,1,.55}`、内边距、(12,8)。任何一层缺键、解析失败、值非有限数、尺寸异常都退到下一层；全部失败时行为与现状一致。

合并后的结构建议：`{fill, frame, paddingX, paddingY, offset, textColor, shadow, lineHeight, nineslice{size,baseW,baseH}, texturePath, source}`，`source` 用于日志指明每一项来自采样、JSON 还是常量。

### 4.2 绘制

- 有贴图时：`context.getTexture(ResourceLocation(texturePath), false)` 取游戏已加载的贴图，按 `nineslice_size/base_size` 用 9 次 `drawImage` 画框（四角、四边、中心），随后 `flushImages`。资源包替换 `purpleBorder` 时会自动跟随。
- 无贴图或失败：退回纯色 `fillRectangle`，颜色取自 `purpleBorder` 的两种像素色（深色 `1b0c1b`、线色 `2c0863`，来自本文 §1.4，可作为常量或在能解码 PNG 时读取），边框厚度 1px、位置在九宫格的第 2 像素，使外观接近原生；再不行用现有常量。
- 文字：颜色/阴影/行距取采样值，缺省白色无阴影、`getWrapHeight()`。

### 4.3 读不到的与近似方法

- 九宫格像素：回读 GPU 贴图没有已知无 hook 路径（§2.3）。改用“直接让游戏用该贴图画”，不需要像素；纯色退路使用 §1.4 的两种颜色。
- 原生框整体 Alpha 与混合模式：不在 JSON 和贴图里。用 `owner.mAlpha`（已用，`GunHud.cpp:619`）作为整体 Alpha，是否与原生一致待实机。
- 原生内边距与偏移的“数值”：只能靠采样得到，没有采样前用常量。

### 4.4 确定性分级

| 项 | 等级 |
| --- | --- |
| 原生外观不在 UI JSON；只有 `purpleBorder` 贴图/元数据可随资源包变化 | 源码确定 |
| 上述字段在 SDK 中存在且可读 | SDK 声明 |
| 无需新 hook 与 MCNAPI 即可采样与绘制（只用已有 `$render`、`Font::$drawCached` hook 和虚函数） | 源码确定（编译层面）/ 待实机（取值） |
| `mLayer` 在原生渲染后非空，且 `quads`/`desc` 含有效值 | 待实机 |
| `mOffset` 即光标偏移；`mBoxDimensions` 含/不含内边距 | 待实机 |
| 原生 `HoverTextRenderer` 实际使用 `textures/ui/purpleBorder` | 待实机 |
| `packs.load` 能取到原版包内 `purpleBorder.json`；`getTexture("textures/ui/purpleBorder")` 可返回有效句柄 | 待实机 |
| 配件走原生框 | 当前不可行（见 §2.4） |

### 4.5 需要的实机诊断（本次未实现，不加 hook）

复用 `/tacztooltip diag`（`GunHud.cpp:787-796`）的限额与窗口，新增只在窗口内输出、每个物品种类最多 2 行的日志，前缀 `[tooltip-style]`。条件：在背包悬停一把枪、一个弹药、一个原版物品（如钻石），各一次，另在改装界面悬停一个配件。必须记录：

1. `owner.mName`、`mMaxWidth`、`mCursorPosition`、`mOffset`、`mBoxDimensions`、`mContent` 与 `mFormattedContent` 的字节数和行数；
2. `mLayer` 是否为空；非空时 `w`、`h`、`desc.u0..u3,v0..v3,w,e,n,s,imgW,imgH`、`excluded`、`quads[0..8]` 的 `x0,x1,y0,y1,u0,u1,v0,v1`、贴图 `mResourceLocationPtr` 的路径、`mClientTexture` 是否为空；
3. `Font::$drawCached` 前两次的 `str` 长度与前 16 字节、`x`、`y`、`color`（RGBA）、`shadow`、`padding`、`getWrapHeight()`，并附 `context.getLineLength` 对同一行的测量宽度；
4. 视口 `clientUIScreenSize` 与 GUI 缩放（用于把像素换成 UI 单位）；
5. `packs.load` 读 `textures/ui/purpleBorder.json`（`UserPackage` 与其他文件系统各试一次）的返回值与内容；`context.getTexture` 对 `textures/ui/purpleBorder` 返回的纹理是否有效、尺寸。

用这些数据可算出：内边距 = (框宽 − 文本宽)/2 等，偏移 = `quads[0].x0/y0 − mCursorPosition`，并回答第 4.4 节所有“待实机”项。若 `mLayer` 为空且 JSON 取不到，则只能保留现有常量，不得宣称“已跟随游戏样式”。

## 可复核的取证方法

- 容器解析：按 §1.1 的结构读取目录，抽出 `ui_common.json`、`_global_variables.json`、`purpleBorder.json/.png`。
- 搜索：在抽出的 183 个 UI JSON 中搜索 `hover_text_renderer`（只在 `ui_common.json` 的 `hover_text` 定义中出现一次）、`hover_text_panel`（无）、`purpleBorder`（`ui_common.json`、`gameplay_common.json`、`pause_screen.json`、`chat_screen.json`、`trade_2_screen.json`）。
- 日志：`logs\2026-11-19.log:42667`、`logs\latest.log:280`。
