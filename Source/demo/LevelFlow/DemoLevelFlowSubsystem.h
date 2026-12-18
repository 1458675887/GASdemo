#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "DemoLevelFlowSubsystem.generated.h"

class AGameModeBase;
class APlayerController;
class UAbilitySystemComponent;

UCLASS(Config=Game)
class DEMO_API UDemoLevelFlowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	bool BlocksEnemyFriendlyFire() const { return bBlockEnemyFriendlyFire; }

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	struct FPlayerBinding
	{
		TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
		FDelegateHandle PawnChangedHandle;
		FDelegateHandle DeadTagHandle;
	};

	void OnPlayerLogin(AGameModeBase* GameMode, APlayerController* Player);
	void OnPlayerLogout(AGameModeBase* GameMode, AController* Controller);
	void TrackPlayer(APlayerController* Player);
	void OnPawnChanged(APawn* Pawn, TWeakObjectPtr<APlayerController> Player);
	void ClearPlayerAbilityBinding(FPlayerBinding& Binding);
	void OnDeadTagChanged(const FGameplayTag Tag, int32 Count);
	bool IsPartyWiped() const;
	void UpdateReturnTimer();
	void ReturnToStartIfWiped();

	UPROPERTY(Config, EditAnywhere, Category="Level Flow", meta=(ClampMin="0.0"))
	float respawnDelay = 5.0f;

	UPROPERTY(Config, EditAnywhere, Category="Level Flow")
	FName startMapName = TEXT("L_Start");

	UPROPERTY(Config, EditAnywhere, Category="Level Flow")
	TArray<FName> wipeFlowMaps = { TEXT("Lvl_ThirdPerson"), TEXT("L_Level2"), TEXT("L_Level3"), TEXT("L_Level4") };

	UPROPERTY(Config, EditAnywhere, Category="Level Flow")
	TArray<FName> invincibleMaps = { TEXT("L_Level3"), TEXT("L_Level4") };

	UPROPERTY(Config, EditAnywhere, Category="Level Flow")
	TArray<FName> noEnemyFriendlyFireMaps = { TEXT("L_Level3"), TEXT("L_Level4") };

	bool bBlockEnemyFriendlyFire = false;
	TMap<TWeakObjectPtr<APlayerController>, FPlayerBinding> Players;
	FGameplayTag DeadTag;
	FGameplayTag InvincibleTag;
	bool bInvincibleLevel = false;
	bool bWipeFlowEnabled = false;
	FTimerHandle ReturnTimer;
};
