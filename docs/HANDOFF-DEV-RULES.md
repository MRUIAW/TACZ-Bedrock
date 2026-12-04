# TaCZ-Bedrock 开发规范与工程约束（交接文档）

> 适用仓库：`F:\MyProject\Minecraft\TaCZ-Bedrock`（分支 `dev`，基线 `0.4.150` / `401da4a`）
> 目标平台：Minecraft Bedrock `1.26.60.05` + LeviLamina `26.60.9`（Client & Server 双端）
> 更新日期：2026-11-24

本文件面向接手开发的 AI Agent 与开发者，汇总本项目的硬性纪律、架构约束、构建测试部署流程与避坑指南。

---

## 一、沟通与协作规范

1. **语言与表达**：默认使用简洁的简体中文回复，结论前置；引用配件/枪械/弹药 ID 时使用完整 `namespace:id` 格式。
2. **明确区分证据等级**：源码确定、单元测试通过、编译链接通过、实机验收通过必须严格区分，**绝不把编译通过或离线单测说成实机已通过**。
3. **只推本地，绝不擅自 push**：所有提交仅保留在本地 `dev` 分支，**严禁执行 `git push`**，由用户亲自推送到 GitHub。
4. **多任务并行开发**：多个互不冲突的功能可派发独立子代理在独立 `git worktree`（位于 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\<branch>`）中并行开发；主代理负责审查、无冲突 cherry-pick/合并、统一升版本号、更新 `CHANGELOG.md` / `docs/ROADMAP.md`、双端全量构建校验、部署与实机联调；验收后及时清理临时 worktree 并 `git worktree prune`。

---

## 二、Hook、SDK 与 `mcapi-requests` 铁律

1. **禁止使用 `MCNAPI` 或手写 RVA/字节签名**：
   - 所有新增函数调用与 Hook 必须使用 LeviLamina `26.60.9` 头文件中明确标记为 `MCAPI` / `MCFOLD` / 虚函数（且链接校验 `missing=0, weak=0`）的合法声明。
   - **严禁**调用 `MCNAPI` 符号、严禁手写修饰名或硬编码 RVA/特征码。
2. **新增 Hook 必须先报批**：
   - 任何新增 Hook 之前，必须先向用户展示来自 SDK 头文件的**精确 typed 声明**、用途、自检与回退策略，获得用户明确批准后再实现。
   - 实现时必须同时包含：
     1. 安装结果运行时自检日志（如 `[fp-offhand] ItemInHandRenderer::renderObject hook=true`）；
     2. 失败/异常安全回退到原生 `origin(...)`；
     3. 在 `docs/` 下补充专题 Hook 清单文档（见 `docs/GUI-ICON-HOOKS-0.4.135.md`、`docs/FP-OFFHAND-HOOK-0.4.146.md`）。
3. **纯 C++ 优先，不覆写原版资源包**：
   - 第三人称玩家姿势、运行时 Snowstorm 粒子等均采用纯 C++ 实现，**禁止修改或覆写原版资源包/玩家动画包**，避免与用户皮肤/动作包冲突。
4. **向 LeviLamina 申请符号（`mcapi-requests`）规范**（详见 `docs/VALIDATION.md:30-36`）：
   - 每个 `Symbols` 条目必须来自针对当前 SDK（`26.60.9`）的**真实最小探针 `LNK2019` 原始输出**（括号内 `__imp_?...`），严禁手写或套用旧版 SDK 名字；
   - 提交前用脚本逐条比对原始 `link-errors.txt`，确保“不在链接输出里 = 0”、重复数 = 0；
   - 严格区分 `Client` / `Server` 平台；已为 `MCAPI` 的不重复申请；非模板空壳类放 `Classes` 栏；模板类（带 `<>`）不放 `mcapi-requests`，另提 LL 主仓库 feature request；
   - `Justification` 只写一句话需求，不写论证。

---

## 三、Arke 光影加载器与三后端渲染约束

依据 Arke 开发者兼容规范（`E:\MRUIAW\Downloads\tacz-arke-compat (1).md`，已针对 `0.4.145` 实测确认）：

1. **在原生渲染调用内部绘制**：
   - 所有枪械、配件、弹药、掉落物、展示框的网格提交必须留在对应的原生渲染 Hook 内部（`ItemInHandRenderer::renderFirstPerson`、`ItemInHandRenderer::renderItem`、`ItemInHandRenderer::renderObject`、`ItemRenderer::$render`、`BlockActorRenderDispatcher::render`），保证 Arke 正确归类为手部/实体/方块实体。
2. **Hook 优先级保持 `HookPriority::Normal`**：
   - Arke 使用 `HookPriority::Highest`，TaCZ 必须保持 `Normal`。
3. **材质与着色参数约定**：
   - 不透明模型分组使用非混合材质（cutout / alphatest），仅半透明分组使用混合材质；
   - 保持 `ActorShaderManager::setupShaderParameters(...)` 调用链与原生光照采样；
   - 粒子继续走引擎原生 `ParticleSystemInterface::addParticleEffect`，不绕过原生粒子管线；
   - LabPBR（`*_n.png` / `*_s.png`）仅上传转码后的 `_normal` 和 `_mer` 并挂载到颜色 `BedrockTexture` 的 `mBedrockNormalTextureData` / `mBedrockMERSTextureData`（不重复上传 Raw `_n`/`_s`），次表面通道公式为 `b >= 65 ? ((b - 65) * 255 + 95) / 190 : 0`，无效 `(0, 0)` 法线像素归平为 `(128, 128, 255)`。

---

## 四、文件编码、换行与版本管理规则

1. **编码与换行**：
   - 源码与文档统一 **UTF-8 without BOM**、工作区 **CRLF**；每次提交前必须执行 `git diff --check` 确保无尾随空格或冲突标记。
2. **版本号规范（`1.2.0-beta.1` 起）**：
   - 版本号跟随所移植的 TaCZ 版本：测试期为 `<TaCZ 版本>-beta.<n>`（如 `1.2.0-beta.1` → `1.2.0-beta.2`），稳定后为 `<TaCZ 版本>`（如 `1.2.0`）。上游 TaCZ 的 hotfix 并入同一版本线，不单独编码进版本号。
   - 单一来源是 `xmake.lua` 的 `tacz_version`。发新版时同步修改：`lip.toml` 的 `version`、`tests/ItemTooltipTests.cpp` 的版本断言、`CHANGELOG.md` 新增一节、`docs/ROADMAP.md` 版本记录。
   - `packs/*/manifest.json` 的 `version` 数组只接受 `[major, minor, patch]`（Bedrock 不识别预发布段），只在 `major.minor.patch` 变化时更新（当前 `[1, 2, 0]`），每个 beta 版保持相同。
   - Git tag 必须是 `v<lip.toml 的 version>`（如 `v1.2.0-beta.1`），否则 `lip`、LeviMC 模组列表和 LeviLauncher 都会跳过该 tag。打 tag 的提交上 `lip.toml` 的 `version` 必须与 tag 完全一致。
   - 保留 `xmake.lua` 中针对 LL `26.60.12` 的本地 `ItemDescriptor` overlay（`assert` 钉死 SDK 版本；SDK 仍缺少移动构造函数）。升级 LL 时需先复核该 overlay。
3. **测试硬约束（修改相关文件时注意）**：
   - `tests/GunHudTests.cpp` 断言内嵌 PNG 数量精确等于 `33`；
   - `tests/PackItemTests.cpp` 断言物品定义 `components.size() == 4` 且 `minecraft:allow_off_hand == true`；
   - `tests/InputHandoffTests.cpp` 与 `tests/InputSwallowTests.cpp` 断言 `ClientAim.cpp` 中的精确源码片段；
   - 运行 `tacz-tests.exe` 时需将工作目录设为仓库/worktree 根目录（有 2 项测试用相对路径读取源码文件）。

---

## 五、构建、校验与实机部署红线

1. **双端全量构建与校验门禁**（每次合版前必须全部通过）：
   - Client Release 配置与构建（`xmake f -y -p windows -a x64 -m release --target_type=client`）；
   - 全量单元测试 `tacz-tests`（当前基线 **1,213** 个用例，0 failed, 0 skipped）；
   - Server Release 配置与构建（`--target_type=server`）；
   - 双端 `symbol_missing.exe` 校验均为 **`missing=0, weak=0`**；
   - 网络包契约校验（当前 **27** 个包，0 missing required receiving handlers, 0 error(s)）与产物 `SHA256SUMS` 校验。
2. **授权测试环境（严格限定，禁止越界）**：
   - **授权客户端（hi2）**：`F:\Games\Minecraft\LeviLauncher\Instances\1.26.60.05-LeviLamina-hi2`
   - **授权服务端（BDS）**：`F:\Games\Minecraft\BDS\LeviLamina-bedrock-server-1.26.60`
   - **严禁触碰**：`hi3` 实例、其他会话的 IDA、用户的枪包/资源包/存档/游戏设置；
   - 部署前必须先备份目标 `mods\tacz\` 下将被覆盖的文件，安装后校验 SHA256，失败自动回滚；
   - 实机测试完成后必须先检查并汇报关键日志，再**正常关闭 hi2 和 BDS**（确认残留目标进程数 = 0）。
   - 具体启停命令、脚本路径、就绪检查与回滚流程见 [实机部署与启停测试手册](HANDOFF-DEPLOY-AND-TEST.md)。
