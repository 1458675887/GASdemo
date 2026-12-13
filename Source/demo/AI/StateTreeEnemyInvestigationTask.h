#pragma once

#include "AITypes.h"
#include "StateTreeTaskBase.h"
#include "StateTreeEnemyInvestigationTask.generated.h"

class AActor;
class AAIController;
class ACharacter;
enum class EVisibilityBasedAnimTickOption : uint8;

USTRUCT()
struct FStateTreeEnemyInvestigationTaskData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bReturnHome = false;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "100", ClampMax = "150", Units = "cm"))
	float acceptanceRadius = 120.0f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.2", ClampMax = "6", Units = "s"))
	float searchTimeout = 6.0f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.2", ClampMax = "15", Units = "s"))
	float returnTimeout = 15.0f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0", ClampMax = "1.5", Units = "s"))
	float lookAroundDuration = 1.0f;

	TWeakObjectPtr<AAIController> Controller;
	TWeakObjectPtr<ACharacter> ReturningCharacter;
	EVisibilityBasedAnimTickOption PreviousAnimTickOption{};
	bool bPreviousOrientToMovement = false;
	bool bPreviousControllerYaw = false;
	FAIRequestID MoveId;
	FVector Destination = FVector::ZeroVector;
	double StartedAt = 0.0;
	double LookStartedAt = -1.0;
	float InitialYaw = 0.0f;
	bool bMoveRejected = false;
};

USTRUCT(meta = (DisplayName = "Enemy Search or Return Home", Category = "Demo|AI"))
struct DEMO_API FStateTreeEnemyInvestigationTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FStateTreeEnemyInvestigationTaskData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const override;
};
