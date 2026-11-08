# 0.4.51：近战 M1 数据与纯规则

基线 dev@f5d8ae9；工作目录 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-melee-m1m2`，分支 feat-melee-m1m2。调查日期 2026-11-08（用户当地 2026-11-07）。本提交只完成 A 路径的数据/离线规则，不接输入、网络包、伤害、配件安装或动画。刀类左键 B 路径的 calcSpread 属于下一提交。

## Java 对照与字段

以 `_reference/TACZ-1.2.0/src/main/java/com/tacz/guns/` 为 J，以 1.1.8 相同前缀为 J118。逐文件核对 GunMeleeData、GunDefaultMeleeData、attachment/MeleeData、EffectData；四个 POJO 两版 `git diff --no-index` 均无差异。GunData 默认初始化 GunMeleeData；显式 melee:null 则为空，不能当 `{}`。

| 对象 | 字段 | Java 默认值 / 单位 |
|---|---|---|
| gun.melee | distance / cooldown / default | 1 格 / 1 秒 / null |
| default | animation_type | 字符串 melee_push；显式 null 保留为空 |
| default | distance / range_angle / cooldown | 1 格 / 30 度 / 0 秒 |
| default | damage / knockback / prep | 0 / .2 / .1 秒 |
| attachment.melee | distance / range_angle / cooldown | 1 格 / 30 度 / 0 秒 |
| attachment.melee | damage / knockback / prep / effects | 0 / 0 / .1 秒 / 空列表 |
| effect | id / time / amplifier / hide_particles | null / 0 整数秒 / 0 整数 / false |

基本数值缺失/显式 null 均保留初始化值；数字字符串按现有 Gson reader 转换，错误布尔、数组、对象拒绝整个 data 文件。对象错型拒绝；default 缺失/null 均无本体动作。effects 缺失为空、显式 null 为空引用、数组 null 元素原样保留，避免假称 Java 可安全消费非法效果。引用字段 null 不与 primitive null 混同。animation_type 接受 Gson 的数字/布尔 primitive 字符串转换。未知字段忽略；没有 prepare、melee_cooldown、melee.bayonet、melee.stock，也没有 default.effects。附件解析入口只供纯规则/离线测试，未接加载安装系统。

## 规则与设计差异

`src/gun/Melee.h` 按 MUZZLE melee → STOCK melee → default 选择整套来源；空附件数据继续回退，已选来源非法则拒绝，不通过回退提升攻击。仅 distance/cooldown 与 gun 基础值相加；damage、range_angle、knockback、prep、effects 不与 default 累加。default 缺失则无本体动作。

读取 `J/resource/modifier/AttachmentCacheProperty.java` 后确认：该类是通用属性 cache；这条 melee resolver 实际直接查附件索引，未走该 cache 或 exclusive override。加法与替换依据是 `LivingEntityMelee.java:61–173`、`ModernKineticGunItem.java:230–277,502–545`；不把普通配件 modifier 的乘法/覆盖套给 melee。builtin/exclusive/附件安装留阶段 7。

冷却保留 Java float 相加、float×1000 后截断 long，再减经过毫秒和 5ms 容差。时钟由调用者提供同 epoch 单调值；异常时间戳饱和、防 signed overflow，属于增强。prep=N=(int)(prep×20)，N>0 tick 只递减并返回，下次观察 N==0 才触发且清为 -1；0 prep 同样要下一次 tick。pending 不可覆盖，prep>cooldown 时仍保持 pending，取消不会留下第二次命中。

命中规则保持后移球心 `C=E−L·F`、攻击者 AABB inflate(L) 严格相交预筛、`r=|T−C|>=L`、`acos(dot(V,L·F)/(rL)) < range_angle/2`，最后 LOS 回调。没有额外目标眼位距 E≤L 的球面限制；所有目标的枚举/身份/生命/权限检查仍由未来原生适配负责。forward 复刻 Java float 弧度、先 X 后 Y 旋转；标准库 sin/cos 与 Java Minecraft 查表三角函数可能有微小精度差异，边界须实机核对，不能把数值 oracle 当 native 验收。

按设计第 10 节的保护建议，纯规则及 parser 拒绝非有限/负值和极端数据：单段 distance≤16、有效总长 (0,16]、angle (0,360]、damage≤1024、knockback≤4、prep≤10 秒、有效总 cooldown≤60 秒。超限 ParseError 通过已有 loader 每文件诊断一次，绝不静默 clamp 成更强动作；应用规则再次校验。有限 acos 输入 clamp [-1,1]、零长度拒绝是 Java 未显式提供的健壮性差异。此提交尚无原生扫描，候选数/每 tick 查询预算由 M3 决定，不能以这组长度限额代替查询预算。

## 只读统计重跑

运行原 `scripts/audit-melee.py`，参数与 DESIGN-MELEE 第 4 节一致，未修改脚本或包。结果逐组一致：

| 输入 | index | 真近战（刀刃） | 普通枪 default | melee 对象 | default | stock/push |
|---|---:|---:|---:|---:|---:|---:|
| 默认 1.1.8 | 54 | 0（0） | 42 | 42 | 42 | 33/9 |
| 默认 1.2.0 | 70 | 0（0） | 58 | 58 | 58 | 45/13 |
| 安装默认 | 54 | 0（0） | 42 | 42 | 42 | 33/9 |
| ClassicRCCRP | 164 | 0（0） | 147 | 147 | 147 | 102/45 |
| MS-Mobius | 58 | 4（2） | 42 | 45 | 43 | 32/11 |
| Cyber Armorer | 35 | 2（2） | 20 | 20 | 20 | 20/0 |
| TWX | 14 | 0（0） | 14 | 14 | 14 | 14/0 |
| 安装合计 | 325 | 6（4） | 265 | 268 | 266 | 201/65 |

七组共449个 index读取，错误0。附件独立 melee 文件依次为8、10、8、2、8、2、0；1.2.0 exclusive另2处。未知别名字段均0；MS inf_x/inf_xj 仅有基础无 default，sword_life 同时有两条路径；未从字段名自动推断刀类型。各数值范围与设计第4节一致，合法总长可达4、附件长度可达5，故没有硬设3格上限。完整派生输出保存在 worktree 外 evidence，不复制官方资源。

## 测试与边界

`tests/MeleeTests.cpp` 覆盖字段默认/null/错型/数字字符串、附件 effects、来源优先级、来源替换/长度冷却加法、5ms 边界、prep 0/1/多 tick及超过冷却、非有限/极端值、前后左右和上下 pitch、严格角度、眼位超L但扫描箱相交、大实体和LOS真假。独立 scalar Java 公式 oracle 对20,000组固定种子 pitch/yaw/目标逐点比较；冷却逐7ms对多个秒值比较。没有复制官方资源或脚本。

验证：server/client Release 均真实编译链接通过，两端 symbol_missing missing=0、weak=0（server 首次报告曾受缓存旧 prelink 干扰为123；重新切配置后完整编译为0，未修改链接规则）。显式构建 tacz-tests，662用例 / 13,768,140断言逐用例独立进程全部通过；新增M1为9用例 / 81,399断言。EXE时间2026-11-08 14:46:49，晚于本次最后源码修改14:46:08。处理器脚本22包 / 0缺失 / 0错误。

全量单进程直接运行最初曾卡在既有 Animation VM syntax/runtime/runaway 组合；该用例单独运行30断言通过，全部662用例逐一执行也均通过。随后重新显式构建测试目标，未修改动画VM，全量单进程662用例 / 13,768,140断言全部通过；旧构建状态为原因候选，未继续扩展调查。最终EXE时间与完整输出另存 evidence，早期14:46:49 EXE不作为最终时间戳。派生证据在工作目录外，最终工件 evidence 汇集。

M1 完成只表示纯规则完成，V 键、原生伤害/击退、Java 属性/附魔、LOS 方块形状、实体覆盖、持枪实例身份与暂停时钟仍待后续。
