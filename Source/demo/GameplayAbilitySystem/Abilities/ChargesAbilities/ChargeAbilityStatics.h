// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpecHandle.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ChargeAbilityStatics.generated.h"

class UGameplayAbility;
class UAbilitySystemComponent;

/**
 * Small helpers so UI blueprints can show cooldowns without casting abilities.
 *
 * Charge queries use the owning ASC and granted spec, even when the ability object
 * returned by GetGameplayAbilityFromSpecHandle is still the class default object.
 */
UCLASS()
class DEMO_API UChargeAbilityStatics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Remaining cooldown of any ability:
	 *  - charge ability: seconds until the next charge comes back
	 *  - normal ability: the engine cooldown remaining (GetCooldownTimeRemaining)
	 * Returns 0 when nothing is cooling down.
	 */
	UFUNCTION(BlueprintPure, Category = "Charges")
	static float GetCooldownRemaining(const UGameplayAbility* Ability, const UAbilitySystemComponent* abilitySystem, FGameplayAbilitySpecHandle abilityHandle);

	/** True when the granted ability has charge data to display. */
	UFUNCTION(BlueprintPure, Category = "Charges")
	static bool GetChargeInfo(const UGameplayAbility* Ability, const UAbilitySystemComponent* abilitySystem, FGameplayAbilitySpecHandle abilityHandle, int32& OutAvailable, int32& OutMax);

	/**
	 * Remaining cooldown as a 0..1 fraction (1 = just started, 0 = ready).
	 * Used by the vertical cooldown sweep in the HUD; returns 0 when nothing is cooling.
	 */
	UFUNCTION(BlueprintPure, Category = "Charges")
	static float GetCooldownFraction(const UGameplayAbility* Ability, const UAbilitySystemComponent* abilitySystem, FGameplayAbilitySpecHandle abilityHandle);
};
