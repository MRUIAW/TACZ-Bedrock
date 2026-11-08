# 0.4.47 — 持枪原生 crawl 的鼠标 pitch 限制

状态：**🟨 已实现待实机验收**。基线 `dev@51ac607`（0.4.44），目标 LeviLamina 26.60.3 / Minecraft Bedrock 1.26.60。分支 `feat-crawl-pitch`，worktree `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-pitch`。0.4.45 recoil push 与 0.4.46 invwatch 为并行任务，本分支不包含它们；不合并 dev、不部署、不启停游戏/BDS、不 push、不访问用户存档。

## Java 对照与设计差异

只读 `_reference/TACZ-1.2.0`，commit `618c927fe4b1a41ddbbfd11dfcb8af638ac570f0`；以下前缀为 `src/main/java/com/tacz/guns/`。

| 源码 | 语义与本版处理 |
| --- | --- |
| `mixin/client/MouseHandlerMixin.java:35–39` | 主手不是枪则原样调用；本端保留 world / 持枪 / exact player 的原样返回路径 |
| 同文件 `60–74` | 同步 ADS 进度计算既有 MDV / Expo 灵敏度，yaw 乘系数，pitch 先乘后限角；本端保持 0.4.39 公式和基准身份/时效条件 |
| 同文件 `78–88` | `!isSwimming && pose==SWIMMING`；以当前 pitch 限制输入，允许越界角向内恢复，不强行 snap；本端复用 0.4.43 的 `anim::crawling(world,client,player,gun)`，其内部读 `gun::nativeCrawl(isCrawling,isSwimming)` 的已采样值 |
| `config/sync/SyncConfig.java:37–39,115–119` | `CrawlMaxUpAngle=45`、`CrawlMaxDownAngle=30`，均 `[0,90]`；实际为 **sync 配置**，不是 client 配置。`config/client` 无这两个定义 |

设计第 4 节的输入顺序、默认值、范围、空手/recoil 边界与源码一致；本任务说明中的“Java 是客户端配置”与源码不一致。本端按已授权范围落盘到客户端 `aim.json`，不新增配置同步包，不将本地限角当服务端反作弊。Java 的主动 crawl operator 与 Bedrock 原生 flag 仍是 0.4.43 已说明的适配差异；本版不实现 C 键或覆盖引擎姿态。

## turn 单位、符号与换算

现有 `ClientRecoil.cpp` 使用同一 `LocalPlayer::_applyTurnDelta(Vec2 const&)`，`model::bedrockRecoilTurn` 将实际 look 角映射为 `(-lookPitch,lookYaw)`。已验的 0.3.15 实机证据见 [ADS-CAMERA-0.3.15](ADS-CAMERA-0.3.15.md) 第 1 节：提交 pitch `-.531189` 后，下一帧 actor 从 `-6.547424` 变为 `-6.016251`（差 `+.531173`，float 误差）；提交 yaw `+.160341` 后，actor 差 `+.160340`。这是**度、一比一、pitch 反号 / yaw 同号**，不是原始鼠标计数或弧度。26.60.3 安装 SDK 的函数签名 static_assert 继续成立；本轮无新实机/反汇编取证，不把历史证据写成 1.26.60 新测量。

当前 pitch 由 hook 的 exact `this->getRotation().x` 读取，SDK `Actor.h:185` 的 inline getter 读 `ActorRotationComponent::mRot`，与既有 recoil 诊断相同。负值向上、正值向下；`Vec2.z` 为 yaw。姿态值只复用动画的 world/client/player/gun 校验函数，不增加全局 primary-client 查询或 native owner 缓存。出 origin 前再校验 world token。

Java vanilla `MouseHandler.turnPlayer` 普通路径先把原始鼠标位移乘 `(sensitivity*0.6F+0.2F)^3*8`，再处理 invertY，把结果传给 `Entity.turn`；TACZ wrap 的就是该 `turn` 调用。`Entity.turn` 内才将 pitch 参数转 float 后乘 `0.15F` 得到度，再加到当前角。故 `.15` 是最后一段 input→degree 转换，不是 `0.6*sensitivity^3*8*0.15` 整体；普通路径完整系数含 `+0.2`，smooth/scoping 还会有不同预处理。补充核对的 vanilla 映射源码为 `https://github.com/mahtomedi/minecraft/blob/main/src/main/java/net/minecraft/client/MouseHandler.java` 与对应 `world/entity/Entity.java`，该外部 main 分支仅用于验证换算结构，TACZ 固定参考的 `.15F` 以本地 mixin 为准。

令 `c=currentPitch`、`U=up`、`D=down`，Java 已缩放 pitch 输入为 `j`，`k=double(float(0.15))`：

```text
Java:    lo = min(0, (-U-c)/k), hi = max(0, (D-c)/k)
         actualDegrees = clamp(j,lo,hi) * k
Bedrock: b = nativePitch * existingAdsSensitivity
         actualDegrees = -b
         limitedDegrees = clamp(-b,min(0,-U-c),max(0,D-c))
         originPitch = -limitedDegrees
```

由于 `k>0`，`clamp(j,a/k,b/k)*k = clamp(j*k,a,b)`，本端已是度，**不再除 `.15`，也不再乘 Java 的鼠标灵敏度系数**。只有既有 ADS 系数先作用于两个轴。例：`c=-40°`、native pitch `+20°`、ADS scale `.5`，先得 `+10°`，只余向上 `5°`，最终 origin pitch `+5°`；先夹后乘会错误得到 `+2.5°`。`c=-60°` 时 native pitch `+1°` 被挡，`-1°` 完整放行，零输入保持 `-60°`；不会立刻回到 `-45°`。下边界对称。

`src/model/CrawlPitch.h` 提供无游戏依赖的度规则、符号适配、配置规范化与 Java 输入单位参考函数。测试用独立 literal oracle 比较；允许 native float / Java 最终 float 累加的舍入差，不宣称跨引擎逐位等价。

## AimSensitivityHook 解耦与配置

只扩已有 turn hook，没有新增 hook/RVA/LL 符号/网络包。`recoil::isApplyingTurn(*this)` 仍在最前直接 `origin(delta)`；后坐力的 ADS modifier、CameraRecoil 曲线/镜头动画均保持原链路。空手/无有效世界/非 exact player 仍直接原样返回。

旧逻辑在 FOV base 不可用时直接返回；现改为仅令 ADS scale=1，然后仍执行 crawl 规则。有 base 时完全沿用 cameraWorld/client/gun/resources/resetSerial、1 秒有效期及 `aimingSensitivity` 的同步进度/Expo/MDV 逻辑，不修改 0.4.39 的 FOV 状态机。腰射或切枪后尚无 FOV 样本时，**只要现有 aim/动画的同身份持枪姿态快照已建立**，限制就生效。

沿用 `mods/tacz/config/aim.json` 的 enable 时加载、规范化写回和保留其它键的流程：

```json
{
  "hold_to_aim": true,
  "screen_distance_coefficient": 1.33,
  "zoom_sensitivity_base_multiplier": 1.0,
  "crawlPitchUp": 45.0,
  "crawlPitchDown": 30.0
}
```

两个新字段分别独立读取数字；缺失、非数字/null、非有限回退对应默认；有限越界 clamp 到 `[0,90]`，包括可表示为 double 但超出 float 的大值在转换前先 clamp。JSON 文本不允许 NaN/Infinity，非法 JSON 沿用现有整文件异常回退；离线测试直接构造非有限 JSON 数字验证规范化。写回新增字段且保留无关键。修改后重启客户端或重新 enable，**不支持热加载**；两值均90恢复完整原版 pitch 范围，均0只允许向水平恢复。服务端 DLL 不读取/强制这些限角。

## 离线验证与工件

显式 `xmake build -y tacz-tests` 后直接运行 `build/windows/x64/release/tacz-tests.exe --no-colors`：**626 用例 / 13,669,105 断言全部通过，0 失败、0 跳过**。相对基线 619 / 13,663,603，新增7用例 / 5,502断言。覆盖多组 current/up/down/input 的 Java 逐点与输入序列、边界/越界恢复、上下符号和 degree 换算、空手/非趴下/游泳、配置缺失/非法/非有限/越界、ADS 先缩放后夹角和无 FOV base、程序化后坐力绕过及其后的鼠标向外阻挡。测试日志中的 sol2 异常为既有错误路径测试输出，最终状态 SUCCESS。

最后源码修改 `tests/CrawlPitchTests.cpp` UTC `2026-11-08T02:16:50.4491461Z`；测试 EXE UTC `2026-11-08T02:17:13.6498085Z`，严格晚于源码。最初两次新增测试编译因 doctest CAPTURE 的单参数/同一行变量命名规则失败，已拆为独立行并成功重编译、全量重跑，没有删断言或降低覆盖。

server / client Windows x64 Release 编译链接均成功，双端 `symbol_missing.summary.missing=0`；`python scripts/check-packet-handlers.py` 为22包、0缺失 required receiving handler、0错误。先 server 验证再 client 构建并 stage，最后 server 重建并 stage，恢复 `target_type=client`；生成 manifest 均为0.4.47且端别正确。工件中50份项目 pack 文件逐个与源码 SHA256 一致。`git diff --check` 通过；本次文本 CRLF、UTF-8无BOM。

| DLL | SHA256 |
| --- | --- |
| client | `3BC4A8FE68FE5D08523E810F289E46D651799BD29C866E353744139479508F43` |
| server | `3CBD2D195B52B1DA3660920167814BCEFC011A964E43021B54416D131ED7D227` |

工件目录为 `C:/Users/MRUIAW/AppData/Local/Temp/opencode/feat-crawl-pitch-artifacts`，含 `client/tacz`、`server/tacz` 的 DLL/PDB/manifest/项目 packs，以及构建/测试/时间戳/符号/处理器证据 `evidence` 和 `SHA256SUMS`。官方枪包只读用于测试，不复制进提交或工件。未部署或启动游戏，运行验收仍为待执行。

## 风险与未核实项

- `_applyTurnDelta` 先改原生相机、actor rotation 下一帧更新是已有实机事实。这里使用 actor 当前角，极高鼠标事件频率、同帧多次 turn、recoil 与鼠标先后时序可能造成瞬时超界；本轮没有添加未经核实的相机组件/RVA 读取或另造累计相机状态。严格游戏边界与手感须用户验收，synthetic 只证明给定 currentPitch 的数学输入约束。
- `anim::crawling` 是 frame-thread 已有值快照，进出低顶/游泳/切枪首帧的采样时序、原生 flag 共存过渡帧待验；不保证在快照建立前限制已生效。既有 aim snapshot 在 UI/put-away/无 display 时为空，这些既有门禁仍保留。
- 共享 turn 边界不能单凭签名证明所有非标输入来源。已知 CameraRecoil 有精确 TLS bypass；其它模组/手柄/触屏若进入同一函数，可能也受既有 ADS 与本次限角影响，未做实机取证，不宣称能区别所有设备。
- 外部相机/引擎纠正/服务端可改变视角，本端不设置绝对角、不 clamp 程序化后坐力；绝不据此信任客户端作服务端反作弊。native 世界上限仍由引擎处理。
- 三后端的可见模型/准星、普通 ADS 手感与程序化 recoil 超界恢复、重进/换维度/快速换枪均待实机；双端编译和离线通过不代表通过这些验收。

## 用户验收步骤（待执行）

1. 在隔离测试环境加载 0.4.47，持枪进入原生低矮空间（1 格高通道），无需 C 键。腰射与 ADS 各上下快速移动鼠标：正常应止于抬头45°、低头30°；yaw 不被限角。刚切枪尚未稳定 ADS 时也测试。
2. 先在通道外抬头超过45°（或低头超过30°），保持角度进入：不得 snap。继续向外鼠标被挡，向内小幅输入应立即完整响应，最终回到界内。
3. 保持趴姿切空手，上下视角恢复原生范围；持枪站立/蹲伏/实际游泳、离开爬行后也恢复普通范围。水边进出低顶不得长期套错限制。
4. 持枪趴下接近上界射击：程序化镜头后坐力可以把角度抬过45°（仍受原生90°），鼠标继续向外被挡，向内可恢复；不应将后坐力夹住、额外缩小或 snap 回边界。腰射与 ADS 都测。
5. 退出测试客户端，修改 `aim.json` 为上20/下10，重启后确认对应边界；试0/90、缺字段/越界值，确认默认补齐/规范化并保留其它键。还原45/30。
6. 回归 ADS FOV倍率/MDV、切枪/死亡复活/换维度/重进/失焦/菜单及高鼠标频率、低FPS。普通/deferred/RTX 各看一个模型/准星样例；记录边界瞬时超限、不同输入设备/其它相机模组组合的完整录屏和日志，未测不标验收。
