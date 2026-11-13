# AstroDialog 蓝图 / C++ 分支对话系统

AstroDialog 是一个可直接安装到其他 UE 5.8 项目的分支对话插件。一个插件内同时包含完整的 Blueprint 和 Native C++ 逻辑版本，两种实现共用同一套 UMG、贴图和音频资源。

## 安装

1. 关闭目标项目的 Unreal Editor。
2. 将整个 `AstroDialog` 文件夹复制到目标项目的 `Plugins` 目录。
3. 打开目标项目，在“编辑 > 插件”中确认 AstroDialog 已启用。
4. 编译目标项目并重启编辑器。
5. 打开 `/AstroDialog/Demo/Maps/L_DialogDemo` 运行示例。

源码版插件需要目标项目具备 UE 5.8 C++ 编译环境。如果内容浏览器中看不到插件资源，请在内容浏览器设置中启用“显示插件内容”。

## 选择实现版本

1. 打开演示地图 `/AstroDialog/Demo/Maps/L_DialogDemo`。
2. 在大纲中选中 `BP_DialogDemoController`。
3. 在细节面板的 `Astro Dialog > Implementation` 中选择 `Blueprint` 或 `Native C++`。
4. 运行地图。

该配置只在 `BeginPlay` 时读取一次，不支持也不需要在运行中切换。演示地图默认使用 Blueprint。

## 快速接入

1. 把 `/AstroDialog/Blueprint/BP_DialogDemoController` 放入自己的关卡。
2. 在 Controller 的细节面板中选择 Blueprint 或 Native C++。
3. 运行关卡。Controller 会生成对应的管理器，共用 `/AstroDialog/UI/WBP_DialogPanel`，并从第 0 个节点开始对话。

需要自行控制开始时机时，也可以直接使用 `/AstroDialog/Blueprint/BP_DialogManager`，或 C++ 类 `AAstroDialogManagerCpp`。

## 编辑对话

选中关卡中的 `BP_DialogManager`，在细节面板中编辑以下数组。相同索引代表同一个对话节点：

| 变量 | 作用 |
| --- | --- |
| `NodeSpeakers` | 说话者名称 |
| `NodeContents` | 对话正文 |
| `NodeIsLeft` | 说话者是否显示在左侧 |
| `NodeNextIds` | 普通下一节点，`-1` 表示结束或等待选择 |
| `NodeChoiceCounts` | 当前节点的选项数量，支持 0 到 3 |
| `NodeChoiceA/B/C` | 三个选项的显示文本 |
| `NodeTargetA/B/C` | 三个选项分别跳转到的节点索引 |

所有节点数组必须保持相同长度。Native C++ 示例数据位于 `AAstroDialogManagerCpp::BuildDemoDialog`。`Resources/SourceArt/Config/dialog_001.json` 保留了两种实现共用的原始对话结构，便于对照或接入自己的数据转换脚本。

## 蓝图接口

| 函数 | 作用 |
| --- | --- |
| `StartDialog` | 创建界面并开始对话 |
| `ShowNode` | 显示指定节点 |
| `Advance` | 补全打字或进入下一节点 |
| `SelectChoice` | 选择分支并跳转 |
| `TypeNextCharacter` | 推进打字机效果 |
| `FinishTyping` | 立即显示完整正文 |
| `EndDialog` | 关闭当前对话 |

Native C++ 管理器提供同名的公开函数和事件，核心实现位于：

- `Source/AstroDialog/Public/AstroDialogManagerCpp.h`
- `Source/AstroDialog/Private/AstroDialogManagerCpp.cpp`
- `Source/AstroDialog/Public/AstroDialogDemoController.h`
- `Source/AstroDialog/Private/AstroDialogDemoController.cpp`

### C++ 推荐阅读顺序

源码已加入中文教学注释，建议按下面顺序阅读：

1. `AstroDialogTypes.h`：先理解节点、选项和两种实现枚举。
2. `AstroDialogDemoController.cpp`：理解 Details 配置如何选择并生成 Manager。
3. `AstroDialogManagerCpp.h`：查看对外函数、事件和运行时状态。
4. `StartDialog` / `ShowNode`：理解 UI 创建、节点切换和打字机启动。
5. `Advance` / `SelectChoice`：理解普通推进与分支跳转。
6. `RenderCurrentNode` / `RenderChoices`：理解流程数据如何映射到共享 UMG。
7. `BuildDemoDialog`：最后查看示例对话图；正式项目可替换成 DataAsset、DataTable 或 JSON。

## 资源路径

- 版本选择入口：`/AstroDialog/Blueprint/BP_DialogDemoController`
- 蓝图管理器：`/AstroDialog/Blueprint/BP_DialogManager`
- C++ 管理器：`/Script/AstroDialog.AstroDialogManagerCpp`
- 对话界面：`/AstroDialog/UI/WBP_DialogPanel`
- 演示地图：`/AstroDialog/Demo/Maps/L_DialogDemo`
- 音频：`/AstroDialog/Audio`
- UI 贴图：`/AstroDialog/UI/Textures`
- 原始资源：`Plugins/AstroDialog/Resources/SourceArt`

## 已包含功能

- 打字机逐字显示，可点击立即补全文本
- 再次点击推进普通节点
- 最多三个分支选项和跨节点跳转
- 左右头像切换与当前说话者高亮
- 背景音乐、点击音效和打字音效
- 对话结束后可重新开始
- 鼠标光标和 UI 输入模式自动设置
