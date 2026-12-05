# 引擎边界、状态布局与本地绑定

Godot、Unity 和 Cocos2d-x 各有一个平台 SDK。房间只支持同一种引擎的玩家，游戏两端按兼容的模板、字段及 RPC 定义解释消息。复用范围是 SDK 的 C++ 核心，每个引擎自行实现对象绑定和生命周期。[同引擎客户端同步](../specs/game-session.md#同引擎客户端同步)

`core/` 提供状态、会话和传输接口，`network/` 提供 TCP、Direct 等传输实现，`engineplatform/` 负责本地对象的访问。最初的 `property-binding` 实验从 Cocos2d-x 声明式绑定起步。Fusion 参考构建的布局另见[原版研究记录](../../research/fusion/findings/property-binding.md)。

## 改动前确认归属

实施任何改动前，先在当前任务说明或对话中写明归属。按**要改变哪条行为、谁持有决定它的状态**来判断。从真实调用入口追到该模块，列出预计修改的源码或资源。跨层需求逐项分工，同一条规则由一个模块维护。排查中发现归属变化时，先更新判断，再继续实施。

| 改动前写明 | 内容 |
| --- | --- |
| 目标与主责 | 哪个可观察行为要改变？依据下表，它归 Core、Platform、项目，还是传输驱动？ |
| 位置与分工 | 主责源码或资源在哪里？还有哪些层要改接口、传参数或消费结果？仅作为复现入口的场景也可在此注明。 |
| 验证 | 用哪个用例证明主责层行为正确？跨层时，从哪个引擎或游戏入口验证接通？文档和工具变更写明其服务的层及对应检查。 |

例如，“把幸存者普通怪的血量改为每 6 帧采集”归项目配置。预计修改 `actors/enemy_replication.tres` 中 `hp` 的覆盖值，沿用 Godot 配置面板与 Core 调度。双端验证持权端读取间隔和客端血量终值。如果问题变成“间隔调大后的同一 tick 又采了一次”，主责转为 Core，先用帧号和 tick 序列复现。

## 归属与源码入口

| 主责 | 由这一层决定的问题 | 源码入口 |
| --- | --- | --- |
| **Core · 状态与采集** | 字段身份、类型与布局，对象默认间隔和字段覆盖的含义，哪些字段到期，跳帧后如何采集。按接收者选快照、计算差量、维护基线、修订与确认。 | [字段绑定与调度](../../core/state/layout.hpp) · [快照复制](../../core/state/replication.cpp) |
| **Core · 会话与发送** | 房间、玩家、对象、写者代次及可写字段，部分采样怎样合并，RPC 的路由与确认，预测输入怎样重演，兴趣筛选和每条连接的快照预算。Session 属于 Core。 | [对象写权](../../core/session/object_authority.cpp) · [部分字段提交](../../core/session/script_game.cpp) · [发送预算](../../core/session/outbound.cpp) · [模型预测](../../core/session/model_prediction.cpp) |
| **Platform · 引擎适配** | 在哪个引擎回调里取样，如何从节点、组件或刚体读取字段，如何转换为 Core 值并写回。平台负责本地对象挂载、setter 重入、插值、信号及编辑器配置的保存和撤销。 | Godot [运行时绑定](../../engineplatform/godot/scene_binding.cpp) / [属性面板](../../engineplatform/godot/scene_editor.cpp) · Unity [复制组件](../../engineplatform/unity/managed/NetcodeReplica.cs) · Cocos2d-x [复制组件](../../engineplatform/cocos2dx/replica_component.hpp) |
| **项目 · 游戏与配置** | 哪些玩法状态需要同步、某个字段具体隔几帧、哪类角色应申请写权、何时开战、怎样判定命中和结算。游戏专用的消息和表现也在这里。车场多引擎共用的驾驶规则仍由车场维护。 | 幸存者 [怪物同步资源](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/actors/enemy_replication.tres) / [写权分配与开局](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/arena/run.gd) / [战斗账本](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/combat/ledger.gd) · [车场共享代码](https://github.com/bobozai2019/netcode_example/tree/main/yard/shared) |
| **Transport · 传输驱动** | TCP、Direct 如何建立连接、分帧、排队并写入套接字，如何报告阻塞、断开及已接纳的消息数。Core 定义会话所用的传输接口，provider ABI、加载和驱动实现在框架的 `network/`。 | [Core 传输接口](../../core/transport/transport.hpp) · [provider ABI](../../network/api/netcode/transport_provider.h) · [模块加载](../../network/host/provider.cpp) · [TCP](../../network/tcp/provider.cpp) · [Direct](../../network/direct/direct.cpp) |

可选 Steam 传输源码在 `core/transport/`，修改其连接行为仍按传输驱动验收。游戏目录里的 `addons/netcode/` 是安装的 SDK。修 SDK 时回到对应框架源码，构建后再更新项目使用的制品。项目自己的 `.tres`、`.tscn` 和玩法脚本直接在示例仓维护。[构建目标](../../core/CMakeLists.txt) · [示例安装入口](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/launch.py)

### 幸存者项目内的分工

| 要改的行为 | 项目代码入口 |
| --- | --- |
| 开房、模式 A/B/C、分配怪物与推进对局 | [arena/run.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/arena/run.gd) |
| 角色与怪物有哪些状态、模板同步哪些属性 | [actors/state.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/actors/state.gd) · [怪物复制配置](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/actors/enemy_replication.tres) |
| 伤害、掉落、升级与重复命中的结算 | [combat/rules.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/combat/rules.gd) · [combat/battle.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/combat/battle.gd) · [combat/ledger.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/combat/ledger.gd) |
| 拾取、命中等业务消息的合批、优先级与重试 | [net/channel.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/net/channel.gd) |
| 场景呈现、怪物批量绘制和 HUD | [arena/view.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/arena/view.gd) · [actors/batch.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/actors/batch.gd) · [ui/interface.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/ui/interface.gd) |
| 压测怎样布场、采指标及核对双端结果 | [benchmark/probe.gd](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/benchmark/probe.gd) · [benchmark/run.py](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/benchmark/run.py) |

## 容易混淆的改动

字段采集调度、部分字段提交和写权就绪的细节取自 2026-11-29 的本地开发版本。

| 需求或现象 | 怎样定位 |
| --- | --- |
| **属性同步间隔** | 游戏选字段和数值。Godot 的 `NetcodeReplicationConfig` 保存默认采集间隔和字段覆盖，复制节点的 `sample_interval` 可覆盖资源默认值。绑定将 `NodePath` 映射为字段槽，提供物理帧号和需要的网络 tick。Core 的 `FieldSamplingSchedule` 处理默认 1 帧、字段值 0 继承、对象 tick 门限和跳帧后每个到期字段只取一次。Godot 按返回掩码调用 getter。复制节点的 `update_interval` 按房间发送步控制客端写者上行和房主快照下行。实际发送还取决于状态变化、观察者兴趣及发送预算。[项目资源](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/actors/enemy_replication.tres) · [Godot 接入](../../engineplatform/godot/scene_binding.cpp) · [Core 调度](../../core/state/layout.cpp) |
| **写权与就绪** | “C 档把哪些怪分给客人”归项目。“这个玩家、这代写权能否提交”归 Core。“Godot 节点是否已把这代完整基线写完，setter 内能否看到就绪”归 Platform。交权问题按授权、基线安装、玩法开始写入三个时刻分别取证。[游戏分配](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/arena/run.gd) · [Core 写权](../../core/session/object_authority.cpp) · [Godot 就绪判断](../../engineplatform/godot/scene_binding.cpp) |
| **部分字段提交与回写** | Core 合并到期字段、保留未采样值，给出应纠正和需要复查的只读字段。Godot 按顺序执行 setter，并检查前一个 setter 是否改动了后面的属性。分别用 Core 样本和带副作用的真实属性验证。[Core 提交回归](../../tests/core/game_session_test.cpp) · [Godot 脚本绑定](../../engineplatform/godot/scene_replicator.gd) |
| **1024 怪时出现积压** | 先量积压发生在哪段。业务队龄升高，查项目的拾取、升级与命中队列。Core 待发量升高，查快照构包和逐连接预算。驱动已接纳的字节堆积，查 TCP 写出。若耗时集中在逐节点 getter 或 setter，查 Platform 的采集和项目属性回调。[业务队列](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/net/channel.gd) · [发送契约](transport-provider.md) · [分项实测](../../task/godot-platform/验收/属性同步性能.md) |

## 按归属验证

- **Core** 用确定的帧号、tick、写权或收发序列直接断言结果。在框架仓运行 `python -B tools/build.py core`。[Core 测试](../../tests/core)
- **Platform** 走受影响引擎的真实入口。Godot 在框架仓运行 `python -B tools/verify_godot_native.py`，按需覆盖资源重载、属性回调、交权或双端收发。Unity 和 Cocos2d-x 的同引擎入口见运行时架构。[平台验收入口](../architecture.md#验证与复现)
- **项目** 用受影响的游戏模式、场景资源和实际加载的 SDK 复现。幸存者的双端压力回放可核对存活数、命中与 HP 摘要。[游戏回放命令](https://github.com/bobozai2019/netcode_example/blob/main/horde-survivors-3d/README.md#复现)
- **Transport** 用驱动契约检查接纳、阻塞和断开。涉及 Core 发送预算时，再验证会话在慢连接上的最终收敛。[驱动契约](../../tests/transport/contract.cpp) · [TCP 用例](../../tests/transport/tcp_contract.py)

## 状态布局与本地绑定

Session 支持房主按对象委托客户端写权。Core 的类型和线协议仅引用对象、模板、玩家、代次和状态进度。游戏模型声明字段、验证与恢复规则，具体引擎负责读写实例。离散拼图和连续运动模型共享此接口，只有启用预测的模型需要实现单步重演。[通用对象同步契约](../specs/object-authority.md)

各平台把本地属性转成 Core 的模板字段值，Core 负责定长 word 布局、发送阶段的 `Shadow` 扫描与差量。平台可分别迭代属性访问、回调和场景生命周期。[属性同步规格](../specs/property-binding.md)
