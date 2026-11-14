#include "DemoNavAIController.h"

#include "DemoNavigationLibrary.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"

ADemoNavAIController::ADemoNavAIController()
{
	// 追击目标一直在动，用定时器按 RepathInterval 重新下发移动请求就够了，不用每帧 Tick。
	PrimaryActorTick.bCanEverTick = false;
	bAttachToPawn = false;
}

void ADemoNavAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 让 AI 角色像玩家一样「转身再走」：朝向交给 CharacterMovement 按速度方向转，
	// 否则寻路只会平移，看起来像滑步。手动调 ChaseActor 的场合也需要，所以放在追击判断前面。
	if (InPawn)
	{
		InPawn->bUseControllerRotationYaw = false;

		if (UCharacterMovementComponent* MoveComp = InPawn->FindComponentByClass<UCharacterMovementComponent>())
		{
			MoveComp->bOrientRotationToMovement = true;
			MoveComp->bUseControllerDesiredRotation = false;
			if (MoveComp->RotationRate.Yaw <= 0.f)
			{
				MoveComp->RotationRate = FRotator(0.f, 480.f, 0.f);
			}
		}
	}

	if (!bAutoChasePlayer)
	{
		return;
	}

	// 玩家 Pawn 可能还没生成好：先试一次，失败就每 0.5 秒重试，成功即停。
	if (!ChasePlayer())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				AutoChaseRetryHandle,
				FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					if (ChasePlayer())
					{
						if (UWorld* World = GetWorld())
						{
							World->GetTimerManager().ClearTimer(AutoChaseRetryHandle);
						}
					}
				}),
				0.5f, true);
		}
	}
}

void ADemoNavAIController::OnUnPossess()
{
	StopChasing();
	Super::OnUnPossess();
}

bool ADemoNavAIController::IsChasing() const
{
	return ChaseTarget.IsValid();
}

void ADemoNavAIController::ChaseActor(AActor* Target, float InAcceptanceRadius)
{
	if (!Target || !GetPawn())
	{
		StopChasing();
		return;
	}

	ChaseTarget = Target;
	CurrentAcceptanceRadius = InAcceptanceRadius >= 0.f ? InAcceptanceRadius : AcceptanceRadius;
	LastRequestedTargetLocation = FVector::ZeroVector;
	bHasRequestedMove = false;

	IssueMoveRequest();
	StartRepathTimer();
}

bool ADemoNavAIController::ChaseNearestActorWithTag(FName Tag, float SearchRadius)
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return false;
	}

	AActor* Target = UDemoNavigationLibrary::FindNearestActorWithTag(
		this, ControlledPawn->GetActorLocation(), Tag, SearchRadius, ControlledPawn);

	if (!Target)
	{
		return false;
	}

	ChaseActor(Target, -1.f);
	return true;
}

bool ADemoNavAIController::ChasePlayer()
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn || PlayerPawn == GetPawn())
	{
		return false;
	}

	ChaseActor(PlayerPawn, -1.f);
	return true;
}

void ADemoNavAIController::StopChasing()
{
	ResetChaseState();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RepathTimerHandle);
		World->GetTimerManager().ClearTimer(AutoChaseRetryHandle);
	}

	StopMovement();
}

void ADemoNavAIController::ResetChaseState()
{
	ChaseTarget = nullptr;
	bHasRequestedMove = false;
	LastRequestedTargetLocation = FVector::ZeroVector;
	CurrentAcceptanceRadius = 0.f;
}

void ADemoNavAIController::StartRepathTimer()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().SetTimer(
		RepathTimerHandle, this, &ADemoNavAIController::HandleRepath, RepathInterval, true);
}

void ADemoNavAIController::HandleRepath()
{
	if (!ChaseTarget.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RepathTimerHandle);
		}
		return;
	}

	// 目标基本没动就别重复下发请求，省掉反复算路径的开销。
	const FVector TargetLocation = ChaseTarget->GetActorLocation();
	if (bHasRequestedMove
		&& FVector::DistSquared(TargetLocation, LastRequestedTargetLocation) < FMath::Square(RepathMoveThreshold))
	{
		return;
	}

	IssueMoveRequest();
}

void ADemoNavAIController::IssueMoveRequest()
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || !ChaseTarget.IsValid())
	{
		return;
	}

	const float Radius = CurrentAcceptanceRadius > 0.f ? CurrentAcceptanceRadius : AcceptanceRadius;

	const EPathFollowingRequestResult::Type Result = MoveToActor(
		ChaseTarget.Get(),
		Radius,
		true,              // bStopOnOverlap
		true,              // bUsePathfinding
		false,             // bCanStrafe
		nullptr,           // FilterClass
		bAllowPartialPath);

	// 只在第一次下发失败时提示，避免每 0.5 秒刷一条：多半是 NavMesh 没覆盖到目标所在的位置。
	if (Result == EPathFollowingRequestResult::Failed && !bHasRequestedMove)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[DemoNav] %s 追击 %s 失败：找不到可行路径，检查 NavMeshBoundsVolume 是否覆盖了双方所在区域。"),
			*GetNameSafe(GetPawn()), *GetNameSafe(ChaseTarget.Get()));
	}

	bHasRequestedMove = true;
	LastRequestedTargetLocation = ChaseTarget->GetActorLocation();
}
