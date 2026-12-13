#pragma once

#include "GameplayTagContainer.h"
#include "StateTreeTaskBase.h"
#include "StateTreeSwitchWeaponTask.generated.h"

class AActor;

USTRUCT()
struct FStateTreeSwitchWeaponTaskData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (Categories = "Weapon"))
	FGameplayTag targetTag;

	uint64 RequestFrame = 0;
};

USTRUCT(meta = (DisplayName = "Switch Weapon (GAS)", Category = "Demo|Combat"))
struct DEMO_API FStateTreeSwitchWeaponTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FStateTreeSwitchWeaponTaskData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
};
