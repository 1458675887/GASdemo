#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "CombatHitLibrary.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;

UCLASS()
class DEMO_API UCombatHitLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Combat|Dodge", meta = (DefaultToSelf = "ability"))
	static void beginDashDodge(UGameplayAbility* ability);

	UFUNCTION(BlueprintPure, Category = "Combat|Dodge")
	static bool isDodging(const UAbilitySystemComponent* target);
};
