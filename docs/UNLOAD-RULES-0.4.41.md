# 0.4.41 — TACZ 1.2.0 卸弹纯规则与资格

基线 `dev@8413047`，Java 只读参考 `TACZ-1.2.0@618c927`，LL 26.60.3 / MC 1.26.60。
本版没有主动输入、卸弹请求/结果或成功音效入口，不改变阶段 4 验收状态。

## Java 逐项复核

- `CommonGunIndex.java:105–125,151–154`：脚本 ID 独立于模块加载结果；
  `allow_ammo_unload` 默认 false。有 ID 需 allow 或实际函数；无 ID 允许默认；
  inventory/fuel/infinite 一律不支持主动卸弹。非函数真值不算能力。
- `ModernKineticGunItem.java:209–226`、`AbstractGunItem.java:83–100`：实际回调优先；
  缺回调调用已有 `ScriptApi::unloadAmmo(1,-1)`，不新增底层 API。错误返回 false，
  已结算部分保留，不重跑默认；底层 API 不回调主动分派，故不递归。
- `GunAmmoUnloadHelper.java:28–81`：barrel 0/1、amount >= -1；-1 全弹匣、0 仅可卸膛弹、
  正数上限；open bolt 假膛弹不计入。普通物理返还前必须有 ammo index 且 stackSize>0，
  否则整体拒绝。服务器 closure 已在 0.4.33 执行该检查，本版保留并补回归。
- needCheckAmmo=false（创造）、infinite、fuel 不生成实体或虚拟弹药；inventory API 拒绝。
- Dummy 使用 `addDummyAmmoAmount` 的截断语义，达到 MaxDummyAmmo 仍卸全部指定弹药。
  用户已明确否决设计文档“余量留枪”建议，不声称 Dummy 溢出守恒。

## 同步与兼容

沿用 `SyncedShooterDataPacket` 的 tick/full/refusal 发送与客户端世界代际 inbox。
ProtocolRevision 3→4；原 16 个 key 原序、原类型、原默认值不变，末尾追加
`HasUnloadAmmoScript`、`CanUnloadAmmo`、`UnloadIdentity`（slot/gunId 绑定，不是枪实例 scope）。
远端无需 Lua 即可读取服务器实际回调能力。无有效枪时 false/false/0；旧端拒绝 revision。
不允许把这个 identity 当作同槽同 ID 替换安全证明。

## 已知差异/实现边界

1. Java 先弹药盒→背包→掉落；Bedrock 没有弹药盒物品，跳过第一步。
   现有 `AmmoItem.cpp` 按实际弹药上限拆栈、平衡 setter/库存同步、溢出掉落，
   返回实际 accepted；普通 give 部分失败余弹留枪，区别于 Dummy 截断。
2. Java 先扣枪再给物；Bedrock 为避免原生插入/掉落失败丢弹，先返还再按 accepted 扣枪。
   不承诺原生异常跨 NBT/物品的事务回滚；原生库存/掉落实机仍待验。
3. 保留现有 INT_MAX 算术保护；不照搬 Java int 溢出，不对损坏 NBT 宣称无界守恒。
4. M870/M1897 默认无 unload_time，脚本无主动回调但 allow=true，走默认全卸；
   Taurus 943 无 allow/回调，主动 unsupported（换弹脚本内部卸弹仍合法）。
5. 同槽同 ID 替换门槛尚无证明；0.4.42 不得在仅 slot/ID 身份上接主动入口。

## 验证

新增 `tests/UnloadRulesTests.cpp`，结合原 `Compat120Tests.cpp`：资格矩阵、加载失败、
函数探测、回调优先/不递归/错误不重跑、默认包只读、Dummy 临界截断、无 ammo 定义拒绝、
创造/infinite/fuel、amount/barrel/open bolt、物理插入/溢出/部分失败守恒、同步版本拒绝。
双端 Release 编译/链接通过，symbol_missing 双端均 0；直接执行新构建的 tacz-tests：
601 用例 / 13,663,000 断言全过（基线 589 / 13,662,750）。再次显式构建用于
CRLF 归一化后的 EXE 时间戳复核，证据留在 worktree build/evidence-0.4.41。
没有部署、启停游戏/BDS 或实机验收。
