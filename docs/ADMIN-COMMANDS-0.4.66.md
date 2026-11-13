# 管理命令（0.4.66）

本次补充 `/tacz dummy <目标> <数量>` 与 `/tacz hide_tooltip_part <目标> <掩码>`。
权限沿用 `/tacz give` 的 GameDirectors，对照 Java 根命令的 OP 等级 2。

参数范围为 0..2147483647；负数与整数溢出拒绝，原生整数参数负责拒绝超 int
输入，命令回调再检查非负范围。Java 命令使用 `IntegerArgumentType.integer(0)`，
`GunItemDataAccessor.setDummyAmmoAmount` 写入 `Math.max(amount, 0)` 的 `DummyAmmo`
Int，不按 `MaxDummyAmmo` 截断；已通过命令校验的非负输入因此原值写入。
`GunTooltipPart.setHideFlags` 直接写入 `HideFlags` Int。已有数值 tag 会被 Int
覆盖，0 也保留字段；只更新目标主手枪械，保留其余 NBT。

目标支持 `@s`、`@a`、`@e` 及相应选择器过滤，使用 LL 的 `CommandSelector<Actor>`。
跳过死亡实体、非玩家且不属于 Mob 的实体、空手以及无有效 `GunId` 的物品。
沿用项目对枪械的识别方式，因此旧版带 `GunId` 的兼容栈也可修改。
已是指定值的枪仍计入成功数量（与 Java 一致）。聊天和命令结果显示修改数量，
`CommandOutput.mSuccessCount` 同步设为数量；0 时明确显示无目标持枪并报错。

注册位于 `src-server/server/ServerProbe.cpp`，与已有 `give` 共用
`GameDirectors` 权限根。生产适配在 `src/nbt/GunItem.cpp::editMainHandGun`：
复制主手栈、clone UserData，仅赋值一个 IntTag，再写回。
玩家与 `writeSelectedGun` 共用 `commitSelectedGunItem`：
`model::writeServerInventorySlot` → `setItemWithForceBalance` → 原有
`InventorySlotPacket` → `recordSentInventorySlot` 提交同槽基线。
非玩家 Mob 使用虚方法 `setCarriedItem`、`Mob::sendInventory(false)` 同步装备。
没有新增 hook、RVA、网络包类型或手工解析符号，也不调用 MCNAPI。
管理写入使用 `admin-gun-edit` reason，使旧的卸弹事务身份失效，避免其沿用命令前的 NBT。

`/tacz give gun tacz:ak47` 生成的枪沿用既有 NBT：本命令保留弹匣、枪膛、
热量、自定义名称、配件等。`DummyAmmo` 的存在（包括 0）选择虚拟备弹模式，
不是填充当前弹匣；没有“删除 DummyAmmo 恢复实体备弹”的子命令。
`GunHud.cpp` 与 `nbt/InventoryAmmo.h` 已读取该字段，后者接现有 Lua 换弹与库存供弹。
设置命令不按 MaxDummyAmmo 截断；后续已有扣取逻辑 `extractDummyAmmo` 会按
MaxDummyAmmo 限制扣取后的剩余值，这是独立的后续供弹行为，未在本次改变。
生存模式验证备弹；创造模式现有无限弹药显示/检查可能覆盖可见的备弹值。

`PackItem.cpp` 读取 HideFlags，`ItemTooltip.cpp` 直接按下列位过滤；
未知高位原样保留，不额外截断到 63。0 恢复全部段，63 隐藏六段，标题与分类仍显示。

| 掩码位 | 隐藏段 |
| --- | --- |
| 1 | 描述 |
| 2 | 弹药信息与小图 |
| 4 | 基础信息 |
| 8 | 额外伤害信息 |
| 16 | 改装提示 |
| 32 | 枪包信息 |

无游戏依赖规则在 `src/nbt/AdminGunEdit.h`；`AdminGunCommandTests.cpp`
覆盖非法/溢出输入不修改状态、0/INT_MAX、保留其它字段、不按 MaxDummyAmmo
截断、重复编辑状态、各 HideFlags 位到现有 tooltip 的联动、虚拟备弹扣取，
并静态检查注册、权限、实体门禁、IntTag 与库存同步调用。

## BDS 实机验收步骤（尚未执行）

1. 两端使用 0.4.66，OP 执行 `/tacz give gun tacz:ak47`，把枪放主手。
   生存模式执行 `/tacz dummy @s 30`，应显示修改 1；HUD 备弹更新为 30。
   射空再换弹，应扣虚拟备弹，背包实体弹药不变。`/tacz nbt` 可核对 DummyAmmo。
2. `/tacz dummy @s 0` 后弹匣保留，虚拟备弹为 0；射空后不能凭实体备弹换弹。
   `/tacz dummy @s 2147483647` 应成功；负数、2147483648 应拒绝且 NBT 不变。
3. 依次执行 `/tacz hide_tooltip_part @s 1`、`2`、`4`、`8`、`16`、`32`，
   每次打开/查看主手枪 tooltip，验证对应段消失；执行 `63` 验证六段消失，
   执行 `0` 验证恢复，无需重登或重新给枪。整数高位与 INT_MAX 也应可写入。
4. 普通物品/空手执行两条命令，应显示修改 0、无匹配持枪目标，物品不变。
   选择非存活类实体（如掉落物）同样跳过；死亡实体不修改。
5. 多名玩家各持枪/空手混合，`/tacz dummy @a 30` 与
   `/tacz hide_tooltip_part @a 63` 应只计主手枪，持有者客户端立即更新。
   用原版命令给可持物品的 Mob 配枪后，针对该 Mob 的 `@e[...]` 验证主手 NBT 与装备同步。
   副手、背包其它槽位均不修改。普通非 OP 玩家应无执行权限。
6. 修改后切槽、丢枪/拾取、换弹并重进，确认 NBT 保留及物品事务无回归。

本次仅构建、离线测试与源码校验；BDS/客户端实际同步、命令反馈展示和非玩家装备同步
仍需按上述步骤确认。未部署，未启停游戏或 BDS。
