# 0.4.44 — 卸弹前置包可选性与 BDS 连接修复

## 现象与范围

0.4.42 引入、0.4.43 保留的缺陷：客户端连接 BDS 时被断开，提示：

```text
This server needs mods on the client that handle: ["tacz::net::UnloadResultPacket"]
```

卸弹主动入口本来就未接通，本修复不启用卸弹，不放宽身份/资格门槛。

## 根因与 SDK 证据

复核 LeviLamina **26.60.3**，本机 SDK：
`%LOCALAPPDATA%\.xmake\packages\l\levilamina\26.60.3\e3a0a9d742d44b83830e98abef0229d6\include\ll\api\network\packet\Packet.h`。

- 第 **47** 行：`Packet::Optional{false}`，继承默认值意味着必需包。
- 第 **123–134** 行：`detail::packetRegistration<Derived>` 调用
  `PacketRegistrar::registerPacket`，传入 `Derived::Side` 和 `Derived::Optional`。
- 第 **145–167** 行：`PacketBase` 继承
  `StaticRegistrationAnchor<detail::packetRegistration<Derived>>`，并具有
  `inline static bool sRegistered = ensureRegistered()`。没有手动注册调用不等于未注册。
- 第 **136–142、169–175** 行：`PacketHandlerBase` 用独立注册路径注册处理器。
  包类型注册不等于存在处理器。

server 配置的 SDK 包缓存子目录为 `82fcbbb50d8d4c1db9747f6043bc696b`；两端
`Packet.h` 内容相同，SHA256 为
`49363992a828e971426083a37733dd55c32225952c8ad14b25a50e8740af7e17`。

`GunPackets.h:6` 包含 `UnloadPackets.h`，双端编译都会自动注册卸弹包。
`UnloadResultPacket` 是 Side=Client 的必需包，但 client 中没有处理器，因而握手拒绝。
`UnloadRequestPacket` 同样缺少 server 处理器，也不能作为必需包保留。
此前“Deliberately UNREGISTERED”注释错误；调试包显式 `Optional{true}` 没有这个问题。

## 修复与防回归

- 两个卸弹包均显式 `static constexpr bool Optional{true};`，准确标注自动注册事实。
- 主动入口接通前不会发送这些包；未来接通时必须同时提供双端处理器，并重新评估
  Optional。**不添加空处理器来绕过握手**。
- 不改协议字段、编解码、Revision、hook、RVA 或 LL 符号。
- `src/net/PacketContract.cpp` 在两个 mod 目标中编译，新增：

  ```cpp
  static_assert(UnloadRequestPacket::Side == PacketSide::Server && UnloadRequestPacket::Optional);
  static_assert(UnloadResultPacket::Side == PacketSide::Client && UnloadResultPacket::Optional);
  ```

  `tacz-tests` 不链接 LL SDK 头，无法直接实例化这些包；因此用真实 SDK 支撑的编译期
  检查防止 Side/Optional 回退，配合双端构建，而非在纯逻辑测试中复制一份包元数据。
- `scripts/check-packet-handlers.py` 无构建依赖，检查所有 `src*` 和 `tests` 下的直接
  PacketBase 子类，按接收端目标匹配 PacketHandlerBase 子类。

## 全量排查表

按 `xmake.lua:119–136`：`src` + `src-server` 编译进 server 和 client（集成服务器）；
`src-client` 仅编译进 client。下面的处理器均在对应接收端目标内，未发现条件编译排除。
未显式声明 Optional 的包继承 SDK 默认 false；tests 中无额外 PacketBase 子类。

| Packet | Side | Optional | 接收端处理器及文件 |
| --- | --- | --- | --- |
| AimPacket | Server | false | AimHandler — src-server/server/Shooter.cpp |
| AmmoVisualPacket | Client | false | Handler — src-client/client/render/AmmoEffects.cpp |
| AnimationDebugPacket | Client | true | AnimationDebugHandler — src-client/client/animation/GunAnimation.cpp |
| BoltPacket | Server | false | BoltHandler — src-server/server/Shooter.cpp |
| BulletHolePacket | Client | false | Handler — src-client/client/render/BulletHoles.cpp |
| BulletPacket | Client | false | Handler — src-client/client/BulletExperiment.cpp |
| BulletPlacementPacket | Client | false | PlacementHandler — src-client/client/BulletExperiment.cpp |
| CancelReloadPacket | Server | false | CancelReloadHandler — src-server/server/Shooter.cpp |
| ChargeInputPacket | Server | false | ChargeInputHandler — src-server/server/Shooter.cpp |
| DebugAckPacket | Client | true | AckHandler — src-client/client/ClientProbe.cpp |
| DebugActionPacket | Server | true | ActionHandler — src-server/server/ServerProbe.cpp |
| DrawPacket | Server | false | DrawHandler — src-server/server/Shooter.cpp |
| FireSelectPacket | Server | false | FireSelectHandler — src-server/server/Shooter.cpp |
| HitDiagnosticPacket | Client | true | HitDiagnosticHandler — src-client/client/HitDiagnostic.cpp |
| HitFeedbackPacket | Client | false | HitHandler — src-client/client/ui/GunHud.cpp |
| HoleDiagnosticPacket | Server | true | HoleDiagnosticHandler — src-server/server/BulletSystem.cpp |
| ReloadPacket | Server | false | ReloadHandler — src-server/server/Shooter.cpp |
| ShootPacket | Server | false | ShootHandler — src-server/server/Shooter.cpp |
| ShootSprintPacket | Server | false | ShootSprintHandler — src-server/server/Shooter.cpp |
| SyncedShooterDataPacket | Client | false | SyncedShooterDataHandler — src-client/client/gameplay/ClientShooter.cpp |
| UnloadRequestPacket | Server | **true（修复前 false）** | 无；可选前置包，无主动发送入口 |
| UnloadResultPacket | Client | **true（修复前 false）** | 无；可选前置包，无主动发送入口 |

共 **22** 个包，修复后 **0** 个必需包缺少接收端处理器；未发现其它同类问题。

### 静态脚本用法

```powershell
python scripts/check-packet-handlers.py
# 也可在其它目录运行并显式指定仓库：
python scripts/check-packet-handlers.py --root C:\path\to\TaCZ-Bedrock
```

输出 Markdown 表格，末行为：

```text
22 packets; 0 missing required receiving handlers; 0 error(s).
```

已用不落盘的文本变异验证退出码：恢复卸弹包的旧默认值时返回 1，准确报告两个缺失处理器；
移除 HitFeedbackPacket 的客户端处理器，或将该处理器显式 Side 改为 Server，均返回 1。
当前树返回 0。复现脚本与输出随产物保存在 `evidence/checker-regression.py` / `.log`。

缺失必需处理器、无法识别的元数据、空扫描返回非零退出码；Optional 包允许无处理器。
它是静态文本分析，不运行 C++ 预处理器；仅覆盖本项目直接 CRTP 继承和字面量元数据风格。
注释/普通字符串被屏蔽，显式 handler Side 和双端构建目录纳入匹配。
若未来加入宏、别名、条件编译、特殊构建排除或复杂继承，需人工复核并扩展脚本；
**通过脚本不替代双端构建和真实握手验收**。

## 构建与验收

离线构建按 server/client 两种 `target_type` 运行 `xmake f -y -p windows -a x64 -m release`
和 `xmake build -y`，验证两端 `symbol_missing = 0`。由于 `tacz-tests` 为非默认目标，
必须显式 `xmake build -y tacz-tests`，然后直接运行
`build\windows\x64\release\tacz-tests.exe`；检查 EXE 修改时间晚于最后源码修改，
基线不少于 **619 cases / 13,663,603 assertions**。

产物暂存 `fix-unload-optional-artifacts`：client/server 的 `tacz` DLL/PDB/manifest、
packs、SHA256SUMS 与 evidence 日志。构建会覆盖 `bin\tacz`，每端构建后立即复制；
最终恢复 client 配置。没有部署、启动/停止游戏或 BDS，也没有进行实机握手验收。

本轮离线结果（2026-11-08）：双端 release 构建成功，`symbol_missing` 均为 **0**；
直接运行测试 **619 / 619 cases，13,663,603 / 13,663,603 assertions** 全部通过。
最新源码（本轮 CRLF 规范化后的 `xmake.lua`）UTC 时间为
`2026-11-07T19:03:00.1425635Z`，测试 EXE 为 `2026-11-07T19:05:34.6173892Z`，
确认不是旧 EXE。最终配置已恢复 client。DLL SHA256：

```text
client  79b864d818e03f4492f533bf4156e64880d5d59e3648f33b5aad27cbf617d54b
server  7a945a0a56c395e6fadc8dd6d125b181d6999bc7d89b476e1c312e931d502400
```

由用户在获准的测试环境执行：

1. 校验 SHA256，确认 BDS 使用 server DLL，客户端使用 client DLL，两端 manifest 和
   BP/RP header/modules/dependencies 均为 0.4.44，LL 26.60.3 / MC 1.26.60。
2. 连接 BDS：不得再因 `UnloadResultPacket` / `UnloadRequestPacket` 缺处理器而断开；
   保存两端日志、成功进入世界和重新连接结果。
3. 回归持枪同步、开火、命中反馈、装填、切换开火模式、开镜和枪包加载，检查其它必需包
   没有握手或处理异常。
4. 验证卸弹仍未接主动入口，没有新增按键、网络发送、返还弹药或声音；身份门槛不变。
5. 单人/集成服务器进入与退出世界也应正常；未来接通卸弹时另验双端真实处理器与
   Optional 契约，不能以本次可选化替代身份安全和结果匹配验收。
