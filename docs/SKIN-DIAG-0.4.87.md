# 0.4.87 皮肤手臂：分项诊断与经典皮肤判定放宽

状态：已实现并通过构建、测试；放宽是否生效待实机。基线 dev/7c4ef1e，2026-11-14。

## 背景

| 项目 | 证据等级 | 含义 |
| --- | --- | --- |
| `source=default reason=nonclassic-or-animated-or-custom-geometry class=unsupported size=0x0 candidate=false`，几何名为 `geometry.humanoid.customslim` 与 `geometry.persona_*` 交替 | 用户提供实机日志 | 候选从未被选中，手臂只显示默认 Steve/Alex |
| `hooksUpdate/hooksDtor/selfcheck=true`，`dtorCalls` 增长，VQ/SEH 拦截为 0，无崩溃 | 用户提供实机日志 | hook 与保护层工作正常，问题在元数据判定 |
| 拒绝来自 `SkinBindingSnapshot.h` 的 `metadata()` 把 persona、图像、片段、动画、几何 JSON 任一项非空都算不支持 | 源码确定 | 日志无法指出具体字段 |
| 导入的经典皮肤 `mGeometryData` / `mGeometryDataMutable` 非空，导致误拒绝 | 待实机验证的推断 | 本版逐项输出后确认 |

## 改动

| 项目 | 位置 | 说明 |
| --- | --- | --- |
| 分项元数据 | `src/model/SkinMetadataRules.h` `SkinMetadataFields` | persona、imagesEmpty、piecesEmpty、animationEmpty、geometryEmpty、mutableEmpty，另有两个 JSON 的 type 与 size。只读 POD，不拷贝 JSON 内容 |
| 放宽规则 | `classicSkinMetadata()` | 几何名必须是 `geometry.humanoid.custom` 或 `customslim`（不分大小写），且 persona=false、图像/片段/动画全空、尺寸为合规经典尺寸。满足时忽略两个几何 JSON 非空。其它情况仍拒绝 |
| 严格开关 | `/taczskin strict <0\|1>`（client） | 默认 0 放宽；1 恢复 0.4.86 的严格规则，用于 A/B。切换时撤销候选并重置日志去重 |
| 诊断输出 | `SkinTextureSource.cpp` `[arm-skin]` 与 `/taczskin diag` | 输出 `local=[...]` 与 `stored=[...]` 两份分项、`allowed`、`relaxed=geometry-json-nonempty-classic-name`、`widthSource`、`strict` |
| 竞态防护 | `SkinBindingSnapshot.h` | `mAnimationData` 保留读两次比对，不弱化 0.4.86 |
| 臂宽来源 | `classicSkinWidthSource()` | 几何名优先（`customslim`=细臂），日志写明来源，不依赖 `armRaw` |

不新增 hook、RVA、手写修饰名、MCNAPI 或网络包。

## 验证（离线）

| 项目 | 结果 |
| --- | --- |
| 测试 | 915 用例 / 16,700,527 断言，全过 |
| 符号 | client、server 的 missing=0、weak=0 |
| 包检查 | 25 包，0 缺失 |
| 测试 EXE 时间 | 晚于最后源码修改 |
| 表驱动测试 | `tests/SkinMetadataRulesTests.cpp`：经典名且 JSON 非空放宽通过；persona 拒绝；非经典名且 JSON 非空拒绝；strict=1 恢复旧行为；动画、片段、图像、尺寸不合规均拒绝 |

## 实机步骤

| 步骤 | 内容 | 预期 |
| --- | --- | --- |
| 1 | 进世界，执行 `/taczskin diag` | 日志给出 `local=[...]` 六项布尔与 JSON type/size |
| 2 | 看第一人称手臂 | 经典皮肤时显示当前皮肤贴图，粗细跟随几何名 |
| 3 | `/taczskin strict 1`，再 `/taczskin diag` | 回到默认手臂，`allowed=false`，用于确认 JSON 非空确是原因 |
| 4 | `/taczskin strict 0`，换皮肤、换维度、退出重进 | 手臂更新，不崩、不空白 |
| 5 | 换成 Persona 皮肤 | 回退默认手臂，这是预期 |

## 不确定点

| 项目 | 说明 |
| --- | --- |
| 放宽后是否能拿到真实贴图 | 取决于其余条件（颜色纹理、有效/脏标记）。若仍回退，看 `reason` 与分项 |
| `customslim` 的 `armRaw=1` | 实测为 Wide，但用户看到细臂，沿用几何名优先 |
| 尺寸 0x0 | 之前 `size=0x0` 来自提前拒绝；放宽后应显示真实尺寸 |
