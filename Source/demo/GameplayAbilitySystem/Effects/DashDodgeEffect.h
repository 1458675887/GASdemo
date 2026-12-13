#pragma once

#include "GameplayEffect.h"
#include "DashDodgeEffect.generated.h"

UCLASS()
class DEMO_API UDashDodgeEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDashDodgeEffect();
	static FGameplayTag GetDodgeTag();
};
