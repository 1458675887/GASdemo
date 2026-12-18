#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ExperienceRewardEffect.generated.h"

UCLASS()
class DEMO_API UExperienceRewardEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UExperienceRewardEffect();
    static const FName amountName;
};
