// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AstroQuestTypes.h"
#include "GameplayTagContainer.h"
#include "QuestSubsystem.generated.h"

class AAstroQuestManagerBase;
class APlayerController;
class UAstroQuestWidget;
class UInputMappingContext;

/**
 * Thin integration layer for the AstroQuest plugin.
 *
 * The plugin ships a manager actor (AAstroQuestManagerBase, implemented by BP_QuestManagerV2 or
 * AAstroQuestManagerCpp) and a quest widget (UAstroQuestWidget). Its own demo entry point
 * (AAstroQuestDemoController) also spawns the 3D camp scene and takes over mouse/movement input,
 * which is not what a normal game wants. This subsystem only does the part a game needs:
 *
 *   - spawn + initialize the quest manager once,
 *   - create the quest widget once and hand it the manager (UAstroQuestWidget::SetManager is a
 *     plain C++ function, so Blueprint cannot call it on its own),
 *   - toggle / show / hide the UI (bind this to IA_Quest),
 *   - report gameplay events and accept/claim quests from Blueprint.
 *
 * Everything is self-initializing: the first call that needs the manager or the widget creates
 * them, so Blueprint only needs one node (for example "Toggle Quest UI" on IA_Quest).
 */
UCLASS()
class DEMO_API UQuestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& collection) override;
	virtual void Deinitialize() override;
	void storeProgress(const TArray<FAstroQuestRuntime>& state);
	void restoreProgress(TArray<FAstroQuestRuntime>& state) const;

	// ---------------------------------------------------------------- manager
	/** Spawns and initializes the quest manager if it does not exist yet. Returns the manager. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	AAstroQuestManagerBase* EnsureQuestManager(
		TSubclassOf<AAstroQuestManagerBase> ManagerClass = nullptr,
		EAstroQuestImplementation Implementation = EAstroQuestImplementation::Blueprint);

	UFUNCTION(BlueprintPure, Category = "Quest")
	AAstroQuestManagerBase* GetQuestManager() const { return QuestManager; }

	// ---------------------------------------------------------------- UI
	/** Opens the quest UI if it is closed, closes it if it is open. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	UAstroQuestWidget* ToggleQuestUI(APlayerController* PlayerController, TSubclassOf<UAstroQuestWidget> WidgetClass = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	UAstroQuestWidget* ShowQuestUI(APlayerController* PlayerController, TSubclassOf<UAstroQuestWidget> WidgetClass = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void HideQuestUI();

	UFUNCTION(BlueprintPure, Category = "Quest")
	bool IsQuestUIVisible() const;

	/**
	 * Mapping context that is registered only while the quest UI is open, so its keys (for example
	 * IA_QuestReset on R) take precedence over the combat mapping contexts. Defaults to
	 * /Game/GameplayAbilitySystem/Input/IMC_QuestUI; pass nullptr to restore the default.
	 */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	void SetQuestUIContext(UInputMappingContext* InContext);

	/** Priority of the UI mapping context while it is registered. Higher than the player contexts (0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 QuestUIContextPriority = 100;

	// ---------------------------------------------------------------- gameplay hooks
	/** Call from kills, loot pickups, dialogue ends or trigger volumes. */
	UFUNCTION(BlueprintCallable, Category = "Quest")
	void ReportQuestEvent(EAstroObjectiveType EventType, FName TargetId, int32 Count = 1);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool AcceptQuest(FName QuestId);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	bool ClaimQuestReward(FName QuestId);

	UFUNCTION(BlueprintCallable, Category = "Quest")
	void ResetQuests();

private:
	UFUNCTION()
	void pawnChanged(APawn* pawn, AController* controller);
	void bindConditions(APawn* pawn);
	void unbindConditions();
	void conditionsChanged();
	void levelChanged(const struct FOnAttributeChangeData& change);
	TWeakObjectPtr<class UPlayerStorySubsystem> observedStory;
	TWeakObjectPtr<class UAbilitySystemComponent> observedASC;
	UPROPERTY()
	TArray<FAstroQuestRuntime> travelState;
	void receive(FGameplayTag event, APawn* player, AActor* target, FName targetId);
	AAstroQuestManagerBase* SpawnManager(TSubclassOf<AAstroQuestManagerBase> ManagerClass, EAstroQuestImplementation Implementation);
	UAstroQuestWidget* CreateWidgetFor(APlayerController* PlayerController, TSubclassOf<UAstroQuestWidget> WidgetClass);
	void ApplyInputMode(APlayerController* PlayerController, bool bUIVisible);

	/** Registers (or removes) the UI mapping context on the local player's Enhanced Input subsystem. */
	void SetUIContextRegistered(APlayerController* PlayerController, bool bRegister);

	/** Resolves the UI mapping context, loading the default one on first use. */
	UInputMappingContext* ResolveUIContext();

	UPROPERTY(Transient)
	TObjectPtr<AAstroQuestManagerBase> QuestManager;

	UPROPERTY(Transient)
	TObjectPtr<UAstroQuestWidget> QuestWidget;

	UPROPERTY(Transient)
	TObjectPtr<APlayerController> CachedPlayerController;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> QuestUIContext;

	EAstroQuestImplementation ActiveImplementation = EAstroQuestImplementation::Blueprint;

	bool bUIContextRegistered = false;

	bool bSavedShowMouseCursor = false;
	bool bSavedIgnoreMoveInput = false;
	bool bSavedIgnoreLookInput = false;
};
