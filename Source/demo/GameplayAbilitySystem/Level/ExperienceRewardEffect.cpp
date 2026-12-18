#include "ExperienceRewardEffect.h"
#include "../AttributeSets/BasicAttributeSet.h"

const FName UExperienceRewardEffect::amountName(TEXT("ExperienceReward"));

UExperienceRewardEffect::UExperienceRewardEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    FSetByCallerFloat amount;
    amount.DataName = amountName;
    FGameplayModifierInfo& modifier = Modifiers.AddDefaulted_GetRef();
    modifier.Attribute = UBasicAttributeSet::GetExperienceAttribute();
    modifier.ModifierOp = EGameplayModOp::Additive;
    modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(amount);
}
