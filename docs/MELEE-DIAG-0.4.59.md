# 0.4.59 逐目标诊断

基线 dev@7499907（0.4.58），MC 1.26.60 / LeviLamina 26.60.3。2026-11-10。
本版仅增加只读取证与等价重构，不调整命中、伤害、击退或网络包；实机取证由用户执行。
0.4.58 BDS 已观察 AK47 命中、M870 六次 `targets=1 hit=0 damaged=0`，尚无逐目标证据。

## 开关与字段

在 BDS 执行 `/tacz rdebug meleediag 1`，默认关闭；采样后 `/tacz rdebug meleediag 0`。
每个通过原有资格复核并进入几何求值的候选输出 `[meleediag] target`，浮点保留三位。
候选消失、身份失效、overflow 整挥取消或 current() 失效仍按原逻辑退出，不虚构目标阶段。

| 字段 | 含义 |
| --- | --- |
| sequence / tick / player / gun | 服务端 actionSequence / 结算 tick / 攻击者 ActorUniqueID raw / GunId；旧 request/accept 的 sequence 是请求序号，action 才是服务端序号 |
| target / type | 目标 ActorUniqueID raw / 原生类型名 |
| stage | 按实际短路顺序的首个失败阶段，全部通过则 hit |
| L / rangeAngle / halfAngle | 总 distance / 完整锥角 / 半角（度） |
| r / degrees | 目标眼到后移顶点 E−L·F 的距离 / 与前向轴的实际三维夹角；前面失败仍计算，无法定义时 nan |
| attackerEye / targetEye | 攻击者 feet+Java 姿态眼高 / 目标 getHeadPos，世界坐标 x,y,z |
| pitch / yaw / forward / dist | 原有适配使用的角度 / 单位前向 x,y,z / 两眼距离 |
| attackerBoxMin/Max / targetBoxMin/Max | 未 inflate 的原始 AABB min/max x,y,z；预筛使用攻击者箱每方向 inflate(L) |
| los | true / false，仅通过前三阶段才调用一次；否则 skipped |

`resolve` 保留 targets/hit/damaged/overflow，追加 `attackerPitchRaw_x`、
`attackerYawRaw_y`、`attackerYawRaw_z`，直接输出同一次 getRotation() 的两个分量及 y/z 别名。

| stage | 首个失败条件 |
| --- | --- |
| aabb | 原有输入合法性检查不通过，或严格 AABB 相交失败（接触边界不相交） |
| inner | r 非有限或 r<L；不会继续角度门禁/LOS |
| angle | cosine 非有限，或 degrees 未严格小于 rangeAngle/2 |
| los | 前三阶段通过，LOS 返回 false（包括原有 128 格限制） |
| hit | 几何与 LOS 全部通过；hurt 仍可能失败，故不等同 damaged |

每动作总预算仍为32行。前置 request/accept/prep/cancel 最多22行，预留最多8个目标行、
1条 `[meleediag] target budget` 与1条 resolve；第9个及后续目标仍正常结算，日志只报一次截断。
长 prep 会较早静默前置日志。已用预算按值传入 Strike，不持有 ShooterState 引用跨原生回调。
关闭时 resolve 只读取一次 diagnostic 原子值，不为诊断分配或格式化；正常几何保持短路。

## 代码初判：可能原因①–⑥

1. **旋转分量误读可排除**：26.60.3 SDK `Actor.h:185` 返回
   ActorRotationComponent.mRot（Vec2）；`mc/math/vector/impl/VecImpl.h:26–32`
   明确 y/z 是同一 union 的别名，x/z 与常说 x/y 为相同两个值。
   本次不改现有 pitch=x/yaw=z，也不改符号。forward 与既有 directionFromRotation
   同向（仅 Java float 弧度精度不同）。读取的是 Actor rotation，未读取独立 head/body yaw；
   实机相位、骑乘、头身差和视觉对准仍不能靠声明排除。
2. **窄锥仍可能**：M870 半角15°，AK47半角20°；后移顶点的三维 degrees 才是比较量，
   不能把鼠标偏转20°直接当成日志夹角。需同时看 pitch/yaw/forward/眼位。
3. **目标眼位仍可能**：SDK `Actor.cpp:81` 的 getHeadPos 是 Head attachment，
   不是 Java getEyePosition 的逐实体等价定义；高度差能改变实际夹角。
4. **贴脸并非必然 inner**：若目标眼严格位于前向 d>0，r=L+d>L，两枪均不排除。
   只有实际 r<L 才是 inner；方向偏差/目标在后方可能触发，不能只凭 M870 L 大断言。
5. **targets=1 不足以排除 aabb**：候选扫描 region.getEntities(scan,1.f) 有宽相位，
   hit 内还有严格箱相交；玩家候选路径已用 scan.intersects，但边界/实体差异仍需日志。
6. **LOS 仍可能**：独立眼到眼 Collision clip，液体不挡，方块 shape 阻挡；
   原有次数和顺序不变。los=skipped 能直接排除该目标是 LOS 阶段拒绝。

## BDS 实机步骤

1. 用户自行安装两端0.4.59并核对工件 hash。在 BDS 用已有 `/tacz setgun tacz:m870`
   与 `/tacz setgun tacz:ak47` 入口分别给自己枪（查询 `/tacz guns` 确认加载 ID）。
2. 开 `/tacz rdebug meleediag 1`，选同一只可存活的生物，记录目标类型、地面高度和姿态。
   每枪分别在水平0.5/1/1.5/2/2.5格距离，对准目标及偏转20°，各按 V 两次；
   每次等冷却结束并复位目标位置，记录实际距离、朝向与 HP。必要时先恢复目标生命，
   保持同一类型、同一姿态。AK47/M870 扫描箱边界不同，不要求所有距离都命中。
3. 关闭 `/tacz rdebug meleediag 0`，保存 BDS `logs/console.txt`。在项目目录运行：

```powershell
python scripts/summarize-melee-diag.py "C:\path\to\BDS\logs\console.txt"
```

不传参数默认读取当前目录 `logs/console.txt`。Python3 标准库，UTF-8（可带BOM），剥ANSI。
表格逐 sequence 列出 gun、target、stage、r、degrees、L、halfAngle，并按 stage 计数；
inner 提示“贴脸，r<L”，angle 提示“夹角超半角，检查朝向或眼位”。统计只包含已记录目标；
target budget、无目标、overflow、缺 resolve 单独提示，不将缺日志解释为命中或失败。
服务端重启 actionSequence 会重新开始，应分次日志运行脚本。

## 离线验证方式

`tests/MeleeDiagnosticTests.cpp` 原样保留0.4.58 hit函数体作 oracle；固定seed459的100000个
随机点，加78个 nextafter 几何/严格半角边界及55个非法/极端点，共100133组。
每组比较 hit、evaluate完整诊断、evaluate快速路径的返回值及 LOS 回调次数；
额外覆盖首失败优先级、nan、r=L、严格角度等号、两枪贴脸正前方、32行与8目标预算。
现有 M1 Java 标量20000点与 M3 多目标/伤害顺序回归保留。
`python -m unittest discover -s tests -p test_melee_diag_summary.py -v` 验证合成ANSI/UTF8日志、
多目标/多枪/全阶段/nan/截断/坏行/缺汇总/CLI。最终构建、测试及hash见工件 evidence。

合成日志摘录（非实机证据，完整字段样例保存在 evidence/synthetic-console.txt）：

```text
[meleediag] target sequence=2 tick=102 player=-5 gun=tacz:m870 target=-42 type=minecraft:zombie stage=angle L=2.250 rangeAngle=30.000 halfAngle=15.000 r=3.132 degrees=28.610 attackerEye=(0.000,1.620,0.000) targetEye=(1.500,1.620,0.500) pitch=0.000 yaw=0.000 forward=(0.000,0.000,1.000) dist=1.581 attackerBoxMin=(-0.300,0.000,-0.300) attackerBoxMax=(0.300,1.800,0.300) targetBoxMin=(1.200,0.000,0.200) targetBoxMax=(1.800,1.800,0.800) los=skipped
[meleediag] resolve sequence=2 tick=102 player=-5 gun=tacz:m870 targets=1 hit=0 damaged=0 overflow=false attackerPitchRaw_x=0.000 attackerYawRaw_y=0.000 attackerYawRaw_z=0.000
```
