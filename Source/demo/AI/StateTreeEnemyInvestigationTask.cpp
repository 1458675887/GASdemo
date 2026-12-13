#include "StateTreeEnemyInvestigationTask.h"

#include "AIController.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnemyTargetingComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"

namespace
{
	constexpr double MinimumStateTime = 0.2;
	constexpr EVisibilityBasedAnimTickOption ReturnAnimTickOption =
		EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	bool IsMoveActive(const FStateTreeEnemyInvestigationTaskData& Data, const UPathFollowingComponent& PathFollowing)
	{
		return Data.MoveId.IsValid() && PathFollowing.GetCurrentRequestId() == Data.MoveId &&
			PathFollowing.GetStatus() != EPathFollowingStatus::Idle;
	}

	void StopInvestigationMove(FStateTreeEnemyInvestigationTaskData& Data)
	{
		if (AAIController* Controller = Data.Controller.Get())
		{
			if (UPathFollowingComponent* PathFollowing = Controller->GetPathFollowingComponent();
				PathFollowing && IsMoveActive(Data, *PathFollowing))
			{
				PathFollowing->AbortMove(*Controller, FPathFollowingResultFlags::ForcedScript, Data.MoveId);
			}
		}
		Data.MoveId = FAIRequestID::InvalidRequest;
	}
}

EStateTreeRunStatus FStateTreeEnemyInvestigationTask::EnterState(
	FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	APawn* Pawn = Cast<APawn>(Data.Actor);
	UEnemyTargetingComponent* Targeting = Pawn ? Pawn->FindComponentByClass<UEnemyTargetingComponent>() : nullptr;
	AAIController* Controller = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!Targeting || !Controller)
	{
		return EStateTreeRunStatus::Failed;
	}

	Data.StartedAt = Pawn->GetWorld()->GetTimeSeconds();
	Data.LookStartedAt = -1.0;
	Data.Controller = Controller;
	Data.Destination = Data.bReturnHome ? Targeting->GetHomeLocation() : Targeting->GetLastSeenLocation();
	FAIMoveRequest Request(Data.bReturnHome ? Targeting->GetHomeNavLocation() : Targeting->GetLastSeenNavLocation());
	Request.SetAcceptanceRadius(Data.acceptanceRadius)
		.SetReachTestIncludesAgentRadius(false)
		.SetUsePathfinding(true)
		.SetAllowPartialPath(true)
		.SetRequireNavigableEndLocation(false)
		.SetProjectGoalLocation(true);
	const FPathFollowingRequestResult Result = Controller->MoveTo(Request);
	Data.MoveId = Result.MoveId;
	Data.bMoveRejected = Result.Code == EPathFollowingRequestResult::Failed;
	if (Data.bReturnHome && Result.Code == EPathFollowingRequestResult::RequestSuccessful)
	{
		ACharacter* Character = Cast<ACharacter>(Pawn);
		if (Character && Character->GetMesh() && Character->GetCharacterMovement())
		{
			USkeletalMeshComponent& Mesh = *Character->GetMesh();
			UCharacterMovementComponent& Movement = *Character->GetCharacterMovement();
			Data.ReturningCharacter = Character;
			Data.PreviousAnimTickOption = Mesh.VisibilityBasedAnimTickOption;
			Data.bPreviousOrientToMovement = Movement.bOrientRotationToMovement;
			Data.bPreviousControllerYaw = Character->bUseControllerRotationYaw;

			// Keep the locomotion pose current while rounding an occluding corner.
			Mesh.VisibilityBasedAnimTickOption = ReturnAnimTickOption;
			Movement.bOrientRotationToMovement = true;
			Character->bUseControllerRotationYaw = false;
		}
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeEnemyInvestigationTask::Tick(FStateTreeExecutionContext& Context, float) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	APawn* Pawn = Cast<APawn>(Data.Actor);
	UEnemyTargetingComponent* Targeting = IsValid(Pawn) ? Pawn->FindComponentByClass<UEnemyTargetingComponent>() : nullptr;
	AAIController* Controller = Data.Controller.Get();
	UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
	if (!Targeting || !PathFollowing)
	{
		if (Targeting && Data.bReturnHome)
		{
			Targeting->ResetSelection();
		}
		return EStateTreeRunStatus::Failed;
	}
	if (Targeting->HasSight() || !Targeting->HasSeenPlayer())
	{
		return EStateTreeRunStatus::Running;
	}

	const double Now = Pawn->GetWorld()->GetTimeSeconds();
	const double Elapsed = Now - Data.StartedAt;
	const bool bMoving = IsMoveActive(Data, *PathFollowing);
	const double Distance = FVector::Dist(Pawn->GetActorLocation(), Data.Destination);
	if (Data.bReturnHome)
	{
		Targeting->DrawAwareness(TEXT("ReturnHome"));
		if (Elapsed >= MinimumStateTime && (Distance <= Data.acceptanceRadius ||
			(!bMoving && Distance <= 150.0) || Elapsed >= Data.returnTimeout))
		{
			Targeting->ResetSelection();
			return EStateTreeRunStatus::Succeeded;
		}
		return EStateTreeRunStatus::Running;
	}

	Targeting->DrawAwareness(Data.LookStartedAt < 0.0 ? TEXT("SearchLKP") : TEXT("SearchLKP: LookAround"));
	if (Data.bMoveRejected)
	{
		return Elapsed >= MinimumStateTime ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
	}
	if (Data.LookStartedAt < 0.0 &&
		(!bMoving || Distance <= Data.acceptanceRadius || Elapsed >= Data.searchTimeout - Data.lookAroundDuration))
	{
		StopInvestigationMove(Data);
		Targeting->SetArrivedAtLKP(Distance <= 150.0);
		Data.LookStartedAt = Now;
		Data.InitialYaw = Pawn->GetActorRotation().Yaw;
	}
	if (Data.LookStartedAt >= 0.0)
	{
		const double LookElapsed = Now - Data.LookStartedAt;
		if (Elapsed >= MinimumStateTime && (LookElapsed >= Data.lookAroundDuration || Elapsed >= Data.searchTimeout))
		{
			return EStateTreeRunStatus::Succeeded;
		}
		const double Alpha = Data.lookAroundDuration > 0.0f ? LookElapsed / Data.lookAroundDuration : 0.0;
		const float Yaw = Data.InitialYaw + 65.0f * FMath::Sin(2.0 * UE_DOUBLE_PI * Alpha);
		const FRotator Rotation(0.0, Yaw, 0.0);
		Controller->SetControlRotation(Rotation);
		Pawn->SetActorRotation(Rotation);
	}
	return EStateTreeRunStatus::Running;
}

void FStateTreeEnemyInvestigationTask::ExitState(
	FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	StopInvestigationMove(Data);
	if (ACharacter* Character = Data.ReturningCharacter.Get())
	{
		if (USkeletalMeshComponent* Mesh = Character->GetMesh();
			Mesh && Mesh->VisibilityBasedAnimTickOption == ReturnAnimTickOption)
		{
			Mesh->VisibilityBasedAnimTickOption = Data.PreviousAnimTickOption;
		}
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
			Movement && Movement->bOrientRotationToMovement)
		{
			Movement->bOrientRotationToMovement = Data.bPreviousOrientToMovement;
		}
		if (!Character->bUseControllerRotationYaw)
		{
			Character->bUseControllerRotationYaw = Data.bPreviousControllerYaw;
		}
	}
	Data.ReturningCharacter.Reset();
}
