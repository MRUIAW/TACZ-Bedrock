# 链接证据版本

- 本目录根下 `linker-*.txt` 与 `symbol_missing-*.json` 属于 **26.60.1**，原样保留；旧报告见 [PORT-26.60.1](../PORT-26.60.1.md)。
- [26.60.3](26.60.3/) 为 server ID 临时方案之前的证据：client 缺失 0 项，server 缺 shared `TargetBlock::$vftable`。
- [26.60.3-target-id](26.60.3-target-id/) 为前轮用户批准 server ID 判断之后的证据：双端缺失均为 0，配置/构建/测试退出码全为 0。
- [26.60.3-handshake](26.60.3-handshake/) 为前轮 19 包 Side/Optional 握手修复后的证据：双端缺失均为 0，配置/构建/测试退出码全为 0。
- [26.60.3-player-hit](26.60.3-player-hit/) 为 0.4.27 玩家候选修复证据：双端缺失均为 0，487 用例 / 1,330,052 断言通过，用户已部署并通过玩家命中验收。
- [26.60.3-cursor-diag](26.60.3-cursor-diag/) 为历史 0.4.27 独立 cursor 诊断构建的双端链接和测试退出码；用户 hi2 实机已定位 selected=[-1] 的失败门禁，见 [诊断结论](../CURSOR-26.60-DIAG.md)。
- [26.60.3-cursor-fix](26.60.3-cursor-fix/) 为 0.4.28 cursor 修复的双端链接、测试退出码及用户诊断摘要；修复版待实机验收。
- [26.60.3-projectile-hit](26.60.3-projectile-hit/) 是原版方块回调的资格阻塞证据（SDK 静态断言编译及只读反汇编），不是新 DLL 构建或缺 API 申请；详见 [调查报告](../PROJECTILE-BLOCK-26.60.md)。
- 26.60.3 的 `linker-server.txt` 直接从全量构建 `build/ll26603/build-server-final.raw` 提取含 `error LNK` 的两行，按 gb18030 解码，未修改符号或链接器措辞。client 重建后单独重放旧 server link 的 LNK1181 不作为构建结果。
