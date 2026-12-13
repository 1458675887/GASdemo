#include "StateTreeEnemyCombatEvaluator.h"

#include "AIController.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "EnemyTargetingComponent.h"
#include "GameFramework/Pawn.h"
#include "StateTreeExecutionContext.h"

void FStateTreeEnemyCombatEvaluator::TreeStart(FStateTreeExecutionContext& Context) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.bHasTarget = false;
	Tick(Context, 0.0f);
}

void FStateTreeEnemyCombatEvaluator::TreeStop(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (IsValid(Data.Actor))
	{
		if (UEnemyTargetingComponent* Targeting = Data.Actor->FindComponentByClass<UEnemyTargetingComponent>())
		{
			Targeting->ResetSelection();
		}
	}
}

void FStateTreeEnemyCombatEvaluator::Tick(FStateTreeExecutionContext& Context, float) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const APawn* Pawn = Cast<APawn>(Data.Actor);
	Data.controller = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	UEnemyTargetingComponent* Targeting = IsValid(Pawn) ? Pawn->FindComponentByClass<UEnemyTargetingComponent>() : nullptr;
	static const FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
	const UAbilitySystemComponent* OwnerASC = Pawn ? UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Data.Actor) : nullptr;
	Data.bIsDead = OwnerASC && OwnerASC->HasMatchingGameplayTag(DeadTag);
	const bool bCanTarget = Targeting && Data.controller && Pawn->HasAuthority() && OwnerASC && !Data.bIsDead;
	if (bCanTarget)
	{
		Targeting->UpdateSelection(*Data.controller);
	}
	else if (Targeting)
	{
		Targeting->ResetSelection();
	}

	const bool bAware = bCanTarget && Targeting->IsChaseBudgetGranted();
	Data.bHasLOS = bAware && Targeting->HasSight();
	Data.bHasSeenPlayer = bAware && Targeting->HasSeenPlayer();
	Data.bArrivedAtLKP = bAware && Targeting->HasArrivedAtLKP();
	Data.homeLocation = Targeting ? Targeting->GetHomeLocation() : FVector::ZeroVector;
	Data.lastKnownLocation = Targeting ? Targeting->GetLastSeenLocation() : FVector::ZeroVector;
	const bool bWithinGrace = bAware && Targeting->IsWithinSightGrace();
	Data.bShouldSearch = Data.bHasSeenPlayer && !Data.bHasLOS && !bWithinGrace;
	if (Targeting && !Data.bShouldSearch)
	{
		Targeting->DrawAwareness(Data.bIsDead ? TEXT("Dead") :
			(Data.bHasLOS || bWithinGrace ? TEXT("Combat") : TEXT("Idle")));
	}

	if (AActor* Player = (Data.bHasLOS || bWithinGrace) ? Targeting->GetCurrentTarget() : nullptr)
	{
		const float Hysteresis = FMath::Clamp(Data.distanceHysteresis, 0.0f, Data.meleeEngageDistance);
		const float Offset = Data.target == Player ? (Data.bPreferRanged ? -Hysteresis : Hysteresis) : 0.0f;
		Data.targetLocation = Targeting->GetLastSeenNavLocation();
		if (Data.bHasLOS)
		{
			Data.bPreferRanged = FVector::DistSquared(Pawn->GetActorLocation(), Data.lastKnownLocation)
				> FMath::Square(Data.meleeEngageDistance + Offset);
		}
		Data.target = Player;
		Data.bHasTarget = true;
		return;
	}
	Data.target = nullptr;
	Data.targetLocation = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	Data.bHasTarget = false;
	Data.bPreferRanged = false;
}
