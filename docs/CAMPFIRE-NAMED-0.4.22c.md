# 0.4.22c：named未初始化取证与实验（待复测）

2026-11-04，基线`530d5ed`（b）。用户部署hi2/RTX后确认不再崩溃。
**未生成的具体根因仍未确认；c为诊断与collision-only隔离候选，不是已证明的修复。**
保持0.4.22；生产轨迹、原尺寸远距、透明度及三后端均未验收。

## 事实与证据等级

| 证据 | 结论 |
| --- | --- |
| hi2 breadcrumb，595行，sample1 | JSON1843字节、纹理719字节读出；map准备、API前后、submit.return均到达 |
| latest.log:40405，17:02:31.641 | namedRequests=70，observedNamedAppends=0；void返回不代表创建成功 |
| latest.log:40406，17:02:31.993 | 20tick且1秒无应答，后续回退native enum |
| latest.log:40440起 | nativeFallbackAppends=30等；用户看到的短距离/半透明烟属于回退 |
| b前12次capture均match=false | 采样未看到正式identifier；单靠12次不能证明全引擎从未创建它，70/0说明没有观察到请求append |
| 原probe同hook/API/map路线已有成功append | 一条named路径可用，定义/identifier、参数及调用阶段仍不同，注册/编译/覆盖/调度均未排除 |

实际只读配置为
`C:/Users/MRUIAW/AppData/Roaming/Minecraft Bedrock/Users/7232932124006255807/games/com.mojang/minecraftpe/options.txt`：
`content_log_file:0`、`content_log_gui:0`。用户/Shared的NonAssertErrorLog.txt均为空；
Roaming logs仅correlation文件，hi2隔离目录、常见logs/logging及旧UWP LocalState未找到
本轮内容错误日志。未改配置；关闭期间的解析错误不能事后恢复。

既有hi2只读反汇编：emitter create `0x14216ba90`检查effect-info及其`+0x70`，缺失则返回
无效句柄。它说明API返回但不初始化存在可能路径，**不是本次运行命中证据**，不能认定
registry为空。未打开IDA、连接进程或调用RVA。

## 定义核对与预检边界

官方collision：enabled为bool/Molang，collision_drag/coefficient_of_restitution/
collision_radius为数值，半径≤.5，expire_on_contact为bool。原true/0/0/.125/false
符合这些声明，没有证据证明键/值非法。

本机1.26.40.05可读vanilla：villager_happy.json在dynamic三轴直接Math.random；
dragon_breath_fire.json结合particle_age；ink.json寿命用变量；arrowspell.json、
lava_particle.json有碰撞字段；water_drip.json/witchspell.json有bool expire_on_contact。
campfire_smoke_tall.json用age/lifetime驱动size，原probe已有age/lifetime tint淡出。

hi2精确原版为`data/resource_packs/vanilla/__brarchive/particles.brarchive`：
16字节头+115个256字节目录项，entry17=campfire_smoke_tall.json，payload相对12373，
length573，绝对0xa365，开头7f4d4342。可提取identifier、particles_alpha、纹理、UV及size表达式。
未完整native反序列化，数值语义主要以可读安装版比较，不把片段当完整schema证明。

生产及八项活动RP预检检查format/identifier/render契约、one-shot、向量长度、Molang输入
类型及collision未知键/数值/半径/bool，日志明确
`nativeRegistry=unverified MolangCompile=unverified`。它是本项目结构约束，**不执行Molang
编译/原生registry查询，不替代Bedrock完整schema**。测试特意证明错误Molang字符串仍可
通过结构检查，避免误报为引擎接受。

## 一次部署、一条命令

`/taczparticle trailtest`复用probe owning-tick/API及现有AmmoInitialize观察。
每进程至多一轮、8请求，每20 client tick一次；窗口200tick或10秒先到即停。
沿用8个lease/64次进程请求预算及生命周期取消，无实验fallback。
固定起点世界+Z四格、player位置+Y两格；life5秒、sizeScale1、速度/Gaussian0，
变量加速度(0,-.0012,0)。无需逐个目测实验烟。

| index | effect | 增量变化 |
| --- | --- | --- |
| 0 | tacz:smoke_probe | 原probe控制，JSON不改 |
| 1 | tacz:trail_exp_0 | 仅probe变量名换trail变量名，独立identifier |
| 2 | tacz:trail_exp_1 | 寿命去clamp |
| 3 | tacz:trail_exp_2 | size去scale变量乘法，数值不变 |
| 4 | tacz:trail_exp_3 | 正式随机水平加速度/固定重力 |
| 5 | tacz:trail_exp_4 | 正式Java alpha表达式 |
| 6 | tacz:trail_exp_5 | 添加b原collision，其余与5相同 |
| 7 | tacz:trail_campfire_signal_smoke | 正式identifier，组件与5完全相同，collision关闭 |

各定义独立加载，前项未append仍继续。首次成功→失败是候选，不是单轮因果证明，每步
也更换identifier。控制也失败时先查资源栈/注册/环境；exp4成功、exp5失败、正式成功时
碰撞相关问题是强候选；exp4成功而正式失败则优先查identifier覆盖/注册。全成功但RPG
失败说明定义在probe路径可用，生产上下文/参数/调度仍需追查。

实际effect+probe token同时匹配才记capture/append。正式identifier实验不带trail token，
不得计为生产应答。最终8份phase=result记录captured/appended；中断时只有已发项结果，
summary的planned/scheduled/requests/reason区分未发完与未初始化。

生产c**只移除collision**，保留随机游走、重力、寿命、尺寸、blend和末段alpha；可能穿墙，
没有live证据证明解决未生成。原collision留在exp5；scripts/trail-experiments.py可重建变体，
测试对实际JSON逐阶段比较。

## alpha、材质与距离

life5的alpha=.95-.3*max(0,age-max(0,life-3))：age0–2=.95、3=.65、4=.35、5=.05。
末60tick每tick减.015对应3秒减.9，端点一致；连续求值与Java离散age++/移除先后有约
一个tick差，短于3秒从出生淡出。纹理alpha、材质、fog/RTX也影响观感，tint .95并非
纹理覆盖区域95%不透明。

可读原版tall campfire无tint组件，size随age变化、life9、y加速度+.4，材质particles_alpha；
hi2精确归档亦含particles_alpha。可读安装版materials/particles.material中alpha用ALPHA_TEST，
blend启用Blending且禁用depth write/culling。旧材质文件不能证明hi2 RTX全部shader行为，
本轮未测原生enum实际逐粒alpha，不能等同JSON默认。c保持已验probe的blend以保留平滑
淡出，不用alpha-test/alpha>1掩盖未生成。

回退恢复旧radius32门，已有日志解释短尾迹；新named代码不套该门。实际仍受弹丸原生
驻留、引擎可见性、fog/深度/投影尺寸影响；未确认global/非global某个引擎剔除常数，
named API也无本轮可设置的isGlobal参数。8倍probe约257格可见只证明该样本，不保证原
尺寸.3–.6在40+格可辨。同FOV/分辨率下投影尺寸约正比size/distance；连续采样增加覆盖
和重叠，有助辨认，但不取消剔除、不保证亚像素对比。先证正式append；本轮不加距离缩放。

## 同步诊断、最少复测及交付

保留前12生产提交；新增独立前12个不同initializer effect名，全名去重。只在生产pending
或probe活动时读名字，不读全局E/P数量。实验另最多48条：8资源+16 API+最多16 capture/
append+8结果，begin独立；WriteFile/FlushFileBuffers和WRITE_THROUGH不变。实际writer测试
覆盖去重/上限/最后结果持久化。同步flush影响时序，本轮不作性能验收。

1. 用户/主代理部署c client DLL/PDB及完整RP（含6变体），一次即可。
2. 建议先在设置→Creator开Content Log File/GUI，再由用户重载资源/进入世界捕获下一次
   加载错误；Profile显示准确路径，Windows常见`%APPDATA%/Minecraft Bedrock/logs/`。
   GUI启用后Ctrl+H看历史，本代理未改设置。
3. 开阔处执行`/taczparticle trailtest`，正常运行约10秒至summary，期间不切世界/重载/stop。
   卡顿/暂停可能未发完8项，按summary判断，不能直接当定义拒绝。
4. 同后端开一发RPG，返回breadcrumb、latest.log及本次ContentLog（如生成）；生产append>0
   后才评价新定义透明度/远距。

Windows x64 server Release先构建stage，随后最终client Release；全部464测试/1,254,204
断言通过。文件CRLF；版本0.4.22。产物：
`C:/Users/MRUIAW/AppData/Local/Temp/opencode/trail-campfire-0.4.22c-artifacts`，server/client
各含tacz DLL/PDB/manifest及packs，证据/说明另存，SHA256SUMS.txt全文件校验。
未部署/启停游戏/push/合dev/改用户设置或存档/碰hi3或他人IDA。

| 产物 | SHA256 |
| --- | --- |
| client tacz.dll | `93AE8FF8B711AEE87DFEE3847B0A80A5CF7B09BE90AEC31E369B651FBBE66035` |
| client tacz.pdb | `996C75B851151C0A1DC0323DF78EB5E6C399E9E97221761BDEB6E5439924DE55` |
| server tacz.dll | `F7BC315DBB9D4ECBFA2637FA43A6389A7E3A836952CC193220044433019FE041` |
| server tacz.pdb | `3F03CC45D84B6FD3C893D5B08ACBD646F7AD0A6D08D9603E5C4548FDA926D43D` |

DLL/PDB配对已核对GUID与age；client age10、server age8，保留各自匹配PDB。

## 官方参照（2026-11-04核对）

- [Content Error Log](https://learn.microsoft.com/en-us/minecraft/creator/documents/contenterrorlog?view=minecraft-bedrock-stable)
- [Particle Motion Collision](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_motion_collision?view=minecraft-bedrock-stable)
- [Particle Motion Dynamic](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/particlesreference/particlecomponents/minecraftparticle_motion_dynamic?view=minecraft-bedrock-stable)
