# 闪电 Niagara 生命周期

项目忽略了第三方资源目录 `Content/__AoeVFX/`。重新导入原始资源包后，请在 `/Game/__AoeVFX/NS/NS_AOE_LightningHoop` 复核以下设置，编译并保存。无需更改技能伤害、GameplayCue、引擎或插件代码。

| 位置 | 属性 | 修复后 |
|---|---|---|
| System Update 中已启用的 System State | Loop Behavior / Loop Duration / Inactive Response | Once / 5 秒 / Complete |
| Mother、Sub、Back、Sub001、Sub002 各自的 Emitter Update → Emitter State | Loop Behavior / Loop Duration Mode / Loop Duration | Once / Fixed / 5 秒 |
| 上述 5 个发射器 | Life Cycle Mode / Inactive Response | 保持 Self / Complete |
| Audio → Particle Update | Particle State | 启用，勾选 Kill Particles When Lifetime Has Elapsed |
| Audio → Particle Update | NMS_infiniteDeactivate | 禁用，保留两个 Persistent Audio 模块 |

原版的五个发射器虽然只循环一次，单次时长却是 Infinite。单独修复音频后，运行时第 14 秒这五个发射器仍为 Active，粒子数均为零，CurrentLoopDuration 为 65500。改为 Fixed 后允许已有粒子自然播完。5 秒是发射器的循环时长，地面残留可继续显示。保留系统状态快速路径与原来的音效、残留参数。

## 验证

1. 在没有战斗的起点关卡，PIE 控制台执行 `fx.Niagara.Debug.SpawnComponent /Game/__AoeVFX/NS/NS_AOE_LightningHoop.NS_AOE_LightningHoop LocationFromPlayer=300 PreCullCheck=0`。
2. 在第 3 秒和第 15 秒分别执行 `fx.Niagara.DumpComponents filter=NS_AOE_LightningHoop`。前者应有活跃组件，后者应无活跃组件。若通过 GameplayCue 播放，池中空闲组件可保留。
3. 在关卡 3 持续交战 120 秒。观察活跃组件是否随施法频率波动。停止施法后等待至少 15 秒，确认活跃数回到基线。Insights 同名计时事件可能嵌套，不能直接按事件数推算组件数。
