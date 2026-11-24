# 主动 C 键爬行：双端 `PlayerBoundingBoxStateUpdateSystem` Hook 清单（0.4.155）

> 适用平台：Minecraft Bedrock `1.26.60.05` + LeviLamina `26.60.9`（Client & Server 双端）
> 复用网络包：`tacz::net::CrawlIntentPacket`（`Optional=true`, `Side=Server`，无新增网络包）

---

## 一、已批准 Hook 声明

本功能仅新增 **1** 个双端共享的 `MCAPI` 静态 Hook，安装于 `src-server/server/CrawlIntent.cpp`（`server::crawlintent::enable()` 安装，`server::crawlintent::disable()` 卸载），单人集成服务端与客户端共享同一个 Hook，避免重复 Hook；优先级保持 `ll::memory::HookPriority::Normal`。

SDK 精确声明（Client 与 Server 完全一致，`mc/entity/systems/PlayerBoundingBoxStateUpdateSystem.h:191-198`）：

```cpp
MCAPI static void tickPlayerBoundingBoxStateUpdateSystem(
    ::StrictEntityContext const&    context,
    ::AABBShapeComponent const&     aabb,
    ::PlayerInputRequestComponent&  request,
    float                           sneakHeight,
    ::GetCollisionShapeViews const& collisionViews,
    ::IConstBlockSource const&      region
);
```

源码内使用 `static_assert` 锁定精确函数指针类型，零 `MCNAPI`、零手写修饰名、零硬编码 RVA。

---

## 二、机制与安全不变量

1. **先执行原生 `origin(...)`**：Hook 入口无条件先调用原生 `origin(context, aabb, request, sneakHeight, collisionViews, region)`，保证所有物理净空探测与 `PlayerInputRequestComponent` 写入完整执行。
2. **仅收紧不放宽（Tightening-Only）**：当实体命中活跃爬行覆盖表时，**仅**执行：
   ```cpp
   request.mUnblockedToStand = false;
   request.mUnblockedToSneak = false;
   ```
   - 绝不修改 `request.mUnblockedToCrawl`；
   - 绝不将 `false` 改回 `true`；
   - 移除 0.4.65 的 `SynchedActorDataAccess::setActorFlag` 直接写标志与 `BlockSource::fetchCollisionShapes` 手动净空查询；`ActorFlags::Crawling`、0.6 碰撞箱高度、0.4 眼高、低顶卡头保护、第三人称同步均完全交由 Bedrock 原生管线处理。
3. **`(registryId, entityId)` 隔离与客户端 Rewind 保护**：
   - 键值编码：`uint64_t key = (uint64_t(registryId) << 32) | uint32_t(entityId.mRawId)`，来源于 `EntityContext::mRegistry.mId` 与 `EntityContext::mEntity.mRawId`。
   - 服务端维护活跃覆盖集 `serverOverrides` 及当前服务端注册表 `serverRegistryId`；客户端（`TACZ_CLIENT`）通过 `server::crawlintent::setClientCrawlOverride(registryId, entityId, active)` 同步本地预测槽位。
   - **Client Rewind 保护**：客户端覆盖激活时，若遇到来自既非当前 `clientRegistryId` 也非 `serverRegistryId` 的预测/回放实体（`!hasServerRegistry || context.mRegistryId != serverRegistryId`），同样收紧并记录一次 `[crawl-bbox] rewind-entity ...`，避免联机回放校正导致抽搐/拉回；单人局域网中服务端其他玩家处于 `serverRegistryId`，绝不会被客户端回放分支误伤。
4. **异常与失败回退**：
   - 若 Hook 安装失败，日志输出 `[crawl-bbox] PlayerBoundingBoxStateUpdateSystem::tickPlayerBoundingBoxStateUpdateSystem hook=false`，主动爬行自动关闭，游戏完全回退至原生行为；
   - Hook 内部除 `origin(...)` 外的逻辑包在 `try { ... } catch (...)` 内，异常时原生 `origin(...)` 结果已完整生效。

---

## 三、配置文件 `config/crawl.json`

默认启用 C 键主动爬行，并向后兼容旧版 `config/crawl.json`（保留用户无关字段）：

```json
{
  "enableCrawl": true,
  "enableCrawlWithoutGun": true,
  "holdToCrawl": false,
  "crawlKey": "C"
}
```

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `enableCrawl` | `true` | 是否启用主动爬行 |
| `enableCrawlWithoutGun` | `true` | 空手/非枪物品是否允许主动爬行（持枪时始终遵循枪包 `can_crawl`） |
| `holdToCrawl` | `false` | `false` 为切换模式（按 C 趴下/再按起身），`true` 为按住模式（松键起身） |
| `crawlKey` | `"C"` | 触发按键（支持单键或 `Alt+X` 等组合键，或 `"Disabled"` 禁用按键） |

资格检查在双端均包含：存活、非旁观、非骑乘、非游泳、`!isInWater()`、`!isFlying()`、在地面、非睡眠、非滑翔、非跳跃（含客户端 `MoveInputState::Flag::JumpDown` 位 7 与服务端 `PlayerAuthInputPacket` 的 `Jumping(6) | StartJumping(31) | JumpDown(3)`）以及持枪 `can_crawl` 策略。离开世界、断线、失焦、打开 UI、死亡、换维度、`disable()` 时立即清空覆盖表。

---

## 四、自检日志与实机验收清单

### 关键启动与运行时自检日志

1. 安装自检（双端启动）：
   - `[crawl-bbox] PlayerBoundingBoxStateUpdateSystem::tickPlayerBoundingBoxStateUpdateSystem hook=true`
   - `[crawl-intent] config enableCrawl=true enableCrawlWithoutGun=true holdToCrawl=false crawlKey=C`
   - 客户端附加：`[crawl-intent] client enabled=true withoutGun=true holdToCrawl=false key=C`
2. 首次运行时命中（确认目标函数未被内联）：
   - `[crawl-bbox] first hit registry=<reg> entity=<ent> stand=<bool> sneak=<bool> crawl=<bool>`
3. 客户端回放实体命中（若实机触发 Client Rewind）：
   - `[crawl-bbox] rewind-entity registry=<reg> entity=<ent> clientReg=<cReg> serverReg=<sReg|none>`

### 实机验证步骤（单人 SP + 客户端连 BDS 双场景）

1. **非内联确认**：进入世界后立即检查日志出现 `hook=true` 与 `[crawl-bbox] first hit ...`。
2. **开阔地切换与物理验证**：空手及持枪按 `C`，确认：
   - 连续 20+ tick 保持爬行（`[crawl-intent]` 服务端 `readback` 连续 `result=held`）；
   - `aabbHeight` 降至 `0.6`，`eyeHeight` 降至 `0.4`，能主动钻入 1 格高通道；
   - 第一人称 LIE 动画、镜头俯仰限位、后坐力/散布倍率与第三人称他人视角同步一致，无联机回弹/拉回；
   - 再按 `C` 起身恢复 `aabbHeight=1.8`、`eyeHeight=1.62`。
3. **空格退出验证**：爬行状态下按 `Space`（跳跃键），验证立即退出爬行并起身（即便 Bedrock 爬行时拦截跳跃本身）。
4. **低顶安全保护验证**：
   - 主动爬行钻入 1 格通道后按 `C` 或 `Space` 退出，玩家应安全保持在低顶爬行姿态不卡头；爬出低顶后自动起身。
   - 不按 `C` 直接用原版活板门/低顶触发原生爬行，行为完全不受影响。
5. **资格与生命周期退出验证**：爬行中进入水中、创造双击起飞、切换至 `can_crawl=false` 枪械、打开背包/聊天栏、窗口失焦、死亡重生、换维度、退出重进世界，确认状态与覆盖表无残留。
6. **配置验证**：修改 `config/crawl.json` 中 `holdToCrawl: true` 或自定义 `crawlKey` 重启测试按住模式与改键冲突优先级（不破坏既有 `unloadKey` / `meleeKey`）。
7. **Rewind 日志排查**：联机 BDS 快速移动+反复开关爬行，检查是否出现 `[crawl-bbox] rewind-entity ...` 及是否无视角/高度抖动。
