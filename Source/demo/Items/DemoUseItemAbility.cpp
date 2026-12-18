#include "DemoUseItemAbility.h"
#include "DemoItemDefinition.h"
#include "DemoHealEffect.h"
#include "../UI/DemoInventoryBridge.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "Engine/GameInstance.h"

UDemoUseItemAbility::UDemoUseItemAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerExecution;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationBlockedTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.Dead")));
}

void UDemoUseItemAbility::ActivateAbility(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* info,
	const FGameplayAbilityActivationInfo activation, const FGameplayEventData* eventData)
{
	auto* item = Cast<UDemoItemDefinition>(GetSourceObject(handle, info));
	auto* asc = info->AbilitySystemComponent.Get();
	const auto* stats = asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
	bool applied = false;
	if (item && item->canUse() && info->AvatarActor.IsValid() && stats && stats->GetHealth() > 0 &&
		stats->GetHealth() < stats->GetMaxHealth())
	{
		auto* inventory = info->AvatarActor->GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>();
		auto spec = asc->MakeOutgoingSpec(item->useEffect, 1.f, asc->MakeEffectContext());
		if (inventory && spec.IsValid())
		{
			spec.Data->SetSetByCallerMagnitude(UDemoHealEffect::amountName, item->healing);
			applied = inventory->consumeOne(item->itemId, [&]()
			{
				const float before = stats->GetHealth();
				return asc->ApplyGameplayEffectSpecToSelf(*spec.Data.Get()).WasSuccessfullyApplied() &&
					stats->GetHealth() > before;
			});
		}
	}
	EndAbility(handle, info, activation, true, !applied);
}
