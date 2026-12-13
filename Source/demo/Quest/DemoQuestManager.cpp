#include "DemoQuestManager.h"

void ADemoQuestManager::InitializeDemo_Implementation()
{
	const UDataTable* table = LoadObject<UDataTable>(nullptr,
		TEXT("/Game/GameplayAbilitySystem/Data/Quest/DT_Quests.DT_Quests"));
	if (!table || table->GetRowStruct() != FDemoQuestRow::StaticStruct())
	{
		UE_LOG(LogTemp, Error, TEXT("Missing or invalid DT_Quests. Using AstroQuest defaults."));
		Super::InitializeDemo_Implementation();
		return;
	}

	Quests.Reset();
	table->ForeachRow<FDemoQuestRow>(TEXT("Initialize quests"), [this](FName rowName, const FDemoQuestRow& row)
	{
		FAstroQuestDefinition& quest = Quests.AddDefaulted_GetRef();
		quest.QuestId = rowName;
		quest.QuestName = row.questName;
		quest.Description = row.description;
		quest.Category = row.category;
		quest.Objectives = row.objectives;
		quest.Rewards = row.rewards;
		quest.PrerequisiteQuestId = row.prerequisiteQuestId;
		quest.GiverNpcId = row.giverNpcId;
	});
	Runtimes = BuildInitialRuntimes(Quests);
	Gold = InitialGold;
	Exp = 0;
}
