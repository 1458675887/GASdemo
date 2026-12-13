#pragma once

#include "GameplayAbilitySpecHandle.h"
#include "StateTreeTaskBase.h"
#include "StateTreeCastAbilityTask.generated.h"

class AActor;
class AAIController;
class UGameplayAbility;

USTRUCT()
struct FStateTreeCastAbilityTaskData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = Input)
	TObjectPtr<AActor> target;

	UPROPERTY(EditAnywhere, Category = Parameter)
	TArray<TSubclassOf<UGameplayAbility>> candidates;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.3", Units = "s"))
	float minimumCastInterval = 0.3f;

	UPROPERTY(Transient)
	FGameplayAbilitySpecHandle ActiveAbility;

	TWeakObjectPtr<AAIController> FocusController;
	TWeakObjectPtr<AActor> LockedTarget;
	bool bRequiresSight = false;
	double EarliestCompletion = 0.0;
};

USTRUCT(meta = (DisplayName = "Cast Available Ability (GAS)", Category = "Demo|Combat"))
struct DEMO_API FStateTreeCastAbilityTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FStateTreeCastAbilityTaskData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
