#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DialogDataAsset.generated.h"

USTRUCT(BlueprintType)
struct DEMO_API FDemoDialogChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FString text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue", meta = (ClampMin = "-1"))
	int32 target = -1;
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
};

UCLASS(BlueprintType)
class DEMO_API UDialogDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (TitleProperty = "content", ToolTip = "Array index is the node ID. Start at 0. -1 ends the conversation."))
	TArray<FDemoDialogNode> nodes;

	bool applyTo(AActor& manager) const;
};
