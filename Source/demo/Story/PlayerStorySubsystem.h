#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "PlayerStorySubsystem.generated.h"

UCLASS()
class DEMO_API UPlayerStorySubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()
public:
	FSimpleMulticastDelegate flagsChanged;
	void changeFlags(const FGameplayTagContainer& add, const FGameplayTagContainer& remove);
	UPROPERTY(BlueprintReadOnly, Category="Story")
	FGameplayTagContainer flags;

	UFUNCTION(BlueprintCallable, Category="Story")
	void setStoryFlag(FGameplayTag flag, bool enabled);

	UFUNCTION(BlueprintPure, Category="Story")
	bool matches(const FGameplayTagContainer& required, const FGameplayTagContainer& blocked) const;

	static UPlayerStorySubsystem* from(APlayerController* controller);

	// The local player survives OpenLevel even when the pawn and PlayerState do not.
	int32 level = 1;
	float experience = 0;
	int32 talentPoints = -1;
	UPROPERTY(Transient)
	TMap<TObjectPtr<UObject>, int32> talentPurchases;
};
