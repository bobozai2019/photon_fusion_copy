# 能力路线图

## 当前项目目标

框架支持 Godot、Unity、Cocos2d-x 三种引擎。**联机只支持同引擎房间**，房主与客人运行同一游戏、使用兼容的对象模板和字段定义。三个平台复用 C++ Core 的会话、对象复制、写权与 RPC，各自负责本地对象、场景和回调。[同步契约](specs/game-session.md#同引擎客户端同步) · [引擎边界](decisions/engine-boundary.md)

| 支持的房主与客人 | 在同级 examples 仓库运行的车场验收命令 |
|---|---|
| Godot ↔ Godot | `python -B tools/verify_yard.py play --platform godot --authority` |
| Unity ↔ Unity | `python -B tools/verify_yard.py play --platform unity --authority` |
| Cocos2d-x ↔ Cocos2d-x | `python -B tools/verify_yard.py play --platform cocos2dx --authority` |

每组分别核对对象身份、属性、写权交接、RPC 和车场断线恢复。早期混合引擎实验单列为历史诊断。[三组同引擎实测](../task/gameplay-components/验收/本机.md) · [历史专项数据](../task/fusion-client-parity/余项验收.md)

2026-11-26，已按当前源码核对[运行时架构](architecture.md)。本地已有的 Core Release 构建复跑 9/9 通过，覆盖复制、兴趣、写权、压缩与迁移等路径。引擎端复现入口和既有各版本实测见[验证与复现](architecture.md#验证与复现)。框架与示例两仓的逐份核对、构建标识、附件复算及本轮未复跑的项目见[文档核对记录](archive/2026-11-26-document-review.md)。

2026-11-29，Core 字段绑定支持对象默认间隔和逐属性覆盖，Godot 的 **Netcode 同步属性** 面板将配置交给 Core，按到期掩码读取属性。对象的 tick 间隔与字段的物理帧间隔现由 Core 一并判断。Godot 在完整应用写权基线后报告就绪，并向 Core 提交本轮实际读取的字段。可用 `python -B tools/verify_godot_native.py` 复跑编辑器、写权交接、字段独立采集和双端投递验证。[五项回归与复现命令](../task/godot-platform/验收/属性同步性能.md#采集调度与写权回归复核) · [配置方式](specs/godot-scene-sync.md) · [读取次数与构建版本](../task/godot-platform/验收/属性同步性能.md#配置普通属性的采集间隔)

同日验证原版 Fusion Godot Preview 555 的 Shared 房。`update_interval` 为 `1、4、16、1` 时，权威端出站的平均间隔分别为 33.430、134.559、533.449、33.153 ms，四轮都读取 240 次。原版 Linux 插件将该设置传入 Core 的本地对象发送分频。Web 探针 `--mode outbound` 直接对照权威端 WebSocket 帧中的状态序号。[出站实测](../research/fusion/findings/client-audit.md#权威端实际出站的对象状态) · [复现命令](../research/fusion/probes/README.md#原版-web--属性采集与发送限频)

2026-11-30，Godot 原生复制节点分开配置物理帧采集间隔 `sample_interval` 与对象发送间隔 `update_interval`。编辑器增加兴趣模式、对象插值时间和普通 Auto 根的坐标空间。Windows x64 构建 `090b3f587fe5a5df/cbf5e42faf86fa66` 通过 Core 9 项测试、Godot 原生编辑器与双端回归，以及 sync-lab 的 128 球双端核验。`--case cadence` 中双方各连续 60 个物理帧写值，将发送间隔从 1 切至 8，房主收到的不同状态数从 34 降至 5，客端从 33 降至 5，两轮均收到终值。复现命令为框架仓的 `python -B tools/verify_godot_native.py` 和示例仓的 `python -B tools/verify_sync_lab.py 128 --sdk sync-lab/addons/netcode --require-proxy-changes`。[配置与兼容规则](specs/godot-scene-sync.md#原生节点接入)

幸存者随附 SDK 的 `cadence` 与 `simulation` 双端复跑通过。怪物模板使用 Global，`update_interval=1`，沿用普通房间 30 ms 发送步。空间 AOI 的分发端、区域形状、距离降频与重入行为已与 Fusion Godot Shared 对照。[AOI 对照](fusion-core-comparison.md#空间兴趣与接收方发送频率) · [幸存者默认配置](../../examples/horde-survivors-3d/README.md#调整玩家和怪物的网络同步)

## 玩家联机全流程与 Fusion 选型

2026-11-25，[联机同步全流程对比](fusion-session-comparison.md)贯通建房、首帧、对象权威、双向复制、输入重演、引擎呈现和恢复，分别列出 Fusion 3 Core/Godot 与 Fusion for Unity 2.1.4 的证据。开发安装 Core `929c4f1663907b23` 的 Release CTest 复跑 9/9 通过，Godot 4.6.1 原生 `shared`、`simulation` 双进程均通过，客人持续输入阶段结束时双方确认至 372、值均为 744。Unity 原版同场、同构建下字段与 word 模式的整房收益、跨网可达性仍待验证。Godot 已另测两款插件在 TCP 回环中同步 1024 个球的字节与耗时。[对象、属性和分项计时](../task/godot-platform/验收/sync-lab单球同步开销.md) · [三轮逐项审核与复跑记录](../task/fusion-client-parity/验收/全流程文档审核.md)

## Unity 与 Photon Fusion 对齐

已规划 Unity 同引擎对照，参照 Fusion for Unity 2.1.4 Build 2500。从同一球 Prefab 的接入、属性内存、上下行差量与回调时序开始，再做 1024 对象分项计时及 UPM 净装复核。当前完成源代码与包版本盘点，原版 Unity 双端对照待执行。[检测范围、实验与验收顺序](../task/unity-platform/Unity与Fusion对齐检测计划.md)

## Godot 原生节点与 sync-lab

幸存者的性能验收保留 1024 怪、每怪 13 个字段。分项覆盖持权采集、代理回写、兴趣筛选、房间构包、压缩和 TCP。能力是否受益以同负载实测为准。聚怪时周围格子可能覆盖绝大多数怪物。单格过滤可以减负，但区外代理会停更，累计对照采用全局兴趣。[1024 怪累计结果与逐轮验收](../task/godot-platform/验收/属性同步性能.md#优化效果总览) · [兴趣覆盖与 Fusion 对照](../task/godot-platform/验收/属性同步性能.md#fusion-godot-3-与-netcode-的-aoi-核对)

原生空间兴趣支持按客机筛选、区域分频、写者保留兴趣和低频对象错峰。后续容量复核应固定可见对象数、持权数量及物理补步口径。当前 1024 怪分项热点与分机复验入口在游戏交接记录。[空间兴趣配置](specs/godot-scene-sync.md#空间兴趣与输入预测) · [压力场景交接](../../examples/task/horde-survivors-3d/1024怪压力场景卡顿交接.md)

2026-11-26，Godot 4.6.1 双端用 1024 个八字段小球分别实测随附版和逐 word 开发版，每版两场。常规 10 Hz 满载下，每条下行对象记录分摊 52.31–52.42 B 和 32.16–32.32 B；四场均通过客机 1023 个远端对象的字段校验。[单球内存、带宽与物理步耗时](../task/godot-platform/验收/sync-lab单球同步开销.md)

2026-11-24，Godot 的原生 Shared、Spawner 和 TCP 房间已交付。原版 555 与 Netcode 的单字段生成对照覆盖预回调、入树、首个 setter 和生成信号。新版 sync-lab 通过 128、512 对象和两组用户键切换。空间 AOI、ServerReplicator 输入重演、旧工程与 Windows 导出通过复跑。[计划与阶段证据](../task/godot-platform/原生节点与Fusion用法对齐计划.md) · [负载和迁移验收](../task/godot-platform/验收/T5.md)

原生协议 v2 的回归覆盖生成首写、Node 引用、回调移除、写权交接 RPC、目录拒绝和连续 60 Hz 输入。v3 发布加入已协商的玩家名单、条件属性更新与删除、单例 RPC、上下文和节点参数，并恢复预测旁观者的字段插值。v4 支持逐条输入 delta、选中本端的同步 RPC 和 Transaction 布尔投票。v5 房主按队首 delta 累计消费远端输入并同步提交本机输入。客端可以在入房回调中同步生成本地节点。RPC 补充发送者便捷方法及零参失败回调。[复审证据与复现](../task/godot-platform/验收/T5.md#原生协议-v5)

v5 的 Shared 动态生成补齐返回后首值。房主及客端可在同一调用栈内给 `spawn()` 返回的节点赋值，远端首个 setter 与两个生成信号读到更新值。原版证据来自 Fusion 555 Web。[首值对照](../task/godot-platform/验收/T0.md#同一调用栈中的返回后赋值) · [双端回归](../task/godot-platform/验收/T3.md#对齐返回后赋值)

早期 512 对象 Windows 双窗口回放覆盖八字段、10 Hz 满载和两组 AOI 切换。该轮 Fusion Cloud 入房返回 1040，随后使用同一 Preview 555 完成了 Cloud 双端入房和字段切换。[早期分项回放](../task/godot-platform/验收/T5.md#512-对象的双窗口帧率) · [后续 Windows 双端证据](../research/fusion/findings/client-audit.md#不同物理步的采集与发送限频)

原生 Shared 接收路径增加按变化回写选项，适用于根节点普通字段，sync-lab 已启用。两轮审核补齐 Fusion 555 接收分支证据，修正绑定前配置读取与 Windows PowerShell 的净装入口。该阶段的 Godot ZIP 与当时随附插件逐文件一致。512 对象在 60 FPS 上限下，客机单核等效 CPU 由 81.6% 降至 33.6%。[两轮审核和复现](../task/godot-platform/验收/T5.md#两轮审核与交付复验)

迁移前，1024 对象的 Netcode 同机双窗口实测为房主 6.14 FPS、客机 60.00 FPS。房主节点同步和业务更新共约 18.77 ms/物理步，停写后仍有约 14.75 ms/步的节点同步。[1024 档计时与对照](../task/godot-platform/验收/T5.md#1024-对象耗时拆分)

先行的 C++ 权威采样原型将 1024 对象满载房主的节点同步从 16.58 降到 8.92 ms/物理步，FPS 从 5.90 升到 37.37。这组原型数据用于验证迁移方向。[C++ 原型对照](../task/godot-platform/验收/T5.md#权威节点直接由-c-采集和提交)

首次迁移到原生 C++ 的 sync-lab 回放使用 `5ce4ee1e67e62812/cbd0dce8d269280e`。当前随附插件、开发安装和原生补装 ZIP 各自按 `build-id.txt` 核对。旧 Room、Spawner 与脚本复制器使用兼容包。[迁移前后验收](../task/godot-platform/验收/T5.md#sync-lab-随附插件部署) · [版本核对](sdk-validation.md#选择要验收的-sdk)

已核对 sync-lab 随附构建的 TCP 收发与 Fusion 555 Shared Authority。实测覆盖 Netcode 压缩快照、对象版本 ACK 和写权上行。Fusion 侧的结论来自公开文档、555 客户端静态路径及既有 Web 双端结果。[迁移前抓包与布局](fusion-core-comparison.md#sync-lab-迁移前的属性状态收发)

2026-11-25，Core 加入定长 word、发送扫描 Shadow 和按确认版本筛选差量，覆盖房主下行及客机持写权上行。Core 9 项测试通过，包括不同 ACK 的掉包恢复、集合缩短、旧 SDK 下行回退和恢复数据更新。Godot、Unity 和 Cocos2d-x Release SDK 使用同一份 Core 构建成功。Godot SDK `9d99fde806a3e930/cbd0dce8d269280e` 通过原生 Shared 双端以及 sync-lab 1024 对象无窗口测试。客机全量窗口推进 1023 个远端对象，AOI 可见数依次为 1024、524、524、1024。复现使用 `python -B tools/build.py core`、`python -B tools/verify_godot_native.py --case shared` 和示例仓的 `python -B tools/verify_sync_lab.py 1024 --sdk ../netcode/out/install/win-x64-msvc-mt/Release/godot/addons/netcode --seconds 36 --require-proxy-changes`。同构建双窗口的帧率、CPU 与线上字节数留待单独对照。[状态布局与流程](specs/property-binding.md#状态布局和差量)

同日两轮复审确认并修复车场直连协商、量化切换和授权基线三个问题。Core `929c4f1663907b23` 的 9 项测试、车场 `match` 与 `prediction` 均通过。回归包含首次协商包丢失、未协商时双向字段回退、换局、旧投影迟到、同一发送间隔内采样值改回原样以及延迟投递同代授权。用现版车场及上一发布 Core `7c86097d5ebf426f` 的车场各编译一个进程，在本机 Direct 链路对调房主与客机，两组均通过移动与持权提交校验，房主分别接纳 69 和 70 次状态。三个 Release SDK 均基于修复后的 Core 构建，Godot `929c4f1663907b23/cbd0dce8d269280e` 通过原生 Shared 双端。[车场协商回归](../../examples/tests/match_test.cpp) · [投影回归](../tests/core/replication_test.cpp) · [授权基线回归](../tests/core/game_session_test.cpp)

修复版 Godot SDK 通过同一条 sync-lab 1024 对象无窗口命令。两端退出码为 0，客机全量窗口持续推进 1023 个远端对象，AOI 可见数依次为 1024、524、524、1024。验收通过 `--sdk` 指定本地安装的 SDK。改动分别提交为 `netcode` 的 `9828d9e` 和 `examples` 的 `25925e5`，提交内容独立构建通过 Core 9 项和车场新旧 SDK 各 2 项测试。[开发安装与随附包](sdk-validation.md#逐-word-修复版开发安装)

2026-11-28，可靠快照和客机写入确认按连接查看发送预算。单客下行限速的 1024 怪定向回放中，房主采样待发峰值 789,325 → 32,986 B，240 次拾取和一次升级完成。八端 512 对象的 AOI 与限速恢复通过。后续可用独立传输流对照 TCP 内核队头阻塞，分机帧率仍待采样。[积压与恢复证据](../task/godot-platform/验收/属性同步性能.md#幸存者操作积压与逐连接快照预算)

2026-11-28，修复单包预算由写入确认独占、可靠写入逐步重复发送、以及初次校时过早替换探测号。同机 400 和 600 ms 附加 RTT 的 A 档回放恢复移动；1024 怪目标的 C 档限速爆发完成对账。分机帧时和长期拥塞仍可按现有 relay 命令复测。[审核复测](../task/godot-platform/验收/属性同步性能.md#单包预算高延迟校时和爆发回放)

2026-11-28，第二轮审核补做单客上行限速。在 1024 怪 C 档持续写入下，客机 TCP/Core 待发合计峰值 783,084 B，240 次拾取于客机启动后 12.236 秒收齐，按最早放置时刻推算的延迟上界为 5.236 秒，恢复后账本一致。现有仓库夹具复测的实际放置至收齐时间为 5.157 秒。客机写入上行预算待实现，下一轮按同一限速窗口对照确认时延、队列峰值和写入终值。[上行积压复测](../task/godot-platform/验收/属性同步性能.md#客机上行持续写入的积压复测)

## 独立 SDK 与示例迁移

Core、Godot、Cocos2d-x、Unity 已按独立安装包交付。当前命令、平台兼容范围和外部消费复验见[SDK 验收](sdk-validation.md)。以下早期任务中的命令以当时的仓库布局记录，当前游戏命令从[示例仓库](../../examples/README.md)执行。

2026-11-24，审核修复覆盖 Core 检查点、对象 RPC 生命周期、TCP 房间准入，以及 Godot 空间兴趣、Unity 字段绑定与 Cocos 回调寿命。Windows x64 Release 的 Core 和三个平台包从同一构建重发到本地包槽。构建标识、验证范围和复现入口见[结项验收归档](archive/2026-11-24-netcode-audit.md)。

## 新增任务 · Godot 3D 局域网 FPS

2026-11-22，`../examples/shiftline/` 已交付独立的 **Shiftline**，复用 Godot Netcode 插件实现 8 人双层仓库团队死亡竞赛。F5 开房、同机满员与补位、双视角换弹、补给和晚加入、30 分结算与同房重开通过复验。仓库、角色、界面和特效可直接在 Godot 场景中编辑。Windows x64 包通过干净解压启动，新旧场景版通过同机互联，修订后的 6 个验收门槛全部通过。[执行状态](../task/godot-fps/执行状态.md) · [玩法与复现](../../examples/shiftline/README.md) · [包与实测](../task/godot-fps/验收/G6.md)

## Godot 属性同步性能记录

纯属性和八人限带宽的历史结果由专项验收维护。15 格主矩阵的终值及身份检查、5,000 字段的空闲与变化、512 对象的限带宽恢复分别有原始记录和复现入口。[属性同步验收](../task/godot-platform/验收/属性同步性能.md) · [八人限带宽](../task/godot-platform/验收/属性同步性能.md#2026-11-23-八人限带宽与构包准入) · [Fusion 双端与 CPU 对照](../research/fusion/findings/property-profile.md)

兼容脚本的场景 RPC、驾驶模板、选择器与导出冒烟见 Godot 专项。当前原生 Spawner 与单例 RPC 的配置在现行规格中维护。[兼容场景验收](../task/godot-platform/执行状态.md) · [驾驶双端](../../examples/tools/verify_godot_racing.py) · [场景 RPC 双端与第三人](../../examples/tools/verify_godot_scene.py) · [原生与兼容 API](specs/godot-scene-sync.md#声明和调用-rpc)

## 最近交付 · 通用玩法接入

2026-11-21，复制字段扩至 16 类，命名 RPC 可按模板校验参数，可挂载组件已接入三种引擎。Windows x64 本机三组同引擎双端均通过。每组都核对了两个进程的最终分数 42、八个字段、引用解析、二维与三维刚体，以及交接写权后的双向方法。Core 的 Debug 和 Release 各通过 11/11 项。[执行状态](../task/gameplay-components/执行状态.md) · [六个进程的指标](../task/gameplay-components/验收/三组双端.json)

从同级示例仓根目录执行 `python -B tools/verify_gameplay_components.py` 可复现控制台用例。这次验收使用按完整字段发送集合的旧格式。逐 word 模式按模板的定长槽位发送变化的 word，接收端按字段解码集合。[现行复制规格](specs/property-binding.md#状态布局和差量) · [计划及范围](../task/gameplay-components/执行计划.md) · [构建与验收](../task/gameplay-components/验收/本机.md#复现)

## 已有里程碑

已验收 [Fusion 客户端深化计划](../task/fusion-client-parity/深化计划.md)。各适配器的局域网玩法、二维和三维刚体、三任玩家房主、源码入口及剩余差异见[本轮逐项结果](../task/fusion-client-parity/深化状态.md)。

深化前的基线审计发现，对象归属按模板登记、部分 RPC 沿用对象原归属、两人房接替以及脚本预测入口，都会影响通用玩法接入。13 项各自的原版依据、当前代码和可区分差异的实验见 [Fusion 逐项对照](../task/fusion-client-parity/Fusion逐项对照.md)。

2026-11-21 的首轮交付完成了 13 项 Fusion 客户端能力的本地验收。通用会话支持逐对象客户端写权、自定义多模型预测、本地房间发现和一次热备房主接替。原车场通过四人百对象弱网回归。合作机关轮换引擎开房和车场九种配对均属于当时的兼容性诊断。Steam 与跨机公网按本轮范围跳过。[执行计划](../task/fusion-client-parity/执行计划.md) · [逐项结果](../task/fusion-client-parity/执行状态.md) · [验收记录](../task/fusion-client-parity/验收/记录.md)

首版访谈、M0–M6 计划和当时的七个验收入口见[首版执行计划](../task/cross-engine-sync/执行计划.md)和[首版执行状态](../task/cross-engine-sync/执行状态.md)。

Godot 4 接入独立登记，沿用 Cocos2d-x 的 M0–M6 门槛。[Godot 接入计划](../task/godot-platform/总纲.md) · [Godot 执行状态](../task/godot-platform/执行状态.md)

可替换传输已通过 Windows x64 的 G1–G4 验收。新会话默认使用纯 TCP，三个引擎均完成外部 DLL 替换、重连和双向 RPC。Direct 通过跨版本互通，三版性能各过 15 格。[传输改造方案](../task/transport-providers/改造方案.md) · [执行状态与复现入口](../task/transport-providers/执行状态.md)

Steam P2P 已接入 Windows x64 构建，可复用原房间、RPC 与状态复制。Steam 账号联机、关闭顺序和重连待双端验证。[后端设计和复现命令](decisions/game-transport.md#可选后端-steam-p2p)

## 三端联机大厅

Cocos2d-x、Godot 和 Unity 的 Windows x64 版默认进入联机大厅。2026-11-20 同机验收覆盖网卡选择、随机与手填端口、加入、名单、双向中文聊天、踢人后原端点重进和开局。Cocos、Godot 通过引擎控件触发操作，Unity 核对 Release 大厅画面和同一构建的原生联机接口。核心四项和三种引擎的真实双进程玩法回归通过。[房间行为规格](specs/room-rejoin.md)

在同级示例仓根目录用 `python -B tools/package_yard.py --verify-play` 和 `python -B tools/package_godot.py --verify-play` 复跑解压包。Unity 用 `python -B tools/verify_yard.py play --platform unity --port 43263 --capture` 复跑 Windows Player。Unity 主客最终摘要均为 `10504552017930006839`。[Unity Player 启动说明](../../examples/yard/unity/README.md)

## 第一阶段验收

每个接入平台以同一种引擎运行房主和客人。首轮优先验收 Unity ↔ Unity，使用 Windows x64 真实 Player 双开，核对属性同步、RPC、对象创建销毁和断线后恢复原身份、原对象与当前场景。三种引擎现均已通过各自的本机写权与重连用例。

Unity ↔ Unity 已在正常网络与 UDP 故障注入下通过。两端的最终状态摘要一致。[Unity 接入设计](decisions/unity-platform.md) · [验收证据](../task/unity-platform/验收/验收.md)

Unity 公网 IPv4 直连技术验收通过。正常和 UDP 故障注入两轮均经本机独立入口转发 TCP 和 UDP，重连使用新的来源端口，原玩家、车辆及最终场景恢复。实际部署仍需确认公网 IPv4、双协议入站及防火墙规则。[公网技术验收](../task/public-connectivity/验收/公网验收.md) · [分机部署命令](../task/public-connectivity/执行计划.md#实际公网部署命令)

<a id="当前活动项--property-binding"></a>

## 首轮单属性基线

此节记录最早的单属性基线。房主 A 向同引擎客人 B 同步浮点字段 `net_input_x`。现有 Fusion Shared Authority 样例用于研究属性机制，运行原版探针时以该对象的实际权威端为 A。可直接复跑的入口是[两条离线基线命令](../research/fusion/probes/README.md)。场景输入和首轮预期结果见[单属性同步规格](specs/property-binding.md)。

| 维度 | 当前状态 |
| --- | --- |
| 原版证据 | 三包的 17 个原生库指纹匹配。47 个可读脚本、295 个 Godot 直接注册方法、Linux Core 与 Realtime 的 210 和 150 个函数起点均可逐项复查。Windows 原版已跑类型布局与 Schema 导出。Web 原版已跑 Shared 属性、权威、AOI、RPC、刚体、地图与成员，以及 Host 的输入重演。[客户端拆解与差距](../research/fusion/findings/client-audit.md) · [构建指纹](../research/fusion/builds/racing-3.0.0.md) |
| 自研实现 | 独立 C++ 核心和 Cocos 4 通过双窗口联机验收。状态差量在丢包、重复、乱序下收敛，房主与三个客人已对齐百对象状态。[首版运行时契约](decisions/first-edition-runtime.md) |
| 原版与自研对照 | 原版 Web 双端均已入房。60 和 30 Hz 下，权威端每 60 个物理步各有 60 次 getter，对照组和稳定代理均为 0。Host 对 60 个不同输入各执行一次，预测端可重置并重复回放。当时的自研对照点是字段采集、ACK、房主保留最新输入和客端显示插值。[复现命令](../research/fusion/probes/README.md) · [两边机制](fusion-core-comparison.md) |

进一步量化时，可固定物理频率改变发送频率，并对齐本机采集、远端应用与真实传输计数。对象依赖的就绪位和通知位已有静态写入与消费证据，人为延迟其中一个依赖的客户端轨迹仍待测。[双端探针](../research/fusion/probes/cloud_web.py) · [原生 Ready 分支](../research/fusion/findings/client-audit.md)

## 本版目标 · 通用对象同步与客户端写权

在同一玩家房间内，房主可以把某个对象的状态写权授给指定客户端，其他对象仍由各自的写入者管理。框架按对象身份、schema 和授权代次处理状态。模板决定业务规则和可委托字段。验收使用一个离散拼图和一个连续运动对象，覆盖获权提交、旁观者同步、交接、失联及旧包失效。现有车场提供引擎接入和既有联机基线。[框架职责与验收](specs/object-authority.md) · [改动落点](fusion-core-comparison.md#10-当前项目的改动顺序与交付能力)

2026-11-21，Windows x64 的三进程拼图、Unity／Godot／Cocos2d-x 同引擎双窗口以及四人百对象 UDP 故障运行均通过。拼图复跑用 `python -B tools/verify_puzzle.py --port 43270`。车场复跑用 `python -B tools/verify_yard.py play --platform <平台> --authority`，平台可选 `unity`、`godot` 或 `cocos2dx`。原版参考构建和边界见能力规格，同机自研数据见[验收报告](../task/cross-engine-sync/验收/M6.md#对象写权专项)。

## 样例专项 · 物理同步与预测

2026-11-22 增加了双端 Godot 活动刚体数量测试。一个玩家驱动全部球，另一个玩家记录物理步、状态标记年龄、动态接触与最终睡眠；覆盖独立运动和成对碰撞。自研回环和 Fusion Preview 555 Web 云房使用同一份运动与采样脚本。多人分别持权及密集接触岛的容量仍待单测。[规模与边界](../research/fusion/findings/rigid-body-scale.md) · [复现命令](../research/fusion/probes/README.md#活动刚体数量与成对碰撞)

[离线交互教程](physics-prediction.html)用同一辆车演示两种权威数据流、首步输入迟到后的同 tick 对账，以及 Unity、Godot 和 Cocos2d-x 的物理适配边界。

房主权威输入预测、检查点、按模拟步重演、远端快照缓冲均已进入运行时代码。断下行 150 ms 的固定步实验中，本车第 16 ms 开始移动。仅扰动车速产生 8.18 个车场单位的偏差，下一检查点重演后位置与参考轨迹相同。该里程碑覆盖九类字段及场景依赖就绪，当前字段表见[属性规格](specs/property-binding.md)。三维接触与关节的独立回放另有[成组实验](../task/fusion-client-parity/余项验收.md)。[时间与重演](specs/physics-prediction.md#已实现的房主预测) · [里程碑实测](../task/cross-engine-sync/验收/M6.md)

车场的车辆单步、输入确认、三端显示与重连用于检验连续运动模型。车辆选择委托时沿用通用对象写权契约，验证交接时的速度和碰撞环境。[车场接管用例](specs/physics-prediction.md#客机写权的交接与续玩)

## 能力顺序

| 顺序 | 能力 | 阶段完成时能够演示什么 |
| --- | --- | --- |
| 1 | 单对象、单属性 | A 写、采集、投递及 B 应用可分开观察，离线可复现 |
| 2 | 多属性与节点寿命 | 同节点两属性、子节点属性、目标被释放后替换的行为均有依据或显式决定 |
| 3 | 首个 engineplatform | 两个 Cocos2d-x 进程在 Windows x64 读取声明式配置；可移植 core 独立构建。后续里程碑分别完成 Godot 和 Unity 接入 |
| 4 | 跨进程与状态收敛 | 两个进程在丢包、重复、乱序情况下达到约定的最终状态 |
| 5 | 会话与 RPC | 验证开局后拒绝新成员、已入局客人收到房主生成或销毁的对象、房主关闭或失联、当前会话 RPC；普通客人保留席位并重连原车，正常结算后回房间等待 |
| 6 | 运动和规模 | 在本机验证 2D/3D 变换及显示位置插值；目标为 4 人（含房主）、100 个复制对象，记录活跃比例与负载。跨设备实测待具备环境 |

### 2026-11-21 工作区验收

九组 Windows x64 联机运行通过。三引擎各自验证房主预测和客户端写权，Godot 房主与 Unity 客人验证故障下的类型化字段和重连，四人百对象分别验证集中结算与混合写权。Godot／Unity 混合房是当时的兼容性诊断。压力数据来自同机 Release 构建。[各场景指标与运行命令](../task/cross-engine-sync/验收/M6.md#三引擎与故障进程复验)

脚本房主接替、三维刚体组和原版同输入编码对照的结果见[余项验收](../task/fusion-client-parity/余项验收.md)。
