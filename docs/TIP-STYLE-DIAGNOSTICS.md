# 提示框样式实机取样

取样默认关闭。进入世界并回到正常游玩画面（HUD）后，按一次 **F9** 开启新的 30 秒取样窗口。可在「设置 → 键盘和鼠标」里重新绑定 `tacz_tooltip_diag`。主菜单、暂停菜单、聊天、背包和改装界面内按键都不会开启窗口。每个窗口最多 12 行 `[tooltip-style]`，计入原有的 64 行总限额。样式取样沿用背包的 `HoverTextRenderer::$render` 和 `Font::$drawCached` 入口，以及改装界面的现有绘制分支。

## 按键取样步骤

1. 完全退出并重新启动客户端，进入有 TACZ 默认枪包的测试世界。准备 AK47、弹药、钻石和 TA31，可使用已有物品。把物品放在背包中间相邻的槽位，记下客户端版本、资源包顺序、窗口尺寸和 GUI 缩放设置。如需补齐物品，可用以下命令。

   ```text
   /tacz give gun tacz:ak47
   /tacz give ammo tacz:762x39 1
   /give @s minecraft:diamond 1
   /tacz give attachment tacz:scope_acog_ta31
   ```

2. 关闭所有界面回到 HUD，按一次 F9，随即打开背包。在 30 秒内依次悬停 AK47、弹药和钻石，每个停留至少一秒。首次悬停 TA31 前按住 Shift，保持鼠标在同一槽位，依次松开、再按住 Shift。确认第一帧可见的配件提示框已经是自绘的，展开和收起均保持同一画风，没有原生框闪现或空白帧。预期看到 `source=native-gun`、`source=native-ammo`、`source=native-other`，以及 `shift=true` 和 `shift=false` 各一条 `source=inventory-self`。每个原生样本有布局/层和字体两条日志。保持诊断开启时，反复悬停同类物品并确认只有首次符合条件的样本输出。`native-other` 也用于未匹配到 TACZ 分类的原生内容，故障排查时可每个物品单独开一个窗口。关闭背包，回到 HUD 按 F9 再重开背包，首次悬停 TA31 时松开 Shift，然后原地按住、松开 Shift，确认收起的第一帧也使用自绘。
3. 关闭背包，主手持 AK47。在 HUD 按 F9，再按 `Z` 打开改装界面。点瞄具槽使右侧显示可装配列表，悬停 TA31。松开 Shift 和按住 Shift 各悬停一次，预期两条 `source=refit-self`，两条的 `id` 都是 `tacz:scope_acog_ta31`。核对配件列表、提示框和既有改装音效的表现。
4. 每次更改 GUI 缩放或资源包后，重复步骤 2 和 3。同一物品的截图应分别覆盖背包中间和右下角位置。要取右下角的数值，先把物品移到那里，关闭背包回到 HUD，按 F9 后再打开背包悬停。确认原生枪、弹药和钻石的提示框、自绘配件的内容及 Shift 展开行为与基线一致。
5. 等待 30 秒后再次悬停，确认窗口过期后没有新的 `[tooltip-style]`。随后分别在聊天、暂停菜单、背包和改装界面中按 F9，确认客户端日志没有出现新的 `trigger=key`。保留每个窗口从 `[tooltip-diag] armed seconds=30 maxLines=64 trigger=key` 到 `END` 的客户端日志及对应截图。启动时的 `[tooltip-key] registered=true` 表示键已加入注册队列。`[tooltip-command] listener subscribed=true` 表示已订阅客户端命令注册事件，`[tooltip-command] registered name=tacztooltip` 表示回调已注册该命令。

## 可选命令检查

- 命令可用时，`/tacztooltip diag <秒数>` 使用同一取样窗口。秒数允许 0–60，正数开启新窗口，`0` 立即停止并清空窗口。用 `/tacztooltip diag 5` 检查过期，用 `/tacztooltip diag 30` 后接 `/tacztooltip diag 0` 检查手动停止。命令日志带 `trigger=command`，停止时另有 `phase=stop`。
- 要比较原生配件框，执行 `/tacztooltip mode 1` 后关闭聊天，回到 HUD 按 F9 并重开背包。按住 Shift 后首次悬停 TA31，然后原地松开 Shift。再执行 `mode 1` 并反向测试，先收起悬停，再原地按住 Shift。原生已有对应排版时可看到 `native-attachment`。若原生缓存的原文与当前所选文本不同，应当帧切换为 `inventory-self`，避免显示旧文本或空白。用 `[tooltip-diag]` 的 `native-box`（`changed`、`ready`）和 `[item-tooltip]` 的回退日志核对。回退后继续悬停应维持自绘，可用 `mode 1` 重试。若原文相同但排版仍未就绪，该次使用自绘并保留原生请求。两种模式下均复查相邻枪、弹药和钻石的原生提示。用 `/tacztooltip mode 0` 恢复默认自绘模式，再悬停 TA31 验证两种 Shift 状态。

## 读数

- 原生第一行包含控件名、渲染 pass、alpha、UI 视口、GUI 缩放、光标、`mOffset`、`mBoxDimensions`、排版宽度上限，以及原文和排版文本的字节与换行统计。层存在时附资源路径和文件系统枚举、纹理数据是否存在及尺寸、层尺寸、描述的 W/E/N/S 边带和 U/V 分割。层尺寸有限且为正时附 9 个缓存四边形，每项为 `(x0,y0,x1,y1|u0,v0,u1,v1)`。`layer=absent` 和 `textureData=false` 也是有效观察值。
- 原生第二行报告同次渲染中前两次非空的 `drawCached` 调用。每次记录字节数、前 16 字节的十六进制、绘制坐标、颜色、阴影、padding、字体 wrapHeight/scale，以及字号为 1 时同一字符串的虚函数测宽。一个调用可能包含多行，而且在缓存复用时可能是 `fontDrawsCaptured=0`。只有确认两次调用对应相邻行时，才能用两次 Y 的差值作为行距。
- 自绘两条路径按 Shift 状态各记录一次实际布局，包含框和文本的位置及尺寸、相对光标的框偏移、内边距、行进量、字号、文字绘制的 alpha 参数和 UI 缩放。`inventory-self` 的 `id` 是控件名，`refit-self` 的 `id` 是配件 ID。`flippedLeft` 表示提示框翻到光标左侧。`styleSource` 为 `native-layer` 时使用当前渲染资源下采集的原生九宫格样式，`default-pack` 使用默认九宫格样式，`fallback-rect` 表示贴图不可用或九宫格没有可绘制的区域，已改用矩形背景。`resource` 记录所选样式的贴图路径（例如 `"textures/ui/purpleBorder"`），矩形回退时也保留该路径。
- 结合中间和边缘的样本与截图验证缓存四边形所用坐标系。确认四边形覆盖的框与文字坐标是同一坐标系后，可用框左上角减光标位置得到实际偏移，用首个文字原点减框左上角得到左、上内边距。
- 枪和弹药的分类使用本窗口内生成的原始提示文本匹配，最多保留 32 个分类键，每个最多 4096 字节。若客户端复用了窗口开始前生成的缓存，同一项可能落入 `native-other`。可移出槽位并重开背包再悬停。

## 2026-11-21 实机结果

- hi2 单人世界使用 TaCZ 0.4.115 / LeviLamina 26.60.8，UI 视口为 640×346，GUI 缩放为 6。F9 开启了 5 次采样，最后一轮正常到期。日志还确认进入世界后注册了 `/tacztooltip`，本轮使用 F9 采样。
- `tacz:hk416d`、`tacz:762x39` 和 `minecraft:diamond` 的原生提示均记录到 `textures/ui/purpleBorder`。贴图为 16×16，九宫格四边均为 4，U/V 分割均为 `(0,0.25,0.75,1)`。字体缩放为 1，`wrapHeight=10`，无阴影。三个样本的框宽均比字号 1 的测宽多 9，框高分别为 138、38、18，对应 13、3、1 行。
- 背包在 Shift 两种状态下均采到 `inventory-self`，用户确认原地按住、松开 Shift 展开和收起过程无闪烁或跳框。改装界面采到收起的 `tacz:scope_acog_ta31` 和展开的 `ccrp:laser_peq15`。改装日志累计记录 2 次安装和 1 次卸下成功，卸下音效是否听到待确认。
