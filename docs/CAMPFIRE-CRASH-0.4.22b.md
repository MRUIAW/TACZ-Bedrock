# 0.4.22 首发 RPG 崩溃：转储定位与修复（待复测）

用户在 hi2 / RTX / `tacz:rpg7` 第一发可复现进程退出。**本轮根因已定位并修复代码，
未部署、未复测、未验收**；版本仍为0.4.22，b只是修复产物/诊断标记。
补充时间线：最后日志为16:22:32.878的recoil-shot（计数shot=2），崩溃约16:22:33；
不把该计数擅自解释为“第二次粒子提交”。旧汇总需要20tick且1秒，缺席不代表路线没进入。

## 证据与真实调用栈

转储：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/campfire-crash-evidence/campfire-crash-0422.dmp`。
EXCEPTION_ACCESS_VIOLATION，thread90156，写地址0，game基址`0x7ff62e980000`。
只读PE与`.pdata/.xdata`解栈；没有连接/修改任何IDA会话、读取IDB或调用游戏RVA。

采用 hi2 **实际部署** DLL：SHA256
`7703A92E307B512A26B030829831CA42B000B8E67E9DFC30E660B5F8403A191B`，
其 RSDS 与 hi2 `tacz.pdb` 均为 GUID `61089303-8EDA-4679-A8DD-FEDDBB96104F` / age405。
本地旧 temp client 产物实际是`202F…3CDC`，不是该DLL；没有混用它的PDB。
game SHA256：`e3bd6b85f5f37c7814b131ba4e0c412957397e2804b71871e6180c773f69605b`。

下表为按异常上下文和每帧unwind codes恢复的帧，不是扫描栈上“像地址”的值。
偏移均为**模块RVA**；源码行指首发构建，inlined行共用同一物理帧。

| 帧 | 模块+RVA | `.pdata`函数边界 | 解析 |
| --- | --- | --- | --- |
| 0 | game+19319e0 | 1931940–1931ca2 | `ResourcePack::getResource(Core::Path const&, std::string&, int) const`，断言故意写0 |
| 1 | game+14c0289 | 14c0110–14c031b | 资源包选择/读取内部路径，直接call帧0 |
| 2 | game+14c00f2 | 14c00d0–14c010e | ResourcePackManager的load包装路径，直接call帧1 |
| 3 | tacz+29eb6f | 29e6c0–29f407 | `checkResources:66`内联于`CampfireTrail::submit:106`，第二次读取纹理 |
| 4 | tacz+28ab4d | 28a0a0–28b6d4 | ammo `particles:304`内联于`step:349` |
| 5 | tacz+28c872 | 28c5c0–28cbeb | ammo `beforeDrive:487` |
| 6 | tacz+264891 | 264020–2657ab | bullet tick:219/220及`State::tick:161`内联 |
| 7 | tacz+2ddc3c | 2dd9e0–2ddd2a | `SoundCleanupTickHook::detour:96` |
| 8 | LeviLamina+1dabc7 | 1dab80–1dabce | hook转发边界；以下为游戏tick调用者，不冒认无PDB的函数名 |
| 9 | game+1171488 | 11713d0–117180d | 游戏上层（无匹配游戏PDB，不命名） |
| 10 | game+26b2ce9 | 26b2c20–26b2d2a | 游戏上层 |
| 11 | game+19d83f3 | 19d7d90–19d9a45 | 游戏上层 |
| 12 | game+5da7e55 | 5da7b30–5da8b6f | 游戏上层 |
| 13 | game+887a97 | 8878e0–887cab | 游戏上层 |
| 14 | game+81f916 | 81f8c0–81f980 | 游戏上层 |
| 15 | game+7da009 | 7d9e40–7da2e6 | 本次有界解栈到此，不作更深推断 |

例如首帧RSP`f25757d210`，按unwind恢复的返回槽为`f25757d288`，不是先扫描到的
`f25757d230`。后者的game+ebc27f7是断言函数名字符串地址。
扫描候选`tacz+388471`是纹理字符串、`+3883d0`是Resource常量、`+38664d`是`"driver"`；
`+160a8f`虽解析成`operator delete[]`，却不在恢复的帧中，不能报成析构崩溃。

## 确凿根因：把已装有JSON的字符串再交给原生load

game首选镜像VA以`0x140000000`为基址，故障点为`0x1419319e0`：

```asm
14193197e  cmp qword ptr [rsi+10h], 0 ; std::string::size
141931983  je  1419319eb
...        ; 调断言处理器，返回true
1419319e0  mov dword ptr [0], 0deadc0deh
```

同函数的静态字符串明确给出`resourceStream.empty()`、
`The input stream should initially be empty when loading '%s' from '%s'.`，
以及`ResourcePack.cpp:175`和完整`ResourcePack::getResource`签名。
**没有证据表明某个对象为空；这是断言主动向绝对地址0写DEADC0DE。**

转储RSI指向本次输出字符串，size=**1843**、capacity1855；堆内容未包含在dump中，
不伪称读到了内容。部署RP JSON为1892字节，去掉CR恰好1843字节。
首发代码先`loadText(..., bytes)`读JSON并解析，再不清空地`load(texture, bytes)`。
部署DLL调用点`+29ea53`与`+29eb62`均将同一个`[rbp+e0]`地址放入R8作为输出，
两次调用间没有clear；第二次return PC恰是`+29eb6f`。资源路径长度36，也与
`textures/particle/campfire_smoke.png`一致。断言条件、上下文、源码和返回PC互相吻合。

**修复**：两种读取都经过生产共用的`readResource()`，在真正调用loader前清空输出，
包括前一次失败但留下部分内容的情形。没有仅靠catch吞掉断言或绕过资源检查。
synthetic回归测试使用这个实际生产helper，连续模拟JSON、PNG、失败部分内容再重读，
要求每次loader入口都为空；不是另写一份镜像预检。

## 其他嫌疑的核对结果

### 上下文、线程、锁与provider（源码强证据 + 本次unwind确凿路径）

`GunSound.cpp:94–96`先让`ClientLevel::$_subTick`的`origin()`完整返回，再sound cleanup、
bullet tick。`BulletExperiment.cpp:178`先`ammo::beginTick(level)`运行probe；随后才在
bullet状态锁作用域中迭代bullet，`b.tick`的本模组lambda调用`ammo::beforeDrive`。
生产采样发生在写actor位置/插值器之前，不是actor原生更新回调，更不是emitter创建回调。
本次unwind吻合后一条路径，没有夹入particle/ActorAnimation的native调用帧。
二者在同一owning POST-subTick线程、同一bullet tick的不同阶段；没有依据把生产发射
搬到另一线程或新增hook。也不声称仅凭这段代码排除了所有外部native锁。

两条路径都在ammo的`std::recursive_mutex`持有期间运行named API。
probe另持有自己的recursive observer mutex，但在dispatch前unlock、返回后relock；
campfire在准备/计数时短暂锁自己的`std::mutex`，资源读取和dispatch均不持有它。
campfire所在driver路径还持有bullet状态锁，probe所在beginTick则在该锁作用域之前。
`AmmoInitialize`不锁ammo或bullet：原生enum请求是thread_local；probe capture/observed
仅用probe锁；campfire observed仅用campfire锁；boundary观察是独立try-lock且不跨origin。
因此同线程同步重入不需要再次获取caller的非递归锁，worker观察也不等待caller持有的
ammo/bullet锁。breadcrumb自己的锁逐条释放、不跨native。**当前没有该链路死锁证据**；
没有为此释放ammo锁后继续使用Visual引用之类的高风险重构。

probe的provider来自`beginTick`参数`ClientLevel& level`，经client owning/level一致检查；
生产从`actor.getLevel().mParticleProvider.get()->mParticleSystemInterface.get()`取得，
经actor runtime/unique/dimension及`client->getLevel()==&actor.getLevel()`检查。
均取同一owning level的相同typed字段，而非两个不同来源的接口。新增tid和前后检查点
用于下一轮实测确认时序；本次尚未调用该接口，不能以此次断言指认provider失效。

| 项目 | 证据等级/结论 |
| --- | --- |
| actor/client/level检查、新增beforeDrive return | 本次栈已越过检查进入submit；不能解释当前断言。保留原检查，不改门禁 |
| 资源预检与probe的差异 | **确凿**：probe的`issue()`不执行这组RP的loadText→load预检；生产新增此预检却复用了非空输出。与本次真实崩溃链完全一致 |
| ResourceLocation/文件系统/线程 | SDK26.51.9为`ResourceLocation(Core::PathView, ResourceFileSystem)`，UserPackage=0；部署调用构造时R8d=0。loadText已成功返回且JSON可解析，随后typed load传同一输出指针并进入资源读取。根因是非空输出，不是本次路径/枚举/ABI或线程猜测；不泛称已证明任意线程资源访问安全 |
| Molang构造/复制/clear/填参 | 与ParticleProbe相同native-owned空数组反序列化、Float sentinel、复制/clear/读回方式；参数名/集合不同。生产source原本比probe更早析构，但副本独立性已有检查。本次在这些步骤之前崩溃，未改变source寿命来掩盖问题 |
| addParticleEffect | 与probe相同typed void API/位置/Molang参数；本次未到达。不是“API返回后粒子线程崩溃” |
| capture/observed/size | 本次该生产效果未提交，不是这条栈。新增pending原子门：没有本模组待初始化请求时，不再对所有原生粒子查询effectName；匹配后才读其Molang。只缩小观察范围，不改origin或append |
| JSON碰撞/随机/alpha/寿命/UV | 本次直接原因无证据指向它们；原样保留，避免把确定的资源修复和不相关外观变化混在一起。仍未获视觉验收 |

原版对照限定于安装资源目录，不改安装内容：hi2 vanilla使用
`data/resource_packs/vanilla/__brarchive/particles.brarchive`，campfire记录为MCB编译内容，
没有完整反序列化该记录，不能当成已读取其松散JSON。
本机1.26.40.05安装版vanilla有113个`format_version=1.26.10`的可读JSON：
`campfire_smoke_tall.json`同纹理、12行UV/particle_random_2、collision_radius；
`arrowspell.json`等在dynamic加速度里用Math.random并同时有碰撞/颜色；
`ink.json`寿命为变量；`mycelium_dust.json`等初速度为数组。官方格式亦支持本定义各键。
这说明“这种键必然非法”的猜测不成立，不保证每个RTX运行效果正确。

## 同步breadcrumb：下一次直接看哪里

LeviLamina **v26.51.9** `Logger::printStr`向线程池execute排队；`flush()`只是flush sinks，
不join消息队列，所以`info(); flush();`也不能保证刚发出的消息已入文件。
独立writer在`getDataDir()`下追加：**`mods/tacz/data/campfire-trail-breadcrumb.log`**。
Windows `GENERIC_WRITE`打开、seek到末尾、每条`WriteFile + FlushFileBuffers`，使用
WRITE_THROUGH，不经过异步logger。初始化失败则named保持关闭，走原生路线。

```text
[trail-breadcrumb] run=... pid=... seq=... utcMs=... tid=... sample=1 token=0 stage=resource.load.before outputBytes=0
```

每进程仅前12次submit尝试完整取证，另最多12次route入口/校验、12次尚未确定effect的
capture尝试；不会因换世界/重载重置额度。token绑定异步capture/observed，各阶段去重。
后续只有原有低频汇总；一次进程保留一个文件句柄，卸载/退出关闭，旧会话不截断。
同步flush会影响前12次的时序/开销，此轮不能拿它做帧时间性能验收。

覆盖route进入/client查找/驻留校验/provider、submit、资源manager/构造/读取/析构、
JSON parse、Molang Json构造/反序列化/复制/clear/逐参数/析构、API前后、capture命中、
initializer origin/size前后以及observed。原API时间统计排除调用前后的flush本身，
同步initializer内的诊断若发生在API中仍会计入耗时，不伪称纯原生性能。

如再崩，取**最后一个run**，按seq结合sample/token/tid看最后未配对的`.before`：
`resource.load.before`缺after是纹理读取；`addParticleEffect.before`缺after是API区间；
`capture.hit`后size/origin缺after是初始化区间。只有`submit.return`而无capture/observed
不能单靠最后一行断言粒子线程故障，需结合新dump。OS写入/flush失败时无法保证文件完整。

## 再测

主代理审阅部署本修复后，RTX、同世界、同`tacz:rpg7`只先开一发。
确认不退出、烟迹出现，再看远段和淡出；若又崩，保留上述breadcrumb文件和新dump，
不要只截latest.log最后一行。版本/资源/预算仍为0.4.22原定义，不要求先做回收验证。
两端构建、测试及新产物目录见CHANGELOG；本次调查不部署/启停游戏。

## 构建与交付

- server x64 Release先构建并stage，随后最终client x64 Release；均成功。
- `xmake build -y tacz-tests`、`xmake run tacz-tests`：**460 tests / 1,254,049 assertions全过**。
  包括清空输出回归、额度/异步token去重、pending超时/取消与实际Windows同步writer测试。
- 修改文件统一CRLF，`git diff --check`通过；版本仍为0.4.22。
- 目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/trail-campfire-0.4.22b-artifacts`。
  `server/`与`client/`各含`tacz/{tacz.dll,tacz.pdb,manifest.json}`和`packs/`。
  `evidence/`保留解栈脚本/输出、反汇编和原版JSON审计；不复制dump进代码库。
  全文件校验见产物根目录`SHA256SUMS.txt`。

| 产物 | SHA256 |
| --- | --- |
| client tacz.dll | `D320670CEBEDE4FE7FD6887327E5CB2841DB30A3CFF1CEADD1CC21BC1627FA4D` |
| client tacz.pdb | `A5052CF13B27C9643C7C1590A4CC0795EB5A985AA3C49315EB91F92419030F7C` |
| server tacz.dll | `29B4D8A3BF048B1F158734207475FEADFD1E4228C710CE6AD4E434B6375210BD` |
| server tacz.pdb | `AA54781D41D29FD0F86E72B2B0F2B4300B4E758391A0BD0C0DCA7DC37A9611C8` |
| campfire JSON（未改） | `9BF5753667704395C31FF031A549957C14A60958A22D520D675E1680BE2FD7B4` |
