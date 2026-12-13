#include "CombatHitLibrary.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "../Effects/DashDodgeEffect.h"

void UCombatHitLibrary::beginDashDodge(UGameplayAbility* ability)
{
	UAbilitySystemComponent* ASC = ability ? ability->GetAbilitySystemComponentFromActorInfo() : nullptr;
	if (ASC && ASC->IsOwnerActorAuthoritative())
	{
		const FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
		ASC->ApplyGameplayEffectToSelf(GetDefault<UDashDodgeEffect>(), 1.f, Context);
	}
}

bool UCombatHitLibrary::isDodging(const UAbilitySystemComponent* target)
{
	return target && target->HasMatchingGameplayTag(UDashDodgeEffect::GetDodgeTag());
}
