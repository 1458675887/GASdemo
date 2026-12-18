#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InputCoreTypes.h"
#include "InputHintDataAsset.generated.h"

class UInputAction;

USTRUCT(BlueprintType)
struct DEMO_API FDemoInputHint
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hint")
    FText label;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hint")
    FKey key;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hint", meta=(ToolTip="Optional Enhanced Input action. Key is the fallback."))
    TObjectPtr<UInputAction> action;
};

UCLASS(BlueprintType)
class DEMO_API UInputHintDataAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(TitleProperty="label"))
    TArray<FDemoInputHint> gameplay;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(TitleProperty="label"))
    TArray<FDemoInputHint> shop;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(TitleProperty="label"))
    TArray<FDemoInputHint> backpack;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(TitleProperty="label"))
    TArray<FDemoInputHint> talents;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(TitleProperty="label"))
    TArray<FDemoInputHint> worldMap;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Panels", meta=(TitleProperty="label"))
    TArray<FDemoInputHint> quests;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style")
    FVector2D bottomRightInset = FVector2D(30, 38);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style", meta=(ClampMin="0.5", ClampMax="2"))
    float hintScale = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style")
    FLinearColor accent = FLinearColor(1.f, .73f, .18f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style")
    FLinearColor textColor = FLinearColor(1.f, .94f, .79f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Style")
    FLinearColor background = FLinearColor(.009f, .011f, .018f, .78f);
};
