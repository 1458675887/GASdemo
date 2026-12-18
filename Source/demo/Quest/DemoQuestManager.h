#pragma once

#include "CoreMinimal.h"
#include "AstroQuestManagerCpp.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "DemoQuestManager.generated.h"

UENUM(BlueprintType)
enum class EDemoQuestAccept : uint8
{
	Manual, Event, Automatic
};

USTRUCT(BlueprintType)
struct DEMO_API FQuestAcceptConditions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(ClampMin="1"))
	int32 requiredLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(ToolTip="All listed quest row names must have been claimed."))
	TArray<FName> requiredQuests;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(ToolTip="Any listed quest already taken blocks acceptance."))
	TArray<FName> blockedQuests;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	FGameplayTagContainer requiredStoryTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	FGameplayTagContainer blockedStoryTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest", meta=(ToolTip="Only checked at acceptance, independent of Kill Map."))
	TSoftObjectPtr<UWorld> requiredMap;
};

USTRUCT(BlueprintType)
struct DEMO_API FDemoQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText questName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest", meta = (MultiLine = true))
	FText description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	EAstroQuestCategory category = EAstroQuestCategory::Main;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FAstroQuestObjective> objectives;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FAstroQuestReward rewards;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FQuestAcceptConditions acceptConditions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName giverNpcId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	EDemoQuestAccept acceptType = EDemoQuestAccept::Manual;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	FGameplayTag acceptEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	FGameplayTag acceptedFlag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	FGameplayTag claimedFlag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest")
	TSoftObjectPtr<UWorld> killMap;
};

UCLASS()
class DEMO_API ADemoQuestManager : public AAstroQuestManagerCpp
{
	GENERATED_BODY()

public:
	virtual void InitializeDemo_Implementation() override;
	void syncWallet();
	virtual bool AcceptQuest_Implementation(FName QuestId, FText& Feedback) override;
	virtual void ResetAllQuests_Implementation() override;
	virtual void EndPlay(const EEndPlayReason::Type reason) override;
	void acceptEvent(FGameplayTag event, FName target);
	void enemyKilled(AActor* victim, FName targetId);
	virtual void ReportEvent_Implementation(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback) override;
	void updateAvailability();
	virtual bool ClaimReward_Implementation(FName QuestId, FText& Feedback) override;

private:
	bool claiming = false;
	bool updating = false;
	bool meetsConditions(const FQuestAcceptConditions& conditions) const;
	bool tryAccept(FAstroQuestRuntime& runtime, EDemoQuestAccept source, FText& feedback);
	UPROPERTY()
	TObjectPtr<UDataTable> definitions;
	const FDemoQuestRow* rowFor(FName id) const;
	void mark(FGameplayTag flag, bool enabled);
};
