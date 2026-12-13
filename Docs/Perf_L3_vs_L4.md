# L_Level3 与 L_Level4 性能对照

## StateTree 与避让实测设置

读取 Unreal Editor 中的原资产及副本。L3、原版敌人蓝图和原版 StateTree 的文件哈希在制作前后相同。

| 项目 | L3 原资产实测 | L4 对照资产实测 |
|---|---|---|
| 交战预算 | 默认 14，B 组临时关闭 | `unlimitedMaps` 自动授权所有注册敌人 |
| RVO / 避让半径 / 权重（蓝图默认值） | 开 / 400 cm / 0 | 关 / 400 cm / 0 |
| StateTree Schema 的 Context Actor Class | BP_Enemy_Base | BP_Enemy_Base_NoOpt |
| Approach → Move To 的 Destination Move Tolerance | 80 cm | 35 cm |
| FallbackApproach → Move To 的 Destination Move Tolerance | 80 cm | 35 cm |
| Idle → Combat 的 Delay Transition / 基础延迟 / 随机偏差 | 开 / 0.00 s / 0.35 s | 关 / 0.00 s / 0.00 s |
| RetryMelee / RetryRanged 的 Delay Task | Random Deviation 0.25 s，Run Forever 开 | Random Deviation 0.00 s，Run Forever 开 |
| 两条 Retry 共三个退出过渡 | 基础等待 0.70 s，随机偏差 0.25 s | 基础等待 0.70 s，随机偏差 0.00 s |
| DecideRange → Melee / Ranged 的 Delay Transition、随机偏差 | 关，0.00 s | 关，0.00 s |

NoOpt StateTree 的 Context Actor Class 指向新蓝图，两个类分别满足各自的 StateTree Schema。

Retry 的 Delay Task 在 `Run Forever` 时不使用 Random Deviation，实际的随机等待来自三个退出过渡。L4 对照同时清除了这三个过渡的随机偏差，保留基础等待。

`/Game/GameplayAbilitySystem/Character/BP_Enemy_Base_NoOpt` 和 `/Game/GameplayAbilitySystem/StateTree/ST_Enemy_NoOpt` 仅供本对照使用。以后维护原版 AI 时，在仍需保留对照的情况下把相同的玩法变更同步到副本。

## 地图与变换

`/Game/Maps/L_Level4` 从 `/Game/Maps/L_Level3` 复制。核对了 6000 × 6000 cm 地面、12 段墙、灯光、导航范围、出生点和回程点的变换，以及 20 个敌人逐个的位置、旋转和缩放。L4 放置 20 个 NoOpt 实例，原版敌人实例数为 0。

| 实例 | 地图 | 世界坐标 (X, Y, Z)，cm |
|---|---|---|
| Portal Lvl_ThirdPerson | L_Start | (500, −300, 38) |
| Portal L_Level2 | L_Start | (500, 300, 38) |
| Portal_L_Level3 | L_Start | (500, 825, 38) |
| Portal_L_Level4 | L_Start | (500, 1350, 38) |
| PlayerStart_Southwest | L3 / L4 | (−2575, −2575, 120) |
| Portal_L_Start | L3 / L4 | (−2225, −2575, 100) |

| 敌人实例 | L3 / L4 世界坐标 (X, Y, Z)，cm | Yaw（°） |
|---|---|---:|
| Perf_Enemy_01 | (450, 525, 100) | -130.60 |
| Perf_Enemy_02 | (-1050, -1300, 100) | 51.07 |
| Perf_Enemy_03 | (2200, -1125, 100) | 152.92 |
| Perf_Enemy_04 | (-1450, 1050, 100) | -35.91 |
| Perf_Enemy_05 | (225, 2350, 100) | -95.47 |
| Perf_Enemy_06 | (2000, 1375, 100) | -145.49 |
| Perf_Enemy_07 | (800, -925, 100) | 130.86 |
| Perf_Enemy_08 | (225, -2400, 100) | 95.36 |
| Perf_Enemy_09 | (-2375, 200, 100) | -4.81 |
| Perf_Enemy_10 | (-2125, -1150, 100) | 28.42 |
| Perf_Enemy_11 | (-550, -175, 100) | 17.65 |
| Perf_Enemy_12 | (2400, 125, 100) | -177.02 |
| Perf_Enemy_13 | (1300, -25, 100) | 178.90 |
| Perf_Enemy_14 | (-1450, 50, 100) | -1.97 |
| Perf_Enemy_15 | (-700, 700, 100) | -45.00 |
| Perf_Enemy_16 | (0, -1625, 100) | 90.00 |
| Perf_Enemy_17 | (-1450, -650, 100) | 24.15 |
| Perf_Enemy_18 | (-1925, 1550, 100) | -38.84 |
| Perf_Enemy_19 | (-2250, -450, 100) | 11.31 |
| Perf_Enemy_20 | (-1175, 475, 100) | -22.01 |

## 采样环境与口径

| 项目 | 数值 |
|---|---|
| CPU | AMD Ryzen 7 6800H，8 核 16 线程 |
| GPU / 内存 | NVIDIA GeForce RTX 3060 Laptop GPU 6 GB / 16 GB 内存 |
| 引擎与构建 | Unreal Engine 5.8，Win64 Development，单机 PIE |
| 渲染与视口 | D3D12 SM6，离屏渲染，PIE 实际视口 911 × 345 |
| 采集 | 同一进程重跑 A/B/C。每轮由 L_Start 触发对应传送点，玩家移到 (0, 0)，等待约 10 秒后采集约 30 秒 |

Frame、Game、GPU 使用 UE CSV Profiler 的 `FrameTime`、`GameThreadTime`、`GPUTime`。同步寻路峰值使用 `NavigationSystem/…/PathfindingSync`。AI 感知与 AnimBP 分别使用 `AIPerception` 和 `Animation/…/BlueprintUpdate`。行为约每 0.25 秒采一次。150 cm 取水平距离，采样开始时已在范围内的单位首次抵达记作 0 秒。贴墙卡死定义为最后约 3 秒持续处于导航 Moving、距墙边不超过 85 cm，且这段期间的最大位移不超过 5 cm。

## A/B/C 实战采样

Frame、Game、GPU 单位为 ms，单元格为“均值 / P95”。人数列均为采样值。名额表示预算计数器，交战表示已获追击资格且感知组件仍记得玩家。

| 组 | 关卡与条件 | 帧数 | Frame | Game | GPU | 同步寻路峰值 | 感知均值 | AnimBP 均值 |
|---|---|---:|---:|---:|---:|---|---:|---:|
| A | L3，预算 14，RVO 与错峰开 | 1404 | 21.38 / 30.11 | 20.95 / 30.64 | 15.82 / 17.89 | — | 0.086 | 0.298 |
| B | L3，预算关，RVO 与错峰开 | 865 | 34.67 / 46.93 | 34.65 / 46.97 | 21.55 / 25.01 | — | 0.083 | 0.292 |
| C | L4，地图自动不限，RVO 与错峰关 | 833 | 36.01 / 44.08 | 35.97 / 43.66 | 19.85 / 24.83 | — | 0.082 | 0.295 |

三组 30 秒站定窗口均未采到同步寻路调用。横线表示窗口内缺少样本。热身期原版状态树每组最多同时有 1 个敌人导航移动，中央站定期间多数敌人在远程分支施法。

| 组 | 名额峰值 / 均值（30 秒） | 交战热身峰值 | 交战峰值 / 均值（30 秒） | 150 cm 内人数 | 首次抵达（s） | 结束时移动 | 贴墙卡死 | 敌人最小水平间距 |
|---|---|---:|---|---:|---|---:|---:|---:|
| A | 14 / 14.00 | 14 | 14 / 14.00 | 0 | — | 0 | 0 | 506 cm |
| B | 19 / 18.23 | 20 | 19 / 18.23 | 1 | 0.00 | 0 | 0 | 506 cm |
| C | 20 / 20.00 | 20 | 19 / 18.39 | 1 | 0.00 | 0 | 0 | 506 cm |

B、C 的这 1 个敌人在首个正式样本时已进入 150 cm。三组最近的敌人距玩家分别为 187.32、134.87、147.95 cm。

## 功能回归

1. 构建结果为 `Result: Succeeded`。以新进程加载模块，NoOpt StateTree 已由 UE 重新编译并保存。
2. 起点已实际触发全部四个目的地。L3、L4 均经原位回程点回到起点。L4 的导航验证为 20/20 条完整路径。
3. L4 热身阶段 20 个敌人同时进入交战。在采样后把 `MaxActive` 临时设为 1，L4 仍为 20 个名额，验证了地图设置的优先级。
4. L3 的 20 个实例全部开启 RVO，L4 的 20 个全部关闭。采样结束后用同一方式触发移动并单帧抓取 `stat AI`。L3 有两条 `ObstacleAvoidance` 采样，分别约 0.005 ms。L4 同一探针没有该项调用记录。C 组采到法杖投射物、范围技能和受击蒙太奇。用伤害 GE 对 L4 敌人施加 30 点伤害，生命从 100 降到 70。
5. L4 玩家进入时无敌计数为 1，施加 10000 点测试 GE 后仍为 100 HP。三组站定期间生命为 100，`State.Dead` 为 0，回到起点后 `State.Invincible` 均为 0。`Lvl_ThirdPerson` 同一 GE 实测 100 → 70 HP。关卡 2 的回起点计时及原版 L3 预算、无敌和回程均通过复查。

## 同帧下发 20 条移动请求

为覆盖站定窗口缺少的拥堵场景，在相同渲染环境中另跑 L3 和 L4。仅在这次 PIE 中暂停状态树，向 20 个 AI Controller 同帧下发移动请求。终点同为中央半径 350 cm 的圆周，接受半径 45 cm，观察 14 秒。

| 地图 | 接收移动请求 | 同时移动峰值 | 同步寻路峰值 | 14 秒内到达 | 结束时仍移动 | 最小间距 | 贴墙卡死 |
|---|---:|---:|---:|---:|---:|---:|---:|
| L3，RVO 开 | 20/20 | 20 | 0.208 ms | 14 | 6 | 70.01 cm | 0 |
| L4，RVO 关 | 20/20 | 20 | 0.182 ms | 17 | 0 | 70.01 cm | 0 |

L4 有 3 个敌人在目标半径外结束导航移动。卡死判据要求导航请求仍在进行，因此这 3 个实例单列为未到达。

## 结论

**帧时间差。** A 比 B 平均帧耗少 13.29 ms，约 38%，这是本轮最清楚的差异。C 比 B 平均多 1.33 ms，P95 少 2.85 ms。B 和 C 同时改变了 RVO、错峰和移动容差，且只有一轮采样，无法从这两个结果推断单个开关的收益。

**行为差。** 站定测试主要比较交战与施法，三组都缺少持续导航负载。同帧移动探针里，L4 在 14 秒内多到达 3 个，同时有 3 个在目标范围外停止。L3 的其余 6 个还在移动。两图最小间距相同，这次探针未观察到叠人或仍在寻路的贴墙卡死。

1. 用固定移动路线带敌人穿过窄口，采集到达率、寻路次数和失败结束原因。
2. 重复 A/B/C 并轮换次序，再分别切换 RVO 和错峰，测量单项收益。
