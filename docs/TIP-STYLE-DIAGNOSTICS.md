# 提示框样式实机取样

`/tacztooltip diag <秒数>` 启用日志取样，默认关闭。秒数允许 0–60，`0` 立即停止并清空窗口，正数开启新窗口。每个窗口最多 12 行 `[tooltip-style]`，包含在原有的 64 行总限额内。样式取样沿用背包的 `HoverTextRenderer::$render` 和 `Font::$drawCached` 入口，以及改装界面的现有绘制分支。

## 实机步骤

1. 在有 TACZ 默认枪包的隔离测试世界中使用键鼠，授予自己测试物品。把枪、弹药、钻石和配件分别放在背包中间的相邻槽位。记下客户端版本、资源包顺序、窗口尺寸和 GUI 缩放设置。

   ```text
   /tacz give gun tacz:ak47
   /tacz give ammo tacz:762x39 1
   /give @s minecraft:diamond 1
   /tacz give attachment tacz:scope_acog_ta31
   ```

2. 完全退出并重新启动客户端。进入测试世界后直接输入 `/tacztooltip diag 30`，先不要执行 `mode` 命令。打开背包，在中间依次悬停 AK47、弹药和钻石，每个停留至少一秒。首次悬停 TA31 前按住 Shift，保持鼠标在同一槽位，依次松开、再按住 Shift。确认第一帧可见的配件提示框已经是自绘的，展开和收起均保持同一画风，没有原生框闪现或空白帧。预期看到 `source=native-gun`、`source=native-ammo`、`source=native-other`，以及 `shift=true` 和 `shift=false` 各一条 `source=inventory-self`。每个原生样本有布局/层和字体两条日志。保持诊断开启时，反复悬停同类物品并确认只有首次符合条件的样本输出。`native-other` 也用于未匹配到 TACZ 分类的原生内容，故障排查时可每个物品单独开一个窗口。再用新窗口重开背包，首次悬停 TA31 时松开 Shift，然后原地按住、松开 Shift，确认收起的第一帧也使用自绘。
3. 关闭背包，主手持 AK47。再次输入 `/tacztooltip diag 30`，关闭聊天后按 `Z` 打开改装界面。点瞄具槽使右侧显示可装配列表，悬停 TA31。松开 Shift 和按住 Shift 各悬停一次，预期两条 `source=refit-self`，两条的 `id` 都是 `tacz:scope_acog_ta31`。核对配件列表、提示框和既有改装音效的表现。
4. 退出改装界面，输入 `/tacztooltip mode 1` 和 `/tacztooltip diag 30`。重开背包，按住 Shift 后首次悬停 TA31，然后原地松开 Shift。再执行 `mode 1` 并反向测试，先收起悬停，再原地按住 Shift。原生已有对应排版时可看到 `native-attachment`。若原生缓存的原文与当前所选文本不同，应当帧切换为 `inventory-self`，避免显示旧文本或空白。用 `[tooltip-diag]` 的 `native-box`（`changed`、`ready`）和 `[item-tooltip]` 的回退日志核对。回退后继续悬停应维持自绘，可用 `mode 1` 重试。若原文相同但排版仍未就绪，该次使用自绘并保留原生请求。两种模式下均复查相邻枪、弹药和钻石的原生提示。
5. 每次更改 GUI 缩放或资源包后，用新的诊断窗口重复步骤 2 和 3。同一物品的截图应分别覆盖背包中间和右下角位置。若要取右下角的数值，把物品移到那里，然后重新执行 `/tacztooltip diag 30` 再悬停。确认原生枪、弹药和钻石的提示框、自绘配件的内容及 Shift 展开行为与基线一致。
6. 用 `/tacztooltip diag 5` 验证窗口过期后再次悬停无样式日志，再用 `/tacztooltip diag 30` 和 `/tacztooltip diag 0` 验证手动停止。保留每个窗口从 `armed` 到 `END` 或 `phase=stop` 的客户端日志及对应截图。用 `/tacztooltip mode 0` 恢复默认自绘模式，再悬停 TA31 验证两种 Shift 状态。

## 读数

- 原生第一行包含控件名、渲染 pass、alpha、UI 视口、GUI 缩放、光标、`mOffset`、`mBoxDimensions`、排版宽度上限，以及原文和排版文本的字节与换行统计。层存在时附资源路径和文件系统枚举、纹理数据是否存在及尺寸、层尺寸、描述的 W/E/N/S 边带和 U/V 分割。层尺寸有限且为正时附 9 个缓存四边形，每项为 `(x0,y0,x1,y1|u0,v0,u1,v1)`。`layer=absent` 和 `textureData=false` 也是有效观察值。
- 原生第二行报告同次渲染中前两次非空的 `drawCached` 调用。每次记录字节数、前 16 字节的十六进制、绘制坐标、颜色、阴影、padding、字体 wrapHeight/scale，以及字号为 1 时同一字符串的虚函数测宽。一个调用可能包含多行，而且在缓存复用时可能是 `fontDrawsCaptured=0`。只有确认两次调用对应相邻行时，才能用两次 Y 的差值作为行距。
- 自绘两条路径按 Shift 状态各记录一次实际布局，包含框和文本的位置及尺寸、相对光标的框偏移、内边距、行进量、字号、文字绘制的 alpha 参数和 UI 缩放。`inventory-self` 的 `id` 是控件名，`refit-self` 的 `id` 是配件 ID。
- 结合中间和边缘的样本与截图验证缓存四边形所用坐标系。确认四边形覆盖的框与文字坐标是同一坐标系后，可用框左上角减光标位置得到实际偏移，用首个文字原点减框左上角得到左、上内边距。
- 枪和弹药的分类使用本窗口内生成的原始提示文本匹配，最多保留 32 个分类键，每个最多 4096 字节。若客户端复用了窗口开始前生成的缓存，同一项可能落入 `native-other`。可移出槽位并重开背包再悬停。诊断读取当前原生层已有的资源信息，资源包 JSON 查询与贴图加载留待取样结果确认后评估。
