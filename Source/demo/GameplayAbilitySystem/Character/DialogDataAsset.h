#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DialogDataAsset.generated.h"

class UDialogDataAsset;
class UPlayerStorySubsystem;

USTRUCT(BlueprintType)
struct DEMO_API FDialogEntryRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TObjectPtr<UDialogDataAsset> dialogue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	int32 priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FGameplayTagContainer requiredTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FGameplayTagContainer blockedTags;
};

USTRUCT(BlueprintType)
struct DEMO_API FDemoDialogChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FString text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (ClampMin = "-1"))
	int32 target = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story", meta=(ToolTip="Published immediately on selection. Use Finish Event on a terminal node for deferred actions."))
	FGameplayTag eventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FGameplayTagContainer requiredTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	FGameplayTagContainer blockedTags;
};

USTRUCT(BlueprintType)
struct DEMO_API FDemoDialogNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FString speaker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (MultiLine = true))
	FString content;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool isLeft = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (ClampMin = "-1"))
	int32 nextId = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (TitleProperty = "text", ToolTip = "Up to three choices. Target -1 ends the conversation."))
	TArray<FDemoDialogChoice> choices;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTagContainer addStoryTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTagContainer removeStoryTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FGameplayTag finishEvent;
};

UCLASS(BlueprintType)
class DEMO_API UDialogDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest", meta = (ToolTip = "Matches a Talk objective TargetId. None disables quest progress."))
	FName questTargetId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (TitleProperty = "content", ToolTip = "Array index is the node ID. Start at 0. -1 ends the conversation."))
	TArray<FDemoDialogNode> nodes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue")
	TArray<FDialogEntryRule> entryRules;

	const UDialogDataAsset* selectEntry(const UPlayerStorySubsystem& story) const;
	bool applyTo(AActor& manager, const UPlayerStorySubsystem& story, TArray<FDemoDialogNode>& session) const;
};
