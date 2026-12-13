# 任务：新增 L_Level3 性能测试关卡（墙体 + 20 敌人追击 + 玩家无敌 + 传送回起点）

你是本仓库（UE 5.8 第三人称 GAS 项目，`F:\UEproject\demo`）的编码代理。先完整读 `AGENTS.md`（尤其 §4 构建顺序、§5 编码约定、§6 已踩过的坑、§10 交付规范），再动手。

本任务四块，彼此独立：

- **A. 地图**：新建 `/Game/Maps/L_Level3`，若干墙体 + 20 个敌人 + 导航网格 + 回程传送点。
- **B. 入口**：在 `L_Start` 加一个指向 `L_Level3` 的传送点。
- **C. 无敌**：进 `L_Level3` 给玩家加 `State.Invincible` 标签（伤害 GE 被拦截），回 `L_Start` 显式移除该标签。
- **D. 性能测试**：在该关卡实测 20 个敌人同时追击，产出数据文档。

不要扩大范围；不要改敌人 AI / StateTree / 武器 / 任务系统。

---

## 1. 已核对的现状（直接用，不要再猜）

### 1.1 地图与传送点

| 项 | 现状 |
|---|---|
| 地图目录 | `Content/Maps/`；已有 `L_Start.umap`、`L_Level2.umap`（`L_Level3` 不存在） |
| `L_Start` | 起始图（`Config/DefaultEngine.ini:5-6` `GameDefaultMap/EditorStartupMap`），**已有 2 个传送点实例**，`targetLevelName` 分别是 `L_Level2` 与 `Lvl_ThirdPerson`；**没有 NavMesh** |
| `L_Level2` | 有 `NavMeshBoundsVolume` + `BP_Enemy_Base` 实例 + `PlayerStart`；**没有回程传送点**（靠全队死亡自动回起点） |
| 传送点类 | `ADemoTeleportPoint`（`Source/demo/LevelFlow/DemoTeleportPoint.h`）：`targetLevelName`(FName)、`displayName`(FText)、`bRequirePlayerOnly=true`、`playerPawnClass`(空=任意玩家 Pawn)、`triggerDelay=0.2s`；`BeginPlay` 里只在 `HasAuthority()` 绑 overlap（`:52-55`），`OpenTarget()` 用 `UGameplayStatics::OpenLevel(this, targetLevelName)`（`:93-95`）——**非无缝切换**，切图后玩家 Pawn/ASC 全部重建 |
| 传送点蓝图 | `/Game/Blueprints/LevelFlow/BP_TeleportPoint`（`ADemoTeleportPoint` 的蓝图子类，实例上填 `targetLevelName`/`displayName`） |
| GameMode | `Config/DefaultEngine.ini:11` `GlobalDefaultGameMode=/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode`，新地图不覆盖即可自动继承 |

### 1.2 关卡流程子系统（**必须改，否则任务 C 不生效**）

`UDemoLevelFlowSubsystem`（`Source/demo/LevelFlow/DemoLevelFlowSubsystem.h/.cpp`，`UWorldSubsystem`，`Config=Game`）：

- `OnWorldBeginPlay`（`.cpp:15-33`）里 **硬编码白名单**：
  ```cpp
  if (InWorld.GetNetMode() == NM_Client || startMapName.IsNone() || MapName == startMapName ||
      (MapName != TEXT("Lvl_ThirdPerson") && MapName != TEXT("L_Level2")))
  {
      return;   // ← 不在白名单的地图直接 return，什么都不做
  }
  ```
  → **直接新建 L_Level3 的话，这个子系统根本不会给玩家挂标签**，这是本任务最容易漏的一点。
- `startMapName = "L_Start"`、`respawnDelay = 5.0f`（`.h:43-48`，`Config=Game` → 可在 `Config/DefaultGame.ini` 的 `[/Script/demo.DemoLevelFlowSubsystem]` 覆盖）。
- 玩家跟踪：`OnGameModePostLoginEvent` / `OnGameModeLogoutEvent` + `PlayerController->GetOnNewPawnNotifier()`（`.cpp:79-108`），`OnPawnChanged` 里缓存 ASC 并绑定 `State.Dead` 标签事件。
- 全队死亡 → `respawnDelay` 后 `OpenLevel(startMapName)`（`.cpp:146-172`）。

### 1.3 伤害管线与 ASC（免疫的插入点）

- 伤害 GE 改的是 **`Damage` 元属性**，由 `UBasicAttributeSet::PostGameplayEffectExecute`（`Source/demo/GameplayAbilitySystem/AttributeSets/BasicAttributeSet.cpp:57-114`，**GBK 编码**）先扣 `Shield` 再扣 `Health`；`Health <= 0` 在 `PostAttributeChange`（`:116-127`）里 `TryActivateAbilitiesByTag("GameplayAbility.Death")`。
- ASC 类：`UDemoAbilitySystemComponent`（`Source/demo/GameplayAbilitySystem/DemoAbilitySystemComponent.h/.cpp`，**GBK 编码**）；`ABasePlayerCharacter.cpp:24` 用它创建 ASC，`BP_Player` 与 `BP_Enemy_Base` 都用这个类。
- 引擎事实（已核对）：`UAbilitySystemComponent::ApplyGameplayEffectSpecToTarget` 内部就是 `Target->ApplyGameplayEffectSpecToSelf(Spec, PredictionKey)`（`Engine/Plugins/Runtime/GameplayAbilities/.../Private/AbilitySystemComponent.cpp:990`），而 `ApplyGameplayEffectSpecToSelf` 是 `virtual` 且返回 `FActiveGameplayEffectHandle`（`.../Public/AbilitySystemComponent.h:345`）。
  → **重写 `ApplyGameplayEffectSpecToSelf` 可以拦截所有"把 GE 应用到本 ASC"的路径**，包括蓝图节点 `Apply Gameplay Effect to Target/Self` 与能力里的 `ApplyGameplayEffectSpecToTarget`。
- 标签配置：`Config/DefaultGameplayTags.ini`（`ImportTagsFromConfig=True`，`+GameplayTagList=(Tag="State.Dead",...)` 这种写法），当前**没有任何免疫类标签**。
- 松散标签 API（UE 5.8 已变更，注意别写老接口）：
  ```cpp
  ASC->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
  ASC->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
  ```
  （没有 `AddReplicatedLooseGameplayTag` 了；`EGameplayTagReplicationState` 定义在 `GameplayEffectTypes.h:1050`。）

### 1.4 敌人与性能相关

- 敌人：`/Game/GameplayAbilitySystem/Character/BP_Enemy_Base`（自带 AIPerception + StateTree + `UEnemyTargetingComponent`），直接摆实例即可，不需要额外配置。
- **追击人数上限会干扰测试**：`UEnemyChaseBudgetSubsystem`（`Source/demo/AI/EnemyChaseBudgetSubsystem.h`）`maxActiveChasers = 14`（`Config=Game`），所以 20 个敌人默认只有 14 个会真正追。
  测试 20 个时必须先执行 `demo.EnemyChaseBudget.Enable 0`（或 `demo.EnemyChaseBudget.MaxActive 20`）。
- 现有调试 CVar：`demo.EnemyChaseBudget.Debug`、`demo.EnemyChaseBudget.Enable`、`demo.EnemyChaseBudget.MaxActive`、`demo.EnemyAwareness.Debug`。
- 敌人 AnimBP `ABP_Unarmed_AI`（`ShouldMove` 用 `Velocity`）不要动。

---

## 2. 任务 A：新建 L_Level3（编辑器操作，`.umap` 是二进制）

1. `/Game/Maps/` 新建关卡 `L_Level3`（空关卡即可，**不要**用模板自带的第三人称地图去改）；GameMode 留空（继承 `GlobalDefaultGameMode`）。
2. 地面：一个 Cube 拉伸成 **6000 × 6000 cm、厚度 100 cm**，顶面在 `Z = 0`，`Mobility = Static`；给一个可平铺的地面材质（随便找一个现有 `M_*` 即可，不要新建材质）。
3. 墙体：用同一 Cube 复制出 **10~12 段**，高度 200~300 cm、厚度 **≥ 100 cm**（薄墙在 NavMesh 上容易出现缝隙），布置成：
   - 场地中央一个"回"字形或两条 T 形通道（保证敌人需要绕行，才能验证寻路）；
   - 至少一条 300~400 cm 宽的窄走廊（验证敌人挤过窄口的表现）。
4. `NavMeshBoundsVolume`：覆盖整个 6000×6000 场地（含墙后区域），Z 从 -200 到 +600。放完后按 `P` 确认绿色导航面**完整铺满**地面，墙体处有正确挖空。
5. `PlayerStart`：放在场地一角（离墙 ≥ 300 cm，`Z = 120` 左右，避免卡进地面）。
6. 20 个 `BP_Enemy_Base` 实例：**分散**摆在场地各处，两两间距 ≥ 400 cm，其中一半放在墙体后面（这样必须绕障）。
7. 1 个 `BP_TeleportPoint` 实例：
   - `targetLevelName = L_Start`，`displayName = 回到起点`
   - 位置：`PlayerStart` 附近 400 cm 内、不挡路
8. 保存关卡；`Window → Levels` 里确认没有多带的子关卡。

---

## 3. 任务 B：在 L_Start 加入口传送点

在 `L_Start` 里复制一个现有 `BP_TeleportPoint` 实例（保持同一蓝图类），改：

- `targetLevelName = L_Level3`
- `displayName = Level 3 性能测试`
- 位置：不与其他两个传送点重叠（建议沿现有传送点的排列方向错开 ≥ 400 cm）

---

## 4. 任务 C：无敌标签（C++，共 3 处）

目标：**进入 `L_Level3` 时玩家 ASC 上带 `State.Invincible`，进 `L_Start`（或任何非 L3 地图）时该标签被显式移除**；其它地图行为完全不变（单敌人、正常受伤）。

### C1. 加标签

`Config/DefaultGameplayTags.ini` 按现有写法追加一行：

```ini
+GameplayTagList=(Tag="State.Invincible",DevComment="Level test invincibility")
```

### C2. 改 `UDemoLevelFlowSubsystem`

把硬编码白名单换成配置数组（保持向后兼容：默认值等价于现在的行为 + 新增 L3）：

- 新增（`UPROPERTY(Config, EditAnywhere)`，命名沿用仓库风格 lowerCamel）：
  - `TArray<FName> wipeFlowMaps = { TEXT("Lvl_ThirdPerson"), TEXT("L_Level2"), TEXT("L_Level3") };`
  - `TArray<FName> invincibleMaps = { TEXT("L_Level3") };`
- 新增成员 `FGameplayTag InvincibleTag;` 与 `bool bInvincibleLevel = false;`
- `OnWorldBeginPlay` 改成：
  ```cpp
  const FName MapName(*UGameplayStatics::GetCurrentLevelName(&InWorld));
  if (InWorld.GetNetMode() == NM_Client || startMapName.IsNone() || MapName == startMapName)
  {
      return;
  }
  bInvincibleLevel = invincibleMaps.Contains(MapName);
  if (!bInvincibleLevel && !wipeFlowMaps.Contains(MapName))
  {
      return;                     // 其它地图（任务营等）继续完全不介入
  }
  DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
  InvincibleTag = FGameplayTag::RequestGameplayTag(TEXT("State.Invincible"));
  // 后面的登录订阅 + 遍历 TrackPlayer 保持原样
  ```
- `OnPawnChanged` 里，拿到 ASC 之后（`DemoLevelFlowSubsystem.cpp:101-106` 那段）增加：
  ```cpp
  // 只在本关是"无敌地图"时加标签；其它地图显式移除，保证回到起点后一定没有该标签
  const bool bAuthoritative = AbilitySystem->IsOwnerActorAuthoritative();
  if (bAuthoritative)
  {
      if (bInvincibleLevel)
      {
          AbilitySystem->AddLooseGameplayTag(InvincibleTag, 1, EGameplayTagReplicationState::TagOnly);
      }
      else
      {
          AbilitySystem->RemoveLooseGameplayTag(InvincibleTag, 1, EGameplayTagReplicationState::TagOnly);
      }
  }
  ```
- `Deinitialize` 不需要额外清理（Pawn 会随关卡销毁），但请加一行注释说明"标签随 Pawn 的 ASC 一起消失，这里的移除是幂等兜底"。
- 注意：`InvincibleTag` 为空时不要调用 `AddLooseGameplayTag`（`RequestGameplayTag` 会 ensure），先判 `InvincibleTag.IsValid()`。

### C3. 免疫生效点：`UDemoAbilitySystemComponent`

在 `Source/demo/GameplayAbilitySystem/DemoAbilitySystemComponent.h/.cpp` 里加**最小 diff**：

```cpp
// header，protected 区
virtual FActiveGameplayEffectHandle ApplyGameplayEffectSpecToSelf(
    const FGameplayEffectSpec& GameplayEffect, FPredictionKey PredictionKey = FPredictionKey()) override;
static bool isIncomingDamageEffect(const FGameplayEffectSpec& Spec);
```

```cpp
// cpp
#include "../AttributeSets/BasicAttributeSet.h"   // 路径按本文件位置写成同目录相对形式，见 AGENTS.md §5
#include "GameplayEffect.h"

bool UDemoAbilitySystemComponent::isIncomingDamageEffect(const FGameplayEffectSpec& Spec)
{
    const UGameplayEffect* Effect = Spec.Def;
    if (!Effect)
    {
        return false;
    }
    // 约定：伤害类 GE 带 Data.Damage 资产标签，或直接改 Damage 元属性
    static const FGameplayTag DamageDataTag = FGameplayTag::RequestGameplayTag(TEXT("Data.Damage"));
    if (Effect->GetAssetTags().HasTag(DamageDataTag))
    {
        return true;
    }
    for (const FGameplayModifierInfo& Modifier : Effect->Modifiers)
    {
        if (Modifier.Attribute == UBasicAttributeSet::GetDamageAttribute())
        {
            return true;
        }
    }
    return false;
}

FActiveGameplayEffectHandle UDemoAbilitySystemComponent::ApplyGameplayEffectSpecToSelf(
    const FGameplayEffectSpec& GameplayEffect, FPredictionKey PredictionKey)
{
    static const FGameplayTag InvincibleTag = FGameplayTag::RequestGameplayTag(TEXT("State.Invincible"));
    if (HasMatchingGameplayTag(InvincibleTag) && isIncomingDamageEffect(GameplayEffect))
    {
        return FActiveGameplayEffectHandle();   // 免疫：整条伤害 GE 都不落地
    }
    return Super::ApplyGameplayEffectSpecToSelf(GameplayEffect, PredictionKey);
}
```

要求与注意事项：

- **只做上面这些插入**。`DemoAbilitySystemComponent.h/.cpp` 与 `BasicAttributeSet.cpp` 是 **GBK 编码**且带中文注释：不要整文件重写、不要改文件编码、不要重排代码；改完用 `git diff --stat` 确认只有几行变化。
- **不要修改** `UBasicAttributeSet` 的伤害算法（护盾/生命/死亡/受击）。
- 治疗类 GE（只改 `Health` 向上、没有 `Data.Damage` 标签、也不改 `Damage`）**必须继续生效**——这就是为什么判定条件不用"凡带 Execution 的 GE 都拦"。
- 如果实测发现某个敌人的伤害 GE 既不满足上面两条判定，就在 `isIncomingDamageEffect` 里补规则，并在交付说明里列出该 GE 的完整资产路径。
- 若某能力依赖"伤害 GE 应用成功"的回调（`WaitGameplayEffectApplied` 之类），被拦截后该回调不会触发；一旦出现技能卡住，记录到交付说明，改为"在 `BasicAttributeSet::PostGameplayEffectExecute` 里把 `Damage` 清零后 early-out"的替代方案（那条路径会保留 GE 落地）。

---

## 5. 任务 D：性能测试（必须产出数据）

### 5.1 测试前置

- 用 **Development** 配置，编辑器 PIE 或 Standalone 二选一，但三次对照必须在同一种环境下做，并在报告里写清楚。
- 每轮先进 `L_Level3`，站到场地中央，等敌人全部聚拢（约 10 秒）再开始计时，每轮跑 **30 秒**。

### 5.2 三轮对照

| 轮次 | 设置 | 目的 |
|---|---|---|
| R1 | 删掉/停用其中 19 个敌人（或换成只有 1 个敌人的判断依据）—— 若不方便，用 `demo.EnemyChaseBudget.MaxActive 1` | 单敌人基线 |
| R2 | 20 个敌人，`demo.EnemyChaseBudget.Enable 0` | 20 个同时追击（目标场景） |
| R3 | 20 个敌人，预算默认（`demo.EnemyChaseBudget.Enable 1`，上限 14） | 对比"软预算"收益 |

### 5.3 采集项

控制台：

```
stat unit          # Frame / Game / Draw / GPU
stat navigation    # PathFindingTime 峰值
stat AI            # AI tick / perception
stat anim          # 动画求值
demo.EnemyChaseBudget.Debug 1
demo.EnemyAwareness.Debug 1
```

每轮记录：**平均 Frame 时间（ms）、Game 时间、Draw、`PathFindingTime` 峰值、同时追击的敌人数（`getActiveChaserCount` 或绿球数量）**。R2/R3 额外记录：是否有敌人卡在墙角不动、是否叠成一摞、是否出现"到位—停—再走"的抖动。

### 5.4 产出文档

新建 `Docs/Perf_Enemy_20.md`，写清：机器配置（CPU/GPU/内存）、分辨率、构建配置、三轮表格、结论（20 个敌人是否可接受、瓶颈在导航还是在动画/渲染）、以及给后续优化的建议（不超过 5 条）。

---

## 6. 验收标准

1. **构建**：`& 'F:\UE_5.8\Engine\Build\BatchFiles\Build.bat' demoEditor Win64 Development -Project='F:\UEproject\demo\demo.uproject' -WaitMutex -FromMsBuild` 返回 `Result: Succeeded`；新增 `UFUNCTION`/`UPROPERTY` 后必须重开编辑器。
2. `L_Start` 里有 **3 个**传送点（`Lvl_ThirdPerson` / `L_Level2` / `L_Level3`）；踩 `L_Level3` 那个能进 `L_Level3`。
3. `L_Level3` 里 20 个敌人**全部能寻路追击**（关掉预算上限时），墙后敌人会绕行，不出现整群卡死。
4. **无敌生效**：站定让敌人打满 30 秒，玩家 `Health` 不掉、不播受击、不触发 `GameplayAbility.Death`。
5. **标签移除**：走回程传送点回到 `L_Start` 后，玩家 ASC 上**没有** `State.Invincible`；用 `Lvl_ThirdPerson` 或 `L_Level2` 里的敌人验证此时**会正常掉血**。
6. **不回归**：`L_Start`（起始图）行为不变；`L_Level2` 的全队死亡 5 秒回起点仍然有效；`Lvl_ThirdPerson` 不受影响。
7. 性能数据文档 `Docs/Perf_Enemy_20.md` 存在且三轮数据齐全。

---

## 7. 非目标（不要做）

- 不改敌人 AI / `ST_Enemy` / `UEnemyChaseBudgetSubsystem` 的逻辑阈值（测试用 CVar 临时改，不要改默认值）。
- 不改 `UBasicAttributeSet` 的伤害/护盾/死亡算法。
- 不改 `Plugins/` 下第三方源码；不引入新插件。
- 不要把 `L_Level3` 设成默认地图或 `GameDefaultMap`。
- 不要给敌人也加无敌；不要在 `L_Level2` 里加回程传送点（那是另一个需求）。
- 不留调试日志、临时资产、测试关卡（`Docs/Perf_Enemy_20.md` 与 `L_Level3` 本体是交付物，保留）。

---

## 8. 交付格式

1. 改动清单：文件/资产**完整路径** + 改了什么 + 为什么（地图与蓝图请给资产路径 + 实例位置说明）。
2. 构建结果（`Result: Succeeded` 原文）。
3. 验收结果：逐条对应 §6，写清"看了什么、看到什么数值/现象"。
4. 性能数据：§5 的三轮表格 + 结论。
5. 回滚方式：分别给出 A（删地图/删传送点）、B（删入口传送点）、C（去掉标签与 ASC 重写）的单独回滚步骤。
6. **如果你无法在 UE 编辑器里改资产**（`.umap`/`.uasset` 是二进制，你只能改文本源码）：
   - 先把 C++ 部分（C1/C2/C3）做完并构建通过；
   - 然后输出**逐步的编辑器操作清单**，精确到：新建/打开哪个资产 → 哪个面板 → 放什么 Actor（类路径）→ 每个属性的旧值→新值（如 `targetLevelName` 从 None 改成 `L_Start`）→ 是否需要保存/重开编辑器；
   - 清单用中文、编号连续；地图部分要给出墙体与敌人的放置坐标建议（可以直接给一张表）。
