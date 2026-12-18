#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PlayerLevelRow.generated.h"

USTRUCT(BlueprintType)
struct DEMO_API FPlayerLevelRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Level", meta=(ClampMin="0", ClampMax="10000000", ToolTip="Row name = current level. XP to next level. Zero marks the level cap."))
    int32 requiredExperience = 0;
};
