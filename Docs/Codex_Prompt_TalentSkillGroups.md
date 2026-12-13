# 任务：天赋「分支互斥」（同分支内多选一，跨分支/跨武器互不影响）

你是本仓库（UE 5.8 第三人称 GAS 项目，`F:\UEproject\demo`）的编码代理。先完整读 `AGENTS.md`（尤其 §4 构建顺序、§5 编码约定、§6 已踩过的坑、§8 新增 API、§10 交付规范），再动手。

## 0. 语义（**先看这段，这里最容易理解错**）

天赋树上存在若干**分支（branch / 槽位）**。规则是：

> **同一个分支内只能选一个**；不同分支之间、以及不同武器的天赋之间，**完全互不限制**。

- ✅ 正确例子：`绿火` 和 `蓝冰` 都是"法杖-投射物"分支 → 学了绿火，蓝冰不可学。
- ✅ 同时：学了绿火之后，法杖的 `闪电`、`法杖护盾`、以及所有 `剑` 系天赋**都还能学**。
- ❌ 不是"选了剑就不能用法杖"，也不是"选了一个组就锁死其它所有组"。

换句话说：互斥的粒度是**"一个槽位只能放一个技能"**，槽位之间彼此独立，可以同时各选一个。

组数量、每个组的成员数量都是可变的（2 个、3 个、10 个互斥都支持），新增分支**不允许改代码**。

---

## 1. 现状（已核实，直接用）

### 1.1 天赋数据

`/Game/GameplayAbilitySystem/Talents/Types/PDA_Talent`（`UPrimaryDataAsset` 蓝图）字段：

```
type(E_TalentType) / name / icon / activeIcon / description / maxLevel
abilitiesToGrant / effectsToApply / abilitiesToRemove
```

`/Game/GameplayAbilitySystem/Talents/Types/E_TalentType`：`Active` / `Passive` / `Triggered`（技能形态，**与分支互斥无关，不要混用**）。

`/Game/GameplayAbilitySystem/Talents/Types/S_GrantedTalent`：`Talent`（`PDA_Talent` 引用）+ `Level`（int）。

现有天赋实例：

| 目录 | 资产 |
|---|---|
| `Talents/TalentData/BladeTalents/` | `DA_Talent_BladeSwing`、`DA_Talent_BladeCombo`、`DA_Talent_BladeShield` |
| `Talents/TalentData/StaffTalents/` | `DA_Talent_GreenFireProjectile`、`DA_Talent_BlueIceProjectile`、`DA_Talent_AOELightning`、`DA_Talent_StaffShield` |
| `Talents/TalentData/CommonTalents/` | `DA_Talent_Dash`、`DA_Talent_StaminaRegen` |

### 1.2 天赋组件

`/Game/GameplayAbilitySystem/Talents/TalentTreeComponent`（蓝图组件，`TalentTreeComponent_C`），关键成员：

```
变量：GrantedTalents (Array<S_GrantedTalent>，已复制) / PointsAvailable / DefaultTalents / AbilitySystem
函数：CanGiveTalent / CanLevelUpTalent / CanSpendPointsOnTalent / GrantTalent /
      LevelUpGrantedTalent / FindGrantedTalent / DeductTalentPoints / GrantAbilities /
      RemoveAbilitiesFromOwner / SetLevelOfAbilitiesGrantedByTalent / SetLevelOfEffectsAppliedByTalent
RPC ：Srvr_SpendPointOnTalent（Server，玩家花点数入口）
OnRep：OnRep_GrantedTalent / OnRep_PointsAvailable
委托：OnTalentsChanged / OnPointsChanged
```

### 1.3 UI

`/Game/Widgets/Blueprint/Talents/W_TalentTree`（天赋树）、`/Game/Widgets/Blueprint/Talents/W_Talent`（单节点）。

### 1.4 使用者

`/Game/GameplayAbilitySystem/Character/BP_Enemy_Base` 用 `DefaultTalents` **同时**预置了 Blade 与 Staff 两组能力（含 `DA_Talent_GreenFireProjectile` 与 `DA_Talent_BlueIceProjectile` 两个同分支天赋）。玩家用 `BP_Player` 上的同一套组件点天赋。

### 1.5 标签

`Config/DefaultGameplayTags.ini`，写法 `+GameplayTagList=(Tag="...",DevComment="")`。目前没有 `Talent.*` 相关标签。

---

## 2. 设计（照做）

**互斥关系由"天赋属于哪个分支" + "该分支已学数量"实时推导，不需要新增任何"已选组"状态字段。**

| 数据 | 位置 | 语义 |
|---|---|---|
| `talentGroup`（`GameplayTag`，默认空） | `PDA_Talent` 新字段 | 该天赋属于哪个分支槽位；**空 = 不参与互斥** |
| `talentGroupRules`（`TArray<F_TalentGroupRule>`） | `TalentTreeComponent` 新字段 | 每个分支的显示名 + 该分支最多能选几个（默认 1） |

新建结构 `/Game/GameplayAbilitySystem/Talents/Types/S_TalentGroupRule`（UserDefinedStruct）：

```
groupTag   : GameplayTag     // 与 PDA_Talent.talentGroup 对应
displayName: Text            // UI 文案用，例如 "法杖-投射物"
maxChoices : int32 = 1       // 该分支最多能选几个（1 = 严格互斥）
```

判定规则（唯一真理，全部从 `GrantedTalents` 实时算）：

```
可学(talent) =
    talent.talentGroup == None                                    // 不参与互斥
 OR CountGrantedInGroup(talent.talentGroup, 排除 talent 自己) < MaxChoices(talent.talentGroup)
```

- `MaxChoices(tag)`：去 `talentGroupRules` 里按 `groupTag` 找；找不到就按 1 处理。
- 学绿火后：`Talent.Group.Staff.Projectile` 计数 = 1，上限 1 → 蓝冰 `1 < 1` 为假 → 不可学 ✅
- 学绿火后：`Talent.Group.Staff.AOE` 计数 = 0 → 闪电可学 ✅；空组天赋 → 恒可学 ✅；剑系天赋（不同组或空组）→ 可学 ✅
- 想支持"某分支 3 选 2"：把该分支的 `maxChoices` 改 2 即可，**不用改代码**。
- 将来"分支内还要再分小类"：用更深层级 Tag（`Talent.Group.Staff.Projectile.Fire`）即可，规则不变。

> **不要**引入 `chosenGroup` 之类的"全局已选组"字段——那是上一版的错误方向，会导致"选了法杖就不能学剑"。

---

## 3. 任务 A：加分支标签（`Config/DefaultGameplayTags.ini`）

按现有写法追加（保持文件编码/风格，只加行）：

```ini
+GameplayTagList=(Tag="Talent.Group.Staff.Projectile",DevComment="Staff projectile branch: green fire / blue ice")
+GameplayTagList=(Tag="Talent.Group.Staff.AOE",DevComment="Staff AOE branch")
+GameplayTagList=(Tag="Talent.Group.Staff.Defense",DevComment="Staff defense branch")
```

约定：`Talent.Group.<武器>.<分支>` 三级命名，方便 UI 分类与以后加分支。**新增分支只需加一个 Tag，不改代码。**

---

## 4. 任务 B：`PDA_Talent` 加字段

在 `/Game/GameplayAbilitySystem/Talents/Types/PDA_Talent` 新增：

- 名字：`talentGroup`
- 类型：`Gameplay Tag`（`FGameplayTag`，不是 Container）
- 默认：空；`Instance Editable`；`Blueprint Read Only`；Category `Talent`
- Tooltip："该天赋所属的分支；同分支最多选 `maxChoices` 个（默认 1）。留空 = 不参与互斥。"

不动 `type`（`E_TalentType`）的语义。

---

## 5. 任务 C：`TalentTreeComponent` 加函数

新增（保持现有函数签名与行为不变，只做新增 + 一个"多一个 false 出口"）：

1. `int32 CountGrantedInGroup(FGameplayTag GroupTag, PDA_Talent* ExcludeTalent)`（Pure）
   遍历 `GrantedTalents`，统计 `Talent != null && Talent.talentGroup == GroupTag && Talent != ExcludeTalent` 的数量。
2. `int32 GetGroupMaxChoices(FGameplayTag GroupTag)`（Pure）
   查 `talentGroupRules`；找不到返回 1。
3. `bool IsTalentGroupBlocked(PDA_Talent* Talent)`（Pure）
   实现 §2 的规则；`Talent == null` 或 `talentGroup` 为空返回 false。
4. `PDA_Talent* GetBlockingTalentInGroup(PDA_Talent* Talent)`（Pure）
   返回同分支里已经学了的那个天赋（可能为 null），用于 UI 文案"该分支已选择：绿火"。
5. `E_TalentBlockReason GetTalentBlockReason(PDA_Talent* Talent)`（Pure）
   优先级：`AlreadyLearnedMaxLevel` → `NotEnoughPoints` → `GroupBlocked` → `CanLearn`（其余拒绝原因归 `OtherBlocked`）。**仅用于 UI 文案，不参与服务器判定。**

新枚举 `/Game/GameplayAbilitySystem/Talents/Types/E_TalentBlockReason`（UserDefinedEnum）：
`CanLearn / AlreadyLearnedMaxLevel / NotEnoughPoints / GroupBlocked / OtherBlocked`

变量：`talentGroupRules`（`Array<S_TalentGroupRule>`），`Instance Editable`，默认填三条（Staff.Projectile / Staff.AOE / Staff.Defense，`maxChoices` 都是 1，`displayName` 用中文如"法杖-投射物"）。

---

## 6. 任务 D：三个校验入口（不要污染底层 `GrantTalent`）

1. `CanGiveTalent(Talent)`：**在函数返回前**追加 `IsTalentGroupBlocked(Talent)` 判定（True → 返回 false）。保留它原有的全部检查与返回路径。
2. `CanSpendPointsOnTalent(Talent)`：确认它内部调用了 `CanGiveTalent`；没有就补上调用（**不要**复制一份规则）。
3. `Srvr_SpendPointOnTalent(Talent)`（Server RPC，安全边界）：在 `GrantTalent` / `DeductTalentPoints` **之前**再查一次 `IsTalentGroupBlocked(Talent)`，被拦就 return（不能只靠客户端灰化）。
4. `GrantTalent`：新增可选参数 `bEnforceGroupRule`（bool，默认 **false**，向后兼容）。为 true 时先查 `IsTalentGroupBlocked`；默认天赋 / 敌人预置 / 调试路径走默认值 **false**，完全跳过分支规则。
5. 任何"移除 / 退款"路径（`RemoveAbilitiesFromOwner` 调用点、以及将来做洗点）：**不需要额外处理**——因为规则是实时从 `GrantedTalents` 推导的，移除后自动恢复可选。只要确认移除后广播了 `OnTalentsChanged` 以刷新 UI。

---

## 7. 任务 E：给现有天赋打分支

| 分支 | 天赋资产 |
|---|---|
| `Talent.Group.Staff.Projectile` | `DA_Talent_GreenFireProjectile`、`DA_Talent_BlueIceProjectile` ← **本任务的核心互斥对** |
| `Talent.Group.Staff.AOE` | 先留空（当前只有 `DA_Talent_AOELightning`，没有同分支竞争者；将来加"闪电变体"时给它打这个组） |
| `Talent.Group.Staff.Defense` | 先留空（同上，`DA_Talent_StaffShield`） |
| 空（不参与互斥） | `DA_Talent_BladeSwing`、`DA_Talent_BladeCombo`、`DA_Talent_BladeShield`、`DA_Talent_Dash`、`DA_Talent_StaminaRegen` |

只填 `talentGroup`，其它字段（`icon`/`activeIcon`/`maxLevel`/`abilitiesToGrant`…）一个都不要动。
`talentGroupRules` 里仍应保留 Staff.AOE / Staff.Defense 两条（显示名 + maxChoices=1），只是暂时没有天赋使用它们。

---

## 8. 任务 F：UI（`W_TalentTree` / `W_Talent`）

1. 灰化仍由 `CanGiveTalent` 驱动（现已含分支规则）；确认节点在 `OnTalentsChanged` 后重新计算灰化，而不是只在 `Construct` 时算一次。
2. 提示文案按 `GetTalentBlockReason`：
   - `GroupBlocked` → `该分支已选择：{GetBlockingTalentInGroup(talent).name}`（例如"该分支已选择：绿火投射物"）
   - `NotEnoughPoints` → `天赋点不足`
   - `AlreadyLearnedMaxLevel` → `已达最高等级`
   - `CanLearn` → 隐藏
3. 可选（不影响验收）：同一 `talentGroup` 的节点在天赋树里用同一边框/底色或连成一组，让"这是一条分支，只能选一个"一眼可见。

---

## 9. 验收（逐条跑，写清现象）

1. **构建/加载**：关编辑器后
   `& 'F:\UE_5.8\Engine\Build\BatchFiles\Build.bat' demoEditor Win64 Development -Project='F:\UEproject\demo\demo.uproject' -WaitMutex -FromMsBuild` → `Result: Succeeded`（本任务大概率不动 C++，但改了 `DefaultGameplayTags.ini` **必须重开编辑器**才会识别新标签）。
2. **核心互斥**：玩家学 `DA_Talent_GreenFireProjectile` → `DA_Talent_BlueIceProjectile` 变灰、点击无效，提示"该分支已选择：绿火投射物"。
3. **反向**：新开一局先学 `DA_Talent_BlueIceProjectile` → 绿火变灰。
4. **不误伤（最关键）**：学了绿火之后，`DA_Talent_AOELightning`、`DA_Talent_StaffShield`、`DA_Talent_BladeSwing`、`DA_Talent_BladeCombo`、`DA_Talent_BladeShield`、`DA_Talent_Dash`、`DA_Talent_StaminaRegen` **全部仍可学**（证明互斥只在同分支内）。
5. **服务器校验**：绕过 UI 直接调 `Srvr_SpendPointOnTalent` 尝试再学同分支另一个 → 服务器拒绝，`GrantedTalents` 不增加、点数不扣。
6. **移除后恢复**：手动从 `GrantedTalents` 移除绿火（或走将来洗点流程）→ 蓝冰恢复可选。
7. **敌人不受影响**：进有关卡的 PIE，敌人仍能正常用 Blade 近战与 Staff 技能（因为 `DefaultTalents` 走 `bEnforceGroupRule=false`）。
8. **最大可选数可调**：把 `Talent.Group.Staff.Projectile` 的 `maxChoices` 临时改成 2 → 绿火与蓝冰可以同时学；改回 1 → 恢复互斥（验证这条不是硬编码在蓝图里）。
9. **复制一致**：PIE 两客户端（或 Listen Server + 客户端）下灰化状态一致。

---

## 10. 非目标（不要做）

- **不要**做"选了某武器就不能选另一武器"的跨武器互斥（上一版设计里那个方向是错的）。
- 不要引入 `chosenGroup` / "全局已选组"字段；不要把组做成成对互斥矩阵或 `conflictsWith` 数组。
- 不要用 GAS 的 `ActivationBlockedTags` / 技能标签来实现互斥（那是运行期激活限制，会连敌人预置能力一起拦）。
- 不要动 `E_TalentType` 的枚举值或语义，不要拿 `type` 当分支。
- 不要改 `BP_Enemy_Base` 的 `DefaultTalents` 列表（敌人现在同时预置绿火+蓝冰；那是"预置不走规则"的验证点）。若你认为它应该只带一个，写进交付说明的"建议"，不要擅自改。
- 不做洗点/退款 UI；不改天赋数值/图标/能力配置；不改 `Plugins/`；不留临时资产/调试代码/临时关卡。

---

## 11. 交付格式

1. 改动清单：每个资产/文件**完整路径** + 改了什么 + 为什么（蓝图给函数名 + 节点位置说明）。
2. 新增结构体/枚举/函数签名清单（便于以后复用）。
3. 构建结果（`Result: Succeeded` 原文）+ 是否重开编辑器。
4. 验收结果：逐条对应 §9，写清"怎么测的、看到什么现象"。
5. 扩展说明（各 2~3 行）：
   - 以后新增一条分支怎么做（只加 Tag + 给天赋填 `talentGroup` + 在 `talentGroupRules` 加一行）；
   - 以后要"某分支 3 选 2"怎么做（改该行 `maxChoices`）；
   - 以后要"分支内再分小类"怎么做（更深层级 Tag，规则不用改）。
6. 回滚方式：清空所有天赋的 `talentGroup` 即回到改动前行为（另附枚举/结构/变量/节点的单独删除步骤）。
7. **如果你无法编辑 `.uasset`（蓝图/数据资产）**：
   - 输出逐步的编辑器操作清单：资产路径 → 打开哪个编辑器 → 哪个函数/变量/默认值 → 旧值 → 新值 → 是否需要保存/重开编辑器；
   - 函数体改动用节点级描述（例：在 `CanGiveTalent` 的 Return 前插入 Branch，条件 `IsTalentGroupBlocked(Talent)`，True → 返回 false）；
   - 若编辑器开着且 MCP（`http://127.0.0.1:8000/mcp`）可用，可用 `BlueprintTools` / `ObjectTools` / `DataAssetTools` 直接改，改完必须保存并按 §9 验证。
