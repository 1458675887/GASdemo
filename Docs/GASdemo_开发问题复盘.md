# UE 5.8 动作 RPG 开发问题复盘

> GASdemo　　项目快照 [07a9659](https://github.com/1458675887/GASdemo/commit/07a9659f9b1856d8623e6ee3bf0bbb8476da3cb9)　　个人开发笔记整理版

同样是“技能没生效”，可能是技能没获准激活、效果施加给了错误目标，也可能只是动画权重为零。排查时先找最后一个仍然正确的结果，再往下一步查。

### 按症状查找

| 遇到的现象 | 优先核对 | 专题 |
| --- | --- | --- |
| 冲刺、耐力或冷却异常 | 首次求值、消耗和结束时机 | [01](#topic-01) |
| 另一端看不到技能或装备 | 实际授予、复制回调与控件时序 | [02](#topic-02) |
| 切换失败、镜头不归位 | 装备事实、互斥标签与技能结束 | [03](#topic-03) |
| 施法没动作，刀光错位 | 动画槽、骨骼、连段和根运动 | [04](#topic-04) |
| 多次命中、元素不转化、护盾异常 | 扫描窗口、效果来源和伤害结算 | [05](#topic-05)–[07](#topic-07) |
| 头顶状态、充能、面板不工作 | 绑定、执行线、材质与输入焦点 | [08](#topic-08)–[10](#topic-10) |
| 敌人选错人或滑步 | 感知样本、追击和移动姿态 | [11](#topic-11) |
| 任务误计、重置或读档不一致 | 目标标识、句柄和恢复顺序 | [12](#topic-12) |
| 群体交战越来越慢 | 对照采样、闪电生命周期、停火复测 | [13](#topic-13)–[15](#topic-15) |

GA 为技能，GE 为游戏效果，GC 为表现提示，ASC 为能力系统组件。Spec 指本次技能或效果规格，Handle 指定位对应运行时记录的句柄。

<a name="topic-01"></a>

## 01　冲刺、冷却与耐力恢复

> 原笔记 ¶289–300、355–387、711–731、1240–1248、1681–1706、2015–2043

### 冲刺一次后才会恢复耐力

早期版本把注册恢复逻辑接在 Shift 后。第一次按键之前没有监听者。后来的天赋版还有另一种复现方式，先耗耐再学恢复，监听已经注册，却等不到过去的那次变化。

在初始版本把绑定移到 BeginPlay。天赋版由 `GA_Reactive_StaminaRegen` 激活并提交成功后，先监听 Stamina 和 MaxStamina，再主动调用一次 EvaluateStaminaRegen。未满且无有效恢复句柄才施加 GE，满值则移除并清空句柄。

**验证**　半耐学习、连续冲刺、提高上限、满耐重置天赋。检查同一来源只有一个恢复效果，技能结束后解绑，满值时无需每帧检测。

### 原地冲不出，或冲完仍向前滑

零输入不能直接当作方向。早期做法是无输入时取角色前向，有方向时归一化。结束后检查根运动任务的 Velocity on Finish，按动作选择限制或设置结束速度。完成、取消和失败都要结束技能。

**验证**　分别从静止、倒退和斜向移动起步。若方向正确但结束后滑行，先看结束速度和任务清理，再改冲刺距离。

### 冲刺的充能应从什么时候开始恢复

早期冲刺把冷却移到 On End Ability。笔记另记过只提交冷却的做法。按开发者回忆，这可能也是充能技能；原记录没有写明技能名。不能据此推断缺少消耗 GE 就会卡死。

当前 `GA_Dash` 继承逐层恢复的充能能力。`ChargesAbilityBase.cpp` 的 ActivateAbility 先调用 CommitAbility，失败即结束。常规冷却类已置空。提交成功后由服务端调用 ApplyChargeStack，施加 `GE_DashChargeCooldown`。第一次消耗就开始计时，结束回调通知刷新。

**验证**　双端各测成功、前摇取消、资源不足。比对实际扣值、冷却标签生效时刻和再次可用时刻，避免只看遮罩。

<a name="topic-02"></a>

## 02　技能授予与多人同步

> 原笔记 ¶630–708、746–804、983–1007、1656–1688。源码 [DemoAbilitySystemComponent.cpp](../Source/demo/GameplayAbilitySystem/DemoAbilitySystemComponent.cpp)、[BasePlayerCharacter.cpp](../Source/demo/GameplayAbilitySystem/Character/BasePlayerCharacter.cpp)

### 客户端能看见武器，却看不见动作

服务端生成了武器，但动画与移动配置只在本机执行；本地预测路径又执行了一次装备。让服务端负责实体和装备事实，开启组件复制，通过 EquippedWeapon 的 RepNotify 让客户端应用表现。服务端也执行同一套表现更新。

**验证**　双人 PIE 中交换主客角色。统计各自的武器实例，并检查另一端的挂点、移速与持武姿态。收到重复通知时不应重复生成。

### 授予成功，客户端技能栏仍为空

PossessedBy 可能早于 HUD 创建。客户端也不执行服务端的授予函数。历史修法是将技能栏持有者改成 BasePlayerCharacter，接齐赋值路径，并在角色构造中实例化自定义 UDemoAbilitySystemComponent。

当前 ASC 在 `OnRep_ActivateAbilities` 中先调用父实现，再比较能力列表数量和各项能力。控件就绪时先填充一次，后续按变化刷新。固定延迟一帧或发多播不能保证技能规格先到。

**建议**　列表相同也可能只改了等级。技能栏结构变化和单格等级、冷却变化应分别刷新，避免重复创建把冲刺遮罩清掉。

### 后撤冲刺被拉回，客户端连招只有第一段

服务端直接读不到客户端最后移动输入。笔记先用事件传方向，后尝试由移动加速度推断。后者不保证等于输入意图。若方向必须精确，建议随本次激活传入并由服务端校验。

旧连招补过服务端事件。改用 InputID 后，Wait Input Press 每次只等一次，同次技能的下一段要重新注册；结束时停止等待。避免 RPC 和输入任务同时推进一次连段。

**验证**　模拟延迟后连按三次，核对两端段号及每段命中次数。检查 GA 默认对象上的 AbilityInputID 是否写进授予的 Spec。

<a name="topic-03"></a>

## 03　武器切换、相机与数据迁移

> 原笔记 ¶614–632、1129。源码 Weapons/[WeaponDataAsset.cpp](../Source/demo/Weapons/WeaponDataAsset.cpp)、[StaffCameraComponent.cpp](../Source/demo/Weapons/StaffCameraComponent.cpp)、AI/[StateTreeSwitchWeaponTask.cpp](../Source/demo/AI/StateTreeSwitchWeaponTask.cpp)

### 装备后移动受阻，武器参数也可能没有写入

武器网格参与实体碰撞时会干扰角色移动。该项目以 TraceStart 和 TraceEnd 独立扫描，展示网格可以设 No Collision。别同步关掉投射物碰撞或用于检测的组件。

武器数据资产仍要写入旧 weaponConfig。项目沿 GetSuperStruct 查父蓝图成员，并对蓝图结构体的编号和 GUID 后缀做兼容。排查时比较数据资产、武器实例和管理组件最终读值，空字段应保留旧默认值。

**建议**　优先精确匹配，再限定前缀边界和属性类型。遇到同名前缀的多个候选应报告歧义，避免写错属性。

### 发了切武器事件，AI 却拿着原武器施法

`GA_EquipWeapon` 受 `GameplayAbility.Active` 与 `State.Dead` 阻挡。任务先确认已装备的 ItemId；已经符合就成功。需要切换时，只发一次装备事件，并将法杖物品标识 `Weapon.Magic.Staff` 转成旧事件使用的 `Weapon.Ranged.Staff`。

当前实现发送后立即查装备结果。符合则等到下一帧再次校验，失败交回状态树延迟重试。若未来改成异步装备，应改为等委托并设超时。

**验证**　攻击中尝试切换，确认没有逐帧重发。恢复后先切成功再进入施法或接近状态。

### 引导时切剑失败，取消后镜头或准星未恢复

玩家请求切剑时，ASC 在原装备校验前结束带 `GameplayAbility.AOEAttack` 的活动能力，其他技能仍遵守装备限制。当前按标签识别，新增非引导型 AOE 时需检查是否被误取消。

镜头以实际武器和技能生命周期为准。普通、瞄准、引导的臂长与高度分别为 400/40、140/55、260/140 厘米，默认过渡 0.18 秒。面板只影响准星。测试释放、取消、死亡、切剑和关面板后的最终状态。

<a name="topic-04"></a>

## 04　蒙太奇、骨骼挂点与刀光

> 原笔记 ¶824–827、1171–1185、1952–1995。资产 ABP_Unarmed、ABP_Unarmed_AI、Montage_BladeCastShield

### 法杖能打出伤害，人物却没有施法动作

火球正常生成，剑的挥砍也正常。差异在动画图。剑走混合之后的 DefaultSlot，法杖走 UpperBody。两个实际使用的动画蓝图中，UpperBodyLayerAlpha 原值为 0，且没有运行时写入，姿势因此被完全混掉。

原记录已将两份动画蓝图的权重改为 1。按蒙太奇槽名、实际 AnimInstance、Slot 到最终输出的权重逐层检查。切回只有事件图的 `ABP_Staff` 或 `ABP_Blade` 会丢失移动姿态。

**验证**　对玩家和敌人分别静止、移动施法。看上半身动作、腿部步态与伤害是否同时成立。

### 剑盾覆盖双腿，或攻击时无法移动

全身槽可能覆盖移动姿态。剑盾应核对 UpperBody 与脊柱分层。若脚步正常但位移不响应，另查序列根运动及移动限制。原记录对允许移动的攻击关闭根运动，带实际位移设计的冲刺不能照搬。

### 法杖留在腰间，补 IK 分层后又偏移

`ik_hand_r` 不在 `spine_01` 分支里。即使加入 `ik_hand_root`，攻击序列也缺少可靠的辅助骨关键帧。原修法将挂点换到 `hand_r` 的 `HandGrip_R`。验证待机、跑动和攻击过渡，逐帧检查手掌与杖柄的相对位置。

### 单次挥砍正确，连击刀光却出现在背后

后续试验用固定锚点与每个技能一组偏移。连击内每一刀方向不同，单个变换无法覆盖所有段。按项目决定撤回这版，恢复两条蒙太奇原有特效。

**建议**　若重做预制弧光，按连段和挥砍窗口分别配置朝向，慢放从正面、侧面、俯视验证。此方案尚未实施。

<a name="topic-05"></a>

## 05　近战扫描、投射物与伤害来源

> 原笔记 ¶875–935、1007–1063、1113–1126、1638–1655。资产 GA_MeleeAttack_Base、BP_Weapon_Base、BP_Projectile_Base

### 挥砍被打断后仍能伤人，或子类完全打不中

若等待结束通知期间蒙太奇被抢占，HitScanEnd 可能缺席。正常窗口由 `Event.HitScan.Start` / End 控制，技能结束时再检查武器有效性并关闭扫描。子类重写开始事件时保留父调用。

**验证**　在首帧命中后打断动作，走近其他目标不再造成伤害。下一刀仍能重新打开扫描。建议保存当次开启扫描的武器引用，避免清错实例。

### 多人模式下通知窗口重复触发

早期笔记观察到网络校正时窗口重复开合，改为独立的开始和结束通知。不能据此推出命中扫描必须依赖根运动，或单点通知永不重复。

**建议**　服务端记录攻击段号、通知名、蒙太奇位置和目标。每一段单独去重，下一段再清表。混出、中断和取消都走结束清理，检查 PlayMontageAndWait 的中断选项。

### 投射物命中自己，客户端出现重复结算或抖动

Other Actor 与 Instigator 的不等比较漏接 Branch。补上条件并确认生成时填了 Instigator。权威端执行伤害和减益，客户端副本只做允许的表现。

原笔记另有复制速度和目标的处理。若仍抖动，先核对初始参数到达顺序及是否同时由本地运动、服务端位置校正驱动。射程销毁用于限制攻击距离，排查命中问题时保留该约束。

### 地面火焰不扣血，补上来源后伤害又随玩家力量变化

伤害公式依赖来源属性，但创建 Spec 时缺少有效来源。把受害者填作来源会误用其力量。环境定伤可用独立 GE 和 SetByCaller；需要施法者加成时，由真实来源 ASC 创建 Spec 后应用到目标。

**验证**　用两名力量不同但防御相同的角色踩同一火区。检查伤害一致、离开后清理效果、再次进入不重复叠加。

<a name="topic-06"></a>

## 06　火焰、蓝冰与状态转换

> 原笔记 ¶1708–1749、2000–2012、2594–2623。源码 [DemoAbilitySystemComponent.cpp](../Source/demo/GameplayAbilitySystem/DemoAbilitySystemComponent.cpp)、[StatusMovementModifierComponent.cpp](../Source/demo/GameplayAbilitySystem/Status/StatusMovementModifierComponent.cpp)

### 蓝冰显示燃烧图标，层数超过三层也未冻结

这是三处相互独立的故障。设计器未执行 InitMID，显示了默认 Burning；运行时 BuffClassTypes 只注册燃烧控件；投射物父蓝图又写死了火焰减益。

在 `W_EnemyBuff_Freeze` 的 PreConstruct 设置预览图标，运行时注册两类控件。在 `BP_Projectile_Base` 的 SphereCollision 重叠事件中，权威分支先结算伤害，再由 DebuffEffectClass 选减益。蓝冰子类覆盖为 `GE_Debuff_Ice`。

**验证**　逐发确认实际 GE、层数和 `Status.Frozen`。检查三层转状态、移速变化及解冻恢复。只看图标不能证明已冻结。状态组件绑定标签后还会立即读取当前值。

### 火球三层后不清层，或已经燃烧却没有持续伤害

先查攻击者是否有响应能力，核对实际命中的 GE、目标句柄和层数。原方案由攻击者监听施加效果，达到阈值施加燃烧；火焰减益在 `Status.Burning` 存在时被移除并拒绝重新叠加。检查多来源是否按目标合并。

后续还发现投射物直接施加燃烧可能绕过响应技能的赋值。当前 ASC 对带精确 `Status.Burning` 资产标签且缺少 `Data.Damage` 的规格复制一份并补 5，保留显式值。这只补伤害参数，不能单独解释层数为何未清。

**建议**　建议统一燃烧规格的创建入口。回归时分开记录第三击清层、燃烧标签、周期伤害和到期后重新叠层，另测射程内与射程外。

### 燃烧结束时出现 GameplayCue 回收警告

`GC_Burning` 的 Removed 分支手动销毁自身，与框架回收冲突。保留 Niagara 组件清理，删除对 Self 的 Destroy Actor。原记录启用 Auto Destroy on Remove，延迟为 0。连续触发并移除，检查重复实例和警告。

<a name="topic-07"></a>

## 07　护盾、闪避与伤害结算

> 原笔记 ¶1293–1378、1407–1412、1517–1597。源码 [BasicAttributeSet.cpp](../Source/demo/GameplayAbilitySystem/AttributeSets/BasicAttributeSet.cpp)、[DashDodgeEffect.cpp](../Source/demo/GameplayAbilitySystem/Effects/DashDodgeEffect.cpp)、[CombatHitLibrary.cpp](../Source/demo/GameplayAbilitySystem/Abilities/CombatHitLibrary.cpp)

### 护盾存在时伤害被全部挡掉，溢出没有扣血

早期按标签拦下整次伤害，无法表达护盾只吸收一部分。当前让伤害 GE 写入正数 Damage，PostGameplayEffectExecute 读取后清零，按命中前护盾扣除，余量再从生命扣减。

**验证**　生命 100、护盾 30，分别独立施加 20、30、50 点结算伤害。预期生命为 100、100、80，护盾为 10、0、0。每次先重置初值，并确认 Damage 没留到下一击。

### 护盾在本地变化，另一端数值不跟随

旧实现缺了 Shield 与 MaxShield 的生命周期复制注册。当前 GetLifetimeReplicatedProps 对两者均使用 `DOREPLIFETIME_CONDITION_NOTIFY` 和 `REPNOTIFY_Always`。属性声明、复制注册和 OnRep 通知三处都要查。

**验证**　让服务端改变上限、补盾、受击。先比较两端 ASC 的数值，再检查控件绑定。敌人头顶护盾使用 Screen 空间并勾选按所需大小绘制，避免显示成整块色片。

### 冲刺闪避和测试关无敌的范围容易混淆

冲刺由权威端施加 0.2 秒 `State.Dodging`，命中入口调用 isDodging 才能识别。另一路 `State.Invincible` 在 ASC 层拦截被判为伤害的规格。二者不能互相替代。

**建议**　分别用近战、投射物、范围伤害和已存在的持续效果做窗口内外测试。新增伤害路径要明确是否允许闪避，别只靠持续时长推断覆盖面。

### 死亡后没有击飞，或身体穿过地面

> 原笔记 ¶1405–1412 把两种现象分开。击飞依赖父类 HandleDeath，蓝图重写要保留父调用。[BasePlayerCharacter.cpp](../Source/demo/GameplayAbilitySystem/Character/BasePlayerCharacter.cpp) 第 14 行已包含下方头文件，提供骨骼网格组件的完整类型。漏引会影响编译，不能据此认定它造成了运行时穿地。

```cpp
#include "Components/SkeletalMeshComponent.h"
```

生命归零触发 `GA_Death`，施加 `GE_Death` 并授予 `State.Dead`。标签回调进入 HandleDeath。父类开启 Mesh 物理模拟和查询与物理碰撞，关闭胶囊碰撞，禁用移动，再施加向后、向上的冲量。

若身体穿地，先查 Mesh 对地面的阻挡响应和物理资产。若出生即瘫倒，检查蓝图默认值。现有代码跳过模板对象，缓存死亡前设置并在 EndPlay 恢复。原笔记未记录具体改错的碰撞项。

<a name="topic-08"></a>

## 08　HUD 与敌人状态栏

> 原笔记 ¶400–481、1242–1245、1489–1512、1588–1590、1753–1776。引擎 AbilitySystemComponent.cpp，GetActiveEffectsWithAllTags

### HUD 不出现，或技能能用却没有图标

玩家控制器走 Create Widget，Owning Player 传自身，随后 Add to Viewport。原来混用了通用对象构造。若只有个别图标缺失，先查 GA 类默认值 Should Show in Abilities Bar，这一项在笔记里出现两次。

图标有而冷却遮罩没有时，检查控件读取的技能实例是否存在。旧遮罩依赖每个 Actor 的实例。改进时可以直接根据 ASC 上的冷却效果刷新，减少对实例策略的依赖。

### 敌人状态栏空白，按四个断点逐层定位

1　刷新入口。原控件没有进入预期 Tick，另一条执行线断在 AddChildToHorizontalBox 前。修通后用 0.15 秒循环定时器刷新。不要推断所有 WidgetComponent 内的控件都无法 Tick。

2　数据来源。OwnerActor 开启实例可编辑与生成时公开，创建子控件时传敌人，确认能取到 ASC。玩家的 Owning Pawn 不能代替敌人。

3　执行路径。两组查询结果分别接入 ForEachLoop 的 Array。层数与剩余时长节点若带执行针脚，接进执行链，检查编译器的裁剪提示。

4　显示对象。三处 SetVisibility 目标显式指向 RootOverlay。子层仍是 Collapsed 时，仅显示外层不会让内容出现。

### 角色有标签，效果查询却始终为空

本机 UE 5.8 的 GetActiveEffectsWithAllTags 构造 MatchAllEffectTags 查询。查 GE 本身的资产标签时核对效果定义与数据资产；查角色身上的冻结、燃烧状态时读 ASC 拥有的标签。确认标签已注册。

**建议**　先拿一个已知有效的效果句柄验证数据，再从标签反查。多敌人场景可在效果增删时刷新列表，仅在有倒计时时启动计时器，控件销毁时解除订阅。

<a name="topic-09"></a>

## 09　充能倒计时与图标材质

> 原笔记 ¶481、1593、1763–1772、1901–1931。源码 GameplayAbilitySystem/Effects/ChargesGameplayEffectBase.h 和 .cpp

### 图标有了，数字和遮罩完全不刷新

TagCountChanged 只在标签数量改变时执行。把自定义刷新事件接到变化回调，同时在等待节点的 Then 路径立即刷新一次。创建时就处于冷却中的技能也应正确显示。

旧 CheckForCooldown 用定时器未激活作为显示条件，常驻计时器令该条件永假。另一处剩余时间为零就清计时器，导致只更新一轮。原修法让 0.1 秒刷新分支管理显隐。

**建议**　更省开销的做法是用效果变更事件启动计时器，归零后停止，下一次变更再启动。分别验证首次创建、第二轮冷却和重新打开技能栏。两处都用“可用数/上限”格式，避免刷新覆盖构造文本。

### 两种充能恢复规则混用，升级后又出现弃用警告

旧截图以计数器记录已用次数，耗尽后统一冷却。当前冲刺用生效中的充能 GE 层数记录已用次数。新增层不重置首层计时，到期移除一层并为剩余层重新计时。另一种策略每次使用重启计时，到期整组恢复。

两处 StackingType 弃用警告来自充能 GE 构造函数。移除直接赋值后，由蓝图子类配置按来源聚合和层数上限。普通技能沿用各自的冷却逻辑。

**验证**　错开时间连续使用两次，检查逐层恢复与末次使用后整组恢复的差异。核对 `GE_DashChargeCooldown` 的来源聚合和最大层数，并单测一个普通冷却技能。

### 圆环不画、压住图标或颜色发黑

原材质 Step 两端接反，改用内外半径两个饱和遮罩相乘。原布局将 Radius 从 0.45 改为 0.85，Thickness 设为 0.1。背景乘色由 0.08 恢复为白，MID 按数据资产写入 Icon 和 Color。尺寸变化后重新量环宽。

### 蓝图报 Runaway loop

一处把循环体末端接回 ForEachLoop 的 Exec，另一处从 SetRenderScale 回到上游 IsValid。去掉回边，循环结束走 Completed。不要靠提高迭代上限掩盖执行环。

<a name="topic-10"></a>

## 10　天赋树、输入焦点与地图

> 原笔记 ¶1676、1777–1896、1934–1949、1998、2046–2061。源码 [DemoMapWidget.cpp](../Source/demo/UI/DemoMapWidget.cpp)、[QuestSubsystem.cpp](../Source/demo/Quest/QuestSubsystem.cpp)

### 天赋点了没反应，点数用完后其他节点仍可点

`W_Talent` 从 GetOwningPlayer 取到的是控制器，天赋组件挂在角色上。改从 GetOwningPlayerPawn 查组件；若角色尚未就绪则推迟初始化。用完最后一点时同时通知点数和天赋列表变化。

**验证**　同分支绿火与蓝冰互斥，跨分支仍可选。检查组规则的 maxChoices 为整数，实际可选上限看规则实例。最后一点、重置和重新加点都应刷新所有受影响按钮。

### 按 T 能开，必须点一下鼠标才能再按 T 关闭

打开时在 Add to Viewport 之前设置 UI Only，目标尚未进入视口，键盘焦点没有落到控件。先创建并加入视口，再将焦点交给可聚焦的面板，最后显示鼠标。关闭时恢复游戏输入及焦点。

**建议**　增强输入负责打开时，仍要核对 UI Only 下的 OnKeyDown 路径。按住 T、快速连按、全程不碰鼠标各测一次，确认一次按下只切换一次。

### 任务面板打开后 WASD 也失效

先区分同键映射被消费、UI 接管键盘和控制器忽略移动。当前 ApplyInputMode 使用 GameAndUI，打开时的 SetIgnoreMoveInput(true) 已注释。单看 IMC 优先级无法解释全部移动失效。

**建议**　关闭时仍调用 SetIgnoreMoveInput(旧值)。这个接口可叠加，已有移动锁时可能多加一次。建议只释放本面板实际取得的锁。测试先眩晕、开关任务面板、解除眩晕后能否移动。

### 小地图空白、挡住天赋树，或随鼠标乱跑

旧 Canvas 宽度为 0，裁剪后整图消失。另一次全屏 Visible 层吞掉点击，拖动标记未复位。检查实际布局尺寸，容器用 SelfHitTestInvisible，仅让可交互区域响应。失焦或松键时释放拖动。

当前地图按约 30 Hz 定时刷新。检查缩放和拖动、切换面板后的小地图居中与鼠标穿透，旧笔记的 50 毫秒不是当前参数。

<a name="topic-11"></a>

## 11　敌人索敌、施法与滑步

> 原笔记 ¶1428–1478、1592–1597、1949。源码 AI/[EnemyTargetingComponent.cpp](../Source/demo/AI/EnemyTargetingComponent.cpp)、[StateTreeEnemyInvestigationTask.cpp](../Source/demo/AI/StateTreeEnemyInvestigationTask.cpp)、[DemoGameplayAbility.cpp](../Source/demo/GameplayAbilitySystem/Abilities/DemoGameplayAbility.cpp)

### 敌人看得到玩家却找不到攻击目标

原 GetAttackTarget 传入了控制器，技能需要场景中的 Pawn。StateTree 的 Enemy 输入也要公开并绑定上下文 Actor。范围攻击若以角色中心为目标会悬空，应根据技能要求取地面命中点。

多人情况下先过滤仍可见、存活且由玩家控制的 Pawn。当前目标仍可见时，候选需达到距离优势才切换。攻击锁定期间避免无故换人，失去视野只记录最后目击点。

**验证**　两个玩家交叉跑动，再让当前目标死亡或离开。观察目标是否频繁跳变，躲到墙后是否仍被实时跟踪。

### 敌人只打第一段，或反复选中护盾

敌人不会发出玩家的连按输入。旧方案按控制器类型决定是否自动续段。另一处误把 `GA_Shield` 放入初始授予列表，导致它进入错误候选。检查初始能力、武器能力、技能标签和 CanActivateAbility 的实际结果。

**建议**　代码审查发现 `HasPC()` 只判空 Pawn，接着直接对 `GetController()` 调用 IsA。未被控制或刚解除控制时仍有风险。可改用 PawnObject && PawnObject->`IsPlayerControlled()`，对无控制器另行决定是否允许续招。

### 追击或施法后滑步，搜索与回家却正常

路径跟随可能已有速度却没有玩家式加速度。AI 动画图应核对水平速度、实际 Velocity 和 ShouldMove。运行时切换 AnimInstanceClass 会重建实例，空类或缺少动画图也会造成定格。

回家任务会暂存并调整姿势刷新和转向设置，退出时恢复。这只能解释该分支的处理。剑和法杖后摇、追击独有滑步的最终修复证据不完整，不能仅凭回家正常就宣告解决。

**验证**　分别在追击、调查和返回时，记录动画类、速度、ShouldMove、槽权重和当前蒙太奇。再测两把武器后摇起步与离屏后回到镜头内。

<a name="topic-12"></a>

## 12　任务、物品与跨关卡恢复

> 原笔记 ¶1816–1829、2064–2591。源码 [DemoQuestManager.cpp](../Source/demo/Quest/DemoQuestManager.cpp)、[PlayerLevelComponentTalents.cpp](../Source/demo/GameplayAbilitySystem/Level/PlayerLevelComponentTalents.cpp)、[DemoUseItemAbility.cpp](../Source/demo/Items/DemoUseItemAbility.cpp)。另见 [SaveGame.md](./SaveGame.md)

### 还没正式接任务就推进，或其他关卡的击杀也计入

守卫介绍、可接取、进行中和已领奖由剧情标记选择。接取用 Finish Event，读完“祝你好运”后再发事件。任务系统独立检查来源、目标与条件；条件未满足时，事件型任务要重新触发。

接取地点 requiredMap 只在接取时检查。击杀地图 killMap 则参与目标匹配，限定目标把 TargetId 与地图包名组合。`quest_002` 应在起点接取，其他关击杀不计，关卡 1 击杀才推进。完成未领取与已领取要分别测试。

### 天赋升级只改了副本，换图又丢技能

蓝图拆出的结构体改完要写回原数组。效果类引用不能替代已施加效果的句柄。重置时按授予记录撤销相应技能和效果，保留初始能力。跨图保存天赋路径与等级，让新角色重建运行时记录。

**验证**　加点后切两次地图，检查点数、技能数量和属性增量。重置后重学一次，排除重复授予和永久加成残留。

### 药水没生效却先扣库存的风险

项目先复制槽位并尝试移除，再由技能把药水的治疗量传给 GE。仅当施加成功且生命增加时，才提交改动后的槽位。验证满血、死亡、库存不足与只差一点血四种情况。

### 读档后旧进度覆盖新进度

这是恢复顺序需要防范的风险。旧关退出仍会导出进度。新角色取得控制后接收目标快照，恢复等级、天赋、任务与库存，再按当前上限还原属性，请求装备并安全传送。旧笔记的会话保存已扩展为三个持久槽位。

**验证**　在测试槽保存、改变状态、跨图再读回。核对任务、护盾、天赋和库存。其他玩家在线时不测试强制读档。冷却、临时效果和地面掉落不在保存范围内。

<a name="topic-13"></a>

## 13　性能复盘一　群体追击的开销

> 本地采样 Saved/Profiling/CPU_AB_041132/Readme.md、Medians.csv（aligned20）。设计对照见 [Perf_L3_vs_L4.md](./Perf_L3_vs_L4.md)。此组采样早于闪电修复。

### 先排除敌人数量变化和帧率上限

敌人互伤会让后半程负载自然降低。当前关卡 3 和 4 对敌方不同个体之间的伤害与火冰状态做过滤，保留玩家对敌伤害。记录各轮存活数，别只核对开局生成数。

原先锁在 60 帧附近时不易判断差别。三轮 PIE 日志记录屏幕百分比 50、关闭垂直同步、`t.MaxFPS` 为 0。各关 20 敌人，取进场第 15 至 35 秒，每轮先算指标，再按关取中位数。

### 组合优化的实测结果

| 指标 | 关卡 4 | 关卡 3 | 变化 |
| --- | ---: | ---: | ---: |
| 平均帧耗时 | 17.960 | 17.243 | −4.0% |
| P95 帧耗时 | 20.900 | 19.912 | −4.7% |
| 角色移动 | 1.283 | 1.070 | −16.6% |
| StateTree | 0.481 | 0.424 | −12.0% |
| 路径跟随事件每帧 | 7.29 | 5.07 | −30.4% |

前四项单位为毫秒。变化以关卡 4 为分母。路径跟随事件数不能直接换算成寻路重算次数，嵌套计时也不能相加。

### 哪些结论可以复用

关卡 3 同时启用追击预算、决策错峰、RVO 和较宽移动容差。默认 14 个名额，延迟随机量应看实际退出过渡。长驻 Delay 任务的随机参数可能并不生效。

机位和实际渲染尺寸没有逐轮核实，不能给单个开关分配收益。另一个早期单轮测试的约 38% 来自不同组别。六轮末段都比开头慢，这才引出下一项持续交战排查。

<a name="topic-14"></a>

## 14　性能复盘二　闪电消失后组件仍在运行

> 资产 /Game/__AoeVFX/NS/NS_AOE_LightningHoop。配置见 [LightningLifecycle.md](./LightningLifecycle.md)，采样见 Saved/Profiling/LightningLifecycle/Lifecycle.csv。

### 为何只改音频没有解决问题

持续交战越久越慢。先单独生成一次闪电，排除敌人数量和施法频率。只调整 Audio 后，第 14 秒仍有五个发射器处于 Active，粒子数为 0，CurrentLoopDuration 为 65500。

关键区别是 Once 只限定循环次数。单轮时长若为 Infinite，第一轮本身就没有正常终点。不能仅凭画面变空或粒子归零认定系统已完成。

### 修复清单

系统层　在启用的 System State 中使用 Once，时长 5 秒，Inactive Response 设为 Complete。

发射器层　Mother、Sub、Back、Sub001、Sub002 的 Emitter State 统一使用 Once，Loop Duration Mode 从 Infinite 改成 Fixed，时长 5 秒。保留 Self 和 Complete，让已生成的粒子自然播完。

音频层　启用 Particle State，勾选寿命结束时杀死粒子。禁用 `NMS_infiniteDeactivate`，保留两个 Persistent Audio 模块。编译保存，重新导入第三方资源后复查，原资源目录受 Git 忽略。

### 如何复测

在空场生成一次，在第 3 秒和第 15 秒分别执行下方检查命令。要看活跃数和发射器状态，避免把池中可复用的空闲实例算成泄漏。

```text
fx.Niagara.Debug.SpawnComponent /Game/__AoeVFX/NS/NS_AOE_LightningHoop.NS_AOE_LightningHoop LocationFromPlayer=300 PreCullCheck=0
```

```text
fx.Niagara.DumpComponents filter=NS_AOE_LightningHoop
```

**验证**　修复后单发样本在第 11 秒仍活跃，第 13 秒起归零。5 秒描述发射器循环时长，不是整个地面效果必须消失的时间。

<a name="topic-15"></a>

## 15　性能复盘三　停火后如何判断回收

> 本地数据 Saved/Profiling/LightningLifecycle/Lifecycle.csv，Combat 组。图取自项目展示材料，按下方原始计数复核。

### 将活跃数与关联数分开记录

20 名敌人持续交战约 120 秒，随后停止 AI 施法。采样间隔为 2 秒。第 121 秒到第 133 秒，活跃数从 26 降至 0；关联总数保持 30。直到第 141 秒，活跃数仍为 0。

![持续交战并停止施法后，活跃闪电组件从 26 降至 0，关联组件仍为 30](images/LightningLifecycle.png)

| 采样秒数 | 121 | 125 | 129 | 133 | 141 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 活跃组件 | 26 | 14 | 8 | 0 | 0 |
| 关联组件 | 30 | 30 | 30 | 30 | 30 |

第 131 秒还有 2 个活跃组件，第 133 秒首次采到 0。约 12 秒指两次采样之间的间隔，不能当作精确销毁时刻。

### 结果能说明什么

在这次独立运行测试中，停火后活跃组件确实回到了基线。池化对象仍可保留。不能据此断言内存全部释放、长期降帧只由闪电造成，或将上一页的 AI 收益记在本次修复名下。

**建议**　复查时固定敌人数、施法频率和采样窗口，分别记录停火后的组件数与帧耗时。若活跃数已归零而帧耗时仍在升高，继续查其他技能、计时器和游戏线程事件。

<a name="topic-16"></a>

## 附录　原笔记红字索引与待核事项

共 22 个含红字的段落。下表按原始顺序列出。相同故障合并处理，保留重复出现的位置。

| 原笔记段落 | 原始线索 | 专题 |
| --- | --- | --- |
| 377 | 按 Shift 后才启动耐力恢复 | [01](#topic-01) |
| 400、481 | 控件创建方式与标签变化事件连线 | [08](#topic-08)、[09](#topic-09) |
| 614 | 武器展示网格碰撞影响移动 | [03](#topic-03) |
| 731 | 客户端冷却与技能结束顺序 | [01](#topic-01) |
| 758、781 | 角色类型、赋值分支与自定义 ASC | [02](#topic-02) |
| 1063 | 投射物忽略发起者的条件漏接 | [05](#topic-05) |
| 1171、1173 | 上半身插槽与攻击时无法移动 | [04](#topic-04) |
| 1177、1181 | 法杖停在腰间或随动作偏移 | [04](#topic-04) |
| 1242、1512 | 技能栏可见性开关，两次记录 | [08](#topic-08) |
| 1245、1248 | 实例依赖和冷却提交时机 | [08](#topic-08)、[01](#topic-01) |
| 1408、1412 | 骨骼网格头文件与角色落地异常 | [07](#topic-07) |
| 1476 | 敌人应获取角色而非控制器 | [11](#topic-11) |
| 1588、1590 | OwnerActor 传参、护盾空间与大小 | [08](#topic-08)、[07](#topic-07) |
| 1597 | 初始授予的护盾干扰敌人选技 | [11](#topic-11) |

### 下次重现时应补的证据

¶1248 暂按充能技能归类，当前冲刺以专题 01 和 09 为准。¶1412 提到角色蓝图的碰撞被改动，缺少当时的具体预设。¶1925 前后均写成“0/1”，仅保留可核对的格式覆盖原因。

构建前退出编辑器，反射声明变动后重新加载模块。蓝图修改需编译保存。多人问题应在主机与客户端分别记录时间、网络角色、技能句柄和目标，避免把单机结果当作联机验证。

> 资料范围　个人笔记 demo.docx、项目协作记录、仓库 AGENTS.md、Docs、Source/demo 及本地 Saved/Profiling。未对无法核实的操作作人员归因。
