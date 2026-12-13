#include "DashDodgeEffect.h"

#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_State_Dodging, "State.Dodging");

UDashDodgeEffect::UDashDodgeEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(0.2f));

	FInheritedTagContainer GrantedTags;
	GrantedTags.Added.AddTag(GetDodgeTag());
	UTargetTagsGameplayEffectComponent* TagComponent = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("DodgeTags"));
	GEComponents.Add(TagComponent);
	TagComponent->SetAndApplyTargetTagChanges(GrantedTags);
}

FGameplayTag UDashDodgeEffect::GetDodgeTag()
{
	return TAG_State_Dodging;
}
