# 手动存读档

在游戏中按 J 打开保存页，按 K 打开读取页。侧栏或另一快捷键可以切换页面。鼠标选中存档位后点右下角操作按钮，也可使用上下键选择、Enter 确认。按当前页快捷键或 Backspace 可取消确认或关闭面板。PIE 中 Esc 可能由编辑器接管。

## 文件及兼容性

编辑器运行时在项目 Saved/SaveGames 下生成 Demo_01.sav、Demo_02.sav、Demo_03.sav。发布版本使用 FPaths::ProjectSavedDir() 所在的 SaveGames 目录。三个槽位各自保存一份进度。覆盖时上一版保留为同名 .bak。删除操作会同时删除主文件和备份。程序退出或手动拷贝文件前应等待“保存成功”。

UDemoSaveGame 通过 UE 的 SaveGameToMemory 序列化，末尾附加 CRC32。文件写入线程只接触字节，先写 .tmp 再替换。主文件缺失或校验失败时尝试 .bak。当前版本号为 1。版本不兼容时禁用读取。更改物品 ID、天赋资产路径、地图或任务目标前请考虑迁移旧数据。校验用于检测文件损坏，存档面向本地可信数据。

## 恢复流程

- 打开面板暂停单人游戏。保存时从 GAS 和各子系统采集玩家状态，包含地图和位置、角色与相机朝向、武器 ID、生命、护盾、耐力、等级、经验、天赋购买记录和可用点数、剧情标记、任务状态与进度、金币、库存物品和商店库存。
- 读取前检查地图、天赋和物品。旧关卡退出时仍走原来的跨地图逻辑。新角色取得控制权后，用选定存档替换旧进度，再恢复等级与天赋。天赋生效后还原生命等属性，并通过现有装备事件请求切换武器。位置被阻挡时使用引擎的安全传送处理，传送失败保留出生位置。
- 本功能供单机和本地监听主机使用，有其他玩家在线时禁用读取。读档会重新加载整张关卡。敌人、掉落、临时增益、冷却与进行中的战斗动作不存档。没有自动存档。

## 修改入口

- Source/demo/Save/DemoSaveGame.h 定义持久化字段。
- Source/demo/Save/DemoSaveSubsystem.h 和 .cpp 负责输入、快照、文件和读档。
- Source/demo/Save/DemoSaveMenu.h 和 .cpp 使用 UUserWidget 与 Slate 绘制侧栏、槽位和确认提示。
- Source/demo/GameplayAbilitySystem/Character/BasePlayerCharacter.cpp 绑定动作。GameplayAbilitySystem/Level 下的 PlayerLevelComponent.h、PlayerLevelComponent.cpp、PlayerLevelComponentTalents.cpp 负责还原时序与天赋快照。
- Source/demo/UI/DemoInventoryBridge.h 和 .cpp 导入导出库存与钱包。InputHintWidget.h 和 .cpp 在存读档面板显示时隐藏普通按键列表。

资产完整路径如下。

```
/Game/GameplayAbilitySystem/Input/IA_SaveGame
/Game/GameplayAbilitySystem/Input/IA_LoadGame
/Game/GameplayAbilitySystem/Input/IMC_SaveGame
/Game/GameplayAbilitySystem/Data/InputHints/DA_InputHints
```

## 回归与回滚

在关卡 1 学习天赋并改变背包、任务进度，按 J 保存。重启游戏，从起点按 K 读取，核对地图、角色、天赋与物品。覆盖前取消一次，确认旧存档仍在。删除一个测试槽位，检查其余两个能独立读取。

停用时还原以上集成文件的本轮变更，移除 Save 目录下新增类，删除新增 IA、IMC 并从 DA_InputHints 移除存读档两行。关闭编辑器后重编。已有 .sav 与 .bak 可独立备份，无需删除。

