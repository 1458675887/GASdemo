# 任务：新增 L_Level4「未优化对照关卡」，与 L_Level3 做 A/B 性能对比

你是本仓库（UE 5.8 第三人称 GAS 项目，`F:\UEproject\demo`）的编码代理。先完整读 `AGENTS.md`（尤其 §4 构建顺序、§5 编码约定、§6 已踩过的坑、§10 交付规范）与 `Docs/Perf_Enemy_20.md`（上一轮 L_Level3 的实测报告），再动手。

本任务只做一件事：**造一个"没有做性能优化"的对照关卡 L_Level4，用和 L_Level3 完全相同的内容跑同一套测量，产出对比报告。** 不改玩法、不改 AI 逻辑、不改 L_Level3。

---

## 1. 现状（已核实，直接用）

### 1.1 L_Level3 已经完成

| 项 | 现状 |
|---|---|
| 地图 | `Content/Maps/L_Level3.umap`：6000×6000 cm 地面、12 段 250 cm 高墙体、350 cm 窄口、`NavMeshBoundsVolume`、`PlayerStart`、20 个 `BP_Enemy_Base`、1 个回程传送点 |
| 入口 | `L_Start` 里的传送点实例 `Portal_L_Level3`，位于 `(500, 825, 38)` cm，`targetLevelName=L_Level3` |
| 回程 | `L_Level3` 里的 `Portal_L_Start`，位于 `(-2225, -2575, 100)` cm，`targetLevelName=L_Start` |
| 无敌 | `Config/DefaultGameplayTags.ini` 有 `State.Invincible`；`UDemoLevelFlowSubsystem`（`Source/demo/LevelFlow/`）用 `invincibleMaps` / `wipeFlowMaps` 两个 `TArray<FName>`（`.h:50/53`，`Config=Game`）驱动：进图时 `AddLooseGameplayTag`，非该地图时 `RemoveLooseGameplayTag`（`.cpp:25-31` 与 `OnPawnChanged`） |
| 免疫实现 | `UDemoAbilitySystemComponent::ApplyGameplayEffectSpecToSelf` 重写 + `isIncomingDamageEffect()`（`Source/demo/GameplayAbilitySystem/DemoAbilitySystemComponent.cpp:34-60`） |
| 已有数据 | `Docs/Perf_Enemy_20.md`：R1（预算 1）Frame 16.69 ms、R2（预算关，20 人全追）35.32 ms、R3（默认 14）23.04 ms；同帧 20 条 `PathfindingSync` 合计 0.244 ms |

### 1.2 当前"优化"实际包含什么（这是本任务的关键定义）

| # | 优化项 | 落点 | 当前状态 |
|---|---|---|---|
| 1 | **交战人数软预算**：最多 14 个敌人同时追击 | `UEnemyChaseBudgetSubsystem`（`Source/demo/AI/EnemyChaseBudgetSubsystem.h`，`maxActiveChasers = 14`，`Config=Game`）；CVar `demo.EnemyChaseBudget.Enable` / `.MaxActive` / `.Debug` | 已在代码里，全局生效 |
| 2 | **RVO 避让** | `BP_Enemy_Base` 的 `CharacterMovement`：`bUseRVOAvoidance=true`、`AvoidanceConsiderationRadius=400` | 已在资产里 |
| 3 | **错峰 / 降低重寻路频率**（`ST_Enemy`）：`Idle → Combat` 过渡加随机延迟、`Approach`/`FallbackApproach` 的 `Destination Move Tolerance` 调大、`Retry*` 的 `Random Deviation` 加大 | `/Game/GameplayAbilitySystem/StateTree/ST_Enemy` | **不确定是否已落地，必须现场核对**（见 §2.2） |

> ⚠️ **不要猜第 3 项的实际值**。请先在编辑器里打开 `ST_Enemy` 逐项查看并记录（见 §2.2 的表），把实测值写进交付说明。如果第 3 项其实没做（tolerance 仍是 35、`Idle → Combat` 没有延迟），那 L4 与 L3 的真实差异就只有 **预算** 和 **RVO** 两项——**照实写，不要为了凑差异去改 `ST_Enemy`**（那属于另一个任务，会影响 L3 的既有数据）。

---

## 2. 定义"未优化"= 把上面三项全部关掉

### 2.1 差别一览（L4 必须达到）

| 参数 | 位置 | L3（有优化） | L4（未优化） |
|---|---|---|---|
| 追击人数上限 | `UEnemyChaseBudgetSubsystem` | 14（默认） | **该地图不限**（走新增的 `unlimitedMaps`，见 §4） |
| `Use RVOAvoidance` | `BP_Enemy_Base` → `CharacterMovement` | true | **false**（走新增的 `BP_Enemy_Base_NoOpt`，见 §3） |
| `Approach` / `FallbackApproach` 的 `Destination Move Tolerance` | `ST_Enemy` | 记录的实测值（80 或 35） | **35**（优化前基线；想测极端最坏情况可另跑一轮用 5） |
| `Idle → Combat` 过渡的 `Delay Transition` / `Delay Random Variance` | `ST_Enemy` | 若已落地：勾选、0.35 | **不勾选**（variance 0） |
| `RetryMelee` / `RetryRanged` 里 `StateTreeDelayTask` 的 `Random Deviation` | `ST_Enemy` | 若已落地：0.25 | **0** |
| `DecideRange → Melee` / `→ Ranged` 过渡的 `Delay Random Variance`（若 L3 有） | `ST_Enemy` | 0.10 | **0** |
| 地图内容 / 20 个敌人 / 玩家无敌 / 回程传送点 | — | 见 §1.1 | **完全一致**（必须一模一样，否则对比无效） |

### 2.2 先核对、再动手

在改任何东西之前，打开 `/Game/GameplayAbilitySystem/StateTree/ST_Enemy`，把下面 4 个值抄下来（写进交付说明与最终文档）：

1. `Approach` 状态 → `Move To` 任务 → `Destination Move Tolerance`
2. `FallbackApproach` 状态 → `Move To` 任务 → `Destination Move Tolerance`
3. `Idle → Combat` 过渡 → 是否勾 `Delay Transition`、`Delay Random Variance` 的值
4. `RetryMelee` / `RetryRanged` 状态 → `Delay` 任务的 `Random Deviation`

再打开 `/Game/GameplayAbilitySystem/Character/BP_Enemy_Base` → `CharacterMovement` 组件，确认 `Use RVOAvoidance` 是否为 true、`Avoidance Consideration Radius` 的值。

---

## 3. 任务 A：未优化敌人变体（资产，2 个）

1. 复制 `/Game/GameplayAbilitySystem/Character/BP_Enemy_Base` → 新蓝图 **`/Game/GameplayAbilitySystem/Character/BP_Enemy_Base_NoOpt`**（必须是子类/副本，其余配置全部保持一致：AIPerception、StateTree 组件、WeaponsManagerComponent、Mesh/AnimBP 等）。
2. 在 `BP_Enemy_Base_NoOpt` 里：
   - `CharacterMovement` 组件 → `Character Movement: Avoidance` → **`Use RVOAvoidance` 取消勾选**（`AvoidanceWeight` 等其他字段不要动）。
3. 复制 `/Game/GameplayAbilitySystem/StateTree/ST_Enemy` → **`/Game/GameplayAbilitySystem/StateTree/ST_Enemy_NoOpt`**，按 §2.1 的"L4"列改回未优化值。
4. `BP_Enemy_Base_NoOpt` 的 StateTree 组件 → `StateTree` 资产改为 `ST_Enemy_NoOpt`。
5. 在交付说明里注明：`ST_Enemy_NoOpt` 与 `BP_Enemy_Base_NoOpt` 是**仅供对照的性能测试资产**；以后 AI 逻辑只改 `ST_Enemy`，若仍要保留对照，需手动同步一次（或者用完删除）。不要用它们替换 L_Level3 里的任何东西。

---

## 4. 任务 B：按地图关闭交战预算（C++）

`Source/demo/AI/EnemyChaseBudgetSubsystem.h/.cpp`（这两个文件是新文件、UTF-8/ASCII，可以直接编辑）：

1. 新增（`Config=Game`，可在 `DefaultGame.ini` 覆盖）：
   ```cpp
   UPROPERTY(Config, EditAnywhere, Category="Enemy Chase Budget")
   TArray<FName> unlimitedMaps = { TEXT("L_Level4") };
   ```
2. 新增私有成员 `bool bUnlimited = false;`，在 `OnWorldBeginPlay(UWorld& InWorld)`（若基类未提供该重写，就用 `Initialize(FSubsystemCollectionBase&)`）里算一次：
   ```cpp
   const FName MapName(*UGameplayStatics::GetCurrentLevelName(&InWorld, true));
   bUnlimited = unlimitedMaps.Contains(MapName);
   ```
   （需要 `#include "Kismet/GameplayStatics.h"` 与 `#include "Engine/World.h"`；`GetCurrentLevelName` 已自动去掉 PIE 前缀。）
3. `Tick` 里，`bUnlimited` 时**跳过名额评估**，直接把所有已注册组件设为已授予：
   ```cpp
   if (bUnlimited)
   {
       for (const TWeakObjectPtr<UEnemyTargetingComponent>& Weak : Components)
       {
           if (UEnemyTargetingComponent* Component = Weak.Get())
           {
               Component->SetBudgetGranted(true);
           }
       }
       ActiveChaserCount = Components.Num();
       return;
   }
   ```
4. `demo.EnemyChaseBudget.Debug 1` 在 L4 里应当**全部显示为绿色（已授予）**；`demo.EnemyChaseBudget.MaxActive` 在 L4 应无效（地图不限优先）。
5. 不要改 `maxActiveChasers = 14` 的默认值，也不要改 `Enable` 的语义。

---

## 5. 任务 C：L_Level4 地图（资产）

**做法：复制 `L_Level3` 后替换敌人类**，这样几何、导航、玩家起点、回程传送点全部一致，避免手工重建导致对不齐。

1. 内容浏览器里复制 `Content/Maps/L_Level3` → `Content/Maps/L_Level4`（同名重命名），打开 `L_Level4`。
2. 选中场内全部 20 个 `BP_Enemy_Base` 实例 → 右键 **`Replace Selected Actors with`** → 选 `BP_Enemy_Base_NoOpt`（保留位置与旋转）。
   - 若该菜单不可用，改成手工替换：记录每个原实例的世界坐标 → 删除 → 在同样坐标放 `BP_Enemy_Base_NoOpt`。**坐标必须逐个一致**，并在交付说明里给出坐标表。
3. 核对：
   - 场内 `BP_Enemy_Base_NoOpt` 恰好 20 个、`BP_Enemy_Base` 0 个；
   - `NavMeshBoundsVolume`、`PlayerStart`、12 段墙体、回程传送点 `Portal_L_Start`（`targetLevelName=L_Start`）都还在，位置与 L3 相同；
   - `P` 键查看导航面完整（复制地图后若没铺满，按 `Build → Build Paths` 重建一次）。
4. 保存 `L_Level4`。

---

## 6. 任务 D：让 L_Level4 也具备无敌 + 回程（少量配置）

1. `Source/demo/LevelFlow/DemoLevelFlowSubsystem.h` 的两个数组加上 L4：
   ```cpp
   TArray<FName> wipeFlowMaps = { TEXT("Lvl_ThirdPerson"), TEXT("L_Level2"), TEXT("L_Level3"), TEXT("L_Level4") };
   TArray<FName> invincibleMaps = { TEXT("L_Level3"), TEXT("L_Level4") };
   ```
   逻辑不用改（已经是"非该地图则显式移除标签"）。
2. `L_Start` 里新增一个传送点：复制 `Portal_L_Level3` → 重命名 **`Portal_L_Level4`**，`targetLevelName=L_Level4`，`displayName=Level 4 未优化对照`，位置与现有三个传送点错开 ≥ 400 cm（不要重叠触发圈）。
3. 不要改 `L_Level3` 里的任何实例。

---

## 7. 任务 E：测量与对比文档

### 7.1 与上一轮保持完全一致的口径

`Docs/Perf_Enemy_20.md` 已经定了口径，本轮必须沿用：**同一台机器、同一构建配置（Win64 Development）、同一 PIE 分辨率、每轮从 `L_Start` 经传送点进入、玩家站到场地中央 `(0,0)`、等约 10 秒后开始、采样 30 秒**。若机器/引擎版本/PIE 分辨率与上一轮不同，必须**同一次重跑 A、B、C 三组**，不能拿旧数据比新数据。

指标（照抄上一轮的定义）：

- `Frame / Game / GPU`：UE CSV Profiler 的 `FrameTime`、`GameThreadTime`、`GPUTime`，取均值与 P95；
- 同步寻路峰值：`NavigationSystem` 每帧 `PathfindingSync`;
- 交战人数峰值 / 30 秒均值（`UEnemyChaseBudgetSubsystem::getActiveChaserCount()` 或调试绿球计数）；
- AI 感知均值、AnimBP 更新均值；
- **行为指标（本轮新增，必须有）**：30 秒内"贴到玩家 150 cm 内"的敌人数、首次抵达时间、结束时仍在移动的敌人数、是否有敌人在墙角完全静止（卡死计数）。

### 7.2 三组对照

| 组 | 关卡 | 设置 | 说明 |
|---|---|---|---|
| A | `L_Level3` | 默认（预算 14 + RVO + 错峰） | 优化后基线；可与上一轮 R3（23.04 ms）对照 |
| B | `L_Level3` | `demo.EnemyChaseBudget.Enable 0` | 20 个都追，但仍有 RVO + 错峰；可与上一轮 R2（35.32 ms）对照 |
| C | `L_Level4` | 不输任何命令（`unlimitedMaps` 自动放开） | 未优化；本轮主角 |

可选第 4 组（若时间允许）：把 `ST_Enemy_NoOpt` 的 `Destination Move Tolerance` 改成 **5** 再跑一次 C'，用来看"重寻路频率"的极端影响。

### 7.3 产出

新建 `Docs/Perf_L3_vs_L4.md`，包含：

1. 环境表（机器、构建、分辨率、口径）；
2. **先列 §2.2 的实测参数表**（L3 真实值 → L4 目标值），让别人知道这次对比到底在比什么；
3. A / B / C 三组数据表 + 每组的"行为指标"；
4. 结论：**分开写"帧时间差"与"行为差"**——注意"未优化"可能反而更省 CPU（没有 RVO 计算）但行为更糟（叠人、堵死），不要只用一个数字下结论；
5. 三条以内的后续建议。

---

## 8. 验收标准

1. **构建**：`& 'F:\UE_5.8\Engine\Build\BatchFiles\Build.bat' demoEditor Win64 Development -Project='F:\UEproject\demo\demo.uproject' -WaitMutex -FromMsBuild` 返回 `Result: Succeeded`；新增 `UPROPERTY` 后必须重开编辑器。
2. `L_Start` 有 **4 个**传送点（`Lvl_ThirdPerson` / `L_Level2` / `L_Level3` / `L_Level4`），都能正常换图。
3. `L_Level4` 与 `L_Level3` 的几何、20 个敌人位置、`PlayerStart`、回程传送点**一致**（给出坐标核对表）。
4. 进 `L_Level4` 后：20 个敌人**全部**进入交战（`demo.EnemyChaseBudget.Debug 1` 全绿），没有名额上限。
5. `L_Level4` 的敌人**没有** RVO：`stat AI` 里 `ObstacleAvoidance` 项应为 0/无耗时（L3 里应非 0）；敌人的追击/攻击/受击行为本身正常。
6. **无敌与回程**：`L_Level4` 里玩家 `Health` 30 秒不掉、不触发 `State.Dead`；走回程传送点回 `L_Start` 后 `State.Invincible` 计数为 0，去 `Lvl_ThirdPerson` 用同一伤害 GE 验证能正常掉血。
7. **L_Level3 不回归**：预算仍是 14、RVO 仍开、无敌/回程仍正常（跑一遍 A 组即验证）。
8. 文档 `Docs/Perf_L3_vs_L4.md` 完成且数据齐全。

---

## 9. 非目标（不要做）

- 不要修改 `ST_Enemy` 本体、`BP_Enemy_Base` 本体、`L_Level3` 里的任何实例/参数。
- 不要修改 `UEnemyChaseBudgetSubsystem` 的默认上限（14）与 `grantHoldTime` / `updateInterval` / `revokeDistancePadding` 的语义。
- 不要把 `BP_Enemy_Base_NoOpt` / `ST_Enemy_NoOpt` 用到 L3 或其他地图。
- 不改武器/能力/任务/AI 逻辑；不改 `UBasicAttributeSet`；不改 `Plugins/`。
- 不把 `L_Level4` 设成默认地图；不留临时关卡、临时蓝图、调试日志。

---

## 10. 交付格式

1. 改动清单：文件/资产完整路径 + 改了什么 + 为什么（地图请给 20 个敌人与传送点的坐标表）。
2. §2.2 的实测参数表（L3 当前值）。
3. 构建结果（`Result: Succeeded` 原文）。
4. 验收结果：逐条对应 §8，写清看到了什么数值/现象。
5. `Docs/Perf_L3_vs_L4.md` 的 A/B/C 数据与结论摘要。
6. 回滚方式：分别给出 A（删除 `L_Level4` 与两个 NoOpt 资产）、B（`unlimitedMaps` 置空）、C（`invincibleMaps`/`wipeFlowMaps` 去掉 L4 + 删除 `Portal_L_Level4`）的单独回滚步骤。
7. **如果你无法在 UE 编辑器里改资产**（`.umap`/`.uasset` 是二进制，你只能改文本源码）：
   - 先把 C++ 部分（§4、§6 的数组）做完并构建通过；
   - 然后输出**逐步的编辑器操作清单**：哪个资产 → 哪个面板/节点 → 哪个属性 → 旧值 → 新值 → 是否需要保存/重开编辑器；
   - 复制地图、`Replace Selected Actors with`、复制 StateTree 这类操作要写成一条条可执行的动作，并给出 L4 的 20 个敌人坐标表（直接沿用 L3 的实例坐标）。
