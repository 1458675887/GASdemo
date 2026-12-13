#include "StateTreeSwitchWeaponTask.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "CoreGlobals.h"
#include "GameFramework/Actor.h"
#include "StateTreeExecutionContext.h"
#include "../Weapons/WeaponDataAsset.h"

namespace
{
	bool IsWeaponEquipped(const FStateTreeSwitchWeaponTaskData& Data)
	{
		const UWeaponDataAsset* Weapon = UWeaponDataAsset::FindForEquippedWeapon(Data.Actor);
		return Weapon && Weapon->ItemId == Data.targetTag.GetTagName();
	}
}

EStateTreeRunStatus FStateTreeSwitchWeaponTask::EnterState(
	FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!IsValid(Data.Actor) || !Data.Actor->HasAuthority() || !Data.targetTag.IsValid())
	{
		return EStateTreeRunStatus::Failed;
	}
	if (IsWeaponEquipped(Data))
	{
		return EStateTreeRunStatus::Succeeded;
	}

	static const FGameplayTag ActiveTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Active"));
	static const FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Data.Actor);
	if (!ASC || ASC->HasMatchingGameplayTag(ActiveTag) || ASC->HasMatchingGameplayTag(DeadTag))
	{
		return EStateTreeRunStatus::Failed;
	}

	// The equip Blueprint uses the original staff event tag. The data asset uses the item ID.
	static const FGameplayTag StaffItemTag = FGameplayTag::RequestGameplayTag(TEXT("Weapon.Magic.Staff"));
	static const FGameplayTag StaffEventTag = FGameplayTag::RequestGameplayTag(TEXT("Weapon.Ranged.Staff"));
	static const FGameplayTag EquipEvent = FGameplayTag::RequestGameplayTag(TEXT("Event.ActivateAbility.EquipWeapon"));
	FGameplayEventData Payload;
	Payload.EventTag = EquipEvent;
	Payload.Instigator = Data.Actor;
	Payload.Target = Data.Actor;
	Payload.TargetTags.AddTag(Data.targetTag == StaffItemTag ? StaffEventTag : Data.targetTag);
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Data.Actor, EquipEvent, Payload);
	if (!IsWeaponEquipped(Data))
	{
		return EStateTreeRunStatus::Failed;
	}

	// Let the state tree start the next action on a later engine frame.
	Data.RequestFrame = GFrameCounter;
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FStateTreeSwitchWeaponTask::Tick(FStateTreeExecutionContext& Context, float) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (GFrameCounter == Data.RequestFrame)
	{
		return EStateTreeRunStatus::Running;
	}
	return IsWeaponEquipped(Data) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}
