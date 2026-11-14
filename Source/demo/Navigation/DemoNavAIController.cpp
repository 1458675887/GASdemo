#include "DemoNavAIController.h"

#include "DemoNavigationLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"

ADemoNavAIController::ADemoNavAIController()
{
	// 追击目标一直在动，用定时器按 RepathInterval 重新下发移动请求就够了；
	// 但朝向要每帧平滑插值，所以这里开 Tick（只在追击时干活，开销很小）。
	PrimaryActorTick.bCanEverTick = true;
	bAttachToPawn = false;
}

void ADemoNavAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateFacing(DeltaSeconds);
}

void ADemoNavAIController::UpdateFacing(float DeltaSeconds)
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || !ChaseTarget.IsValid())
	{
		return;
	}

	// 只看水平方向：玩家跳起来的时候敌人不该抬头。
	FVector ToTarget = ChaseTarget->GetActorLocation() - ControlledPawn->GetActorLocation();
	ToTarget.Z = 0.f;
	if (ToTarget.IsNearlyZero())
	{
		return;
	}

	const FRotator DesiredRotation(0.f, ToTarget.Rotation().Yaw, 0.f);

	// 敌人是战斗姿态（移动组件开了「朝向控制器旋转」），所以先让控制器朝目标，
	// 移动组件会照着这个朝向把角色转过去。
	SetControlRotation(DesiredRotation);

	// 再自己插值一次兜底：不管移动组件的朝向选项怎么设，敌人都会转身面向目标。
	ControlledPawn->SetActorRotation(FMath::RInterpConstantTo(
		ControlledPawn->GetActorRotation(), DesiredRotation, DeltaSeconds, TurnRateDegPerSec));
}

void ADemoNavAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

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
