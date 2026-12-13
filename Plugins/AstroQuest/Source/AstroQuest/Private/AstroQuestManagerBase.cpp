#include "AstroQuestManagerBase.h"

#define LOCTEXT_NAMESPACE "AstroQuest"

AAstroQuestManagerBase::AAstroQuestManagerBase()
{
	PrimaryActorTick.bCanEverTick = false;
}

// 默认实现不伪造蓝图结果；各子类必须实现初始化和状态转换。
void AAstroQuestManagerBase::InitializeDemo_Implementation() {}
int32 AAstroQuestManagerBase::GetGold_Implementation() const { return Gold; }
int32 AAstroQuestManagerBase::GetExp_Implementation() const { return Exp; }
TArray<FAstroQuestDisplay> AAstroQuestManagerBase::GetVisibleQuests_Implementation(EAstroQuestCategory Filter) const
{ return BuildVisibleDisplays(Quests, Runtimes, Filter); }
bool AAstroQuestManagerBase::FindQuest_Implementation(FName Id, FAstroQuestDisplay& Out) const
{ return FindQuestDisplay(Quests, Runtimes, Id, Out); }
bool AAstroQuestManagerBase::AcceptQuest_Implementation(FName Id, FText& Feedback) { return false; }
bool AAstroQuestManagerBase::ClaimReward_Implementation(FName Id, FText& Feedback) { return false; }
void AAstroQuestManagerBase::ReportEvent_Implementation(EAstroObjectiveType Type, FName Id, int32 Count, FText& Feedback) {}
void AAstroQuestManagerBase::ResetAllQuests_Implementation() {}
void AAstroQuestManagerBase::EnsureDemoData()
{ ensureMsgf(Quests.Num() > 0 && Runtimes.Num() == Quests.Num(), TEXT("任务实现尚未完成初始化")); }
int32 AAstroQuestManagerBase::QueryGold() const { return Gold; }
TArray<FAstroQuestDisplay> AAstroQuestManagerBase::QueryVisibleQuests(EAstroQuestCategory Filter) const
{ return BuildVisibleDisplays(Quests, Runtimes, Filter); }
bool AAstroQuestManagerBase::QueryFindQuest(FName Id, FAstroQuestDisplay& Out) const
{ return FindQuestDisplay(Quests, Runtimes, Id, Out); }
// 调用 UHT 生成的事件包装函数，按实例类型分派到蓝图覆盖或 C++ 实现。
bool AAstroQuestManagerBase::ExecuteAccept(FName Id, FText& Feedback) { return AcceptQuest(Id, Feedback); }
bool AAstroQuestManagerBase::ExecuteClaim(FName Id, FText& Feedback) { return ClaimReward(Id, Feedback); }
void AAstroQuestManagerBase::ExecuteReport(EAstroObjectiveType Type, FName Id, int32 Count, FText& Feedback)
{ ReportEvent(Type, Id, Count, Feedback); }
void AAstroQuestManagerBase::ExecuteReset() { ResetAllQuests(); }

/**
 * Demo 内置三连任务，和 Unity 那套 JSON 对齐，蓝图 / cpp 共用。
 * quest_001 拜访站长（对话）
 * quest_002 采集样本 + 交给研究员（前置：001 已领奖）
 * quest_003 收集零件 + 交给工程师（无前置，开局就能接）
 */
TArray<FAstroQuestDefinition> AAstroQuestManagerBase::GetDefaultQuests()
{
	TArray<FAstroQuestDefinition> Result;

	FAstroQuestDefinition Visit;
	Visit.QuestId = TEXT("quest_001");
	Visit.QuestName = LOCTEXT("Q1Name", "拜访站长");
	Visit.Description = LOCTEXT("Q1Desc", "你来到了一个边境研究站。去和站长聊聊，了解一下营地的情况吧。");
	Visit.Category = EAstroQuestCategory::Main;
	Visit.GiverNpcId = TEXT("village_chief");
	FAstroQuestObjective TalkChief;
	TalkChief.Type = EAstroObjectiveType::Talk;
	TalkChief.TargetId = TEXT("village_chief");
	TalkChief.TargetCount = 1;
	TalkChief.Description = LOCTEXT("Q1Obj", "与站长对话");
	Visit.Objectives.Add(TalkChief);
	Visit.Rewards.Gold = 50;
	Visit.Rewards.Exp = 20;
	Result.Add(Visit);

	FAstroQuestDefinition Herbs;
	Herbs.QuestId = TEXT("quest_002");
	Herbs.QuestName = LOCTEXT("Q2Name", "采集样本");
	Herbs.Description = LOCTEXT("Q2Desc", "研究员需要一些样本来完成研究。帮她采集样本，然后交给她。");
	Herbs.Category = EAstroQuestCategory::Side;
	Herbs.GiverNpcId = TEXT("herbalist");
	Herbs.PrerequisiteQuestId = TEXT("quest_001");
	FAstroQuestObjective CollectHerb;
	CollectHerb.Type = EAstroObjectiveType::Collect;
	CollectHerb.TargetId = TEXT("herb");
	CollectHerb.TargetCount = 3;
	CollectHerb.Description = LOCTEXT("Q2Obj1", "采集样本");
	FAstroQuestObjective TalkHerb;
	TalkHerb.Type = EAstroObjectiveType::Talk;
	TalkHerb.TargetId = TEXT("herbalist");
	TalkHerb.TargetCount = 1;
	TalkHerb.Description = LOCTEXT("Q2Obj2", "交给研究员");
	Herbs.Objectives.Add(CollectHerb);
	Herbs.Objectives.Add(TalkHerb);
	Herbs.Rewards.Gold = 100;
	Herbs.Rewards.Exp = 40;
	Result.Add(Herbs);

	FAstroQuestDefinition Wood;
	Wood.QuestId = TEXT("quest_003");
	Wood.QuestName = LOCTEXT("Q3Name", "帮助工程师");
	Wood.Description = LOCTEXT("Q3Desc", "工程师正在修复设备，需要零件。帮忙收集后交给他。");
	Wood.Category = EAstroQuestCategory::Side;
	Wood.GiverNpcId = TEXT("builder");
	FAstroQuestObjective CollectWood;
	CollectWood.Type = EAstroObjectiveType::Collect;
	CollectWood.TargetId = TEXT("wood");
	CollectWood.TargetCount = 4;
	CollectWood.Description = LOCTEXT("Q3Obj1", "收集零件");
	FAstroQuestObjective TalkBuilder;
	TalkBuilder.Type = EAstroObjectiveType::Talk;
	TalkBuilder.TargetId = TEXT("builder");
	TalkBuilder.TargetCount = 1;
	TalkBuilder.Description = LOCTEXT("Q3Obj2", "交给工程师");
	Wood.Objectives.Add(CollectWood);
	Wood.Objectives.Add(TalkBuilder);
	Wood.Rewards.Gold = 150;
	Wood.Rewards.Exp = 60;
	Result.Add(Wood);

	return Result;
}

bool AAstroQuestManagerBase::FindQuestDefinition(const TArray<FAstroQuestDefinition>& InQuests, FName QuestId, FAstroQuestDefinition& OutQuest)
{
	for (const FAstroQuestDefinition& Quest : InQuests)
	{
		if (Quest.QuestId == QuestId)
		{
			OutQuest = Quest;
			return true;
		}
	}
	return false;
}

bool AAstroQuestManagerBase::AreAllObjectivesComplete(const FAstroQuestDefinition& Quest, const FAstroQuestRuntime& Runtime)
{
	if (Quest.Objectives.Num() == 0 || Runtime.Progress.Num() < Quest.Objectives.Num())
	{
		return false;
	}
	for (int32 Index = 0; Index < Quest.Objectives.Num(); ++Index)
	{
		if (Runtime.Progress[Index] < Quest.Objectives[Index].TargetCount)
		{
			return false;
		}
	}
	return true;
}

FText AAstroQuestManagerBase::MakeStatusText(EAstroQuestStatus Status)
{
	switch (Status)
	{
	case EAstroQuestStatus::Locked: return LOCTEXT("Locked", "未解锁");
	case EAstroQuestStatus::Available: return LOCTEXT("Available", "可接取");
	case EAstroQuestStatus::InProgress: return LOCTEXT("InProgress", "进行中");
	case EAstroQuestStatus::Completed: return LOCTEXT("Completed", "可领奖");
	case EAstroQuestStatus::Claimed: return LOCTEXT("Claimed", "已领取");
	default: return FText::GetEmpty();
	}
}

FText AAstroQuestManagerBase::MakeProgressText(const FAstroQuestDefinition& Quest, const FAstroQuestRuntime& Runtime)
{
	int32 Done = 0;
	const int32 Total = Quest.Objectives.Num();
	for (int32 Index = 0; Index < Total && Index < Runtime.Progress.Num(); ++Index)
	{
		if (Runtime.Progress[Index] >= Quest.Objectives[Index].TargetCount)
		{
			++Done;
		}
	}
	return FText::Format(LOCTEXT("ProgressFmt", "{0}/{1}"), Done, Total);
}

FAstroQuestRuntime AAstroQuestManagerBase::MakeInitialRuntime(const FAstroQuestDefinition& Quest)
{
	FAstroQuestRuntime Runtime;
	Runtime.QuestId = Quest.QuestId;
	Runtime.Status = Quest.PrerequisiteQuestId.IsNone() ? EAstroQuestStatus::Available : EAstroQuestStatus::Locked;
	Runtime.Progress.Init(0, Quest.Objectives.Num());
	return Runtime;
}

void AAstroQuestManagerBase::UnlockDependentQuests(TArray<FAstroQuestRuntime>& InRuntimes, const TArray<FAstroQuestDefinition>& InQuests, FName CompletedQuestId)
{
	// 领奖后调用。只把「前置正好是刚领完那条」且仍 Locked 的任务改成 Available。
	for (const FAstroQuestDefinition& Quest : InQuests)
	{
		if (Quest.PrerequisiteQuestId != CompletedQuestId)
		{
			continue;
		}
		for (FAstroQuestRuntime& Runtime : InRuntimes)
		{
			if (Runtime.QuestId == Quest.QuestId && Runtime.Status == EAstroQuestStatus::Locked)
			{
				Runtime.Status = EAstroQuestStatus::Available;
			}
		}
	}
}

TArray<FAstroQuestRuntime> AAstroQuestManagerBase::BuildInitialRuntimes(const TArray<FAstroQuestDefinition>& InQuests)
{
	TArray<FAstroQuestRuntime> Result;
	for (const FAstroQuestDefinition& Quest : InQuests)
	{
		Result.Add(MakeInitialRuntime(Quest));
	}
	return Result;
}

bool AAstroQuestManagerBase::FindRuntimeIndex(const TArray<FAstroQuestRuntime>& InRuntimes, FName QuestId, int32& OutIndex)
{
	for (int32 Index = 0; Index < InRuntimes.Num(); ++Index)
	{
		if (InRuntimes[Index].QuestId == QuestId)
		{
			OutIndex = Index;
			return true;
		}
	}
	OutIndex = INDEX_NONE;
	return false;
}

FAstroQuestRuntime AAstroQuestManagerBase::GetRuntimeAt(const TArray<FAstroQuestRuntime>& InRuntimes, int32 Index)
{
	return InRuntimes.IsValidIndex(Index) ? InRuntimes[Index] : FAstroQuestRuntime();
}

void AAstroQuestManagerBase::SetRuntimeAt(TArray<FAstroQuestRuntime>& InRuntimes, int32 Index, FAstroQuestRuntime Runtime)
{
	if (InRuntimes.IsValidIndex(Index))
	{
		InRuntimes[Index] = Runtime;
	}
}

EAstroQuestStatus AAstroQuestManagerBase::GetRuntimeStatus(const FAstroQuestRuntime& Runtime)
{
	return Runtime.Status;
}

bool AAstroQuestManagerBase::IsRuntimeStatus(const FAstroQuestRuntime& Runtime, EAstroQuestStatus Status)
{
	return Runtime.Status == Status;
}

FAstroQuestRuntime AAstroQuestManagerBase::SetRuntimeStatus(FAstroQuestRuntime Runtime, EAstroQuestStatus Status)
{
	Runtime.Status = Status;
	return Runtime;
}

FAstroQuestDisplay AAstroQuestManagerBase::MakeQuestDisplay(const FAstroQuestDefinition& Quest, const FAstroQuestRuntime& Runtime)
{
	FAstroQuestDisplay Display;
	Display.Definition = Quest;
	Display.Runtime = Runtime;
	Display.StatusText = MakeStatusText(Runtime.Status);
	Display.ProgressText = MakeProgressText(Quest, Runtime);
	return Display;
}

FText AAstroQuestManagerBase::GetQuestName(const FAstroQuestDefinition& Quest)
{
	return Quest.QuestName;
}

int32 AAstroQuestManagerBase::GetRewardGold(const FAstroQuestDefinition& Quest)
{
	return Quest.Rewards.Gold;
}

int32 AAstroQuestManagerBase::GetRewardExp(const FAstroQuestDefinition& Quest)
{
	return Quest.Rewards.Exp;
}

int32 AAstroQuestManagerBase::AddInt32(int32 A, int32 B)
{
	return A + B;
}

bool AAstroQuestManagerBase::IsPositiveInt(int32 Value)
{
	return Value > 0;
}

TArray<FAstroQuestDisplay> AAstroQuestManagerBase::BuildVisibleDisplays(const TArray<FAstroQuestDefinition>& InQuests, const TArray<FAstroQuestRuntime>& InRuntimes, EAstroQuestCategory Filter)
{
	TArray<FAstroQuestDisplay> Result;
	for (const FAstroQuestDefinition& Quest : InQuests)
	{
		int32 Index = INDEX_NONE;
		if (!FindRuntimeIndex(InRuntimes, Quest.QuestId, Index))
		{
			continue;
		}
		const FAstroQuestRuntime& Runtime = InRuntimes[Index];
		if (Runtime.Status == EAstroQuestStatus::Locked)
		{
			continue;
		}
		if (Filter == EAstroQuestCategory::Main && Quest.Category != EAstroQuestCategory::Main)
		{
			continue;
		}
		if (Filter == EAstroQuestCategory::Side && Quest.Category != EAstroQuestCategory::Side)
		{
			continue;
		}
		Result.Add(MakeQuestDisplay(Quest, Runtime));
	}
	return Result;
}

bool AAstroQuestManagerBase::FindQuestDisplay(const TArray<FAstroQuestDefinition>& InQuests, const TArray<FAstroQuestRuntime>& InRuntimes, FName QuestId, FAstroQuestDisplay& OutDisplay)
{
	FAstroQuestDefinition Quest;
	int32 Index = INDEX_NONE;
	if (!FindQuestDefinition(InQuests, QuestId, Quest) || !FindRuntimeIndex(InRuntimes, QuestId, Index))
	{
		return false;
	}
	OutDisplay = MakeQuestDisplay(Quest, InRuntimes[Index]);
	return true;
}

void AAstroQuestManagerBase::AdvanceMatchingObjectives(TArray<FAstroQuestRuntime>& InRuntimes, const TArray<FAstroQuestDefinition>& InQuests, EAstroObjectiveType EventType, FName TargetId, int32 Count, int32& OutUpdated, int32& OutCompletedNow)
{
	// 蓝图图表上报用。cpp 的 ReportEvent 自己写循环，两边不要互相调用。
	OutUpdated = 0;
	OutCompletedNow = 0;
	if (Count <= 0)
	{
		return;
	}
	for (FAstroQuestRuntime& Runtime : InRuntimes)
	{
		if (Runtime.Status != EAstroQuestStatus::InProgress)
		{
			continue;
		}
		FAstroQuestDefinition Quest;
		if (!FindQuestDefinition(InQuests, Runtime.QuestId, Quest))
		{
			continue;
		}
		bool bChanged = false;
		for (int32 Index = 0; Index < Quest.Objectives.Num(); ++Index)
		{
			const FAstroQuestObjective& Objective = Quest.Objectives[Index];
			if (Objective.Type != EventType || Objective.TargetId != TargetId)
			{
				continue;
			}
			if (Runtime.Progress.Num() <= Index)
			{
				Runtime.Progress.SetNum(Quest.Objectives.Num());
			}
			if (Runtime.Progress[Index] >= Objective.TargetCount)
			{
				continue;
			}
			Runtime.Progress[Index] = FMath::Min(Runtime.Progress[Index] + FMath::Min(Count, Objective.TargetCount - Runtime.Progress[Index]), Objective.TargetCount);
			bChanged = true;
			++OutUpdated;
		}
		if (bChanged && AreAllObjectivesComplete(Quest, Runtime))
		{
			Runtime.Status = EAstroQuestStatus::Completed;
			++OutCompletedNow;
		}
	}
}

FText AAstroQuestManagerBase::MakeAcceptOkText(FText QuestName)
{
	return FText::Format(LOCTEXT("Accepted", "已接取：{0}"), QuestName);
}

FText AAstroQuestManagerBase::MakeAcceptFailText(FText QuestName)
{
	return FText::Format(LOCTEXT("CannotAccept", "{0} 现在不能接取"), QuestName);
}

FText AAstroQuestManagerBase::MakeClaimOkText(int32 Gold, int32 Exp)
{
	return FText::Format(LOCTEXT("ClaimedFmt", "领取奖励：金币 +{0}，经验 +{1}"), Gold, Exp);
}

FText AAstroQuestManagerBase::MakeClaimFailText(FText QuestName)
{
	return FText::Format(LOCTEXT("CannotClaim", "{0} 还不能领奖"), QuestName);
}

FText AAstroQuestManagerBase::MakeMissingQuestText()
{
	return LOCTEXT("MissingQuest", "任务不存在");
}

FText AAstroQuestManagerBase::MakeNoProgressText()
{
	return LOCTEXT("NoProgress", "当前没有进行中的任务需要这个事件");
}

FText AAstroQuestManagerBase::MakeEventCompleteText()
{
	return LOCTEXT("EventComplete", "目标达成，可以领奖了");
}

FText AAstroQuestManagerBase::MakeEventProgressText()
{
	return LOCTEXT("EventProgress", "任务进度已更新");
}

#undef LOCTEXT_NAMESPACE
