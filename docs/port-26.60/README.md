# 链接证据版本

- 本目录根下 `linker-*.txt` 与 `symbol_missing-*.json` 属于 **26.60.1**，原样保留；旧报告见 [PORT-26.60.1](../PORT-26.60.1.md)。
- [26.60.3](26.60.3/) 为本轮证据：client 缺失 0 项，server 仅缺 shared `TargetBlock::$vftable`。详见 [当前报告](../PORT-26.60.md)。
- 26.60.3 的 `linker-server.txt` 直接从全量构建 `build/ll26603/build-server-final.raw` 提取含 `error LNK` 的两行，按 gb18030 解码，未修改符号或链接器措辞。client 重建后单独重放旧 server link 的 LNK1181 不作为构建结果。
