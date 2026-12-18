#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "DemoUseItemAbility.generated.h"

UCLASS()
class DEMO_API UDemoUseItemAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UDemoUseItemAbility();
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* info,
		const FGameplayAbilityActivationInfo activation, const FGameplayEventData* eventData) override;
};
