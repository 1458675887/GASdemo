#include "AstroQuestManagerCpp.h"

#define LOCTEXT_NAMESPACE "AstroQuest"

/**
 * Native C++ 状态机。蓝图图表禁止调用这个类。
 *
 * Locked → Available → InProgress → Completed → Claimed
 *
 * 为什么不和蓝图共用 UAstroQuestLogic：买家要能单独读 cpp 或单独读图表，
 * 任何一边改状态机都不应 silently 改到另一边。容器 Helper（Find 下标、
 * 拼字、解锁后置）可以共用，因为那不是玩法分支。
 */

void AAstroQuestManagerCpp::InitializeDemo_Implementation()
{
	// 初始化完全由本实现负责；不会借用蓝图或 Base 的备用逻辑。
	Quests = GetDefaultQuests();
	Runtimes = BuildInitialRuntimes(Quests);
	Gold = InitialGold;
	Exp = 0;
	UE_LOG(LogTemp, Display, TEXT("[AstroQuest][Native C++] 初始化完成，共 %d 个任务"), Quests.Num());
}

FAstroQuestRuntime* AAstroQuestManagerCpp::FindRuntime(FName QuestId)
{
	for (FAstroQuestRuntime& Runtime : Runtimes)
	{
		if (Runtime.QuestId == QuestId)
		{
			return &Runtime;
		}
	}
	return nullptr;
}

const FAstroQuestRuntime* AAstroQuestManagerCpp::FindRuntime(FName QuestId) const
{
	for (const FAstroQuestRuntime& Runtime : Runtimes)
	{
		if (Runtime.QuestId == QuestId)
		{
			return &Runtime;
		}
	}
	return nullptr;
}

const FAstroQuestDefinition* AAstroQuestManagerCpp::FindDefinition(FName QuestId) const
{
	for (const FAstroQuestDefinition& Quest : Quests)
	{
		if (Quest.QuestId == QuestId)
		{
			return &Quest;
		}
	}
	return nullptr;
}

/**
 * 只能接 Available。接完变成 InProgress，之后 ReportEvent 才会改进度。
 *
 * 未解锁（有前置未领奖）、已在进行、已完成、已领取都不能再接。
 * 正式项目这里通常还要扣接取消耗、写接取时间、发任务开始事件。
 */
bool AAstroQuestManagerCpp::AcceptQuest_Implementation(FName QuestId, FText& Feedback)
{
	FAstroQuestRuntime* Runtime = FindRuntime(QuestId);
	const FAstroQuestDefinition* Quest = FindDefinition(QuestId);
	if (!Runtime || !Quest)
	{
		Feedback = MakeMissingQuestText();
		return false;
	}
	if (Runtime->Status != EAstroQuestStatus::Available)
	{
		Feedback = MakeAcceptFailText(Quest->QuestName);
		return false;
	}
	Runtime->Status = EAstroQuestStatus::InProgress;
	Feedback = MakeAcceptOkText(Quest->QuestName);
	UE_LOG(LogTemp, Display, TEXT("[AstroQuest][Native C++] Accept %s"), *QuestId.ToString());
	return true;
}

/**
 * 只能领 Completed。发奖后变成 Claimed，再按 PrerequisiteQuestId 解开后置任务。
 *
 * Demo：领完村长（quest_001），草药任务（quest_002）才从 Locked 变成 Available。
 * 解锁发生在领奖，不是发生在目标完成——避免玩家还没领奖就接到下一条。
 * 物品奖励数组 Demo 没用，正式项目在这里进背包，不要写到 UI。
 */
bool AAstroQuestManagerCpp::ClaimReward_Implementation(FName QuestId, FText& Feedback)
{
	FAstroQuestRuntime* Runtime = FindRuntime(QuestId);
	const FAstroQuestDefinition* Quest = FindDefinition(QuestId);
	if (!Runtime || !Quest)
	{
		Feedback = MakeMissingQuestText();
		return false;
	}
	if (Runtime->Status != EAstroQuestStatus::Completed)
	{
		Feedback = MakeClaimFailText(Quest->QuestName);
		return false;
	}
	Gold += Quest->Rewards.Gold;
	Exp += Quest->Rewards.Exp;
	Runtime->Status = EAstroQuestStatus::Claimed;
	UnlockDependentQuests(Runtimes, Quests, QuestId);
	Feedback = MakeClaimOkText(Quest->Rewards.Gold, Quest->Rewards.Exp);
	UE_LOG(LogTemp, Display, TEXT("[AstroQuest][Native C++] Claim %s gold=%d exp=%d"), *QuestId.ToString(), Gold, Exp);
	return true;
}

/**
 * 游戏世界对接点。拾取、对话、走进触发器、击杀掉落都走这里。
 *
 * 只推进 InProgress 且 Type+TargetId 完全一致、还没满额的目标。
 * 满额后若该任务全部目标完成，立刻变成 Completed，等玩家去 NPC 处领奖。
 *
 * cpp 自己写循环，不调用蓝图用的 AdvanceMatchingObjectives——两套逻辑必须独立。
 * 正式项目：角色/物品 Actor 只报 EventType+TargetId，不要让场景脚本直接改 Status。
 */
void AAstroQuestManagerCpp::ReportEvent_Implementation(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback)
{
	if (Count <= 0)
	{
		Feedback = LOCTEXT("BadCount", "上报数量必须大于 0");
		return;
	}

	int32 Updated = 0;
	int32 CompletedNow = 0;
	for (FAstroQuestRuntime& Runtime : Runtimes)
	{
		if (Runtime.Status != EAstroQuestStatus::InProgress)
		{
			continue;
		}
		const FAstroQuestDefinition* Quest = FindDefinition(Runtime.QuestId);
		if (!Quest)
		{
			continue;
		}

		bool bChanged = false;
		for (int32 Index = 0; Index < Quest->Objectives.Num(); ++Index)
		{
			const FAstroQuestObjective& Objective = Quest->Objectives[Index];
			if (Objective.Type != EventType || Objective.TargetId != TargetId)
			{
				continue;
			}
			if (Runtime.Progress.Num() <= Index)
			{
				Runtime.Progress.SetNum(Quest->Objectives.Num());
			}
			if (Runtime.Progress[Index] >= Objective.TargetCount)
			{
				continue;
			}
			Runtime.Progress[Index] = FMath::Min(Runtime.Progress[Index] + FMath::Min(Count, Objective.TargetCount - Runtime.Progress[Index]), Objective.TargetCount);
			bChanged = true;
			++Updated;
		}

		if (bChanged && AreAllObjectivesComplete(*Quest, Runtime))
		{
			Runtime.Status = EAstroQuestStatus::Completed;
			++CompletedNow;
		}
	}

	if (Updated == 0)
	{
		Feedback = MakeNoProgressText();
		return;
	}
	Feedback = CompletedNow > 0 ? MakeEventCompleteText() : MakeEventProgressText();
}

void AAstroQuestManagerCpp::ResetAllQuests_Implementation()
{
	// 清空后走同一条初始化，保证重置和第一次 Play 看到的表一致。
	Quests.Reset();
	Runtimes.Reset();
	Gold = 0;
	Exp = 0;
	InitializeDemo_Implementation();
}

#undef LOCTEXT_NAMESPACE
