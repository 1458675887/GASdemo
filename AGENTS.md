# AGENTS.md — 项目说明（给 Codex / 自动化编码代理）

本文件是本仓库的工作说明。开始改代码前请完整读一遍，尤其是 §4（构建顺序）和 §6（已踩过的坑）。

---

## 1. 项目概况

| 项 | 值 |
|---|---|
| 引擎 | Unreal Engine **5.8**（`F:\UE_5.8`） |
| 项目 | `demo`，仓库根 `F:\UEproject\demo`，`demo.uproject` |
| 类型 | 第三人称 C++ 项目 + GAS（GameplayAbilitySystem）+ 蓝图资产 |
| 编辑器语言 | 中文 UI |
| 默认地图 | `/Game/ThirdPerson/Lvl_ThirdPerson` |
| GameMode | `/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode` |
| 分支 | `master`，HEAD `ce76b91` |
| 项目插件 | `AstroDialog`（对话）、`AstroInventory`（背包/商店）、`AstroQuest`（任务，本轮新接入） |
| 引擎插件 | `GameplayAbilities`、`GameplayStateTree`、`ModelingToolsEditorMode`、`ModelContextProtocol`（MCP）、`AllToolsets` |
| 非构建目录 | `extracontent/`（外部开源 demo 源码，已 gitignore，仅作参考） |

---

## 2. 目录结构

```
Source/demo/                             C++ 模块 demo（宏 DEMO_API）
  demo.Build.cs                          依赖：Core/CoreUObject/Engine/InputCore/UMG
                                         私有：GameplayAbilities/GameplayTasks/GameplayTags/Slate/SlateCore
                                               AstroInventory/AstroQuest/EnhancedInput
  GameplayAbilitySystem/
    Character/BasePlayerCharacter.*       玩家基类（ASC、属性集、启动能力）
    Abilities/                            GA 基类、蓄力/冷却派生
    AttributeSets/                        BasicAttributeSet / CombatAttributeSet
    Effects/                              GE 基类
    DemoAbilitySystemComponent.*
  Quest/QuestSubsystem.*                  ★ AstroQuest 集成层（GameInstance 子系统）
  Weapons/WeaponDataAsset.*               ★ 武器主数据资产
  UI/DemoInventoryBridge.*  DemoMapWidget.*
Content/                                 资产（见 §3）
Plugins/AstroDialog|AstroInventory|AstroQuest    第三方插件，**不要改源码**
Config/DefaultEngine.ini                 地图 / GameMode
Saved/Logs/demo.log                      运行日志（排查首选）
Saved/ubt_build.log                      最近一次构建日志
```

---

## 3. Content 关键资产

| 路径 | 说明 |
|---|---|
| `/Game/ThirdPerson/Lvl_ThirdPerson` | 主关卡（World Partition，actor 存在 `Content/__ExternalActors__`） |
| `/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed` | 玩家动画蓝图（Locomotion + MainStates，含 `DefaultSlot`/`UpperBody` 槽） |
| `/Game/GameplayAbilitySystem/Character/ABP_Unarmed_AI` | 敌人用副本（`ShouldMove` 用 Velocity 判定，AI 专用） |
| `/Game/Characters/Mannequins/Anims/Unarmed/ABP_Blade` / `ABP_Staff` | 空壳（只有 EventGraph，**没有 AnimGraph**） |
| `/Game/GameplayAbilitySystem/Character/BP_Player` | 玩家角色（Enhanced Input 绑定、ASC） |
| `/Game/GameplayAbilitySystem/Character/BP_Enemy_Base` | 敌人（AI Perception + StateTree + WeaponsManagerComponent） |
| `/Game/GameplayAbilitySystem/StateTree/ST_Enemy` | 敌人状态树（Idle / ChasePlayer / AttackPlayer） |
| `/Game/GameplayAbilitySystem/Abilities/GA_MeleeAttack_Base` | 近战能力基类（`PlayMontageAndWait` + HitScan 事件） |
| `/Game/GameplayAbilitySystem/Talents/…` | 天赋树（`PDA_Talent` + `DA_Talent_*`，`E_TalentType`） |
| `/Game/GameplayAbilitySystem/Input/` | `IMC_FunctionInputMapping`(0)、`IMC_AbilityInputMapping`(0)、`IMC_QuestUI`(100，仅面板打开时注册)、`IA_*` |
| `/Game/Weapons/BP_Weapon_Base` | 武器基类（组件：`WeaponMesh`/`TraceStart`/`TraceEnd`/`SpawnPoint` + hitscan 逻辑 + `weaponData`） |
| `/Game/Weapons/BP_Weapon_Blade` / `BP_Weapon_Staff` | 具体武器（网格、`weaponData`、`weaponConfig`） |
| `/Game/Weapons/Data/DA_Weapon_Blade` / `DA_Weapon_Staff` | 武器主数据资产（`UWeaponDataAsset`） |
| `/Game/Weapons/Data/S_WeaponConfig` / `S_MovementProperties` | 旧蓝图结构体（运行时镜像，`weaponConfig` 仍以它为准） |
| `/Game/Animations/Blade|Staff/*` | 蒙太奇（剑挥砍走 `DefaultSlot`，法杖施法走 `UpperBody`） |
| `/AstroQuest/*` | 任务插件内容：`Blueprint/BP_QuestManagerV2`、`UI/WBP_Quest`、`Demo/Maps/L_QuestCamp` |
| `/AstroInventory/*`、`/AstroDialog/*` | 插件内容（背包/商店/对话） |

---

## 4. 构建与验证（**顺序不能错**）

### 4.1 构建

**构建前必须关闭编辑器**，否则 Live Coding 会直接拒绝：

```
Unable to build while Live Coding is active. Exit the editor and game, ...
```

命令（PowerShell）：

```powershell
& 'F:\UE_5.8\Engine\Build\BatchFiles\Build.bat' demoEditor Win64 Development `
  -Project='F:\UEproject\demo\demo.uproject' -WaitMutex -FromMsBuild
```

- 成功判据：`Result: Succeeded`（输出里会有 `Link [x64] UnrealEditor-demo.dll`）
- 新增/删除源文件或改 `Build.cs` 会先说 `Invalidating makefile`，耗时 20~60 秒
- 构建日志：`Saved/ubt_build.log`

### 4.2 编辑器

- **编辑器由人启动，代理不要拉起编辑器**（会带来 Live Coding / DLL 锁的问题）
- **构建完成后必须重开编辑器**才会加载新 DLL；新增/修改 `UFUNCTION`/`UPROPERTY`（反射声明）**不能靠 Live Coding 热更**
- 编辑器开着时如果一定要构建 → 先请人关闭

### 4.3 验证

1. 跑 PIE，观察行为；
2. 查 `Saved/Logs/demo.log` 的关键字（例：`[Quest] Manager ready`）；
3. 属性值核对可用控制台：`obj dump <PIE世界的完整对象路径>`（短名有二义性，必须写全路径）。

### 4.4 可选：Unreal MCP

编辑器启用 `ModelContextProtocol` 插件时，可通过 `http://127.0.0.1:8000/mcp` 读写资产/蓝图、跑 PIE、读运行时属性。**不可用时不要假设它存在**，改为人工在编辑器里操作。

---

## 5. 编码约定

- 模块导出宏 `DEMO_API`；一个类一个头/源文件，文件名与类名一致（去前缀）。
- **include 用"同目录相对"写法**：`#include "WeaponDataAsset.h"`、`#include "Character/BasePlayerCharacter.h"`。
  （`Source/demo` 根目录**不在** include path 里，写 `"Weapons/WeaponDataAsset.h"` 会编译失败。）
- **新文件注释用英文/ASCII**：仓库里既有源文件是 GBK 编码的中文注释，`#include`/编辑它们时不要整体重写，避免编码混乱。
- `UPROPERTY`/`UFUNCTION` 用 lowerCamel 反射名（蓝图里显示 PascalCase）；参数默认值写在头文件。
- 资产命名前缀：`BP_ / WBP_ / ABP_ / DA_ / PDA_ / S_ / E_ / IMC_ / IA_ / GA_ / GE_ / ST_ / STT_`。
- **第三方插件源码（`Plugins/`）不要修改**；需要定制就在 `Source/demo` 里包一层（已有先例：`UQuestSubsystem`）。

---

## 6. 已踩过的坑（改代码前必读）

1. **`UStruct::FindPropertyByName` 只查自身属性链，不查父类**
   → 运行时类是 `BP_Weapon_Blade_C`，但 `weaponConfig`/`weaponData` 声明在 `BP_Weapon_Base_C`，精确查找会返回 `nullptr`。必须沿 `GetSuperStruct()` 逐级找（实现见 `WeaponDataAsset.cpp` 的 `FindMember`）。

2. **蓝图结构体成员的真实 FName 带 `_序号_GUID` 后缀**
   例：`EquippedSocketName_7_F65F037A42E6A094D94C64B9E3006252`。按 `equippedSocketName` 精确查找必然失配 → 忽略 `_idx_GUID` 做**前缀匹配**。

3. **运行时 `SetAnimInstanceClass` 是"换掉整个 AnimInstance"**
   会丢运行时变量、可能让 GAS 缓存的 AnimInstance 失效、让蒙太奇/槽位全部跟着变。
   → 武器不要靠改 `AnimClass` 换动画；`WeaponsManagerComponent` 里那两处 `SetAnimInstanceClass` 是**无条件调用**（配置里填空会变成 `None`，角色直接没有动画）。

4. **AnimBP 的 Slot 与混合权重**
   `DefaultSlot` 在混合之后、无权重门控；`UpperBody` 槽的权重来自 `LayeredBoneBlend` 的 `UpperBodyLayerAlpha`。
   本仓库该变量**没有任何 setter**，默认值即运行时值：`ABP_Unarmed`/`ABP_Unarmed_AI` 原本是 **0**（法杖施法蒙太奇因此不可见），已改为 **1**；`ABP_Staff` 本来就是 1。

5. **AI 走 NavMesh 不会设置 `Acceleration`**
   `PathFollowing` 用 `RequestDirectMove` 直接给速度，`CharacterMovement->GetCurrentAcceleration()` 恒为 `(0,0,0)`。
   → 判断"是否在移动"必须用 `Velocity`（`ABP_Unarmed_AI` 的 `ShouldMove = GroundSpeed>0.01 AND Velocity!=0`）。原版 `ABP_Unarmed` 用 Acceleration，所以 AI 只会站立滑行。

6. **Enhanced Input 的键位冲突规则**
   上下文按 `Priority` 从高到低展开，**逐键**占用：只有 `bConsumeInput = true`（默认）的 action 才会"抢走"该键，低优先级上下文里的同键映射**根本不会注册**；不冲突的键不受影响。
   同一份 IMC 内同键多 action 无法靠优先级解决，只能用 Modifier/Trigger（含 Chorded Action，chord 映射不占键）。

7. **武器配置的数据流**
   `UWeaponDataAsset`（DA）→ `ApplyWeaponDataToActor`（反射写进武器 actor 的 `weaponConfig` 结构体，**DA 里为空的字段跳过**，保留蓝图默认值）→ `WeaponsManagerComponent` 读 `weaponConfig` 应用到角色。
   调用时机：`BP_Weapon_Base` 的 `BeginPlay`。

---

## 7. 当前状态（本轮工作，**尚未提交**）

`git status`：11 个修改 + 12 组未跟踪。

**新增**

```
Source/demo/Quest/QuestSubsystem.h/.cpp          AstroQuest 集成层（GameInstance 子系统）
Source/demo/Weapons/WeaponDataAsset.h/.cpp       武器主数据资产 + DA→weaponConfig 桥接
Plugins/AstroQuest/                              任务插件（第三方）
Content/Weapons/Data/DA_Weapon_Blade|Staff        武器 DA 实例
Content/GameplayAbilitySystem/Character/ABP_Unarmed_AI   敌人用 AnimBP 副本
Content/GameplayAbilitySystem/Input/IA_Quest|IA_QuestReset|IMC_QuestUI
Content/GameplayAbilitySystem/StateTree/          敌人状态树资产
```

**修改**

| 资产/文件 | 改动 |
|---|---|
| `demo.Build.cs` | 私有依赖加 `AstroQuest`、`EnhancedInput` |
| `BP_Player` | `IA_Quest(Started) → Toggle Quest UI`；`IA_QuestReset(Started) → Reset Quests` |
| `BP_Weapon_Base` | 新增变量 `weaponData`；`BeginPlay → Apply Weapon Data To Actor(Self)` |
| `BP_Weapon_Blade` / `BP_Weapon_Staff` | `weaponData` 指向对应 DA；`weaponConfig` 值同步 |
| `BP_Enemy_Base` | Mesh `AnimClass = ABP_Unarmed_AI` |
| `ABP_Unarmed` | `ShouldMove` 回滚为原始（Acceleration）；`UpperBodyLayerAlpha` 0→1 |
| `ABP_Blade` / `ABP_Staff` | `UpperBodyLayerAlpha` = 1 |
| `IMC_FunctionInputMapping` | 移除了 `IA_QuestReset` 的空格映射（重置改由 `IMC_QuestUI` 负责） |

> **建议**：先把这个状态提交成一个基线 commit，再开始新工作，否则后续 diff 里会混进本轮所有改动。

---

## 8. 本轮新增的 C++ API

### `UWeaponDataAsset`（`Source/demo/Weapons/WeaponDataAsset.h`）

字段：`ItemId`、`DisplayName`、`Description`、`Icon`、`WeaponActorClass`、`WeaponMesh`、`EquippedSocketName`、`OffhandSocketName`、`AnimLayerClass`、`AnimClass`、`AbilitiesToGrant`、`EffectsToApply`、`MovementProperties`、`HitScanRadius`（重引用全部为 soft）。

| 函数 | 说明 |
|---|---|
| `LoadWeaponActorClass()` / `LoadWeaponMesh()` / `LoadIcon()` / `LoadAnimLayerClass()` / `LoadAnimClass()` / `LoadAbilitiesToGrant()` / `LoadEffectsToApply()` | BlueprintPure，按需同步加载软引用 |
| `static ApplyWeaponDataToActor(AActor*)` | 把 DA 值写进武器 actor 的 `weaponConfig`（空字段跳过） |

### `UQuestSubsystem`（`Source/demo/Quest/QuestSubsystem.h`，GameInstance 子系统）

| 函数 | 说明 |
|---|---|
| `EnsureQuestManager(ManagerClass, Implementation)` | 惰性生成并 `InitializeDemo()`（默认 `BP_QuestManagerV2`） |
| `ToggleQuestUI(PC, WidgetClass)` / `ShowQuestUI` / `HideQuestUI` / `IsQuestUIVisible` | 开/关面板；同时注册/注销 `IMC_QuestUI`(Priority 100) 并接管/还原鼠标与移动输入 |
| `SetQuestUIContext(IMC)` | 覆盖默认 `IMC_QuestUI` |
| `ReportQuestEvent(Type, TargetId, Count=1)` | 玩法上报：`Collect/Kill/Talk/Reach` + TargetId |
| `AcceptQuest(Id)` / `ClaimQuestReward(Id)` / `ResetQuests()` | 逻辑侧接取/领奖/重置（都自带"确保管理器存在"） |
| `GetQuestManager()` | 只读查询 |

任务数据来自插件：`FAstroQuestDefinition`（`QuestId/QuestName/Description/Category/Objectives[]/Rewards/PrerequisiteQuestId/GiverNpcId`），状态机 `Locked→Available→InProgress→Completed→Claimed`。

---

### `UEnemyChaseBudgetSubsystem`（`Source/demo/AI/EnemyChaseBudgetSubsystem.h`）

- `maxActiveChasers` 默认 14，每 0.25 秒评估。失去名额的敌人仍保留感知和记忆，在原地待机。
- `demo.EnemyChaseBudget.MaxActive` 默认 -1，非负值覆盖上限。
- `demo.EnemyChaseBudget.Enable` 默认 1，设为 0 解除限制。
- `demo.EnemyChaseBudget.Debug` 默认 0，设为 1 显示名额（绿色）和候补（灰色）。

## 9. Backlog（建议顺序）

1. **任务定义 DataTable 化**：把 `BP_QuestManagerV2.Initialize Demo` 里的硬编码定义换成 `DataTable`（行结构 = `FAstroQuestDefinition`），方便策划改表。
2. **任务进度持久化**：在 `UQuestSubsystem` 里加 `USaveGame`（存 `Gold/Exp/Quests/Runtimes`）。注意：任务管理器是插件设计的 **Actor**，切关卡会被销毁，子系统必须在切关前导出、新关卡导入。
3. **动画架构收敛**：给 `ABP_Blade` / `ABP_Staff` 补 AnimGraph（或改用 Linked Anim Layer，`UWeaponDataAsset::AnimLayerClass` 已预留字段），最终移除"武器覆盖 `AnimClass`"这条路径。
4. **敌人 AI 完善**：`STT_ChasePlayer` 里 `AI Move To` 的 `AcceptanceRadius` 目前 5cm（太小，导致贴身后反复启停），建议 100~150；考虑改用 `UStateTreeAIComponent` + 内置 "Move To" 任务。
5. **每次改动后的回归清单**：编译通过 → PIE → 查日志 → 抽查关键属性值。

---

## 10. 交付规范（代理必须遵守）

- 每次改动都要给出**构建结果**（`Result: Succeeded`）与**验证方法**；不能只改代码不编译。
- 不留**调试日志**、临时资产、测试关卡。
- 资产改动要列出**完整路径清单**，并说明是否需要重新打开编辑器。
- 不引入新第三方依赖；不修改 `Plugins/` 下第三方源码。
- 文档/注释用中文，代码标识符用英文；不确定的资产路径先在编辑器里查证，**不要猜**。
- 涉及行为改变时，说明"改前 / 改后"以及**回滚方式**。
