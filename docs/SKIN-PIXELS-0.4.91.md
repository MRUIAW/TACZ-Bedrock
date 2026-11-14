# 0.4.91 皮肤原始像素复制与自建上传

状态：计划，待实现/离线验证/实机。2026-11-15，基线 dev/f2eae41，分支 feat-skin-pixels。

| 阶段 | 工作 | 验收 |
| --- | --- | --- |
| 1 | 核对 SDK Image/SkinImage、现有快照头、上传与生命周期路径 | 区分源码依据与实机不确定点；不依赖引擎 ClientTexture variant |
| 2 | 纯规则验证 RGBA8、尺寸、字节数、上限、hash 与上传去重 | 表驱动测试；64×32 保持 legacy 回退；几何名和 JSON 放宽不变 |
| 3 | 评估门内受保护复制到自有 vector，成功缓存只在身份/revision/dirty/生命周期变化时更新 | 稳态无复制/上传/分配；失败500ms限频；不缓存引擎像素指针 |
| 4 | 接入 PlayerArms 既有 uploadTexture/TexturePtr/dropTexture | 换肤/析构/世界/维度/strict/退出释放；pixels诊断与上传/释放计数 |
| 5 | 同步0.4.91版本与文档，冻结后后台双端构建/全测/分配检查 | 两端missing=0、EXE新于源码、25包0缺失、CRLF/UTF-8无BOM、DLL SHA256 |

用户实机证据：0.4.90 loaded=true/loadRaw=10/outerTrackerRaw=1，但variant-empty/monostate；0.4.89同路径为invalid。不能继续以该SDK variant作为主贴图来源。元数据与customslim正常。0.4.89性能已恢复至CPUmean约0.22ms、450–600FPS；本轮目标gunAndArmDrawMean≤0.30ms，待实机。

只用自建手臂与枪骨骼动画，不采用Playback原版手绘制；不新增hook/RVA/MCNAPI/手写修饰名/网络包，不使用IDA，不部署/启停游戏/BDS，不修改merge-build，不push或合并dev。每块提交，构建期间不改源码。
