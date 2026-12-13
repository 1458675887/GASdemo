#include "EnemyTargetingComponent.h"

#include "AIController.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "DrawDebugHelpers.h"
#include "EnemyChaseBudgetSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"

namespace
{
	TAutoConsoleVariable<int32> DebugEnemyAwareness(TEXT("demo.EnemyAwareness.Debug"), 0,
		TEXT("Draw enemy awareness state and positions."));

	bool IsDead(const UAbilitySystemComponent* ASC)
	{
		static const FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
		return ASC && ASC->HasMatchingGameplayTag(DeadTag);
	}

	bool HasCurrentSightSample(const UAIPerceptionComponent& Perception, const AActor& Target)
	{
		const FActorPerceptionInfo* Info = Perception.GetActorInfo(Target);
		if (!Info)
		{
			return false;
		}
		const FVector SightSample = Info->GetStimulusLocation(UAISense::GetSenseID<UAISense_Sight>());
		// Reject cached sight after a teleport, but record the pawn's actual position.
		return FVector::DistSquared(SightSample, Target.GetActorLocation()) <= FMath::Square(120.0);
	}
}

UEnemyTargetingComponent::UEnemyTargetingComponent()
{
	bWantsInitializeComponent = true;
}

void UEnemyTargetingComponent::InitializeComponent()
{
	Super::InitializeComponent();
	if (!bCapturedHome)
	{
		homeLocation = GetOwner()->GetActorLocation();
		const APawn* Pawn = Cast<APawn>(GetOwner());
		HomeNavLocation = Pawn ? Pawn->GetNavAgentLocation() : homeLocation;
		bCapturedHome = true;
	}
	if (UEnemyChaseBudgetSubsystem* Budget = UEnemyChaseBudgetSubsystem::get(this))
	{
		Budget->RegisterComponent(this);
	}
}

void UEnemyTargetingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEnemyChaseBudgetSubsystem* Budget = UEnemyChaseBudgetSubsystem::get(this))
	{
		Budget->UnregisterComponent(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool UEnemyTargetingComponent::IsLivePlayer(AActor* Actor)
{
	APawn* Pawn = Cast<APawn>(Actor);
	if (!IsValid(Pawn) || !IsValid(Cast<APlayerController>(Pawn->GetController())))
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Pawn);
	return ASC && !IsDead(ASC);
}

AActor* UEnemyTargetingComponent::getSelectedAttackTarget(const AActor* enemy)
{
	const UEnemyTargetingComponent* Selection = IsValid(enemy) ? enemy->FindComponentByClass<UEnemyTargetingComponent>() : nullptr;
	if (!Selection)
	{
		return nullptr;
	}
	return Selection->bAttackLocked
		? (IsLivePlayer(Selection->LockedTarget.Get()) ? Selection->LockedTarget.Get() : nullptr)
		: (Selection->HasSight() ? Selection->GetCurrentTarget() : nullptr);
}

AActor* UEnemyTargetingComponent::GetCurrentTarget() const
{
	return IsLivePlayer(CurrentTarget.Get()) ? CurrentTarget.Get() : nullptr;
}

void UEnemyTargetingComponent::UpdateSelection(AAIController& Controller)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	const double Now = Owner->GetWorld()->GetTimeSeconds();
	if (IsDead(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(CurrentTarget.Get())))
	{
		ResetSelection();
	}
	AActor* Previous = GetCurrentTarget();

	UAIPerceptionComponent* Perception = Controller.GetPerceptionComponent();
	if (!Perception)
	{
		Perception = Owner->FindComponentByClass<UAIPerceptionComponent>();
	}
	TArray<AActor*> SeenActors;
	if (Perception)
	{
		Perception->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), SeenActors);
		SeenActors.RemoveAll([Perception](const AActor* Candidate)
		{
			return !IsValid(Candidate) || !HasCurrentSightSample(*Perception, *Candidate);
		});
	}

	const bool bStillVisible = Previous && SeenActors.Contains(Previous);
	const FVector Origin = Owner->GetActorLocation();
	const float Ratio = FMath::Clamp(switchDistanceRatio, 0.0f, 1.0f);
	double BestDistance = bStillVisible ? FVector::DistSquared(Origin, Previous->GetActorLocation()) * FMath::Square(Ratio) : TNumericLimits<double>::Max();
	AActor* Selected = bStillVisible ? Previous : nullptr;
	if (!bAttackLocked && (!bStillVisible || Now >= NextSelectionTime))
	{
		NextSelectionTime = Now + FMath::Max(selectionInterval, 0.05f);
		for (AActor* Candidate : SeenActors)
		{
			if (Candidate == Previous || !IsLivePlayer(Candidate))
			{
				continue;
			}
			const double Distance = FVector::DistSquared(Origin, Candidate->GetActorLocation());
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Selected = Candidate;
			}
		}
	}

	bHasSight = Selected != nullptr;
	if (Selected)
	{
		CurrentTarget = Selected;
		bHasSeenPlayer = true;
		bArrivedAtLKP = false;
		lastKnownLocation = Selected->GetActorLocation();
		LastSeenNavLocation = CastChecked<APawn>(Selected)->GetNavAgentLocation();
		LastSeenTime = Now;
	}
}

bool UEnemyTargetingComponent::IsWithinSightGrace() const
{
	return bHasSeenPlayer && !bHasSight && GetWorld()->GetTimeSeconds() - LastSeenTime < loseSightGrace;
}

void UEnemyTargetingComponent::DrawAwareness(const TCHAR* StateName) const
{
#if ENABLE_DRAW_DEBUG
	if (DebugEnemyAwareness.GetValueOnGameThread() == 0)
	{
		return;
	}
	DrawDebugSphere(GetWorld(), homeLocation, 60.0f, 12, FColor::Blue);
	if (bHasSeenPlayer)
	{
		DrawDebugSphere(GetWorld(), lastKnownLocation, 40.0f, 12, FColor::Yellow);
	}
	DrawDebugString(GetWorld(), GetOwner()->GetActorLocation() + FVector(0, 0, 110),
		FString::Printf(TEXT("%s | LOS: %d"), StateName, bHasSight), nullptr, FColor::White, 0.0f, true);
#endif
}

bool UEnemyTargetingComponent::LockAttackTarget(AActor* Target)
{
	if (bAttackLocked || !Target || Target != GetCurrentTarget() || !HasSight())
	{
		return false;
	}
	LockedTarget = Target;
	bAttackLocked = true;
	return true;
}

void UEnemyTargetingComponent::UnlockAttackTarget()
{
	bAttackLocked = false;
	LockedTarget.Reset();
	NextSelectionTime = 0.0;
}

void UEnemyTargetingComponent::ResetSelection()
{
	UnlockAttackTarget();
	CurrentTarget.Reset();
	bHasSight = false;
	bHasSeenPlayer = false;
	bArrivedAtLKP = false;
	lastKnownLocation = FVector::ZeroVector;
	LastSeenNavLocation = FVector::ZeroVector;
	LastSeenTime = 0.0;
}
