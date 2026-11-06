# 原版方块回调静态证据

此目录只记录资格阻塞，不是新功能构建或缺符号申请。完整结论见 ../../PROJECTILE-BLOCK-26.60.md。

typed-probe.cpp 使用 26.60.3 server 构建实际头文件/工具链编译；所有静态断言通过，退出码见 typed-probe-exit.json。该探针只编译，不执行，不构造或按值传递游戏占位对象。

asm.txt 是本机 Capstone 5.0.9 对 PROVENANCE.json 指定 BDS 备份副本的只读反汇编，地址只作证据。回调经 target 注册的构造虚表与 SDK BlockType 顶层 slot 15 定位。SDK 的类型哈希、组件尺寸、HitResult 坐标偏移、烟花枚举均用编译断言核对。getSourceUniqueID 的 SDK 虚表槽为 0x298/8，信号计算先于来源查找。未用运行中实体验证；未操作其它 IDA 会话，本次会话已保存关闭。

外部 evidence 另外保存相关 SDK/当前源文件快照和复现脚本；不复制游戏 exe 或 IDA 数据库。symbol-probe 的早期自声明非虚函数名字与真实虚函数不一致，不作为缺 API、链接失败或资格结论的依据，也不纳入申请。
