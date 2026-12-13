## 正式 UI 与美术资产（本次更新）

- `Content/UI` 保存可在 UMG 设计器编辑的 Widget Blueprint，文字、布局、按钮和列表条目均可直接修改；原有 C++ / 蓝图业务逻辑共用这套界面。
- 运行时只更新控件、绑定事件和实例化条目资产；不依赖离线制作工具。修改资源后保存，再运行对应 Demo 关卡。
- `Content/Art/BP_QuestVisuals` 保存可编辑的场景、机器人与组件层级，`Art/Materials` 保存材质实例。组件标签用于角色肢体和交互对象绑定，修改外观时保留这些标签。

# UE 5.8 任务系统

黑白青紫的 3D 营地示例：任务接取、目标推进、奖励领取与后续任务解锁。提供 Blueprint 和 C++ 两套任务流程，共用配置、基础数据辅助函数、界面与场景。

## 运行与操作

1. Windows 上用 UE 5.8 打开包内 Quest58.uproject，点击 Play。最小宿主包含匹配的 Win64 编辑器 DLL；修改 C++ 或接入其他环境需要相应编译工具链。
2. 地图为 /AstroQuest/Demo/Maps/L_QuestCamp。看不到插件内容时，在内容浏览器设置中开启“显示插件内容”。
3. WASD 移动，E 与附近角色交谈；右侧任务卡点击“接取”或“领奖”。接取后靠近样本、零件自动采集，R 清空进度并重置角色与采集物。鼠标不锁在窗口内。
4. 先接取拜访站长，与站长交谈并领奖；随后解锁采集样本任务。研究区有三个样本，收集后与研究员交谈并领奖。工程师支线可独立接取：维修区四个零件，加上工程师交谈目标。
5. 停止 Play，选中地图中的 AstroQuestDemoController，将 Implementation 切为 Native Cpp 或 Blueprint，再运行。默认使用 BP_QuestManagerV2；缺失蓝图会明确报错，不静默替换实现。

## 接入自己的工程

复制 Plugins/AstroQuest 到宿主的 Plugins，重启并按需编译。插件代码只使用 /AstroQuest 与 /Engine 资源路径，不依赖作者磁盘、Python 或其他 Demo 插件。示例不修改宿主默认 GameMode。

正式玩法可直接使用任务管理器接口，不必启动示例控制器、3D 营地或全屏界面。多个插件可放在同一宿主，不建议同时启动各自的全屏 Demo UI。

## 源码与蓝图阅读顺序

- AstroQuestTypes：静态任务定义、目标类型、运行时进度、展示数据；配置与状态分开。
- AstroQuestManagerBase：共同接口和数据查询；数组查找、目标匹配、进度上限等辅助函数供蓝图调用。
- AstroQuestManagerCpp：接取、事件上报、完成检查、领取奖励、解锁后置任务的 C++ 实现。
- Blueprint/BP_QuestManagerV2：同接口的蓝图流程。通过标准 BlueprintNativeEvent 分派，共享辅助函数，但不调用 C++ 管理器作为替代。
- AstroQuestWidget / RowBinder：任务列表、按钮、追踪提示与反馈；只通过管理器接口读写进度。
- AstroQuestScene：基本几何体搭建营地和机器人，负责移动、建筑范围阻挡、邻近交谈和采集，向任务层上报事件。
- AstroQuestDemoController：创建管理器、UI、场景，管理示例启动与清理。

## 核心接口

InitializeDemo 读取示例定义；AcceptQuest 仅接受可接取状态；ReportEvent 按 Type + TargetId 推进已接取目标，进度不超过需求；ClaimReward 仅处理已完成任务，一次发奖后转为已领取并解锁后续任务。ResetAllQuests 重建初始状态。

扩展任务可在 GetDefaultQuests 中增加定义和前置 ID，或替换为自己的配置读取。世界交互只需上报事件，不需要知道哪个任务正在监听它。

## 交付范围

包含源码、蓝图、地图、材质、音效与 Windows UE 5.8 预编译产物。场景和 UI 为共享 C++，因此不是纯蓝图无编译插件。示例未包含存档、联网复制、导航寻路与通用战斗系统。

宿主 Config 默认启用高 DPI、100% 渲染、FXAA 并关闭运动模糊，保证简单场景与文字清楚；只复制插件到自己的项目时，应按项目需求自行设置画面参数。

开发录制可显式传入 -QuestShowcase 自动走示例路线；普通 Play 不会自动操作。该路线调用真实移动、采集与任务接口，仅用于素材录制，不影响正常玩法。
