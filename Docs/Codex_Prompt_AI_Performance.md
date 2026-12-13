# 任务：降低"数十个敌人同时追击"的开销（错峰重算 + 软人数预算 + 开启 RVO 避让）

你是本仓库（UE 5.8 第三人称 GAS 项目，`F:\UEproject\demo`）的编码代理。先完整读 `AGENTS.md`（尤其 §4 构建顺序、§5 编码约定、§6 已踩过的坑、§10 交付规范），再动手。

本任务只做三件事，**彼此独立、可单独开关**，便于逐项对比性能：

- 任务 A（纯参数/资产改动，无代码）：把"同一帧几十个敌人一起重算路径"打散。
- 任务 B（C++ + 少量接线）：给"同时追击"加软人数上限，超出上限的敌人原地待机。
- 任务 C（纯资产改动）：给敌人打开 RVO 避让（`bUseRVOAvoidance`），**不**引入 Detour Crowd。

不要扩大范围，不要顺手重构其他东西。

---

## 1. 已核对的现状（不要再猜，直接用）

### 1.1 敌人 AI 结构与寻路链路

`/Game/GameplayAbilitySystem/StateTree/ST_Enemy` 现在的状态与任务（名字取自过渡目标名，请在编辑器里核对标签）：

```
(根)
└─ 容器状态
   ├─ Idle        : StateTreeDelayTask(bRunForever=true)                   → Combat
   ├─ Combat      : 子状态 DecideRange / Melee / Ranged / RetryMelee / RetryRanged
   │                → Idle（丢失目标） / → SearchLKP
   ├─ SearchLKP   : demo.StateTreeEnemyInvestigationTask(bReturnHome=false) → Combat / Idle / OnStateCompleted→ReturnHome
   └─ ReturnHome  : demo.StateTreeEnemyInvestigationTask(bReturnHome=true)  → Combat / Idle / OnStateCompleted→Idle
```

`Melee` 组：`SwitchWeapon(Blade) → Approach → Attack([GA_MeleeAttack_BladeSwing, GA_MeleeAttack_BladeCombo])`，另有 `FallbackSwitchToBlade → FallbackApproach` 兜底。
`Ranged` 组：`SwitchWeapon(Staff) → Cast([GA_AOEAttack_Lightning, GA_ShootProjectile_GreeFireProjectile, GA_Shield_Staff])`。

两个 `StateTreeMoveToTask`（`Approach`、`FallbackApproach`）当前参数：

```
acceptableRadius=120  destinationMoveTolerance=35  bAllowPartialPath=true
bTrackMovingGoal=true  bProjectGoalLocation=true  bReachTestIncludesAgentRadius=true  filterClass=None
```

`RetryMelee` / `RetryRanged` 里的 `StateTreeDelayTask`：`duration=1  randomDeviation=0`。

### 1.2 引擎侧事实（已核对源码，给结论即可，不要重新验证）

- 寻路是**同步**的：`AAIController::MoveTo` → `FindPathSync`（`Engine/Source/Runtime/AIModule/Private/AIController.cpp:906`），游戏线程执行 Detour A*。
- 路径跟随把速度直接推给移动组件：`PathFollowingComponent.cpp:1159` `RequestDirectMove`（因此 AI 的 `GetCurrentAcceleration()` 恒为 0，见 `AGENTS.md §6.5`）。
- `StateTreeMoveToTask` 只在**目标位置移动超过 `DestinationMoveTolerance`** 时重算路径（`Engine/Plugins/Runtime/GameplayStateTree/Source/GameplayStateTreeModule/Private/Tasks/StateTreeMoveToTask.cpp:57`）。
- `StateTreeDelayTask.randomDeviation` 的实际语义是 `FRandRange(max(0, Duration-Dev), Duration+Dev)`（`StateTreeDelayTask.cpp:23`）。
- 状态树过渡延迟 `bDelayTransition / delayDuration / delayRandomVariance` 的实际值是 `RandRange(max(0,D-V), D+V)/100`（`StateTreeTypes.h:574`，量化单位 0.01s）；`delayDuration=0` + `delayRandomVariance=0.35` 就是每次触发随机等 0~0.35s。
- RVO 只在 **Authority + 站在地上 + 速度非零** 时生效（`CharacterMovementComponent.cpp:4115/4126`）；`AvoidanceWeight >= 1.0` 会**直接跳过避让**（`:4110`，务必保持默认 < 1）；路径跟随虽然是 `RequestDirectMove`（它只是写入 `RequestedVelocity`，`:4024-4040`），但仍会走到 `CalcVelocity` 末尾的 `CalcAvoidanceVelocity`（`:3953-3956`），所以 **RVO 对走 NavMesh 的 AI 有效**。
- `AvoidanceWeight` 默认即"0.5 左右"（见 `CharacterMovementComponent.h:1194` 注释），别改；`AvoidanceConsiderationRadius` 默认 500，`AvoidanceGroup.bGroup0=true`、`GroupsToAvoid=0xFFFFFFFF`、`GroupsToIgnore=0`。

### 1.3 相关 C++ 文件

```
Source/demo/AI/EnemyTargetingComponent.h/.cpp              目标选择/感知缓存（已有 HasSight/HasSeenPlayer/GetLastSeenLocation/GetHomeLocation）
Source/demo/AI/StateTreeEnemyCombatEvaluator.h/.cpp        每帧把感知结果喂给 ST 的全局 Evaluator（:41 调 UpdateSelection）
Source/demo/AI/StateTreeEnemyInvestigationTask.h/.cpp      SearchLKP / ReturnHome
Source/demo/AI/StateTreeMoveToTask                         用的是引擎内置任务，不用改
```

`FStateTreeEnemyCombatEvaluator::Tick` 目前输出：`bHasLOS / bHasSeenPlayer / bShouldSearch / bArrivedAtLKP / homeLocation / lastKnownLocation / target / targetLocation / bHasTarget / bPreferRanged`。ST 的过渡条件全部绑在这些字段上。

### 1.4 敌人资产

`/Game/GameplayAbilitySystem/Character/BP_Enemy_Base`（有 `AIPerception`、`StateTree`、`UEnemyTargetingComponent`、`WeaponsManagerComponent`）。
`/Game/GameplayAbilitySystem/Character/ABP_Unarmed_AI`（敌人 AnimBP，`ShouldMove` 用 `Velocity`，不要动）。
当前 **没有开启任何避让**（资产里没有 `bUseRVOAvoidance` / `Avoidance` 相关字段）。

---

## 2. 任务 A：错峰重算（只改资产参数，不写代码）

目标：把"一帧内 N 次 `FindPathSync`"摊到几十帧。

1. `ST_Enemy` 里 **`Idle → Combat` 的过渡**：勾选 `Delay Transition`，
   `Delay Duration = 0.0`，`Delay Random Variance = 0.35`。
2. 同一次编辑顺带确认：`Combat → SearchLKP`、`Combat → Idle` 这些过渡**不要**加延迟（否则丢失目标会迟钝）。
3. `Approach` 与 `FallbackApproach` 两个 `StateTreeMoveToTask` 的 **`Destination Move Tolerance`：35 → 80**。
   （语义：玩家横向移动超过 80cm 才重算路径；目前 35 会让追击中每 0.5s 左右重算一次。）
4. `RetryMelee` / `RetryRanged` 的 `StateTreeDelayTask`：**`Random Deviation`：0 → 0.25**。
5. 可选（若你在编辑器里判断代价很小就做，否则跳过并在交付说明里写"未做"）：`DecideRange → Melee` / `DecideRange → Ranged` 的过渡加 `Delay Random Variance = 0.10`，避免一波敌人同一帧一起换武器/施法。

注意：`Idle` 里的 `StateTreeDelayTask` 是 `bRunForever=true`，**不要**给它加 randomDeviation（它永远不完成，随机没有意义）。

---

## 3. 任务 B：软人数预算（C++，共 3 处改动）

目标：任何时刻最多 `maxActiveChasers` 个敌人处于"追击/交战"，其余敌人保持 `Idle`（不移动、不寻路），感知照常运行，名额一空立刻补位。

### B1. 新增 `Source/demo/AI/EnemyChaseBudgetSubsystem.h/.cpp`

`class DEMO_API UEnemyChaseBudgetSubsystem : public UTickableWorldSubsystem`

要求：

- `ShouldCreateSubsystem`：只在 game world 创建（`Cast<UWorld>(Outer)` 且 `IsGameWorld()`）。
- 暴露给蓝图/编辑器的参数（`UPROPERTY(EditAnywhere)`）：
  - `int32 maxActiveChasers = 14;`（ClampMin 1，UIMax 64）
  - `float updateInterval = 0.25f;`（秒，ClampMin 0.05）
  - `float grantHoldTime = 2.0f;`（已获名额的敌人至少保留这么久，防抖）
  - `float revokeDistancePadding = 300.0f;`（cm；比名额边界更远这么多才可能被撤）
- 注册表：`RegisterComponent(UEnemyTargetingComponent*)` / `UnregisterComponent(...)`，内部用 `TArray<TWeakObjectPtr<UEnemyTargetingComponent>>`，遍历时清理失效项。
- 评估逻辑（在 Tick 里按 `updateInterval` 累积触发，不每帧跑）：
  1. 候选 = 已注册 且 `IsValid` 且 `HasSeenPlayer()`；
  2. 距离 = `FVector::Dist(Component->GetOwner()->GetActorLocation(), Component->GetLastSeenLocation())`，升序排序；
  3. 前 `maxActiveChasers` 个 → 授予；
  4. 已授予但排名掉出前 `maxActiveChasers` 的：若排名仍在前 `maxActiveChasers + 3` **且** 获得名额时间距今 `< grantHoldTime`，继续保留（滞回）；否则撤销；
  5. 撤销时 `revokeDistancePadding` 参与判断：只有当新候选距离比它近 `revokeDistancePadding` 以上，才允许在 `grantHoldTime` 之后撤销它；
  6. 把结果**推**到组件：`Component->SetBudgetGranted(bGranted)`（不要在每次查询时反查 map）。
- `UFUNCTION(BlueprintPure)`：`static UEnemyChaseBudgetSubsystem* Get(const UObject* WorldContextObject)`；`bool IsBudgetGranted(const AActor* Enemy) const`；`int32 GetActiveChaserCount() const`。
- 调试（默认关闭，必须可关）：`TAutoConsoleVariable<int32> CVarEnemyChaseBudgetDebug(TEXT("demo.EnemyChaseBudget.Debug"), 0, ...)`，=1 时对获名额的敌人画绿球、未获名额但已察觉的画灰球（`#if ENABLE_DRAW_DEBUG`，风格照抄 `EnemyTargetingComponent.cpp:152` 的 `DrawAwareness`）。
- 另外加两个只读 CVar 便于 PIE 里调参与 A/B：
  - `demo.EnemyChaseBudget.MaxActive`，默认 `-1` 表示用 `maxActiveChasers`；`>=0` 时覆盖（每次评估读一次）；
  - `demo.EnemyChaseBudget.Enable`，默认 `1`；`=0` 时所有敌人视为获名额（用于复现改动前行为）。

### B2. 改 `Source/demo/AI/EnemyTargetingComponent.h/.cpp`

- 新增：`virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;`（`InitializeComponent` 里注册到子系统，`EndPlay` 注销）。
- 新增：`void SetBudgetGranted(bool bGranted);`、`bool IsChaseBudgetGranted() const;`（默认 `true`，**保证没有子系统/没有预算时行为与现在完全一致**）。
- **禁止**因为预算而调用 `ResetSelection()`：`ResetSelection` 会清掉 `bHasSeenPlayer`，导致该敌人永远无法成为候选。

### B3. 改 `Source/demo/AI/StateTreeEnemyCombatEvaluator.cpp`

在 `Tick` 里加预算闸门（**只在输出侧闸门，不动感知、不动 ST 资产**）：

```cpp
const bool bBudgetGranted = !Targeting || Targeting->IsChaseBudgetGranted();
const bool bAware = bCanTarget && bBudgetGranted;
Data.bHasLOS        = bAware && Targeting->HasSight();
Data.bHasSeenPlayer = bAware && Targeting->HasSeenPlayer();
const bool bWithinGrace = bAware && Targeting->IsWithinSightGrace();
Data.bShouldSearch  = bAware && Data.bHasSeenPlayer && !Data.bHasLOS && !bWithinGrace;
```

- 未获名额时 `bHasTarget=false`、`bPreferRanged=false`，敌人自然回落到 `Idle`。
- **不要**给 Evaluator 的 InstanceData 新增字段（避免 ST 资产重新编译/重绑定的风险），预算只做局部变量。
- 注意现有代码 `:61` 处 `Targeting->GetCurrentTarget()` 的解引用依赖 `bCanTarget`，改动后仍需保证 `Targeting` 非空。

### B4. 文档

在 `AGENTS.md` §8（本轮新增 API）追加 5~8 行：子系统名、`maxActiveChasers` 默认值、三个 CVar、以及"未获名额的敌人仍保留感知但不追击"的语义。

---

## 4. 任务 C：开启 RVO 避让（资产改动，不要写代码）

在 `/Game/GameplayAbilitySystem/Character/BP_Enemy_Base` 的 `CharacterMovement` 组件上：

1. `Use RVOAvoidance` = **true**。
2. `Avoidance Consideration Radius` = **400**（默认 500，几十个敌人时略微收窄）。
3. `Avoidance Weight`：保持默认（约 0.5），**绝对不要设 1.0**（设 1.0 等于关闭避让，见 `CharacterMovementComponent.cpp:4110`）。
4. `Avoidance Group` / `Groups To Avoid` / `Groups To Ignore`：保持默认（`bGroup0=true` / `0xFFFFFFFF` / `0`）。
5. `Use RVOPostProcess`：保持 false。
6. **不要**给 `BP_Player` 打开 RVO（AI 靠 `acceptableRadius=120` 保持距离即可；给玩家开避让会改变玩家手感）。

预期效果：敌人之间不再直线对撞/互相卡住，会侧向绕开；**它不改变寻路路径**，只改速度方向，所以不会让敌人"绕过墙"。

---

## 5. 验收标准

### 5.1 构建

- 关掉编辑器后构建：
  `& 'F:\UE_5.8\Engine\Build\BatchFiles\Build.bat' demoEditor Win64 Development -Project='F:\UEproject\demo\demo.uproject' -WaitMutex -FromMsBuild`
  必须 `Result: Succeeded`。
- 新增 `UFUNCTION`/`UPROPERTY` → 必须重开编辑器（不能用 Live Coding）。
- 构建日志 `Saved/ubt_build.log`，运行日志 `Saved/Logs/demo.log`。

### 5.2 功能

1. **单敌人回归（最重要）**：地图只放 1 个 `BP_Enemy_Base`，行为与改动前**完全一致**（察觉→追击→近战→丢失→搜索→回家）。这是"预算授予 = 全部"的证明。
2. **预算生效**：同一片区域放 30~40 个 `BP_Enemy_Base`，把 `demo.EnemyChaseBudget.Debug 1`：
   - 获名额（绿球）数量 **≤ `maxActiveChasers`**，且基本等于该值；
   - 未获名额的敌人在原地 `Idle`，不移动；
   - 杀掉一个获名额的敌人后，`updateInterval` 内补位；
   - 不出现名额反复来回跳（同一敌人 2 秒内不被撤销）；
   - `demo.EnemyChaseBudget.Enable 0` 时，30 个敌人全部追击（= 改动前行为）。
3. **错峰**：`stat navigation` 下，30 个敌人同时进入战斗时不再出现单帧 `PathFindingTime` 尖峰（对比改动前后同一场景）；`Destination Move Tolerance=80` 后，追击中重算次数明显减少。
4. **RVO**：30 个敌人追击同一目标时不再叠成一摞/互相顶住不动；`stat AI` 里 `ObstacleAvoidance` 有非零耗时但不夸张。
5. **性能对比**：同一场景（同一批敌人、同一位置）用 `stat unit` / `stat navigation` / `stat AI` / `stat anim` 记录改前改后；要求帧时间不恶化（±0.5 ms 内），尖峰帧消失。

### 5.3 边界

- 敌人死亡、玩家死亡、`ReturnHome` 完成、切关卡（`DemoLevelFlowSubsystem` 的传送/复活流程）后不残留错误名额（重开一局时 `GetActiveChaserCount()` 归零）。
- PIE 反复启停不报 `WeakObjectPtr` 失效相关警告。

---

## 6. 非目标（不要做）

- 不要换成 `UCrowdFollowingComponent` / Detour Crowd。
- 不要改 `PathFollowingComponent`，不要自己写异步寻路，不要动 `Plugins/` 下第三方源码。
- 不要改 `ABP_Unarmed_AI` 的 `ShouldMove`，不要改武器/能力/任务系统。
- 不要重命名、重排 `ST_Enemy` 的现有状态；只允许加参数、加过渡延迟。
- 不要给玩家开避让，不要让敌人之间互相忽略碰撞（那是另一件事，先不做）。
- 不留调试日志、不留临时资产、不留测试关卡。

---

## 7. 交付格式

1. 改动清单：每个文件/资产的**完整路径** + 改了什么 + 为什么。
2. 构建结果（`Result: Succeeded` 原文）。
3. 验收结果：逐条对应 §5，写清"看了什么、看到什么数值"。
4. 兼容性：说明"单敌人行为不变"的证据。
5. 回滚方式：分别给出 A / B / C 三项的单独回滚步骤（A/C 是资产参数回滚，B 是代码回滚）。
6. **如果你（代理）无法在 UE 编辑器里改资产**（`.uasset`/`.umap` 是二进制，你只能改文本源码）：
   - 先把所有 C++ 部分做完并构建通过；
   - 然后输出**逐步的编辑器操作清单**，精确到：资产路径 → 打开哪个编辑器（State Tree / 蓝图 / 组件细节面板）→ 哪个节点或哪个属性行 → 改成什么值（给出旧值→新值）；
   - 清单用中文，编号连续，关键处说明"改完需要保存 / 需要重开编辑器"。
