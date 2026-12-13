#pragma once

#include "StateTreeEvaluatorBase.h"
#include "StateTreeEnemyCombatEvaluator.generated.h"

class AActor;
class AAIController;

USTRUCT()
struct FStateTreeEnemyCombatEvaluatorData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0", Units = "cm"))
	float meleeEngageDistance = 600.0f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0", Units = "cm"))
	float meleeAttackRange = 150.0f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0", Units = "cm"))
	float distanceHysteresis = 50.0f;

	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bRangedFallbackToMelee = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	TObjectPtr<AActor> target;

	UPROPERTY(VisibleAnywhere, Category = Output)
	TObjectPtr<AAIController> controller;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bHasTarget = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bHasLOS = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bHasSeenPlayer = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bShouldSearch = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bArrivedAtLKP = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bIsDead = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	FVector homeLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, Category = Output)
	FVector lastKnownLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, Category = Output)
	bool bPreferRanged = false;

	UPROPERTY(VisibleAnywhere, Category = Output)
	FVector targetLocation = FVector::ZeroVector;
};

USTRUCT(meta = (DisplayName = "Enemy Combat Distance", Category = "Demo|Combat"))
struct DEMO_API FStateTreeEnemyCombatEvaluator : public FStateTreeEvaluatorCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FStateTreeEnemyCombatEvaluatorData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual void TreeStart(FStateTreeExecutionContext& Context) const override;
	virtual void Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void TreeStop(FStateTreeExecutionContext& Context) const override;
};
