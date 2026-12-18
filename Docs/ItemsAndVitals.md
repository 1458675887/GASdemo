# 物品与玩家状态条

## 配置入口

1. 在 /Game/GameplayAbilitySystem/Data/Items 下复制同类物品 DA，设置唯一的 Item Id。修改现有 ID 时需同步更新商店、背包初始格和任务目标。
2. 在 DA_ItemRegistry 的 Definitions 里添加引用。Enemy Drop 决定玩家击杀普通敌人后掉落的一件物品，清空即可关闭击杀掉落。也可以在关卡中放置 DemoItemPickup 并设置 Item。
3. DA_Inventory 的 Shop Entries 只配置上架 ID 和库存，Inventory Slots 配置初始物品和数量。初始金币和背包容量也在这里配置。商店和背包共用同一份运行时库存。改完定义后重新进入 PIE。
4. 生命药水的 Healing 默认 50，Use Effect 为 DemoHealEffect。详情数值与 GAS 恢复量共用 Healing。使用物品会临时授予并激活 DemoUseItemAbility，只有实际增加生命才扣除一件。未配置使用效果的物品仅支持交易和持有。护甲等的 Stats 是展示文本，暂未实现穿戴加成。
5. 收集任务在 DT_Quests 的 Objectives 中设置 Type 为 Collect，TargetId 填物品 ID。只有成功拾取才发布 Event.Item.PickedUp，每件计一次。示例 quest_003 手动接取，收集一瓶 potion_hp，提交奖励为 10 金币和 10 经验。购买、初始库存、饮用和出售均不计入。

## 玩家状态条

W_PlayerHUD 中 W_PlayerVitals 的画布槽锚在底部中央，大小为 466 × 62，距底部 22 个 UMG 单位。技能栏上移至距底部 86。W_PlayerVitals 的类默认值 Vitals 分类可调三种颜色。旧控件树留作兼容，运行时隐藏，实际外观由 PlayerVitalsWidget 的 NativePaint 绘制。GAS 属性变化委托更新比例和文字。青色覆盖宽度取当前护盾除以护盾上限，中央数字只表示当前生命和生命上限。

## 本轮资产完整路径

```
/Game/GameplayAbilitySystem/Data/Items/DA_ItemRegistry
/Game/GameplayAbilitySystem/Data/Items/DA_Item_ArmorIron
/Game/GameplayAbilitySystem/Data/Items/DA_Item_ArmorLeather
/Game/GameplayAbilitySystem/Data/Items/DA_Item_OreIron
/Game/GameplayAbilitySystem/Data/Items/DA_Item_PotionHp
/Game/GameplayAbilitySystem/Data/Items/DA_Item_PotionMp
/Game/GameplayAbilitySystem/Data/Items/DA_Item_ShieldWood
/Game/GameplayAbilitySystem/Data/Items/DA_Item_SwordIron
/Game/GameplayAbilitySystem/Data/Items/DA_Item_SwordSteel
/Game/GameplayAbilitySystem/Data/Items/DA_Item_Wood
/Game/GameplayAbilitySystem/Data/Inventory/DA_Inventory
/Game/GameplayAbilitySystem/Data/Quest/DT_Quests
/Game/Widgets/Blueprint/Player/W_PlayerHUD
/Game/Widgets/Blueprint/Player/W_PlayerVitals
```

## 代码与回滚

- Source/demo/Items 下的 DemoItemDefinition、DemoItemRegistry、DemoItemSubsystem、DemoItemPickup、DemoUseItemAbility、DemoHealEffect 负责定义、查询、掉落、拾取和使用。
- Source/demo/UI 下的 InventoryDataAsset、DemoInventoryBridge 和 Inventory 下的 DemoInventoryPanel、DemoInventorySlot、DemoItemDetail 适配现有插件与界面。GameplayAbilitySystem/Character/DialogNpc.cpp 在附近没有对话 NPC 时把 E 交给拾取。Quest/QuestSubsystem.cpp 订阅拾取消息。
- Config/DefaultGame.ini 增加 Items 打包目录，Config/DefaultGameplayTags.ini 增加拾取事件。当前按本地单玩家流程运行，不包含远程客户端 RPC 或存档扩展。
- 单独还原状态条时，先在关闭编辑器后恢复本次前的 W_PlayerHUD 和 W_PlayerVitals，再移除 Source/demo/UI/PlayerVitalsWidget.h 和 .cpp 并重编。还原物品时需同时恢复迁移前含 Catalog 的 DA_Inventory、上述代码与配置，删除新增 Items 资产和 quest_003。项目已有其他未提交改动，应只还原本轮差异，勿整仓重置。

