#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "DemoHealEffect.generated.h"

UCLASS(Blueprintable)
class DEMO_API UDemoHealEffect : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UDemoHealEffect();
	static const FName amountName;
};
