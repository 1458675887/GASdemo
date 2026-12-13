#include "StateTreeCastAbilityTask.h"

#include "AIController.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "EnemyTargetingComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FStateTreeCastAbilityTask::EnterState(
	FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.ActiveAbility = FGameplayAbilitySpecHandle();
	if (!IsValid(Data.Actor) || !Data.Actor->HasAuthority() || !IsValid(Data.target))
	{
		return EStateTreeRunStatus::Failed;
	}

	static const FGameplayTag ActiveTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Active"));
	static const FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Data.Actor);
	if (!ASC || !ASC->AbilityActorInfo.IsValid() || ASC->HasMatchingGameplayTag(ActiveTag) || ASC->HasMatchingGameplayTag(DeadTag))
	{
		return EStateTreeRunStatus::Failed;
	}

	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> Available;
	for (TSubclassOf<UGameplayAbility> Class : Data.candidates)
	{
		const FGameplayAbilitySpec* Spec = Class ? ASC->FindAbilitySpecFromClass(Class) : nullptr;
		if (!Spec || Spec->IsActive())
		{
			continue;
		}
		const UGameplayAbility* Ability = Spec->GetPrimaryInstance();
		Ability = Ability ? Ability : Spec->Ability.Get();
		// CanActivateAbility also checks available charges for UChargesAbilityBase.
		if (Ability && Ability->CanActivateAbility(Spec->Handle, ASC->AbilityActorInfo.Get()))
		{
			Available.AddUnique(Spec->Handle);
		}
	}
	if (Available.IsEmpty())
	{
		return EStateTreeRunStatus::Failed;
	}
	UEnemyTargetingComponent* Targeting = Data.Actor->FindComponentByClass<UEnemyTargetingComponent>();
	const FGameplayAbilitySpecHandle Selected = Available[FMath::RandHelper(Available.Num())];
	const FGameplayAbilitySpec* SelectedSpec = ASC->FindAbilitySpecFromHandle(Selected);
	static const FGameplayTag AOETag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.AOEAttack"));
	static const FGameplayTag ProjectileTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.ShootProjectile"));
	const APawn* Pawn = Cast<APawn>(Data.Actor);
	AAIController* Controller = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	if (!SelectedSpec || !SelectedSpec->Ability || !Controller || !Targeting)
	{
		return EStateTreeRunStatus::Failed;
	}
	const FGameplayTagContainer& Tags = SelectedSpec->Ability->GetAssetTags();
	Data.bRequiresSight = Tags.HasTag(AOETag) || Tags.HasTag(ProjectileTag);
	if ((Data.bRequiresSight && !Controller->LineOfSightTo(Data.target)) || !Targeting->LockAttackTarget(Data.target))
	{
		return EStateTreeRunStatus::Failed;
	}

	Data.LockedTarget = Data.target.Get();
	Data.FocusController = Controller;
	Controller->SetFocus(Data.target);
	if (!ASC->TryActivateAbility(Selected))
	{
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
		Data.FocusController.Reset();
		Data.LockedTarget.Reset();
		Targeting->UnlockAttackTarget();
		return EStateTreeRunStatus::Failed;
	}

	Data.ActiveAbility = Selected;
	Data.EarliestCompletion = Data.Actor->GetWorld()->GetTimeSeconds() + FMath::Max(Data.minimumCastInterval, 0.3f);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeCastAbilityTask::Tick(FStateTreeExecutionContext& Context, float) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Data.Actor);
	if (!ASC || !IsValid(Data.Actor) || !Data.Actor->GetWorld())
	{
		return EStateTreeRunStatus::Failed;
	}

	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Data.ActiveAbility);
	AActor* Target = Data.LockedTarget.Get();
	AAIController* Controller = Data.FocusController.Get();
	if (Spec && Spec->IsActive() && (!UEnemyTargetingComponent::IsLivePlayer(Target)
		|| (Data.bRequiresSight && (!Controller || !Controller->LineOfSightTo(Target)))))
	{
		ASC->CancelAbilityHandle(Data.ActiveAbility);
		return EStateTreeRunStatus::Failed;
	}
	const bool bStillCasting = (Spec && Spec->IsActive()) || Data.Actor->GetWorld()->GetTimeSeconds() < Data.EarliestCompletion;
	return bStillCasting ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

void FStateTreeCastAbilityTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.ActiveAbility.IsValid() && IsValid(Data.Actor))
	{
		if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Data.Actor))
		{
			const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Data.ActiveAbility);
			if (Spec && Spec->IsActive())
			{
				ASC->CancelAbilityHandle(Data.ActiveAbility);
			}
		}
		if (UEnemyTargetingComponent* Targeting = Data.Actor->FindComponentByClass<UEnemyTargetingComponent>())
		{
			Targeting->UnlockAttackTarget();
		}
	}
	if (AAIController* Controller = Data.FocusController.Get())
	{
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
	}
	Data.FocusController.Reset();
	Data.LockedTarget.Reset();
	Data.ActiveAbility = FGameplayAbilitySpecHandle();
}
