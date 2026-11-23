# TaCZ-Bedrock 实机部署与启停测试手册（hi2 & BDS）

> 适用环境：Minecraft Bedrock `1.26.60.05` + LeviLamina `26.60.9`
> 配套文档：[开发规范与工程约束](HANDOFF-DEV-RULES.md) · [当前进度与后续计划](HANDOFF-STATUS-AND-PLAN.md)
> 更新日期：2026-11-24

本手册记录本机**已授权测试实例**的标准部署、启动、就绪检查、日志采集与安全关闭流程，供后续接手开发的 AI Agent 直接复用。

---

## 一、已授权路径与边界

| 项目 | 路径 | 说明 |
| --- | --- | --- |
| 授权客户端（hi2） | `F:\Games\Minecraft\LeviLauncher\Instances\1.26.60.05-LeviLamina-hi2` | 客户端实例根目录 |
| 客户端启动器脚本 | `F:\Games\Minecraft\LeviLauncher\Instances\1.26.51.01-LeviLamina-hi2\mods\BeDD\Start-BeDDGame.ps1` | 通过 `-Instance` 启动 hi2 |
| 授权服务端（BDS） | `F:\Games\Minecraft\BDS\LeviLamina-bedrock-server-1.26.60` | BDS 根目录 |
| BDS 启停脚本 | `Start-Server.ps1` / `Stop-Server.ps1`（位于 BDS 根目录） | 通过命名管道 `\\.\pipe\TaczBds2660-Control` 管控 |
| 临时目录（备份与日志） | `C:\Users\MRUIAW\AppData\Local\Temp\opencode` | 存放部署备份、控制台日志与临时 worktree |

**严格禁止**：
- 严禁操作 `hi3` 实例或其他未授权游戏目录；
- 严禁触碰其他会话的 IDA 实例；
- 严禁修改或删除用户的枪包、资源包、存档与游戏设置；仅替换 `mods\tacz\` 下模组产物。

---

## 二、部署前检查与带回滚的文件安装

部署客户端（hi2）和服务端（BDS）均遵循同一套原子化流程（以 PowerShell 为例）：

1. **进程与版本防呆**：
   - 检查目标路径下的 `Minecraft.Windows.exe` 或 `bedrock_server_mod.exe` 未在运行（防止文件被占用或重复启动）。
   - 核对主仓库 `git rev-parse --short HEAD` 等于本次待测提交。
2. **校验 staged 产物**：
   - 读取产物目录中的 `SHA256SUMS`，核对以下 5 个待安装文件的哈希：
     - `tacz.dll`（client 或 server 对应版本）
     - `tacz.pdb`
     - `manifest.json`
     - `behavior_packs\tacz_bp\manifest.json`
     - `resource_packs\tacz_rp\manifest.json`
   - 若本次改动涉及 `packs/` 下其他文件（如物品 JSON、粒子定义等），须一并纳入备份、拷贝与哈希校验列表。
3. **备份 → 安装 → 二次校验 → 失败回滚**：
   - 先把 `<目标实例>\mods\tacz\` 中待覆盖文件备份到 `C:\Users\MRUIAW\AppData\Local\Temp\opencode\backup-{hi2|bds}-before-<版本>-<yyyyMMdd-HHmmssfff>\`；
   - 复制新文件覆盖目标路径；
   - 逐个重新计算安装后文件的 SHA256，与 `SHA256SUMS` 比对；
   - `catch` 块中任意失败均自动从备份目录还原，保证实例不被破坏。

---

## 三、启动客户端（hi2）与就绪检查

### 1. 启动命令

```powershell
$o         = 'C:\Users\MRUIAW\AppData\Local\Temp\opencode'
$instances = 'F:\Games\Minecraft\LeviLauncher\Instances'
$instance  = '1.26.60.05-LeviLamina-hi2'
$launcher  = Join-Path $instances '1.26.51.01-LeviLamina-hi2\mods\BeDD\Start-BeDDGame.ps1'
$console   = Join-Path $o ('hi2-<版本>-' + (Get-Date -Format 'yyyyMMdd-HHmmssfff') + '.log')

$argsForLauncher = @(
    '-NoProfile', '-File', ('"{0}"' -f $launcher),
    '-Instance', $instance,
    '-VersionsDir', ('"{0}"' -f $instances),
    '-NoManager'
)
Start-Process -FilePath (Get-Process -Id $PID).Path `
    -ArgumentList $argsForLauncher `
    -WindowStyle Hidden `
    -RedirectStandardOutput $console `
    -RedirectStandardError "$console.stderr"
```

### 2. 就绪检查

轮询 `$console`（最长 65 秒），等待 `[refit] key at enable:.*hooksReady=true` 出现后，抽取并确认以下关键行全部正常：

```powershell
$deadline = (Get-Date).AddSeconds(65)
do {
    $ready = Select-String -LiteralPath $console -Pattern '\[refit\] key at enable:.*hooksReady=true' -Encoding UTF8 -ErrorAction SilentlyContinue | Select-Object -Last 1
    if ($ready) { break }
    Start-Sleep -Seconds 2
} while ((Get-Date) -lt $deadline)

Select-String -LiteralPath $console `
    -Pattern 'Loading TACZ <版本>|\[gui-icon\]|\[3p-gun\]|\[3p-pose\]|\[fp-offhand\]|\[drop-render\]|\[frame-render\]|\[refit\] key at enable:' `
    -Encoding UTF8 | Select-Object -Last 16 | ForEach-Object { $_.Line -replace '\x1b\[[0-9;]*m','' }

Get-Process Minecraft.Windows,bedrock_server_mod -ErrorAction SilentlyContinue | Format-Table Id,ProcessName,Responding
```

期望确认：
- `Loading TACZ <版本> (client)...`
- 所有核心 Hook 均报告 `=true`（`renderItem`、`$applyToPose`、`$render`、`BlockActorRenderDispatcher::render`、`renderObject`、4 个 `[gui-icon]` Hook、`hooksReady=true`）
- `Minecraft.Windows` 状态为 `Responding = True`。

---

## 四、启动服务端（BDS）与就绪检查

```powershell
$s = 'F:\Games\Minecraft\BDS\LeviLamina-bedrock-server-1.26.60'

& "$s\Start-Server.ps1" -TimeoutSeconds 90

# 1. 确认控制管道已就绪
Get-ChildItem '\\.\pipe\' | Where-Object Name -eq 'TaczBds2660-Control' | Select-Object -ExpandProperty Name

# 2. 确认版本号与 Server started
Select-String -LiteralPath "$s\logs\latest.log" `
    -Pattern 'Loading TACZ <版本>|Server started' -Encoding UTF8 |
    Select-Object -Last 4 | ForEach-Object Line
```

期望确认：
- 命名管道 `TaczBds2660-Control` 存在；
- 日志出现 `Loading TACZ <版本> (server)...` 与 `Server started`；
- `bedrock_server_mod` 进程状态为 `Responding = True`。

---

## 五、测试完成后的日志采集与安全关闭

**顺序要求**：先从 `$console` 读取并整理本次测试的模组日志（含目标功能标签及 `WRN [tacz]` / `ERR [tacz]`），再关闭客户端与服务端，最后确认残留进程数为 0。

```powershell
$c = 'F:\Games\Minecraft\LeviLauncher\Instances\1.26.60.05-LeviLamina-hi2'
$s = 'F:\Games\Minecraft\BDS\LeviLamina-bedrock-server-1.26.60'

# 1. 采集本次客户端测试日志（按需补充模块标签）
Select-String -LiteralPath $console -Encoding UTF8 `
    -Pattern '\[runtime-particle\]|\[fp-offhand|\[3p-pose\]|\[3p-hotbar\]|\[3p-offhand\]|\[gun-pbr\]|\[laser-beam\]|\[tracer-model\]|WRN \[tacz\]|ERR \[tacz\]' |
    ForEach-Object { $_.Line -replace '\x1b\[[0-9;]*m','' }

# 2. 优雅关闭 hi2 客户端（仅匹配目标路径，等待最多 20 秒）
$p = Get-Process Minecraft.Windows -ErrorAction SilentlyContinue | Where-Object Path -eq "$c\Minecraft.Windows.exe"
if ($p) {
    $null = $p.CloseMainWindow()
    if (-not $p.WaitForExit(20000)) {
        Stop-Process -Id $p.Id -Force
        Start-Sleep -Seconds 2
    }
}

# 3. 优雅关闭 BDS 服务端（通过控制管道发送 stop 并存盘退出）
if (Get-Process bedrock_server_mod -ErrorAction SilentlyContinue | Where-Object Path -eq "$s\bedrock_server_mod.exe") {
    & "$s\Stop-Server.ps1" -TimeoutSeconds 45
}

# 4. 核验残留目标进程数为 0
$left = Get-Process Minecraft.Windows,bedrock_server_mod -ErrorAction SilentlyContinue |
    Where-Object Path -in "$c\Minecraft.Windows.exe","$s\bedrock_server_mod.exe"
"Remaining target processes=$($left.Count)"
```

---

## 六、临时 Worktree 清理（每轮收尾）

若本轮使用了独立 `git worktree`（带 `_reference` junction），验收并关闭进程后务必先移除 junction 再删 worktree，避免误删主仓库 `_reference`：

```powershell
$ow  = 'C:\Users\MRUIAW\AppData\Local\Temp\opencode\<branch>'
$ref = Join-Path $ow '_reference'
if (Test-Path -LiteralPath $ref) { cmd /c rmdir "$ref" | Out-Null }
git worktree remove --force $ow
git worktree prune
```
