#include "DemoHealEffect.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"

const FName UDemoHealEffect::amountName(TEXT("ItemHealing"));

UDemoHealEffect::UDemoHealEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	FSetByCallerFloat value;
	value.DataName = amountName;
	auto& modifier = Modifiers.AddDefaulted_GetRef();
	modifier.Attribute = UBasicAttributeSet::GetHealthAttribute();
	modifier.ModifierOp = EGameplayModOp::Additive;
	modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(value);
}
