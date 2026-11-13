# 0.4.65：C 键爬行意图（B+D，默认关闭）

0.4.64 BDS 已证实：开阔地 AuthInput 位 40 虽正常注入并到达，服务端 Crawling 始终为 false。本版本按已批准的 B+D 方案新增可选意图通道，服务端通过 MCAPI `SynchedActorDataAccess::setActorFlag` 写 `ActorFlags::Crawling`。开关默认 0；旧 try 的纯决策 `src/gun/CrawlTrial.h` 保持字节相同。

## 设计与边界

包只有 `desired: bool`、`sequence: int64` 两个字段，`Optional=true`，可靠有序；客户端序号进程内单调增长，开关重置、换世界不归零。发送子客户端由已有包头 `mSenderSubId` 标识，不接受包体自报玩家身份、枪、位置、资格、碰撞尺寸。

服务端包 handler 不在分发线程读 ECS：只复制网络标识、已由服务端 tick 绑定的世界/玩家指针等值 token、runtime、维度、subId、generation 和两个字段，入总量 128、单人 16 的有界队列。已有 `HitInput.cpp` 的 `ServerLevelTickEvent` 回调调用执行器，**相位是 pre-native-subTick**，在服务端线程重新通过 `_getServerPlayer(network, subId)` 解析玩家，检查玩家、世界、维度、runtime 与 generation 完全匹配后才接受意图；无已绑定发送者、scope 不符、非正/不递增序号、进入不足 10 tick 均拒绝。序号高水位在死亡、换维度后保留，断线结束连接账本。拒绝也消费已检查的新序号；退出绕过进入冷却和资格门禁。

每个 `desired=true` 玩家每 tick 重判：存活、非旁观、非乘坐、非游泳、在地面、非睡眠/滑翔/跳跃；实际主手为 TACZ 枪时必须在 common gun registry 中存在且 `can_crawl=true`（枪包默认 true），非枪物品按服务端 `config/crawl.json` 的 `enableCrawlWithoutGun`（默认 true）。该文件沿用现有模组 config JSON 读写方式，另有 `enableCrawl`（默认 true）；客户端命令开关仍默认 false。配置在模组启用时读入。未增加 reload、bolt、ADS 的统一禁入项。Java 自旋攻击暂无独立 Bedrock 对应判定，列为已知映射差异。

`desired` 是客户端意图，`ownedIntent` 只在本执行器把 false 写成 true 后建立。持有时每 tick 复写 true，对抗原生清除；失败、退出、死亡、换维度、断线、服务端停止/模组禁用时释放，只清自己写入且安全站立的 flag。原生低顶已为 true 时不取得 ownership；进入低顶后交还原生，不在退出时强清。

净空优先使用 `PlayerInputRequestComponent.mUnblockedToStand`。服务端无此组件时，用首次写入前读取的实际站立 AABB 高度，通过现有虚函数 `BlockSource::fetchCollisionShapes` 查询站立空间（脚底小幅内缩以避免地面接触）；缺失尺寸/区块则保守交还原生。只查询、不改变 AABB、方块、游泳标志或眼高。净空查询对特殊碰撞形状和旁观/载具过渡的准确性仍需实机；未知净空导致释放不强清时依赖原生自动起身。

客户端 `/taczcrawl intent 1|0` 只在启用后处理 C，沿用现有 melee/unload 冲突、修饰键、文本框、HUD/焦点与生命周期门禁。默认 toggle（按 C 进入、松键保持、再按 C 退出），`/taczcrawl intent hold 1|0` 切为 hold（松键退出）；切模式先发送 false。输入线程只记录有界按键边沿，资格与游戏姿态在现有客户端 tick 读取；失焦、UI、死亡、换维度、离开世界主动发 false 并清状态。传输已断开时只能记录发送失败，服务端断线清理兜底。开启 intent 自动关 try；intent 开着时拒绝重新启用 try，避免位 40 同时注入。

没有新增 hook、RVA、LL 符号、手写修饰名或 MCNAPI 调用；新增 setter 是 SDK 已公开 MCAPI。沿用 HitInput 已有换维度 hook 的清理入口，没有新 hook 定义。

## 消费者与待实机问题

`src/gun/NativeCrawl.h` 的 `isCrawling && !isSwimming` 为共同入口。`GunAnimation.cpp` 的 LIE/动画、`ClientRecoil.cpp` 镜头倍率、`ClientAim.cpp` pitch 限制与服务端 `Shooter.cpp` 散布/后坐力分类已读此原生标志。只要原生标志同步到客户端，既有消费者即可读取，不另造 C 键姿态。是否实际同步给所有者/旁观者、消费者时序、客户端预测是否冲突均需实机。

**没有证据证明只写 Crawling 就会更新碰撞箱、眼高或本地预测。** 不手拼尺寸，不调用不可用 size/pose thunk；本版本是默认关闭的行为验证。原生是否在下一个 tick 清标志，以及 pre-native-subTick 写入能否可见到足够长时间，必须由读回与双端实测回答。

## 独立日志与判读

双端 `[crawl-intent]` 不依赖 `/taczcrawl diag` 或服务端探针开关。记录包发送/收到/拒绝，服务端每 tick 的 canCrawl 分量、ownedIntent、protectedNative、写入前后读数、AABB 高度/眼高（缺失明确 unavailable），客户端 nativeCrawl 及资格分量。每 2 秒状态行包括 heldTicks 与 suppressed。每个会话详细行最多 2048、每秒最多 64、状态最多 45 行，复用 `CrawlObservability.h` 预算及与 crawlprobe 共用的进程限速（128 行/秒，普通 96）；预算耗尽仍执行行为，不重放缺失日志。客户端重新开关重新计预算；服务端生命周期重新计预算，按键/包不能刷新预算。

服务端每次写 true 后，**下一 tick 写入之前**记录 `event=readback previousWriteTick=... nextTickCrawl=...`，heldTicks 为连续读回 true 的 tick 数，false 归零。日志不把服务端 localMonotonicMs 与客户端相减。`python scripts/summarize-crawl-probe.py console.txt latest.log` 输出新增 `intent-events`：按服务端 world/runtime/dim/subId/sequence 分组，不跨 scope/序号拼接保持时间。

| 判读 | 证据与局限 |
| --- | --- |
| `intent=held` | 至少 20 个连续 serverTick 的下一 tick 读回 true；不能据此证明碰撞箱/眼高正确 |
| `intent=cleared-by-engine` | 出现下一 tick 读回 false，即使当 tick 又写成功；说明两个采样点之间被清掉，不定位具体原生系统 |
| `intent=rejected-by-checks` | 记录身份/scope/序号/冷却拒绝，或 canCrawl=false；查看 reason 与分量 |
| `intent=no-intent` | 无服务端可归属意图/写入证据，或连续读回不足；仅描述日志证据，缺样不证明用户没按 C |

合成样例（不是实机结果）：

```text
[crawl-intent] side=client event=send sequence=1 world=1 runtime=55 dim=0 subId=0 clientTick=20 packetDesired=true reason=key
[crawl-intent] side=server event=receive sequence=0 world=1 runtime=55 dim=0 subId=0 serverTick=100 packetSequence=1 packetDesired=true
[crawl-intent] side=server event=execute sequence=1 world=1 runtime=55 dim=0 subId=0 serverTick=100 desired=true ownedIntent=true canCrawl=true reason=none write=true before=false after=true aabbHeight=1.8 eyeHeight=1.62
[crawl-intent] side=server event=readback sequence=1 world=1 runtime=55 dim=0 subId=0 serverTick=101 previousWriteTick=100 nextTickCrawl=false result=cleared-by-engine heldTicks=0
intent=cleared-by-engine reason=next-tick-readback-false
```

`tests/CrawlIntentTests.cpp` 覆盖进入/逐 tick 保持/各资格失败/退出/低顶 ownership/冷却/序号/离线/换维度/关闭及输入 toggle/hold；Python 合成日志覆盖 held、引擎清除、拒绝、无意图、缺样、跨维度/序号与预算缺失。测试不能替代游戏物理与预测验收。

## BDS 实机步骤

1. 使用同版本两端 DLL，记录 SHA256、MC/LL 与枪包版本；保留默认关闭先确认原有动作正常。分别执行 `/taczcrawl intent 1`、`/taczcrawl intent status`（客户端），不需要开 probe。启动 intent 时旧 try 应自动关。
2. 开阔地空手按 C，观察是否趴下、持续至少 3 秒；松键应保持，再按 C 应起身。核对动画/镜头/视角限制、移动、实际通行高度、眼位与第三方观察者。使用持枪重复，并比较不同枪及 can_crawl=false 枪。
3. `/taczcrawl intent hold 1`，按住进入、松键起身；快速连按、冷却内退出、失焦、聊天/背包 UI 也要退出；不要把 toggle 的松键保持误当失灵。
4. 在已成功原生爬行的低顶下开关/按 C，原生应不受干预；主动爬行进入低顶后退出 C 仍允许低顶原生姿态，离开低顶应能自然站起。分别空手/持枪、切枪、切到禁爬枪、跳跃、游泳/上岸、睡眠、乘坐、滑翔验证资格退出。
5. 死亡/重生、换维度、退世界/重连后无旧 desired；开启 intent 后尝试 `/taczcrawl try 1` 应提示先关 intent。`/taczcrawl intent 0` 后恢复旧行为，需要时可独立启用旧 try。
6. 保存双端日志并运行汇总脚本；读回 false 时不要仅凭当 tick after=true 判成功。分别记录“flag 保持”“owner/他人同步”“动画/镜头/pitch”“AABB/眼高/预测纠正”的结果。若需新 hook 才能解决，停止并上报，不扩展本轮权限。

工件目录：`C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-intent-artifacts`。本轮不部署、不启停 BDS/客户端、不 push、不合并 dev、不改用户存档。
