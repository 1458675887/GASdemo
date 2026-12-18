#include "DemoQuestManager.h"
#include "QuestSubsystem.h"
#include "../Story/PlayerStorySubsystem.h"
#include "Engine/World.h"
#include "../GameplayAbilitySystem/Level/PlayerLevelComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "../UI/DemoInventoryBridge.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "AbilitySystemGlobals.h"
#include "Engine/GameInstance.h"

void ADemoQuestManager::syncWallet()
{
	// AstroQuest's non-virtual QueryGold reads its own display cache.
	if (auto* inventory = GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>())
		Gold = inventory->walletGold();
}

bool ADemoQuestManager::ClaimReward_Implementation(FName QuestId, FText& Feedback)
{
	FAstroQuestDisplay entry;
	if (claiming || !FindQuest(QuestId, entry) || entry.Runtime.Status != EAstroQuestStatus::Completed ||
		!AreAllObjectivesComplete(entry.Definition, entry.Runtime))
	{
		Feedback = NSLOCTEXT("DemoQuest", "NotClaimable", "任务未完成或奖励已领取。");
		return false;
	}
	auto* player = Cast<APlayerController>(GetOwner());
	APawn* pawn = player ? player->GetPawn() : nullptr;
	auto* inventory = GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>();
	if (!inventory || !pawn || !pawn->HasAuthority())
	{
		Feedback = NSLOCTEXT("DemoQuest", "NoPlayer", "当前无法向玩家发奖。");
		return false;
	}

	TGuardValue<bool> guard(claiming, true);
	const auto& reward = entry.Definition.Rewards;
	auto grantExperience = [&]()
	{
		if (reward.Exp == 0)
			return true;
		auto* levels = pawn->FindComponentByClass<UPlayerLevelComponent>();
		auto* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn);
		const auto* stats = asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
		if (reward.Exp > 0 && levels && stats && (stats->GetMaxExperience() == 0 || levels->grantExperience(reward.Exp)))
			return true;
		Feedback = NSLOCTEXT("DemoQuest", "ExperienceUnavailable", "经验奖励发放失败，请稍后领取。");
		return false;
	};
	if (!inventory->tryGrantReward(reward, grantExperience, Feedback))
		return false;

	const bool claimed = Super::ClaimReward_Implementation(QuestId, Feedback);
	syncWallet();
	claiming = false;
	if (claimed)
	{
		if (const auto* row = rowFor(QuestId))
			mark(row->claimedFlag, true);
		// Reward XP may also have changed the level during this transaction.
		updateAvailability();
	}
	return claimed;
}

void ADemoQuestManager::InitializeDemo_Implementation()
{
	UDataTable* table = LoadObject<UDataTable>(nullptr,
		TEXT("/Game/GameplayAbilitySystem/Data/Quest/DT_Quests.DT_Quests"));
	if (!table || table->GetRowStruct() != FDemoQuestRow::StaticStruct())
	{
		UE_LOG(LogTemp, Error, TEXT("Missing or invalid DT_Quests. Using AstroQuest defaults."));
		Super::InitializeDemo_Implementation();
		return;
	}

	definitions = table;
	Quests.Reset();
	table->ForeachRow<FDemoQuestRow>(TEXT("Initialize quests"), [this](FName rowName, const FDemoQuestRow& row)
	{
		FAstroQuestDefinition& quest = Quests.AddDefaulted_GetRef();
		quest.QuestId = rowName;
		quest.QuestName = row.questName;
		quest.Description = row.description;
		quest.Category = row.category;
		quest.Objectives = row.objectives;
		// Keep scoped kills out of AstroQuest's generic Type + TargetId route.
		if (!row.killMap.IsNull())
			for (auto& objective : quest.Objectives)
				if (objective.Type == EAstroObjectiveType::Kill)
					objective.TargetId = FName(*(objective.TargetId.ToString() + TEXT("@") + row.killMap.ToSoftObjectPath().GetLongPackageName()));
		quest.Rewards = row.rewards;
		quest.GiverNpcId = row.giverNpcId;
	});
	Runtimes = BuildInitialRuntimes(Quests);
	GetGameInstance()->GetSubsystem<UQuestSubsystem>()->restoreProgress(Runtimes);
	{
		TGuardValue<bool> guard(updating, true);
		for (const auto& runtime : Runtimes)
		{
			const auto* row = rowFor(runtime.QuestId);
			if (!row)
				continue;
			const bool taken = runtime.Status != EAstroQuestStatus::Available && runtime.Status != EAstroQuestStatus::Locked;
			mark(row->acceptedFlag, taken);
			mark(row->claimedFlag, runtime.Status == EAstroQuestStatus::Claimed);
		}
	}
	updateAvailability();
	syncWallet();
	Exp = 0;
}

const FDemoQuestRow* ADemoQuestManager::rowFor(FName id) const
{
	return definitions ? definitions->FindRow<FDemoQuestRow>(id, TEXT("Quest"), false) : nullptr;
}

void ADemoQuestManager::mark(FGameplayTag flag, bool enabled)
{
	if (auto* story = UPlayerStorySubsystem::from(GetGameInstance()->GetFirstLocalPlayerController()))
		story->setStoryFlag(flag, enabled);
}

bool ADemoQuestManager::meetsConditions(const FQuestAcceptConditions& conditions) const
{
	if (!conditions.requiredMap.IsNull() &&
		conditions.requiredMap.ToSoftObjectPath().GetLongPackageName() != UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()))
		return false;

	auto* pc = GetGameInstance()->GetFirstLocalPlayerController();
	if (conditions.requiredLevel > 1)
	{
		auto* asc = pc ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pc->GetPawn()) : nullptr;
		const auto* stats = asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
		if (!stats || stats->GetLevel() < conditions.requiredLevel)
			return false;
	}
	if (!conditions.requiredStoryTags.IsEmpty() || !conditions.blockedStoryTags.IsEmpty())
	{
		const auto* story = UPlayerStorySubsystem::from(pc);
		if (!story || !story->matches(conditions.requiredStoryTags, conditions.blockedStoryTags))
			return false;
	}

	const auto find = [this](FName id)
	{
		return Runtimes.FindByPredicate([id](const auto& item) { return item.QuestId == id; });
	};
	for (FName id : conditions.requiredQuests)
	{
		const auto* prerequisite = find(id);
		if (!prerequisite || prerequisite->Status != EAstroQuestStatus::Claimed)
			return false;
	}
	for (FName id : conditions.blockedQuests)
	{
		const auto* other = find(id);
		if (!other || (other->Status != EAstroQuestStatus::Locked && other->Status != EAstroQuestStatus::Available))
			return false;
	}
	return true;
}

bool ADemoQuestManager::tryAccept(FAstroQuestRuntime& runtime, EDemoQuestAccept source, FText& feedback)
{
	const auto* row = rowFor(runtime.QuestId);
	if (!row || row->acceptType != source || claiming ||
		(runtime.Status != EAstroQuestStatus::Locked && runtime.Status != EAstroQuestStatus::Available) ||
		!meetsConditions(row->acceptConditions))
	{
		feedback = NSLOCTEXT("DemoQuest", "CannotAccept", "当前无法接取该任务。");
		return false;
	}

	const auto previous = runtime.Status;
	runtime.Status = EAstroQuestStatus::Available;
	if (!Super::AcceptQuest_Implementation(runtime.QuestId, feedback))
	{
		runtime.Status = previous;
		return false;
	}
	mark(row->acceptedFlag, true);
	return true;
}

void ADemoQuestManager::updateAvailability()
{
	if (updating || claiming || !definitions)
		return;
	TGuardValue<bool> guard(updating, true);
	// Each successful pass consumes at least one unaccepted quest. Recheck earlier
	// rows in case a later automatic quest supplied a required or blocked flag.
	bool accepted;
	do
	{
		accepted = false;
		for (auto& runtime : Runtimes)
		{
			if (runtime.Status != EAstroQuestStatus::Available && runtime.Status != EAstroQuestStatus::Locked)
				continue;
			const auto* row = rowFor(runtime.QuestId);
			if (!row)
				continue;
			runtime.Status = row->acceptType == EDemoQuestAccept::Manual && meetsConditions(row->acceptConditions)
				? EAstroQuestStatus::Available : EAstroQuestStatus::Locked;
			if (row->acceptType == EDemoQuestAccept::Automatic)
			{
				FText feedback;
				accepted |= tryAccept(runtime, EDemoQuestAccept::Automatic, feedback);
			}
		}
	} while (accepted);
}

bool ADemoQuestManager::AcceptQuest_Implementation(FName QuestId, FText& Feedback)
{
	if (!definitions)
		return Super::AcceptQuest_Implementation(QuestId, Feedback);
	auto* runtime = Runtimes.FindByPredicate([QuestId](const auto& item) { return item.QuestId == QuestId; });
	if (!runtime || !tryAccept(*runtime, EDemoQuestAccept::Manual, Feedback))
		return false;
	updateAvailability();
	return true;
}

void ADemoQuestManager::acceptEvent(FGameplayTag event, FName target)
{
	for (auto& runtime : Runtimes)
	{
		const auto* row = rowFor(runtime.QuestId);
		if (!row || row->acceptType != EDemoQuestAccept::Event || row->acceptEvent != event ||
			(!row->giverNpcId.IsNone() && row->giverNpcId != target))
			continue;
		FText feedback;
		if (tryAccept(runtime, EDemoQuestAccept::Event, feedback))
			updateAvailability();
	}
}

void ADemoQuestManager::ReportEvent_Implementation(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback)
{
	// Only the verified death path can supply a scoped kill key.
	if (EventType == EAstroObjectiveType::Kill && TargetId.ToString().Contains(TEXT("@")))
		return;
	Super::ReportEvent_Implementation(EventType, TargetId, Count, Feedback);
}

void ADemoQuestManager::enemyKilled(AActor* victim, FName targetId)
{
	if (!victim || victim->GetWorld() != GetWorld())
		return;
	const FString map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	FText feedback;
	ReportEvent(EAstroObjectiveType::Kill, targetId, 1, feedback);
	Super::ReportEvent_Implementation(EAstroObjectiveType::Kill, FName(*(targetId.ToString() + TEXT("@") + map)), 1, feedback);
}

void ADemoQuestManager::EndPlay(const EEndPlayReason::Type reason)
{
	if (reason == EEndPlayReason::LevelTransition && GetGameInstance())
		GetGameInstance()->GetSubsystem<UQuestSubsystem>()->storeProgress(Runtimes);
	Super::EndPlay(reason);
}

void ADemoQuestManager::ResetAllQuests_Implementation()
{
	GetGameInstance()->GetSubsystem<UQuestSubsystem>()->storeProgress({});
	Super::ResetAllQuests_Implementation();
}
