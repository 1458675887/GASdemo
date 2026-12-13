# 参考工程梳理：MultiplayerCourseBlasterGame 的联网实现

路径：`extracontent/网络/MultiplayerCourseBlasterGame-main`（Blaster，课程工程，UE 5.7）
行号均指该工程内文件。

---

## 0. 一句话概括

**服务器权威（server-authoritative）+ 客户端预测 + 服务端回滚（SSR）+ Steam 会话联机**。
它不是"专用服务器工程"，而是**listen server（房主当服务器）**架构；但代码里几乎没有"客户端自己判定结果"的地方，所以整体可直接用作 DS 的起点。

---

## 1. 联机形态与基建

| 项 | 现状 |
|---|---|
| 启动形态 | listen server：`ServerTravel("/Game/Maps/XXX?listen")`（`LobbyGameMode.cpp:30/34/38`） |
| 会话服务 | Steam（`DefaultEngine.ini:35 DefaultPlatformService=Steam`，AppId 480 测试号，`bInitServerOnClient=true`） |
| NetDriver | `SteamNetDriver`，回退 `IpNetDriver`（`DefaultEngine.ini:32`） |
| Tick 率 | 仅 `[/Script/OnlineSubsystemUtils.IpNetDriver] NetServerMaxTickRate=120`（`:46`）；Steam 段没写，实际值建议用 `net.NetServerMaxTickRate` 实测 |
| 包模拟 | `[PacketSimulationSettings] PktLag = 0`（`:107`）——课程用它配合 SSR 调试 |
| 自定义 trace 通道 | `SkeletalMesh`、`HitBox`（`DefaultEngine.ini:86-87`），SSR 命中盒用 `HitBox` 通道 |
| 打包地图 | Lobby / GameStartupMap / TransitionMap / BlasterMap / Teams / CaptureTheFlag（`DefaultGame.ini` MapsToCook） |
| **DS 支持** | **没有独立 Server Target**：`Blaster.Target.cs` 只有 `TargetType.Game`，`BlasterEditor.Target.cs` 是 Editor，全工程 **0 处** `IsDedicatedServer()` / `GetNetMode()` / `UE_SERVER` / `WITH_SERVER_CODE`；两个 Target 都还是 `BuildSettingsVersion.V2`、没写 `IncludeOrderVersion` |
| GameMode 指定 | ini 里**没有** `GlobalDefaultGameMode`：各地图的 WorldSettings 决定（Lobby→LobbyGameMode、BlasterMap→BlasterGameMode、Teams→TeamsGameMode、CaptureTheFlag→CaptureTheFlagGameMode） |
| GameInstance | **没有**自定义 `GameInstanceClass`（用默认 `UGameInstance`）——这正是 GameInstanceSubsystem 能在切图时保住会话句柄的前提 |
| `ServerTravel` 参数 | 只拼 `?listen`；**全仓没有** `?game=` / `?MAXPLAYERS=`，人数与 GameMode 都不靠 URL 传 |

结论：想跑 DS 可以用打包后的 Game target 加 `-server -log`（引擎允许），但工程本身没做 DS 适配——没有 server-only 启动脚本、没有 DS 专用地图列表、没有"无渲染/无玩家表现"的分支判断。这是课程工程的取舍，不是 bug。

---

## 2. 三类复制手段的实际用法

### 2.1 属性复制（`DOREPLIFETIME`）

| 类 | 属性 | 复制条件 | OnRep 作用 |
|---|---|---|---|
| `ABlasterCharacter` | `OverlappingWeapon` | `COND_OwnerOnly`（`BlasterCharacter.cpp:168`） | 只有自己能捡枪，别人不需要知道 |
| | `Health` / `Shield` | 全量（`:169-170`） | `OnRep_Health` → 刷新 HUD + 掉血播受击蒙太奇（`:937-953`） |
| | `bDisableGameplay` | 全量（`:171`） | 死亡后禁用输入 |
| `UCombatComponent` | `EquippedWeapon` / `SecondaryWeapon` | 全量（`CombatComponent.cpp:33-34`） | 换枪动画/挂点 |
| | `bAiming` | 全量（`:35`） | `OnRep_Aiming` 同步瞄准姿态 |
| | `CarriedAmmo` | **`COND_OwnerOnly`**（`:36`） | 备弹只有自己看 |
| | `CombatState` / `Grenades` / `bHoldingTheFlag` | 全量（`:37-39`） | 状态机（换弹/扔雷/换枪）需所有人一致 |
| `AWeapon` | `WeaponState` | 全量（`Weapon.cpp:77`） | `OnRep_WeaponState` → `OnWeaponStateSet()` 驱动拾取/装备/丢弃的表现（`:204`） |
| | `bUseServerSideRewind` | **`COND_OwnerOnly`**（`:78`） | 只有枪主关心是否发 SSR 请求 |
| `AProjectile` | `bReplicates=true`（`Projectile.cpp:18`）+ `ProjectileMovementComponent->SetIsReplicated(true)`（`ProjectileBullet.cpp:15`、`ProjectileGrenade.cpp:17`、`ProjectileRocket.cpp:22`） | — | 弹体靠移动组件复制，不需要自定义 RPC |
| `APickup` / `APickupSpawnPoint` | `bReplicates=true`（`Pickup.cpp:15`、`PickupSpawnPoint.cpp:10`、`HealthPickup.cpp:10`） | — | 拾取物存在性同步 |
| `ABlasterGameState` | `TopScoringPlayers`、`RedTeamScore`、`BlueTeamScore`（`BlasterGameState.cpp:13-15`） | 全量 | 记分板/队伍分数 |
| `ABlasterPlayerState` | `Defeats`、`Team`（`BlasterPlayerState.cpp:13-14`） | 全量 | 击杀数、队伍色；父类 `Score` 用 `OnRep_Score` |
| `ABlasterPlayerController` | `MatchState`、`bShowTeamScores`（`BlasterPlayerController.cpp:71-72`） | 全量 | `OnRep_MatchState` 是"客户端处理比赛阶段"的唯一入口（中途加入的关键） |

**规律**：会影响别人的放全量复制；只跟"我"有关的（备弹、可拾取武器、是否用 SSR）走 `COND_OwnerOnly`——省带宽 + 信息最小化。

### 2.2 RPC 清单

**Server（客户端 → 服务器，全部 Reliable）**

| RPC | 用途 | 备注 |
|---|---|---|
| `ServerFire(TraceHitTarget, FireDelay)` | 开火 | `WithValidation`（`CombatComponent.h:73`），`FireDelay` 用于校验射速 |
| `ServerShotgunFire(TraceHitTargets, FireDelay)` | 霰弹开火 | `WithValidation`（`:79`） |
| `ServerReload()` / `ServerSetAiming(bool)` | 换弹 / 瞄准姿态 | `:89` / `:57` |
| `ServerThrowGrenade()` / `ServerLaunchGrenade(Target)` | 扔雷两段（起手 / 出手） | `:97` / `:48`，目标点用 `FVector_NetQuantize` |
| `ServerEquipButtonPressed()` | 拾取/换枪 | `BlasterCharacter.h:191`、`:708` |
| `ServerLeaveGame()` | 主动退出 | `BlasterCharacter.h:60` |
| `ServerScoreRequest(...)` / `ProjectileServerScoreRequest(...)` / `ShotgunServerScoreRequest(...)` | SSR 命中确认 | `LagCompensationComponent.h:103/111/119` |
| `ServerRequestServerTime(T)` | 时间同步 | `BlasterPlayerController.h:57` |
| `ServerCheckMatchState()` | 中途加入补状态 | `:72` |
| `ServerReportPingStatus(bool)` | 高 ping 上报 | `:156` |

**Client（服务器 → 单个客户端）**

| RPC | 用途 |
|---|---|
| `ClientReportServerTime(T,T)` | 回传服务器时间（`:61`） |
| `ClientJoinMidgame(State, Warmup, Match, Cooldown, StartTime)` | 中途加入时一次性补齐比赛状态（`:75`） |
| `ClientElimAnnouncement(Attacker, Victim)` | 击杀播报（`:84`） |
| `ClientUpdateAmmo(ServerAmmo)` / `ClientAddAmmo(AmmoToAdd)` | 弹药校正（`Weapon.h:177/180`） |

**NetMulticast（服务器 → 所有客户端，表现层）**

| RPC | 用途 |
|---|---|
| `MulticastFire(TraceHitTarget)` / `MulticastShotgunFire(TraceHitTargets)` | 让别人看到枪口特效/弹道（`CombatComponent.h:76/82`） |
| `MulticastElim(bPlayerLeftGame)` | 死亡表现：溶解、禁用移动、播动画（`BlasterCharacter.cpp:187`） |
| `MulticastGainedTheLead()` / `MulticastLostTheLead()` | 反超提示（`BlasterCharacter.cpp:65/68`） |
| `MulticastSpeedBuff(...)` / `MulticastJumpBuff(...)` | 加速/跳跃 Buff（`BuffComponent.h:57/67`） |

**分工原则**：`Server` 只传"意图 + 少量参数"，`Multicast` 只传"表现"，`Client` 传"该客户端专有的数据"。

### 2.3 移动复制

- `ACharacter` 的 `CharacterMovement` 自带复制，工程只调频率：`NetUpdateFrequency = 66`、`MinNetUpdateFrequency = 33`（`BlasterCharacter.cpp:67-68`）。
- 远程玩家"原地转身"的动画：`OnRep_ReplicatedMovement()` 里调 `SimProxiesTurn()`（`:174-179`），且 `RotateInPlace()` 给模拟代理加了 **0.25s 手动节流**（`:459-463` 反复调 `OnRep_ReplicatedMovement`），因为移动复制是稀疏的，靠它插值出转向。
- 权威/模拟代理的区分写法：`GetLocalRole() > ENetRole::ROLE_SimulatedProxy && IsLocallyControlled()`（`:453`）。
- 模拟代理的 `AO_Pitch` 需要单独算（`:808`），因为瞄准俯仰不在移动复制里。

---

## 3. 开火 → 命中 的完整权威流程（最值得抄的部分）

### 3.1 不开 SSR（本地服务器/低延迟）

```
客户端输入 FireButtonPressed (CombatComponent.cpp:FireButtonPressed)
  ├─ 本地立刻: PlayFireMontage / 后坐力 / 准星扩散 / SpendRound（预测扣弹）
  ├─ ServerFire(TraceHitTarget, FireDelay)   ← 服务器复算
  └─ MulticastFire(TraceHitTarget)           ← 他人的特效/弹道
服务器 Fire → 条件 "HasAuthority() && !bUseServerSideRewind" 直接 ApplyDamage (HitScanWeapon.cpp:34-46)
```

### 3.2 开 SSR（高延迟补偿）

```
客户端本地 trace 得到 HitTarget
  → 判定命中后调用 ServerScoreRequest(HitCharacter, Start, HitTarget,
        GetServerTime() - SingleTripTime)        ← "我开火那一刻"的服务器时间
服务器 LagCompensation::ServerScoreRequest_Implementation (LagCompensationComponent.cpp:424)
  → 把目标的 17 个 hitbox 回滚到 HitTime 那一帧（GetFrameToCheck 取帧 + InterpBetweenFrames 插值）
  → 用回滚后的碰撞盒重做 trace（ConfirmHit）
  → 确认命中才 ApplyDamage（:432）
  → 伤害复制回客户端（Health → OnRep_Health → 播受击）
```

关键实现点：

- **帧历史**：`TickComponent` 每帧在服务器调用 `SaveFramePackage()`（`:488-515`），用 `TDoubleLinkedList<FFramePackage>` 存，超过 `MaxRecordTime = 4s` 从尾部淘汰（`LagCompensationComponent.h:179`）。一帧记录 17 个 `FBoxInformation`（位置/旋转/尺寸）。
- **回滚的方式**：真正移动 hitbox 组件（`MoveBoxes`）、并把角色 Mesh 碰撞临时关掉，重做完 trace 再 `ResetHitBoxes` 复原（`:275-326`）——所以它必须跑在服务器，且是"临时改世界状态"。
- **`HitTime` 的算法**：`GetServerTime() - SingleTripTime`，其中 `SingleTripTime = 0.5 * RoundTripTime`（`BlasterPlayerController.cpp:562`），即"包从客户端发出时的服务器时间"。
- **命中判定参数防作弊**：`FVector_NetQuantize`（0.1cm 精度）/ `FVector_NetQuantize100`（弹道初速度）而不是 `FVector`，省带宽且限制精度。
- **弹体矩阵**（`ProjectileWeapon.cpp:27-69`）是最典型的"谁生成什么"判断：

| 运行位置 | 生成物 |
|---|---|
| 服务器 + 本机控制（房主） | 复制弹体，`bUseServerSideRewind=false`（自己就是服务器，不需要回滚） |
| 服务器 + 非本机控制 | 非复制弹体（`ServerSideRewindProjectileClass`），`bUseServerSideRewind=true` ← 服务器替远端客户端"预演" |
| 客户端 + 本机控制 | 非复制弹体，`bUseServerSideRewind=true`，手动填 `TraceStart`/`InitialVelocity` 供服务器回滚用 |
| 客户端 + 非本机控制 | 非复制弹体，`bUseServerSideRewind=false`（纯表现） |
| 不开 SSR | 只有服务器生成复制弹体，客户端什么都不生成 |

### 3.3 高 ping 自动降级

链路是"客户端上报 → 服务器判定 → 复制回客户端"：

```
客户端 CheckPing（仅 !HasAuthority 分支，PC.cpp:158-166）
  → ServerReportPingStatus(bHighPing)                     ← Server RPC
  → 服务器 HighPingDelegate.Broadcast(bHighPing)          (PC.cpp:215-218)
  → 武器在 HasAuthority() 下绑定过该委托（Weapon.cpp:228）→ bUseServerSideRewind = !bHighPing
  → 该属性 COND_OwnerOnly 复制回枪主
  → 客户端此后不再发 ServerScoreRequest，退回"服务器直接判定"
```

好处：高 ping 玩家不会因为 4s 回滚窗口里的误差拿到大量误命中；代价是这类玩家要接受"打偏就是打偏"。

### 3.4 哪些东西"故意不复制"

- 弹壳 `ACasing` 不开复制（`Casing.cpp:9-20`），枪口火焰/音效/曳光在 `AWeapon::Fire`、`AHitScanWeapon::Fire` 里各端自己 spawn（`Weapon.cpp:306-323`、`HitScanWeapon.cpp:62-95`）。纯本地表现，复制反而浪费。
- `AProjectile` 的 `bUseServerSideRewind`、`TraceStart`、`InitialVelocity` 是**裸成员不是 UPROPERTY**（`Projectile.h:23-25`），靠"只在生成它的那台机器上使用"这个隐式契约——一旦复制就会变成越权判定。
- **火箭是个反直觉的例外**：`APawn`/`AProjectile` 基类在 `HasAuthority()` 下绑 `OnComponentHit`（`Projectile.cpp:46-49`），而 `AProjectileRocket` 反过来**只在客户端绑**（`ProjectileRocket.cpp:29-32`），并且 `URocketMovementComponent::HandleImpact` 是空实现、`HandleBlockingHit` 直接返回 `AdvanceNextSubstep`（`RocketMovementComponent.cpp:6-15`）。目的：让火箭撞到墙/人时**不减速、不爆炸**（避免在空中被卡住），只由 Box 的 `Hit` 事件触发爆炸。照抄手雷/子弹的绑定方式，火箭会卡在半路。

---

## 4. 客户端预测 + 服务器校正的三个实例

### 4.1 弹药（★ 最经典）

`AWeapon::SpendRound()`（`Weapon.cpp:117-138`）：

- **服务器**：扣弹后 `ClientUpdateAmmo(Ammo)` 把权威值发回。
- **客户端**：先本地扣 1 发（保持手感），同时 `++Sequence` 记录"我预测了几发"。
- 收到 `ClientUpdateAmmo(ServerAmmo)` 时：`Ammo = ServerAmmo; --Sequence; Ammo -= Sequence;`——**用未决请求数补偿**，避免"服务器值覆盖掉我本地已经打出的那几发"。

这就是"预测 + 权威覆盖 + 未决请求重放"的最小实现。

### 4.2 换枪/换弹动画

客户端 `EquipButtonPressed` 里先本地播 `SwapMontage` 并把 `CombatState = ECS_SwappingWeapons`（`BlasterCharacter.cpp:694-704`），服务器随后 `ServerEquipButtonPressed` 真正换枪；`CombatState` 复制回来后所有人的动画对齐。

### 4.3 受击反馈

服务器 `ApplyDamage` → `Health` 复制 → `OnRep_Health(LastHealth)`：**只有 `Health < LastHealth` 才播受击蒙太奇**（`BlasterCharacter.cpp:940-943`）。用 OnRep 的 `Last*` 参数做"变化方向判断"，避免回血也播受击。

---

## 5. 联机流程（Steam 会话 → 大厅 → 比赛）

```
主菜单 (Menu.cpp)
 ├ 创建: MultiplayerSessionsSubsystem->CreateSession(MaxPublicConnections, MatchType)  (:161)
 │   → 写入 SessionSettings: NumPublicConnections / bShouldAdvertise / MatchType（Custom）
 │   → ServerTravel(PathToLobby)            ← ":listen"，把大厅开成地图 (:87)
 ├ 查找: FindSessions → 按 MatchType 过滤（:115-116）
 └ 加入: JoinSession → OnJoinSessionComplete 里取解析后的连接串
      → PlayerController->ClientTravel(Address, TRAVEL_Absolute)   (:142)

LobbyGameMode::PostLogin (LobbyGameMode.cpp:8)
 └ 玩家数 == Subsystem->DesiredNumPublicConnections  → bUseSeamlessTravel = true
    → ServerTravel("/Game/Maps/BlasterMap|Teams|CaptureTheFlag?listen")   (:25-39)
```

要点：

- **人数上限靠会话**：`NumPublicConnections` 决定 Steam 侧能否再加入；工程里 **没有** `PostLogin` 踢人代码（`BlasterGameMode` 不重写 PostLogin）。`DefaultGame.ini` 的 `[/Script/Engine.GameSession] MaxPlayers=100` 是引擎默认会话上限，不是他们的房间人数。
- **人满开局**用 `DesiredNumPublicConnections` 比对 `PlayerArray.Num()`，简单粗暴但够用。
- 会话子系统是 `UGameInstanceSubsystem`（`MultiplayerSessionsSubsystem.h:24`），把 `IOnlineSession` 的 5 个委托（Create/Find/Join/Destroy/Start）封装成自己的 5 个委托给 UI 绑；`bCreateSessionOnDestroy` + `LastNumPublicConnections/LastMatchType` 解决"改设置必须销毁旧会话再建新的"这个时序问题（`.cpp:173`）。
- 队伍分配只在服务器：`ATeamsGameMode::PostLogin` 按人数平衡塞进 Red/Blue（`TeamsGameMode.cpp:15-37`），`Logout` 时移除（`:39-55`），`HandleMatchHasStarted` 再给漏网的 `ET_NoTeam` 兜底（`:57-82`）。
- 会话设置项（`MultiplayerSessionsSubsystem.cpp:44-53`）：`NumPublicConnections`、`bShouldAdvertise`、`bUsesPresence`、`bUseLobbiesIfAvailable`、`bAllowJoinInProgress`、`BuildUniqueId=1`、自定义键 `MatchType`（Join 侧据此筛房间），`bIsLANMatch` 靠"子系统名 == NULL"判定。
- **队伍出生点不是 `ChoosePlayerStart`**：`ATeamPlayerStart` 只多一个 `ETeam Team` 字段（`TeamPlayerStart.h:19`）。流程是"先按默认出生点生成 Pawn → `PollInit` 拿到 PlayerState 后 `OnPlayerStateInitialized` → `SetSpawnPoint` 在 `HasAuthority() && Team != ET_NoTeam` 时按队伍挑 start 并 `SetActorLocationAndRotation` 传送"（`BlasterCharacter.cpp:313-345`、`998-1006`）。因为依赖 PlayerState 复制，出生瞬间可能站错位置一帧。
- **离场链路**：`ServerLeaveGame`（Server RPC）→ `GameMode->PlayerLeftGame` → 从 `TopScoringPlayers` 摘除 + `Elim(true)` → `MulticastElim(true)` → 各端置 `bLeftGame` 并起 3s 计时器 → **只有本机控制的那个**在 `ElimTimerFinished` 里广播 `OnLeftGame` → Widget 里 `DestroySession()` → 回调里分两路：有 `AuthGameMode`（= 主机）走 `ReturnToMainMenuHost()`，纯客户端走 `ClientReturnToMainMenuWithTextReason()`（`ReturnToMainMenu.cpp:54-79`、`131-139`）。会话句柄在本地 OSS，所以 `DestroySession` 必须在客户端自己调，不能发包给服务器。
- 掉线/崩溃没有专门处理：无重连、无超时清理，`Logout` 只清队伍数组，`TopScoringPlayers` 会残留到下一局。

---

## 6. 时间同步与中途加入

- **时钟同步**：客户端 `ReceivedPlayer()` 立刻发 `ServerRequestServerTime(客户端当前时间)`；服务器回 `ClientReportServerTime(请求时间, 收到时的服务器时间)`；客户端算 `ClientServerDelta = (服务器收到时间 + SingleTripTime) - 本地时间`，之后 `GetServerTime()` = 本地时间 + Delta（`BlasterPlayerController.cpp:562-570`）。每 `TimeSyncFrequency=5s` 重同步一次。
- **`MatchState` 复制 + OnRep**：`MatchState` 变化时客户端才知道"热身/比赛/结算"，HUD 倒计时全靠它。
- **中途加入补状态**：新客户端发现 `MatchState` 为空时发 `ServerCheckMatchState()`，服务器用 `ClientJoinMidgame(...)` 把各阶段时长一次性发给它（`BlasterPlayerController.h:72-76`），否则加入者永远停在初始状态。

---

## 7. 这份代码里的"权威性判定"惯用法

| 写法 | 语义 | 例子 |
|---|---|---|
| `HasAuthority()` | 只有服务器执行 | `OnTakeAnyDamage.AddDynamic`（`BlasterCharacter.cpp:417`）、`SetSpawnPoint`（`:323`）、`SpawDefaultWeapon` 只在有 GameMode 时跑 |
| `!HasAuthority() && IsLocallyControlled()` | 客户端预测段 | 换枪蒙太奇（`BlasterCharacter.cpp:695`）、SSR 请求（`HitScanWeapon.cpp:47-60`） |
| `IsLocallyControlled() && !HasAuthority() → return` | 阻止客户端执行"服务器专有逻辑" | `CombatComponent.cpp:205/226` |
| `IsLocallyControlled()` 单独用 | 只影响本机表现（HUD、狙击镜、武器可见性 `bOwnerNoSee`） | `BlasterCharacter.cpp:1053`、`CombatComponent.cpp:840-844` |
| `GetLocalRole() > ROLE_SimulatedProxy` | 区分自主代理/模拟代理 | `BlasterCharacter.cpp:453` |
| Multicast 只在服务器调用 | 表现同步，不需要回传 | `Elim()` → `MulticastElim()`（`:181-185`） |

---

## 8. 踩坑清单（读这份代码能直接避开的）

1. **`Elim()` 必须在服务器调用**：它由服务器的 `ReceiveDamage` 触发；客户端只该响应 `MulticastElim`。
2. **复制顺序**：武器的 `OnRep_Owner()`（`Weapon.cpp:159-175`）专门处理"Owner 比武器晚到/被清空"的情况，并重建 `BlasterOwnerCharacter/Controller` 缓存；写类似逻辑时必须处理 `Owner == nullptr`。
3. **`COND_OwnerOnly` 属性**（备弹、`bUseServerSideRewind`、`OverlappingWeapon`）在别的客户端永远是默认值，别在非 owner 上读它做判断。
4. **高 ping 关闭 SSR 是"服务器改 + 复制给 owner"**，不是客户端自己改（客户端改复制属性会被下一次复制覆盖）。
5. **SSR 会临时移动 hitbox 组件**，所以必须保证 `ResetHitBoxes`/`EnableCharacterMeshCollision` 一定被执行（早期 return 前先复原）。
6. **模拟代理的转向/瞄准要单独插值**，`CharacterMovement` 只复制位置和 Yaw 速率，不复制"原地转身"的意图。
7. **`ServerFire` 的 `FireDelay` 参数**是射速校验用的，别删；`WithValidation` 只有 Server RPC 才能加。
8. **`bUseSeamlessTravel = true` 要在 ServerTravel 之前设**（`LobbyGameMode.cpp:25-30`），否则会走非无缝切换，玩家的 PlayerState/连接会重建。

---

## 9. 如果要搬到自己的项目，最小可用清单

1. `DefaultEngine.ini`：`DefaultPlatformService=Steam` + `SteamNetDriver`（或先只用 `IpNetDriver` 跑 LAN）+ `NetServerMaxTickRate`。
2. 一个 `UGameInstanceSubsystem` 包 `IOnlineSession`：Create/Find/Join/Destroy + 自己的委托。
3. `GameMode` 重写 `PostLogin`（人数/队伍）+ `Logout`；大厅人满 `ServerTravel("...?listen")`。
4. 玩家 pawn：`NetUpdateFrequency`、关键属性 `Replicated`、受击/死亡走 `Multicast`。
5. 战斗：`ServerFire(FVector_NetQuantize)` + `MulticastFire` 分离；弹药做 `Sequence` 式校正。
6. 需要延迟补偿时再加 `ULagCompensationComponent`（帧历史 4s + 回滚 hitbox + `ServerScoreRequest`）。
7. 时钟同步（`ServerRequestServerTime`/`ClientReportServerTime`）——SSR、倒计时、击杀判定都要用。

---

## 10. 这份工程的风险 / 可改进点（照抄前先看）

| # | 问题 | 依据 | 影响 |
|---|---|---|---|
| 1 | 三个 `ServerScoreRequest` **没有 `WithValidation`**，也不校验 `HitTime` 是否落在 4s 窗口内 | `LagCompensationComponent.h:103-125` | 客户端可伪造任意 `HitTime`/位置刷命中，这是课程版的信任边界 |
| 2 | 大厅开赛用 `NumberOfPlayers == DesiredNumPublicConnections` | `LobbyGameMode.cpp:20` | 有人进大厅后又退出 → 永远不开赛；`>=` 更稳 |
| 3 | `LobbyGameMode` 里 `check(Subsystem)` | `LobbyGameMode.cpp:18` | 子系统为 null 直接断言崩溃 |
| 4 | `UMenu::MenuTearDown` **不解绑**子系统委托（`UReturnToMainMenu` 解了） | `Menu.cpp:174-188` vs `ReturnToMainMenu.cpp:99-102` | 子系统寿命 > Widget，切图后留下悬挂的 UObject 委托 |
| 5 | `*LocalPlayer->GetPreferredUniqueNetId()` 未判空、`LastSessionSearch` 在回调里未判空 | `MultiplayerSessionsSubsystem.cpp:55/79/98/145` | 编辑器/PIE 里偶发崩溃 |
| 6 | `GameState::RedTeamScores/BlueTeamScores` 用 `GetFirstPlayerController()` 去推 HUD | `BlasterGameState.cpp:37-55` | 专用服务器上没有本地 PC，这段空转（有判空不崩）；真正生效的是 `OnRep_*` |
| 7 | `RedTeam`/`BlueTeam` 数组**不复制** | `BlasterGameState.h:30-31` | 客户端只能看分数，看不到队伍名单 |
| 8 | `CombatState` / `Grenades` / `bHoldingTheFlag` 全广播，但实际只有 owner 的 HUD 用得上 | `CombatComponent.cpp:37-39` | 可收紧成 `COND_OwnerOnly` 省带宽（`CombatState` 例外，模拟代理要播换弹蒙太奇） |
| 9 | 弹药两套语义混用：预测 + `ClientUpdateAmmo` 差量 与 `CombatState` 整体复制并存 | `Weapon.cpp:117-138`、`CombatComponent.cpp:564-592` | 最容易出竞态的地方（换弹与开火同时发生） |
| 10 | `BuildSettingsVersion.V2`，未写 `IncludeOrderVersion` | `Blaster.Target.cs:10` | 引擎已到 V5 时代，出 DS/升级引擎时需要先升 |

---

## 11. 与当前项目（demo）对照时的注意点

| 差异 | Blaster | demo |
|---|---|---|
| 联机形态 | Steam 会话 + listen server | 单机（无 NetDriver 配置、`HasAuthority()` 永远真） |
| 游戏逻辑权威 | 全部 C++ 类，逻辑在服务器 | GAS（`GameplayAbility` 默认在服务器执行、`NetExecutionPolicy` 决定客户端预测）+ StateTree AI |
| 复制对象 | 手写 `DOREPLIFETIME` | GAS 属性走 `GAMEPLAYATTRIBUTE_REPNOTIFY`；`UBasicAttributeSet` 已具备复制基础 |
| 延迟补偿 | 自制 4s hitbox 帧历史 | 无；GAS 的 `GameplayEffect`/`TargetActor` 是另一套命中管线 |
| DS | 无 Server Target、无 `IsDedicatedServer` 分支 | 同样没有，但 demo 依赖 `QuestSubsystem`（GameInstance）、AI StateTree 这些在 DS 上要额外验证的部分 |

