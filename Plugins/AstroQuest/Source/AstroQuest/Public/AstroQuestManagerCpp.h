#pragma once

#include "CoreMinimal.h"
#include "AstroQuestManagerBase.h"
#include "AstroQuestManagerCpp.generated.h"

/**
 * 任务系统的 Native C++ 实现。买家对照蓝图时读这个类。
 *
 * 接取 / 上报 / 领奖的状态机全部写在本 cpp，不调用蓝图图表，也不抽一份
 * 两边共用的 Logic 库。蓝图版 BP_QuestManager 父类只能是 Base，图表里用
 * Helper 节点自己拼同一套流程。两套只共用：任务表、UMG、容器 Helper。
 *
 * 推荐阅读顺序：
 * 1. AstroQuestTypes.h —— 状态机枚举和静态/运行时结构
 * 2. AstroQuestDemoController.cpp —— Details 怎么选出本类
 * 3. 本文件 + AstroQuestManagerCpp.cpp —— 接取 / 上报 / 领奖
 * 4. AstroQuestWidget.cpp 的 InteractWithNpc / CollectItem —— 游戏世界怎么对接 ReportEvent
 *
 * 正式项目替换点：GetDefaultQuests 换成 DataTable / JSON；ReportEvent 仍由
 * 角色碰撞、对话结束、击杀掉落调用，UI 不要自己改 Runtime。
 */
UCLASS(BlueprintType)
class ASTROQUEST_API AAstroQuestManagerCpp : public AAstroQuestManagerBase
{
	GENERATED_BODY()

public:
	virtual void InitializeDemo_Implementation() override;
	virtual bool AcceptQuest_Implementation(FName QuestId, FText& Feedback) override;
	virtual bool ClaimReward_Implementation(FName QuestId, FText& Feedback) override;
	virtual void ReportEvent_Implementation(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback) override;
	virtual void ResetAllQuests_Implementation() override;

private:
	/** 按 QuestId 找运行时进度。找不到说明任务表和 Runtime 数组不同步。 */
	FAstroQuestRuntime* FindRuntime(FName QuestId);
	const FAstroQuestRuntime* FindRuntime(FName QuestId) const;
	const FAstroQuestDefinition* FindDefinition(FName QuestId) const;
};
