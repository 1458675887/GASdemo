# 任务：仿 greenfire 做 blueice 技能链（debuff / 冻结 / UI / 天赋图标）

你是本仓库（UE 5.8 第三人称 GAS 项目，`F:\UEproject\demo`）的编码代理。先完整读 `AGENTS.md`（尤其 §4 构建顺序、§5 编码约定、§6 已踩过的坑、§10 交付规范），再动手。

用户已经完成的部分（**不要重做，只做对齐/接线**）：
`GA_ShootProjectile_BlueIceProjectile`、`GC_ProjectileSpawn_BlueIce`、`GC_ProjectileImpact_BlueIce`、`BP_Projectile_BlueIce`、`DA_Talent_BlueIceProjectile`（内容未填）。

你的任务是把它补成和 fire/burn **完全同构**的一条链，并且**先诊断现有 fire/burn 是否真的有 bug**。

---

## 1. 已核对清楚的 fire/burn 现状（照这个抄，不要猜）

### 1.1 伤害/持续伤害

| 资产 | 关键配置 |
|---|---|
| `/Game/GameplayAbilitySystem/Effects/Debuff/GE_Debuff_Fire` | 蓝图子类 GE；`DurationPolicy=HasDuration`，时长 **5 s**；`StackingType=AggregateByTarget`，`StackLimitCount=0`（不限层数）；`StackDurationRefreshPolicy=RefreshOnSuccessfulApplication`；`StackPeriodResetPolicy=NeverReset`；`StackExpirationPolicy=RemoveSingleStackAndRefreshDuration`；`bFactorInStackCount=true`；**无 Modifiers / 无 Executions / 无 GameplayCues** |
| 同上 GE 组件 | ① `TargetTagsGameplayEffectComponent`：授予 **`Debuff.Fire`**；② `AssetTagsGameplayEffectComponent`：`Debuff.Fire`；③ `TargetTagRequirementsGameplayEffectComponent`：`ApplicationTagRequirements.ignoreTags = Status.Burning`（正在燃烧时不能再叠） |
| `/Game/GameplayAbilitySystem/Effects/Debuff/GE_Status_Burn` | 蓝图子类 GE；`HasDuration`，时长 **10 s**；`period=1 s`；`StackingType=None`；Modifier：`BasicAttributeSet.Damage`、`Override`、`CustomCalculationClass = /Game/GameplayAbilitySystem/Effects/DamageCalculationModifier`；组件：`TargetTagsGameplayEffectComponent` 授予 **`Status.Burning`** + `AssetTagsGameplayEffectComponent`（`Status.Burning`） |

### 1.2 数据资产（这是"3 层触发"的真正配置来源）

`/Game/GameplayAbilitySystem/Data/PDA_StatusEffect`（`UPrimaryDataAsset` 蓝图）字段：

```
debuffTag(GameplayTag) / maxStackCount(int) / statusDuration(float)
gameplayEffectClass(TSubclassOf<UGameplayEffect>) / statusEffectTag(GameplayTag)
icon(Texture2D) / iconBackgroundColor(LinearColor)
```

`/Game/GameplayAbilitySystem/Data/DA_StatusEffect_Burn` 当前值：

```
debuffTag        = Debuff.Fire
maxStackCount    = 3
statusDuration   = 10
gameplayEffectClass = GE_Status_Burn
statusEffectTag  = Status.Burning
icon             = /Game/Widgets/Image/Burning
iconBackgroundColor = (R=1.0, G=0.35, B=0.05, A=1.0)   # 橙
```

### 1.3 反应能力（层数 → 状态）

- `/Game/GameplayAbilitySystem/Abilities/ReactiveAbilities/GA_Reactive_Base`：读 `PDA_StatusEffect`，图里用到 `GetActiveGameplayEffectStackCount`、`HasMatchingGameplayTag`、`K2_ApplyGameplayEffectSpecToTarget`，变量含 `MaxStackCount`、`GameplayEffectClass`、`GameplayTag`。
- `GA_Reactive_Burn`：子类，默认数据 = `DA_StatusEffect_Burn`。
- `GA_Reactive_StaminaRegen`：另一个子类，被 `DA_Talent_StaminaRegen.abilitiesToGrant` 授予 → **说明"反应能力靠 Talent DA 授予"是既有做法**。

> ⚠️ **我已确认的疑点（很可能是 burning 的 bug 根因）**：全工程二进制扫描里，`GA_Reactive_Burn` **只被它自己引用**，`BP_Enemy_Base`、任何 `DA_Talent_*`、任何 GE 的 `grantedAbilities` 都没有引用它。同时 `BP_Projectile_Base` 里有 `GE_Debuff_Fire` 的硬引用（说明 debuff 是弹体命中去施加的）。请**先在编辑器里核实**：`GA_Reactive_Burn` 到底有没有被授予、`Debuff.Fire` 到 3 层后 `Status.Burning` 会不会出现。如果确实没有授予 → 这就是"燃烧不触发"的根因，需要一并修好（见 §4）。

### 1.4 弹体

- `BP_Projectile_Base`（`/Game/Projectiles/BP_Projectile_Base`）里**硬引用** `GE_Debuff_Fire`，命中时施加。
- `BP_Projectile_GreenFire` / `BP_Projectile_BlueIce` 都是它的子类，只换网格/Niagara。
  → **现在的实际后果：蓝冰弹会施加 `GE_Debuff_Fire`（火焰 debuff）**，必须改成可配置（见 §5）。

### 1.5 UI

- `W_EnemyBuff`（`/Game/Widgets/Blueprint/Enemy/W_EnemyBuff`）：基类控件，变量有 `OwnerActor`、`StackText`、`Percent`，函数 `RefreshFromOwner` / `SetRingPercent` / `SetText`；用动态材质 `M_UI_CircleSolid` / `M_UI_IconCircleMask` / `M_UI_RadialProgress`，`GetAbilitySystemComponent(OwnerActor)` 取 ASC。
- `W_EnemyBuff_Burning`：`W_EnemyBuff` 的子类，硬引用 `PDA_StatusEffect` 与 `DA_StatusEffect_Burn`（用哪个变量名请在编辑器里确认）。
- `W_EnemyBuffBar`：变量 `BuffClassTypes`（控件类数组）、`BuffBox`（HorizontalBox）、`OwnerActor`；函数 `RefreshFromOwner`；用 `CreateWidget` + `AddChildToHorizontalBox`。

### 1.6 图标与纹理

- 状态图标：`/Game/Widgets/Image/Burning`（导入自同一套图标包 `Scarlet/icons/icon_misc/8_misc.png`，设置 `TC_Default`、`SRGB`、`TEXTUREGROUP_UI`、`NeverStream`）。
- `/Game/Widgets/Image/Ice` **已存在**（同包 `13_misc.png`，同导入设置）。同目录还有 `Fireball`(7_misc)、`Lightning`(9_misc)、`Shield`(21_shield)。
- 天赋图标：`/Game/GameplayAbilitySystem/Talents/Icons/StaffTalents/FireProjectile`（同 `7_misc.png`）+ 两个**材质**（不是材质实例）：`M_TalentIcon_FireProjectile_Gray`、`M_TalentIcon_FireProjectile_Yellow`。材质内部参数：`Icon`(Texture2D 参数)、`IconRadius`、`IconZoom`(Scalar)、`Color`、`BackgroundColor`(Vector)。
- 天赋数据 `/Game/GameplayAbilitySystem/Talents/TalentData/StaffTalents/DA_Talent_BlueIceProjectile` 当前：`type=Active`、`name="Ice Projectile"`、`description="Shoot a ice projectile that adds a freeze debuff"`、`maxLevel=3`、`abilitiesToGrant=[GA_ShootProjectile_BlueIceProjectile]`、**`icon=None`、`activeIcon=None`**。
- fire 版对照：`DA_Talent_GreenFireProjectile` → `icon=M_TalentIcon_FireProjectile_Gray`、`activeIcon=M_TalentIcon_FireProjectile_Yellow`、`maxLevel=3`。

### 1.7 标签（`Config/DefaultGameplayTags.ini`，`+GameplayTagList=(Tag="...")` 风格）

已有：`Debuff.Fire`、`Status.Burning`、`GameplayCue.Burning`、`Data.Damage`、`State.Dead`、`State.Invincible` 等。
**没有**任何 ice/freeze 相关标签。

### 1.8 移动速度

`CombatAttributeSet` 只有 `Armor/MaxArmor/Strength/MaxStrength`，**没有速度属性**；项目里改速度都是直接写 `CharacterMovement.MaxWalkSpeed`（例：`WeaponDataAsset.cpp:245` 通过反射写 `weaponConfig` 的速度）。
→ 所以"冻结减速 50%"**不能**靠 GE 的 Attribute Modifier 实现，必须落到 `MaxWalkSpeed` 上（见 §6）。

---

## 2. 任务 A：加标签

`Config/DefaultGameplayTags.ini` 追加（保持文件原编码/风格，只加行）：

```ini
+GameplayTagList=(Tag="Debuff.Ice",DevComment="Ice debuff stack on target")
+GameplayTagList=(Tag="Status.Frozen",DevComment="Frozen status: movement speed halved")
```

可选（只有在你决定给冻结加循环特效时才需要）：`GameplayCue.Freeze`。

---

## 3. 任务 B：两个 GE（`/Game/GameplayAbilitySystem/Effects/Debuff/`）

### 3.1 `GE_Debuff_Ice` —— 逐项照抄 `GE_Debuff_Fire`

| 项 | 值 |
|---|---|
| 父类 | 与 `GE_Debuff_Fire` 相同的蓝图 GE 父类 |
| `DurationPolicy` | `HasDuration`，**5 s** |
| `StackingType` | `AggregateByTarget` |
| `StackLimitCount` | `0`（不限） |
| `StackDurationRefreshPolicy` | `RefreshOnSuccessfulApplication` |
| `StackPeriodResetPolicy` | `NeverReset` |
| `StackExpirationPolicy` | `RemoveSingleStackAndRefreshDuration` |
| `bFactorInStackCount` | `true` |
| `Modifiers` / `Executions` / `GameplayCues` | 全空（和 fire 一致） |
| `TargetTagsGameplayEffectComponent` | 授予 **`Debuff.Ice`** |
| `AssetTagsGameplayEffectComponent` | **`Debuff.Ice`** |
| `TargetTagRequirementsGameplayEffectComponent` | `ApplicationTagRequirements.ignoreTags = Status.Frozen`（对应 fire 里的 `Status.Burning`） |

### 3.2 `GE_Status_Freeze` —— 结构照抄 `GE_Status_Burn`，但**不带伤害**

| 项 | 值 |
|---|---|
| `DurationPolicy` | `HasDuration`，**10 s**（与 burn 一致，方便对比；可调） |
| `period` | **0**（冻结不做周期伤害） |
| `StackingType` | `None` |
| `Modifiers` / `Executions` | **全空**（速度不通过 GE 改，见 §6） |
| `TargetTagsGameplayEffectComponent` | 授予 **`Status.Frozen`** |
| `AssetTagsGameplayEffectComponent` | **`Status.Frozen`** |

不要抄 `GE_Status_Burn` 的 `Damage` Modifier 和 `period=1`。
如果确实想要冻结时也掉血，先**不要**加，放到交付说明的"可选扩展"里。

---

## 4. 任务 C：数据资产 + 反应能力（3 层 → 冻结）

### 4.1 新建 `/Game/GameplayAbilitySystem/Data/DA_StatusEffect_Freeze`

父类 `PDA_StatusEffect`，值：

```
debuffTag           = Debuff.Ice
maxStackCount       = 3
statusDuration      = 10
gameplayEffectClass = GE_Status_Freeze
statusEffectTag     = Status.Frozen
icon                = /Game/Widgets/Image/Freeze      （见 §8 生不出来时先用 /Game/Widgets/Image/Ice）
iconBackgroundColor = (R=0.35, G=0.75, B=1.0, A=1.0)  # 冰蓝
```

### 4.2 新建 `/Game/GameplayAbilitySystem/Abilities/ReactiveAbilities/GA_Reactive_Ice`

复制 `GA_Reactive_Burn` → 改名 `GA_Reactive_Ice`，默认数据从 `DA_StatusEffect_Burn` 换成 `DA_StatusEffect_Freeze`；其余（激活策略、`MaxStackCount` 读取方式、`GetActiveGameplayEffectStackCount` 判定、`K2_ApplyGameplayEffectSpecToTarget` 应用状态 GE）**保持逐字一致**。

### 4.3 把"3 层 → 状态"这条链真正接通（**这一步最容易漏**）

先诊断（必须做，并把结论写进交付说明）：

1. 打开 `GA_Reactive_Base` / `GA_Reactive_Burn`，记录：`AbilityTriggers`、`ActivationRequiredTags`/`ActivationBlockedTags`、`AutoActivateWhenGranted`、`NetExecutionPolicy`、`InstancingPolicy`。
2. 搜全工程：谁把 `GA_Reactive_Burn` 授予给"会被点燃的对象"（预期是 `BP_Enemy_Base` 或某个 `DA_Talent_*` 的 `abilitiesToGrant`）。
3. PIE 实测：用绿火弹打敌人 3 发，看 `Status.Burning` 是否出现、`W_EnemyBuff_Burning` 是否显示、是否周期掉血。

如果第 2 步结论是"没授予"，就按下面任一方案修（优先方案 A，改动最小且和 `DA_Talent_StaminaRegen` 既有做法一致）：

- **方案 A（推荐）**：新建 `/Game/GameplayAbilitySystem/Talents/TalentData/CommonTalents/DA_Talent_ReactiveStatus`，`type` 选与 `DA_Talent_StaminaRegen` 相同的类型、`abilitiesToGrant = [GA_Reactive_Burn, GA_Reactive_Ice]`（一个 talent 里放两个能力即可），然后把该 DA 加到 `BP_Enemy_Base` 已有的 talent 列表里（它现在已引用了 `DA_Talent_Dash`/`DA_Talent_StaminaRegen`/`DA_Talent_BladeSwing` 等，找到那个列表加进去）。
- **方案 B**：直接在 `BP_Enemy_Base` 里把 `GA_Reactive_Burn`/`GA_Reactive_Ice` 加进"默认授予能力"数组（如果它有这么个数组）。

然后再解决"什么时候激活"：

- 若 `GA_Reactive_Base` 已有触发入口（事件/标签变化/tick 轮询），照着接上 ice 即可。
- 若它只有在被显式激活时才检查层数（图里只有 `GetActiveGameplayEffectStackCount` 判断），就补一条事件触发：
  1. `Config/DefaultGameplayTags.ini` 加 `+GameplayTagList=(Tag="Event.Debuff.Applied",DevComment="")`；
  2. `GA_Reactive_Base` 的 `AbilityTriggers` 加一条：`Event.Debuff.Applied`（`GameplayEvent`）；
  3. `BP_Projectile_Base` 在施加 debuff GE 之后，对命中目标调用 `Send Gameplay Event to Actor`（目标 = 被击中角色，Tag = `Event.Debuff.Applied`）；
  4. `GA_Reactive_Base` 里按 `statusEffectData->statusEffectTag` 区分（或直接用子类各自的默认数据），层数 ≥ `maxStackCount` 时应用状态 GE，并把 debuff 层数清零/移除（**和 burn 现在的行为保持一致**；如果 burn 现在不清层，冰也先别清，但要在交付说明里写清楚当前语义）。

> 关键要求：**burn 与 ice 必须走同一条链路**。修 burn 的时候不要只修 ice——如果 burn 是坏的，一起修好，并在 PIE 里两个都验证。

---

## 5. 任务 D：让弹体能施加自己的 debuff

现在 `BP_Projectile_Base` 是硬引用 `GE_Debuff_Fire`，蓝冰弹会点着火。改成可配置：

1. 在 `BP_Projectile_Base` 新增变量：`DebuffEffectClass`，类型 `GameplayEffect Class`（`TSubclassOf<UGameplayEffect>`），`Instance Editable`、`Expose on Spawn` 关闭即可，默认值 = `GE_Debuff_Fire`。
2. 把图里原来硬引用 `GE_Debuff_Fire` 的节点改成读这个变量（`GE_Debuff_Fire` 只作为默认值保留）。
3. `BP_Projectile_BlueIce` 里把 `DebuffEffectClass` 覆盖为 `GE_Debuff_Ice`。
4. 顺带检查 `GC_ProjectileImpact_BlueIce` 是否已经被 `BP_Projectile_BlueIce` 触发对（用户说已完成，这里只做只读核对，不重做）。

---

## 6. 任务 E：冻结减速 50%（C++）

项目没有速度属性，GE 改不了 `MaxWalkSpeed`，所以新增一个小组件：

**新文件** `Source/demo/GameplayAbilitySystem/Status/StatusMovementModifierComponent.h/.cpp`（新文件用英文注释，`DEMO_API`，include 用同目录相对写法）

```cpp
UCLASS(ClassGroup=(Demo), meta=(BlueprintSpawnableComponent))
class DEMO_API UStatusMovementModifierComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UStatusMovementModifierComponent();

    /** 冻结时速度乘数（0.5 = 减速 50%） */
    UPROPERTY(EditAnywhere, Category="Status", meta=(ClampMin="0.05", ClampMax="1.0"))
    float freezeSpeedMultiplier = 0.5f;

    /** 触发减速的状态标签 */
    UPROPERTY(EditAnywhere, Category="Status")
    FGameplayTag freezeTag;

    /** 是否同时缩放蹲伏速度 */
    UPROPERTY(EditAnywhere, Category="Status")
    bool bAffectCrouchSpeed = true;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    void BindAbilitySystem();
    void OnFreezeTagChanged(const FGameplayTag Tag, int32 Count);
    void ApplyFreeze(bool bFrozen);
    void RefreshFrozenSpeed();

    TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
    TWeakObjectPtr<UCharacterMovementComponent> Movement;
    FDelegateHandle FreezeTagHandle;
    float baseMaxWalkSpeed = 0.f;
    float baseMaxWalkSpeedCrouched = 0.f;
    bool bFrozen = false;
    bool bHasCachedBase = false;
};
```

行为要求：

1. `BeginPlay`：缓存 `UCharacterMovementComponent`；`UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner())` 取 ASC 并用 `RegisterGameplayTagEvent(freezeTag, EGameplayTagEventType::NewOrRemoved)` 订阅；ASC 取不到时不要崩，下一帧 Tick 里重试一次并记录原因。
2. 冻结开始（`Count > 0`）：缓存 `baseMaxWalkSpeed` / `baseMaxWalkSpeedCrouched`，再写 `MaxWalkSpeed = base * freezeSpeedMultiplier`（蹲伏同理，受 `bAffectCrouchSpeed` 控制）。
3. 冻结结束（`Count == 0`）：把两个值恢复到缓存值。
4. `TickComponent`：仅当 `bFrozen` 时做**每帧校正**——如果 `MaxWalkSpeed != base * freezeSpeedMultiplier`（说明有其它系统，比如换武器写 `weaponConfig`，覆盖了它），就重新写回。非冻结状态直接 early-out（不要每帧做无谓比较的写操作）。
5. `EndPlay`：`UnregisterGameplayTagEvent`。
6. 组件挂在 `ABasePlayerCharacter`：构造函数 `CreateDefaultSubobject` + `SetupAttachment`（`UActorComponent` 不需要 attach）。**先在编辑器里确认 `BP_Enemy_Base` 的父类是不是 `ABasePlayerCharacter`**：是 → 玩家和敌人自动都有；不是 → 在 `BP_Enemy_Base` 里手动加同一个组件（组件是 `BlueprintSpawnableComponent`）。
7. 不需要新的控制台变量；验证靠"冻结期间敌人移动明显变慢、解除后恢复"。

---

## 7. 任务 F：Debuff UI（`/Game/Widgets/Blueprint/Enemy`）

### 7.1 先修 burning（用户已提示可能有 bug）

必须先在 PIE 里复现并**写出根因**，再动手。重点检查这几处（按可能性排序）：

1. `W_EnemyBuffBar::RefreshFromOwner` 每次刷新都 `CreateWidget` + `AddChildToHorizontalBox` 但**没有先清空 `BuffBox`** → 图标越堆越多。
2. 创建子控件时**没有设置子控件的 `OwnerActor`** → 子控件里 `GetAbilitySystemComponent(OwnerActor)` 拿不到 ASC → 图标/层数不更新。
3. 只在 `Construct` 时刷新一次，**没有监听标签/层数变化** → 层数一直显示 1，状态结束后图标不消失。
4. 层数取错：应取 `GetActiveGameplayEffectStackCount(debuffGE)` 或 `GetGameplayTagCount(Debuff.Fire)`，二者语义不同（前者是 GE 层数，后者是标签计数，`Debuff.Fire` 由 3 个组件同时授予会放大计数）。**必须写清你用了哪个、为什么。**
5. 状态结束时没有 `RemoveFromParent`。

修复要求：`W_EnemyBuff` / `W_EnemyBuff_Burning` / `W_EnemyBuffBar` 三个控件**允许重构**，但重构后必须满足：

- 完全数据驱动：图标、颜色、最大层数、状态标签全部来自 `PDA_StatusEffect`，控件里不再硬编码 `Burning`；
- 不每帧创建控件；层数/显隐变化时才刷新；
- `BuffClassTypes` 仍然是"要显示哪些 buff"的唯一入口。

### 7.2 加 freeze

1. 复制 `W_EnemyBuff_Burning` → **`W_EnemyBuff_Freeze`**（放在同一目录），把里面指向 `DA_StatusEffect_Burn` 的默认值改成 `DA_StatusEffect_Freeze`；图标/颜色由数据资产驱动，不要在控件里写死。
2. 在 `W_EnemyBuffBar` 的 `BuffClassTypes` 里加入 `W_EnemyBuff_Freeze`。
3. 验证：绿火弹 3 发 → 敌人出现燃烧图标 + 层数 + 周期掉血；蓝冰弹 3 发 → 出现冻结图标、层数、移速减半。

---

## 8. 任务 G：纹理与材质

### 8.1 状态图标（`/Game/Widgets/Image`）

`Ice` 已经存在（同图标包 `13_misc.png`）。按"和 `Burning` 风格一致"的要求：

- 新建 `/Game/Widgets/Image/Freeze`：**优先**从同一个图标包重新导入 `13_misc.png`（保持 `TC_Default` / `SRGB` / `TEXTUREGROUP_UI` / `NeverStream`，尺寸与 `Burning` 一致）；或者在编辑器里复制 `Ice` 后重命名。**不要**用 AI/程序画出风格不一致的图。
- 如果一定要自己生成图形（例如包内没有合适的雪花图），则生成 **256×256 RGBA、透明背景、白色主体 + 冰蓝描边、圆角柔边** 的 PNG，导入设置与 `Burning` 完全一致，并在交付说明里给出生成脚本/参数。

### 8.2 天赋图标（`/Game/GameplayAbilitySystem/Talents/Icons/StaffTalents`）

1. 新建纹理 `/Game/GameplayAbilitySystem/Talents/Icons/StaffTalents/BlueIce`：来源用 `Widgets/Image/Ice`（或同包 `13_misc.png`），导入设置对齐现有 `FireProjectile`（同尺寸、`TC_Default`、`SRGB`、`TEXTUREGROUP_UI`、`NeverStream`）。
2. 新建两个材质（**是 Material，不是 MaterialInstance**，照抄现有两个）：
   - `M_TalentIcon_BlueIce_Gray`：复制 `M_TalentIcon_FireProjectile_Gray`，`Icon` 参数指向 `BlueIce`，`Color`/`BackgroundColor` 用灰色系（与 Gray 版一致）；
   - `M_TalentIcon_BlueIce_Blue`：复制 `M_TalentIcon_FireProjectile_Yellow`，`Icon` 指向 `BlueIce`，`Color` 用冰蓝（例如 `(0.45, 0.8, 1.0)`），`BackgroundColor` 用深蓝（例如 `(0.05, 0.15, 0.35)`）。
   - `IconRadius`/`IconZoom` 保持与源材质一致（不要重画构图）。
3. 在 `DA_Talent_BlueIceProjectile` 里填：
   - `icon = M_TalentIcon_BlueIce_Gray`
   - `activeIcon = M_TalentIcon_BlueIce_Blue`
   - `name`/`description`/`maxLevel` 保持用户已填的值（`description` 里的 "a ice" 语法可以顺手改成 "an ice"，属于文案，改不改都行，改了要说明）。

---

## 9. 验收（必须在 PIE 里逐条跑）

1. **构建**：`& 'F:\UE_5.8\Engine\Build\BatchFiles\Build.bat' demoEditor Win64 Development -Project='F:\UEproject\demo\demo.uproject' -WaitMutex -FromMsBuild` → `Result: Succeeded`；新增 `UPROPERTY`/`UFUNCTION` 后必须重开编辑器。
2. **绿火回归**：绿火弹打敌人 → 出现 `Debuff.Fire` 层数 → 到 3 层出现 `Status.Burning` → 每秒掉血 → 敌人身上有燃烧图标且层数正确 → 10 秒后状态结束、图标消失、层数归零。
   （如果改前这条就是坏的，交付说明里要写"改前：X 层不触发燃烧，根因是 ……"。）
3. **蓝冰**：蓝冰弹打敌人 → `Debuff.Ice` 层数 1/2/3 → 3 层出现 `Status.Frozen` → 敌人 `MaxWalkSpeed` 变为 50%（可用 `showdebug abilitysystem` 或直接观察移动）→ 10 秒后恢复原速度（恢复值必须等于冻结前的值）。
4. **冻结期间换武器/切速度不被永久破坏**：冻结中让敌人换武器（或直接改速度）→ 速度仍应保持 50%，解冻后恢复到冻结前基准。
5. **多个敌人同时**：两个敌人分别被点燃/冻结，各自 UI 独立、层数正确、不串。
6. **弹体不再错施加**：`BP_Projectile_BlueIce` 命中后目标**不会**出现 `Debuff.Fire`；`BP_Projectile_GreenFire` 命中后**不会**出现 `Debuff.Ice`。
7. **天赋树**：打开天赋树 UI，BlueIce 节点显示新图标；未解锁显示 `_Gray`，激活显示 `_Blue`；点击能授予 `GA_ShootProjectile_BlueIceProjectile`。
8. **性能**：20 个敌人（`L_Level3` 场景）同时被冻结，`stat unit` 无明显新增 Game 线程开销（组件每帧只做一次比较）。

---

## 10. 非目标

- 不改 `BasicAttributeSet` 的伤害/护盾/死亡算法（它是 GBK 文件，别动）。
- 不给冻结加周期伤害/冰冻定身（只做"移速 -50%"）。
- 不改敌人 AI / `ST_Enemy` / 追逐预算；冻结只影响移速和表现。
- 不修改 `Plugins/`；不引入新插件。
- 不清洗 `GE_Debuff_Fire`/`GE_Status_Burn` 的既有数值（除了"修 bug"需要的改动，并单独说明）。
- 不留调试日志、临时资产、临时关卡。

---

## 11. 交付格式

1. **诊断结论**：先写 fire/burn 的现状与 bug 根因（含证据：哪个资产、哪一行/哪个节点）。
2. 改动清单：每个资产/文件的**完整路径** + 改了什么 + 为什么；新建资产请给出父类与关键字段值。
3. 构建结果（`Result: Succeeded` 原文）。
4. 验收结果：逐条对应 §9，写清"怎么测的、看到什么现象/数值"。
5. 语义说明：ice 与 fire 在"层数清零时机、状态时长、忽略标签"上是否完全一致；不一致的地方写原因。
6. 回滚方式：按 A~G 分组给出单独回滚步骤。
7. **如果你（代理）无法编辑 `.uasset`/UMG/蓝图**：
   - 先把 C++ 部分（§6 组件 + 标签 ini）做完并构建通过；
   - 然后输出**逐步的编辑器操作清单**：资产路径 → 打开哪个编辑器 → 哪个节点/属性 → 旧值 → 新值 → 是否保存/重开编辑器；
   - 含 GE 的组件（TargetTags/AssetTags/TargetTagRequirements）这类"新增组件并填标签"的操作要逐项写清。
8. 如果编辑器开着且 MCP（`http://127.0.0.1:8000/mcp`）可用，可以用 `UMGToolSet`/`BlueprintTools`/`ObjectTools` 直接改控件和蓝图；改完**必须保存**并在 PIE 里按 §9 验证。MCP 不可用时按第 7 条输出清单。
