# 配件安装与提示 0.4.77

基线 `f154b68`（0.4.76），分支 `feat-attachment-install`。本文的“源码确定”表示已核对源码和离线逻辑，不能代替游戏验收；全部原生背包/NBT/UI 行为仍待实机。未部署、启动游戏或修改用户枪包/存档。

## Java 提示取证与移植

以下 Java 路径均相对 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/`，只读。

| 行/行为 | Java 来源（文件:行号） | Bedrock 实现与结论 |
| --- | --- | --- |
| 名称及绿色 | `item/AttachmentItem.java:43` 返回翻译组件，颜色来自枪包翻译中的 `§a`，不是物品固定绿色 | `src/pack/ItemTooltip.cpp:142` 保留翻译格式；自定义名称仍走现有去格式路径 |
| 提示组件入口 | `item/AttachmentItem.java:99` 的 `getTooltipImage`，没有自定义 `appendHoverText`；`client/init/ClientSetupEvent.java:50` 注册客户端组件 | `src/nbt/PackItem.cpp:137` 复用既有 `getFormattedHovertext` hook |
| 多余类型行 | `client/tooltip/ClientAttachmentItemTooltip.java:159` 的 `addText` 没有输出 scope/muzzle 等类型名称 | 移除 0.4.75 的蓝色“瞄具”行；`src/pack/ItemTooltip.cpp:146` |
| 说明文字 | `ClientAttachmentItemTooltip.java:166` 按换行拆分，GRAY | 保留灰色说明，缺 display 仍可输出 data 摘要 |
| 倍率 | `ClientAttachmentItemTooltip.java:205`，仅 SCOPE 且 zoom 非 null，所有值 `"x" + float` 后用 `, ` 拼接，GOLD | `src/pack/ItemTooltip.cpp:56`；TA31 输出 `§6放大倍率：x2.5`；整数保留 `.0`，缺 zoom/display 不输出 |
| ZoomNumber | `api/item/nbt/AttachmentItemDataAccessor.java:37` 缺标签默认 0；`api/item/nbt/GunItemDataAccessor.java:346` 仅实际瞄准时取模选倍率 | 提示不读取 ZoomNumber；保存物品时原样保留此 tag |
| modifier 摘要 | `ClientAttachmentItemTooltip.java:243` 调每个 JsonProperty 的 `getComponents`；`resource/modifier/AttachmentPropertyManager.java:27` 给注册顺序 | `src/pack/ItemTooltip.cpp:69` 按该顺序生成静态方向摘要，见下表；没有把 modifiers 应用到枪械 |
| Shift 提示 | `ClientAttachmentItemTooltip.java:45`/`:114`，非 Shift 时灰色文字 | `src/pack/ItemTooltip.cpp:108`，使用 Java 原文键 `tooltip.tacz.attachment.yaw.shift` |
| Shift 支持列表 | `ClientAttachmentItemTooltip.java:66` 遍历所有枪，用 `allowAttachment` 判定；`:127` 渲染图标网格 | 本版用相同允许规则输出本地化枪名文本列表（不渲染新图标网格），`src/pack/ItemTooltip.cpp:110`；UI 刷新/长列表边界待实机 |
| 包名 | `ClientAttachmentItemTooltip.java:59` BLUE + ITALIC，`:120` 尾行绘制 | 保持 `§9§o` 包名尾行；不新增“pack_name”键，直接使用枪包元数据指向的翻译 |
| 高级 ID 提示 | `client/event/TooltipEvent.java:21` 仅高级提示和配置均开启时追加深灰 AttachmentId | 本版未增加高级提示模式 |

语言键直接复制 Java 1.2.0 的 `assets/tacz/lang/en_us.json`、`zh_cn.json` 中 `tooltip.tacz.attachment.*` 原文；已有枪械键和卸弹消息不改。中文倍率/Shift 来源为 `src/main/resources/assets/tacz/lang/zh_cn.json:379`、`:382`；所有翻译有逐键源值测试。

### 摘要条件、符号和颜色（源码确定）

`IAttachmentModifier.java:95` 的 `positivelyBetter` 描述属性图表方向；物品摘要实际由各 modifier 的 `initComponents` 决定。增加/减少的 `+`/`-` 本身来自语言键，不代表一定有益。灰色零变化不显示一行。

| 类别 | Java 摘要实现 | 增加 / 减少 | 本版 |
| --- | --- | --- | --- |
| ADS、重量 | `custom/AdsModifier.java:93`、`WeightModifier.java:92`，固定样本 0.2 | `+` 红 / `-` 绿（positivelyBetter=false） | 支持 ads/weight_modifier；缺失时兼容 ads_addend/weight |
| 弹速、穿甲、伤害、射程、爆头、击退 | AmmoSpeed:103、ArmorIgnore:114、Damage:139、EffectiveRange:106、HeadShot:114、Knockback:106 | `+` 绿 / `-` 红（true） | 样本分别 300、0.5、9、25、2、0.2 |
| 穿透、射速 | Pierce:81、Rpm:96 | `+` 绿 / `-` 红 | 样本 5/300，Java Math.round 后比较 |
| 腰射/瞄准/潜行/趴伏精度 | `InaccuracyModifier.java:208`/`:215`，样本 5 | 散布增加输出“精度减少”红；散布减少输出“精度增加”绿 | 显式反转语言键后缀；不是只切颜色 |
| 竖直/水平后座 | `RecoilModifier.java:141`，样本 1 | `+` 红 / `-` 绿 | recoil.pitch/yaw；兼容 recoil_modifier 的 percent |
| 声音范围、消音 | `SilenceModifier.java:73` | 增加红，减少绿；Java 两支都用 `.increase`（源码如此） | 保留此 Java 文案行为；样本默认 64（GunConfig:21），未映射 Java Forge 配置；use_silence_sound=true 输出绿色消音 |
| 移动/开镜/换弹移速 | `ExtraMovementModifier.java:53` | 数值正为 `+` 绿，负为 `-` 红 | movement_speed.base/aim/reload |
| 爆炸/点燃 | `ExplosionModifier.java:87`、`IgniteModifier.java:62` | explode=true 橙黄；entity/block=true 绿 | 仅显示静态布尔摘要 |
| 后坐力推进、火光/烟雾、弹匣等级 | `ClientAttachmentItemTooltip.java:173`、`:178`、`:232` | 推进青色；火光/烟雾有限且非负才有摘要，减少绿/增加红；等级 I 灰/II 蓝/III 紫 | 只输出文本，不改变功能 |

方向判断仅在 Java 的固定样本上探测 `(sample + addend) * max(0, 1 + percent) * max(0, multiplier)`；它不是完整 modifier 求值器，没有枪械属性缓存或脚本执行。有 `function` 字符串的该项摘要跳过，避免伪造方向；自定义 modifier ID 跳过。新增激光颜色、测距、火控、热成像、弹容计数的 display 专有行未在本版输出；这些不影响 TA31 验收目标。极端 float 的指数文本/最短舍入未做逐字节 Java 格式兼容（常见 x1.0/x2.5/x4.0 已测试）。

### Shift 结论

| 检查点 | 结论 |
| --- | --- |
| 已有安全输入来源 | `src-client/client/gameplay/ClientShooter.cpp:1076` 的 KeyInputEvent 已使用 GetKeyState 读取左右 Shift；新增 `tooltipShiftHeld()`（`:987`）在相同源码内复用该 Win32 路径，额外核对前台进程和 worldToken，无输入拦截 |
| 文本生成点 | `src/nbt/PackItem.cpp:143` 将 Shift 状态传给纯 tooltip builder |
| 原生绘制路径 | `src-client/client/ui/GunHud.cpp:500` 的 Font::$drawCached 仅记忆弹药图标，`:519` 的 HoverTextRenderer::$render 仅绘制；没有改它们的测量/缓存或新增 hook |
| 列表允许规则 | `src/pack/AttachmentCompatibility.h:8` 把 loader 中去前缀的枪根转换回规则资源键；对所有已加载枪调用 0.4.76 的 allowAttachment，包含 #tag 展开 |
| 待实机边界 | 持 Shift 再移入物品应生成列表；悬浮不动时按/放 Shift，是否重新调用原生 getFormattedHovertext 尚未实机。若原生缓存不刷新，需后续找到既有 UI 刷新入口；本版没有为此增加 hook、RVA 或包 |

## 命令（源码确定，待实机）

复用 `/tacz` 原有 GameDirectors 权限，只允许玩家源；集成服与 BDS 共用实现。`src-server/server/ServerProbe.cpp:104` 注册 attach，`:112` 注册 detach。

| 命令 | 规则 |
| --- | --- |
| `/tacz attach <slot>` | 整数，0 起，`0 <= slot < inventory.getContainerSize()`；快捷栏 0–8，后续为背包格（实际布局/上限以引擎返回为准）；玩家主手必须是已加载枪；配件使用真实物品类型与 AttachmentId 索引类型，不接收类型声明 |
| `/tacz detach <type>` | SCOPE/MUZZLE/STOCK/GRIP/LASER/EXTENDED_MAG；接受序列化小写与任意 ASCII 大小写；NONE 与未知值拒绝；返回第一空背包格，不掉落 |
| 同类替换 | 旧件完整物品栈返回 attach 的源格，背包满也可同格交换；没有旧件则清空源格 |
| 重复安装同 ID | 允许交换，仍保存新旧各自完整 tag，不合并/复制配件 |
| 虚拟分支 | 保留 0.4.76 的 InstallAndClearSource/ClearVirtual 决策；本版不制造/推导虚拟 OEM，桥接输入 virtualMarked=false |

| 错误 | 英文反馈 / 触发 |
| --- | --- |
| 非玩家 | `Player only` |
| 槽越界 | `Inventory slot out of range (0-based)`；负数或达到上限 |
| 非枪/未知枪 | `Hold a loaded TACZ gun in your main hand` |
| 枪锁定 | `Gun attachments are locked`；AttachmentLock byte 非零 |
| 非配件/未知配件 | `Selected slot is not a loaded TACZ attachment`；必须原生 tacz:attachment + 有效且已加载 AttachmentId |
| 源格是主手格 | 纯决策含 `Attachment source must differ from main-hand slot`；当前正常枪先命中“不是配件”的既有检查优先级 |
| 类型不允许 | `Attachment type is not allowed on this gun` |
| 配件不允许 | `Attachment is not allowed on this gun`；枪根与递归标签不匹配 |
| 非法类型参数 | `Unknown attachment type; use SCOPE/MUZZLE/STOCK/GRIP/LASER/EXTENDED_MAG` |
| 空配件槽 | `No attachment installed in this slot` |
| 卸载背包满 | `Inventory is full; cannot detach attachment`；不修改枪，不掉落 |
| 非法堆叠 | `Attachment stack count must be exactly one`；拒绝异常大于 1 配件栈 |
| 保存/还原失败 | `Attachment serialization round trip failed; no items changed` 或 installed stack 无法还原，写入前拒绝 |
| 事务失败 | `Attachment transaction failed; original items restored`；若回滚本身失败，明确报告并写 error 日志、同步现状，不能保证原子 |

错误与成功都调用现有 CommandOutput，并给玩家 sendMessage，避免单人命令输出不可见。参数解析/范围检查：`src/gun/AttachmentCommand.h:6`；全部 0.4.76 允许/锁定/装卸决策仍实际调用，没有复制另一套规则。

## NBT、交换与同步

`src/nbt/AttachmentItem.cpp:25` 对非空 ItemStack 调原生 `save(SaveContext{})`，完整保留 Bedrock Name/Damage 等字段和所有 tag 类型（不经过 JSON）；再补 Java 的 id 与 byte Count。返回物品使用原生 `ItemStack::fromTag`，兼容仅有 id 的旧复合时补 Name。安装前原生保存→还原→再保存（`:102`）并对完整 SNBT 比较，失败不改背包。纯规则/Lua 查询继续读 `Attachment<TYPE>.tag.AttachmentId`，`src/gun/AttachmentRules.h:55` 无需修改。

```snbt
{
  GunId: "tacz:ak47", GunCurrentAmmoCount: 17, HasBulletInBarrel: 1b,
  AttachmentSCOPE: {
    Name: "tacz:attachment", id: "tacz:attachment", Count: 1b,
    tag: { AttachmentId: "tacz:scope_acog_ta31", ZoomNumber: 0, OtherTag: "kept" }
  }
}
```

示例只展示关键字段；实际保留原生 save 的所有其它字段。卸载后不删除 key，写成 `AttachmentSCOPE: { id: "minecraft:air", Count: 0b }`，没有 tag；getAttachment 返回 `tacz:empty`。原生保存字段集合及其重进持久性待实机。

| 步骤 | 设计 / 证据 |
| --- | --- |
| 预检 | 主手枪/锁定、源格、真实配件与类型、allowAttachment/type、旧件还原、空格、单栈与 native roundtrip，全在写槽前完成 |
| 生成 | 克隆枪完整 userData，在克隆上调用 0.4.76 installAttachment/unloadAttachment，只替换指定 Attachment key；弹药、热量、名字与其它 tag 保留 |
| 写入 | `src/gun/AttachmentCommand.h:33` 的 commitAttachmentSlots；先枪、后配件，均用 `model::writeServerInventorySlot` → setItemWithForceBalance(...,true)，并用完整序列化值读回核对 |
| 回滚 | 写入抛异常或核对不一致时，对两格分别尝试恢复、分别验证；第二次恢复失败有独立 RollbackFailed 分支和服务端 error 日志；离线测试注入首写/次写/静默失败/回滚失败 |
| 追踪 | 每次原生写入都使用 `debug::invwatch::ModWriteScope`；`src/nbt/AttachmentItem.cpp:115` |
| 同步 | 两次写入完成或恢复后，对枪/配件分别 sendTrackedInventorySlot；原有 `src/nbt/InventorySync.cpp:251` 发送 InventorySlotPacket 并在 `:256` 更新相同格 baseline，含同数量 NBT 改变 |
| 实际原子性限制 | 一个服务端命令回调内顺序操作，中间不主动让出线程；引擎原生槽回调仍可观察中间态。不是跨两包的网络原子提交，也不是进程崩溃持久化事务；此限制明确保留 |
| 接口兼容 | 未修改 0.4.76 AttachmentRules/AllowAttachment/AttachmentInstall/AttachmentExchange 接口及旧测试；新增 command 参数/事务模板与 registry 标签转换 |

## 不在范围

| 项目 | 本版边界 / 备忘 |
| --- | --- |
| EXTENDED_MAG | 0.4.83 起按枪械扩容数组改变容量；创造装卸填新最大值不退弹，生存退整个弹匣并保留膛内弹，背包不足时沿用既有退弹落地路径，见 [配件效果](ATTACHMENT-EFFECTS-0.4.83.md)。 |
| modifier | 只有静态提示方向，不应用枪属性、不执行 function/脚本，不接 ADS/后坐力/弹药缓存 |
| 外观与 UI | 不渲染配件模型、不做改装界面、变体/adapter/虚拟 OEM；不改第一人称枪渲染 |
| 命令与基础设施 | 不做 attachment_lock 命令，不新增 hook/RVA/LL 自定义符号/网络包，不调用 MCNAPI、不改 SDK |

## 实机验收步骤（全部待实机）

| 步骤 | 操作 | 预期 |
| --- | --- | --- |
| 1 | `/tacz give gun tacz:ak47`，主手选择该枪；`/tacz give attachment tacz:scope_acog_ta31` | 名称/图标正常；中文 TA31 为名称、橙黄 x2.5、红色 +开镜时间、红色 +重量、灰 Shift、蓝斜体包名 |
| 2 | 切英文再看提示 | Java 原文 Zoom/ADS Time/Weight/Shift；无额外 Scope 行 |
| 3 | 按住 Shift 后移入配件；悬浮不动时再按/放 Shift | 支持枪械名称列表与允许表一致；记录是否需要移出再移入（原生缓存边界） |
| 4 | 确认配件槽号 N（快捷栏 0–8；如把配件放第二快捷栏即 N=1），主手另格枪；`/tacz attach N` | 配件源格清空，枪 NBT 有 AttachmentSCOPE；HUD/枪名/开火模式/弹药数不变 |
| 5 | `/tacz nbt`；`/tacz detach SCOPE` | 配件回第一空格，完整物品 tag 保留；枪上保留空栈 AttachmentSCOPE key；再次 detach 报空槽 |
| 6 | 两个相同 TA31 依次 attach；再用另一个同类兼容瞄具替换；背包满时同格替换 | 旧件回原源格，不丢失/复制；重复 ID 也只有两个既有物品在交换 |
| 7 | attach 普通物品格、空格、负数、越界；detach none/unknown | 明确错误，背包与枪均不变 |
| 8 | 使用允许表不含该配件的枪（必要时从现有枪包选择），或枪不支持的配件类型 | 分别报“类型不允许”或“配件不允许”；不要修改用户枪包来构造测试 |
| 9 | 枪锁定 | 本版无设置命令，可跳过；已有 AttachmentLock byte 非零枪应拒绝装卸（离线覆盖） |
| 10 | 安装后填满背包，再 `/tacz detach scope` | 报背包满，枪仍持有配件；腾一格后成功；大小写扩容名 EXTENDED_MAG/extended_mag 都可解析 |
| 11 | 安装后退出重进，再 nbt、detach | 配件保留，原有其它 tag 不损坏；重进后的 HUD、枪名、弹药显示正常 |
| 12 | 装卸前后射击/换弹、切枪；若有匹配 EXTENDED_MAG 安装再卸 | 弹药/HUD 行为回归正常；0.4.83 按新容量装弹，创造补满，生存退整个弹匣并保留膛内弹 |
| 13 | 在集成服和 BDS 各重复核心步骤 | 本人 UI 收到两格同步，没有重影、回弹、幽灵配件或复制 |

## 构建、离线验证与不确定性

| 项目 | 结果 |
| --- | --- |
| 工作目录 | `C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-attachment-install`；git worktree list 已核对 |
| 构建环境 | 从 merge-build 只读复制 .xmake 与 symbol_missing.exe；_reference junction 指向主树参考源；双端构建/测试后台运行 |
| 离线测试 | 856 用例、16,607,919 断言全部通过（基线 848 + 新增 8）；含既有 0.4.76 完整类型回调往返、新增命令解析/事务故障注入与表驱动提示 |
| 包检查 | `python scripts/check-packet-handlers.py`：25 包，0 缺失 required handler，0 错误；无新增网络包 |
| staging | `C:\Users\MRUIAW\AppData\Local\Temp\opencode\feat-attachment-install-artifacts`，仅暂存，不部署 |
| 原生依赖边界 | 离线测试使用 fake compound 保留类型与完整栈；真实 CompoundTag/ItemStack save/fromTag 不能在无游戏运行时的测试 EXE 中执行，命令运行时会做原生往返预检，仍须实机 |
| 未确认 | UI Shift 动态缓存刷新、长支持列表可读范围、native save/fromTag 运行时完整字段稳定性、背包同步与重进保留、HUD/弹药回归均只是源码推断，未声称实机通过 |

## 改动文件清单

| 类别 | 文件 |
| --- | --- |
| 提示、兼容规则 | `src/pack/ItemTooltip.cpp`、`ItemTooltip.h`、新增 `AttachmentCompatibility.h` |
| 原生桥接与命令 | 新增 `src/nbt/AttachmentItem.cpp`、`AttachmentItem.h`、`src/gun/AttachmentCommand.h`；`src-server/server/ServerProbe.cpp` |
| Shift 接线 | `src-client/client/gameplay/ClientShooter.cpp`、`ClientShooter.h`；`src/nbt/PackItem.cpp` |
| 内置语言 | `resources/tacz/lang/en_us.json`、`zh_cn.json` |
| 测试 | 新增 `tests/AttachmentCommandTests.cpp`、`AttachmentTooltipTests.cpp`；更新 `AttachmentDataTests.cpp`、`ItemTooltipTests.cpp` |
| 版本字符串 | `xmake.lua`、`tooth.json`、BP/RP `manifest.json`（modules/dependencies 一并替换）、`README.md` 版本句；LL 26.60.7 断言不改，README 其它文档链接不改 |
| 文档 | 本文、`CHANGELOG.md`、`docs/ROADMAP.md`（阶段 7 状态符号不改） |

## 最终构建证据

| 项目 | 结果 |
| --- | --- |
| doctest 用例 | 856，总通过 856，失败 0，跳过 0 |
| doctest 断言 | 16,607,919，总通过 16,607,919，失败 0 |
| doctest | `[doctest] Status: SUCCESS!` |
| 最新源码 | `tests\AttachmentTooltipTests.cpp`，本地时间 `2026-11-14T11:38:18` |
| 测试 EXE | `2026-11-14T11:39:13`，晚于最后一次源码修改：`True` |
| client DLL | 本地时间 `2026-11-14T11:39:06`；SHA256 `8CB52BFEF29EA84CC88D852AF35F3AC2555AD936C77EF314ED72DA132582F2E3` |
| client 符号 | missing=0，weak=0；独立报告 `symbol_missing-client.json` |
| server DLL | 本地时间 `2026-11-14T11:42:58`；SHA256 `59CCFA17962EB245ADA944922A17EF4BFC6C2ACDAF6709FE254954CB64940E2E` |
| server 符号 | missing=0，weak=0；独立报告 `symbol_missing-server.json` |
| 构建顺序 | client configure/build → tests build/run → server configure/build → client reconfigure → stage，各步骤退出 0 |
| 其它核对 | 25 包、0 缺失、0 错误；24 个改动文件均 CRLF、UTF-8 无 BOM；git diff --check 通过；最终配置回 client |

完整日志、逐项时间戳/哈希、符号报告与 packet 检查保存在 staging 的 `build.log`、`validation.json`、`symbol_missing-client.json`、`symbol_missing-server.json`、`packet-handlers.txt`。
