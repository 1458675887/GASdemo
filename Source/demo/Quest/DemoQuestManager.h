#pragma once

#include "CoreMinimal.h"
#include "AstroQuestManagerCpp.h"
#include "Engine/DataTable.h"
#include "DemoQuestManager.generated.h"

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
	FName prerequisiteQuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName giverNpcId;
};

UCLASS()
class DEMO_API ADemoQuestManager : public AAstroQuestManagerCpp
{
	GENERATED_BODY()

public:
	virtual void InitializeDemo_Implementation() override;
};
