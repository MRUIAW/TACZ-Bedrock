# Windows 粒子回收采样边界调查 — 0.4.20

2026-11-04，独立树 `particle-probe-0420`，起点 `721a818`，clean 且
`git merge --ff-only dev` 返回 Already up to date。**结果：同步前置条件未通过，
没有实现回收计数读取或专项命令，没有消耗新的 named 请求预算。**

## 对象与复核方法

只读目标：`F:\Games\Minecraft\LeviLauncher\versions\1.26.51.01-LeviLamina-hi2\Minecraft.Windows.exe`。
文件大小 311251456，PE timestamp `0x6aa482fd`，SHA256：

```text
e3bd6b85f5f37c7814b131ba4e0c412957397e2804b71871e6180c773f69605b
```

读取 PE sections/.pdata，以 Capstone 反汇编，关键 getter、caller、暂停分支和
render 调用另用 llvm-objdump 交叉核对。扫描 E8/E9 得到的候选必须回到函数内
核指令；不能将字节匹配或 .pdata 前一个条目直接当函数归属。未使用 IDA session、
游戏进程或 Education 同步推断。以下 VA 只用于这个文件的静态复核，禁止硬编码调用。

实际 SDK 为 client LeviLamina 26.51.9。prelink 能解析两个 engine getter 与
`tick(float,bool)` 名字，但生成的 import lib 不提供目标 RVA；下表的函数身份由
SDK 布局、ABI、相邻虚函数及数据流**强匹配**，不是有符号地址映射。

## 已定位的执行链

| 边界 | 当前 Windows 证据 | 能证明的范围 |
| --- | --- | --- |
| emitter E/P wrapper | `0x142160440..0x1421605b7` / `0x142160730..0x1421608a7`；从 emitter+0x570 取 engine | 内联查 engine+0x1100 / +0x1140；不是直接 engine getter |
| 直接 engine E/P getter | `0x1421605c0..0x142160722` / `0x1421608b0..0x142160a12`；RCX=engine、RDX=HashedString；命中读 node+0x40，未命中返回0 | `0x1446d1722/1734` 依次调用并比较20/500；没有看到保护 map 的锁 |
| engine tick | `0x14216d250..0x14216da85` | E 递减、移除析构、幸存 emitter tick、P 汇总/替换的同函数顺序 |
| tick 直接 caller | `0x1447f49a0..0x1447f74c5`，`0x1447f7021` 从所属对象+0x3c0 取 engine，`0x1447f7051` 调 tick | 该调用同步返回；不证明其他 render/job 或 create/clear 不并发 |
| tick 上两层 | `0x1404ba840..0x1404bd473` 在 `0x1404bb87a` 调上述 caller；`0x1404ba090..0x1404ba665` 在 `0x1404ba652` 调此层 | 再上一层含遍历和间接调用；尚未对应到覆盖 render 的调度/join 契约 |
| render effects | player 主 vtable `0x14e8de6b0` 的 +0x78，即 `0x14e8de728` → `0x1446d0c10..0x1446d0d5d` | 现有 HoleEffects 所选 override 的匹配体；origin 处理 context 和原生 effects，没有在此识别到 engine 排他保护 |
| render 父边界 | camera/player 的 render 槽+0xb8 → `0x144686e50..0x14468c073`；`0x144689a6e` 加载 effects 槽+0x78，`0x144689a75` 经间接分派调用 | 把已有 effects hook 连到 render 函数体；render 槽的上层发布、执行线程及 join 尚未闭合 |
| create writer | `0x1421667d0` 在 `0x142166864` 调 `0x14216ba90`；后者 `0x14216c92b` 查/插 E 节点，`0x14216c934` 递增计数 | create 与 getter 共享 E map；更上层 named 请求/初始化调度未完成排他证明 |
| clear writer | `0x14216b930..0x14216ba89` 析构 emitter，`0x14216ba5c/ba68` 清 E/P map | caller `0x1447fcb70` 在 `0x1447fcd73` 调 clear 后更换 BlockSource；另有删除链 caller `0x1421709e0`，生命周期排他仍待证 |

vtable 身份还由当前文件构造体 `0x1446970c0` 的 `0x1446971bb–1c2` 写入
`0x14e8de6b0`、SDK camera 虚函数次序以及相邻 override 体交叉核对。
复用了旧研究的地址线索，但上述关键体和指针在本轮 hi2 文件重新读取。

## 两个不能忽略的结果

getter 的 `const` 不代表完全没有写入。E getter 的命中路径包含：

```text
0x1421606f0: lea r15, [r12 + 0x10]       ; map key
0x1421606f5: mov qword ptr [rdi + 0x28], r15
0x1421606f9: mov qword ptr [r12 + 0x38], rdi
```

这与实际 SDK `HashedString.h:98–110,137` 的双向 mutable `mLastMatch`
缓存匹配；P getter 的 `0x1421609e5/9e9` 同样写缓存。因此即使临时创建查询名，
也不能据此放行并发查找：map key 本身仍可能被写。已有原生 getter caller
只表明原生某条路径使用它，不为新的 render 位置提供调用契约。

timestamp 在暂停检查前更新：

```text
0x14216d394: sub rax, qword ptr [rsi + 0xc0]
0x14216d39f: mov qword ptr [rsi + 0xc0], rdx
0x14216d3a6: test bl, bl
0x14216d3a8: jne 0x14216d9e5
```

E 在 `0x14216d51d` 递减，`0x14216d5a0/5da` 调删除析构；其后
`0x14216d874` tick 幸存 emitter，`0x14216d8d4` 写 total P，
`0x14216d8db–993` 替换 effect P map。顺序支持最后粒子归零与 emitter
移除可能隔一次更新，但不同 timestamp **不能单独证明两次非暂停模拟更新**。

## 确切缺口及本轮交付

缺少的是从 `0x1404ba090 → 0x1404ba840 → 0x1447f49a0 → tick` 到
`render 槽 → 0x144686e50 → effects 槽 → 0x1446d0c10 → HoleEffects origin 后`
之间、覆盖同一 engine 的所有 create/clear/析构及 getter 缓存写入的同步关系。
尚未识别可证明覆盖它们的 job 发布/完成/join，也未证明它们属于同一串行执行域。
这不是“已证明存在竞态”；是**尚无合法采样证明**。已有 shared_ptr 原子引用计数、
普通 NonOwnerPointer validity 检查、同一次函数中的 call/return 都不能补齐此缺口。

依照 [PLAN section 2](PARTICLE-INTEGRATION-PLAN.md#2-named-emitter-自然回收已找到的链和准确阻塞)
停止新增 native 读取；没有增加 hook、线程诊断、回收状态机、RP 或生产代码，
没有项目 build/dualRelease/test 重跑，没有游戏操作/部署/push/合 dev。
版本保持0.4.20，8/window、64/process保持原值。后续先补同步契约和正常更新标志，
再实现完整 token 对账及一次8粒专项；零基线、未知/迟到 token、scope-ended、暂停、
无渲染仍不能通过 drain。当前**没有可执行的回收专项命令**；已有
`/taczparticle status` 只显示旧探针状态，stream/lease 归零不证明 native 回收。

完整只读产物保留在本机
`C:\Users\MRUIAW\AppData\Local\Temp\opencode\particle-probe-evidence\windows-reclaim\`：
各函数 `VA.txt`、关键 `llvm-VA.txt`、`callers.txt` 及符号调查产物；
关键证据和脚本的 SHA256 已保存为 `SHA256SUMS.txt`。脚本为父目录
`windows-reclaim.py`。未把大型镜像、IDB、SDK 或宽泛 pattern 候选提交进仓库。
