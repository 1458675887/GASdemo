#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "StatusMovementModifierComponent.generated.h"

class UAbilitySystemComponent;
class UCharacterMovementComponent;

UCLASS(ClassGroup=(Demo), meta=(BlueprintSpawnableComponent))
class DEMO_API UStatusMovementModifierComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStatusMovementModifierComponent();

	UPROPERTY(EditAnywhere, Category="Status", meta=(ClampMin="0.05", ClampMax="1.0"))
	float freezeSpeedMultiplier = 0.5f;

	UPROPERTY(EditAnywhere, Category="Status")
	FGameplayTag freezeTag;

	UPROPERTY(EditAnywhere, Category="Status")
	bool bAffectCrouchSpeed = true;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool BindAbilitySystem();
	void OnFreezeTagChanged(FGameplayTag Tag, int32 Count);
	void ApplyFreeze(bool bShouldFreeze);
	void RefreshFrozenSpeed();

	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	TWeakObjectPtr<UCharacterMovementComponent> Movement;
	FDelegateHandle FreezeTagHandle;
	FGameplayTag BoundFreezeTag;
	float BaseWalkSpeed = 0.0f;
	float BaseCrouchSpeed = 0.0f;
	bool bFrozen = false;
	bool bScalingCrouch = false;
	bool bRetryAbilitySystem = false;
};
