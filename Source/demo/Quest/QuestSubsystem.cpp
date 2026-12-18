// Fill out your copyright notice in the Description page of Project Settings.

#include "QuestSubsystem.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "../Story/PlayerStorySubsystem.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "TimerManager.h"
#include "../Story/DemoMessageSubsystem.h"
#include "Engine/GameInstance.h"

#include "AstroQuestManagerBase.h"
#include "DemoQuestManager.h"
#include "AstroQuestWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"

namespace
{
	const TCHAR* DefaultQuestWidget = TEXT("/AstroQuest/UI/WBP_Quest.WBP_Quest_C");
	const TCHAR* DefaultQuestUIContext = TEXT("/Game/GameplayAbilitySystem/Input/IMC_QuestUI.IMC_QuestUI");
}

AAstroQuestManagerBase* UQuestSubsystem::EnsureQuestManager(
	TSubclassOf<AAstroQuestManagerBase> ManagerClass,
	EAstroQuestImplementation Implementation)
{
	if (IsValid(QuestManager) && QuestManager->GetWorld() == GetWorld())
	{
		return QuestManager;
	}

	QuestWidget = nullptr;
	CachedPlayerController = nullptr;
	bUIContextRegistered = false;
	return SpawnManager(ManagerClass, Implementation);
}

AAstroQuestManagerBase* UQuestSubsystem::SpawnManager(
	TSubclassOf<AAstroQuestManagerBase> ManagerClass,
	EAstroQuestImplementation Implementation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UClass* ClassToSpawn = ManagerClass.Get();
	ActiveImplementation = Implementation;
	if (!ClassToSpawn)
	{
		ActiveImplementation = EAstroQuestImplementation::NativeCpp;
		ClassToSpawn = ADemoQuestManager::StaticClass();
	}

	FActorSpawnParameters Params;
	if (auto* local = World->GetFirstLocalPlayerFromController())
		Params.Owner = local->GetPlayerController(World);
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	QuestManager = World->SpawnActor<AAstroQuestManagerBase>(ClassToSpawn, FTransform::Identity, Params);
	if (!QuestManager)
	{
		UE_LOG(LogTemp, Error, TEXT("[Quest] Failed to spawn the quest manager."));
		return nullptr;
	}

	QuestManager->InitializeDemo();
	if (!QuestManager->Quests.IsEmpty())
	{
		QuestManager->EnsureDemoData();
	}
	UE_LOG(LogTemp, Display, TEXT("[Quest] Manager ready: class=%s visible=%d"),
		*QuestManager->GetClass()->GetName(),
		QuestManager->QueryVisibleQuests(EAstroQuestCategory::Main).Num() +
			QuestManager->QueryVisibleQuests(EAstroQuestCategory::Side).Num());
	return QuestManager;
}

UAstroQuestWidget* UQuestSubsystem::CreateWidgetFor(
	APlayerController* PlayerController,
	TSubclassOf<UAstroQuestWidget> WidgetClass)
{
	if (!EnsureQuestManager(nullptr, ActiveImplementation))
		return nullptr;
	if (IsValid(QuestWidget) && QuestWidget->IsInViewport())
	{
		return QuestWidget;
	}

	if (!IsValid(QuestWidget))
	{
		UClass* ClassToUse = WidgetClass.Get();
		if (!ClassToUse)
		{
			ClassToUse = LoadClass<UAstroQuestWidget>(nullptr, DefaultQuestWidget);
		}
		if (!ClassToUse)
		{
			UE_LOG(LogTemp, Error, TEXT("[Quest] WBP_Quest not found."));
			return nullptr;
		}

		QuestWidget = CreateWidget<UAstroQuestWidget>(PlayerController, ClassToUse);
		if (QuestWidget)
		{
			QuestWidget->SetManager(EnsureQuestManager(nullptr, ActiveImplementation), ActiveImplementation);
		}
	}

	if (!QuestWidget)
	{
		return nullptr;
	}

	if (IsValid(QuestManager))
	{
		if (auto* demoManager = Cast<ADemoQuestManager>(QuestManager))
			demoManager->syncWallet();
		QuestWidget->SetManager(QuestManager, ActiveImplementation);
	}

	QuestWidget->AddToViewport(50);
	if (IsValid(QuestManager))
		QuestManager->SetOwner(PlayerController);
	QuestWidget->RefreshAll();
	CachedPlayerController = PlayerController;
	ApplyInputMode(PlayerController, true);
	SetUIContextRegistered(PlayerController, true);
	return QuestWidget;
}

UAstroQuestWidget* UQuestSubsystem::ShowQuestUI(
	APlayerController* PlayerController,
	TSubclassOf<UAstroQuestWidget> WidgetClass)
{
	APlayerController* Target = PlayerController;
	if (!Target)
	{
		Target = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	}
	if (!Target)
	{
		return nullptr;
	}

	return CreateWidgetFor(Target, WidgetClass);
}

void UQuestSubsystem::HideQuestUI()
{
	if (!IsValid(QuestWidget))
	{
		return;
	}

	QuestWidget->RemoveFromParent();
	SetUIContextRegistered(CachedPlayerController, false);
	ApplyInputMode(CachedPlayerController, false);
}

UAstroQuestWidget* UQuestSubsystem::ToggleQuestUI(
	APlayerController* PlayerController,
	TSubclassOf<UAstroQuestWidget> WidgetClass)
{
	if (IsQuestUIVisible())
	{
		HideQuestUI();
		return QuestWidget;
	}

	return ShowQuestUI(PlayerController, WidgetClass);
}

bool UQuestSubsystem::IsQuestUIVisible() const
{
	return IsValid(QuestWidget) && QuestWidget->IsInViewport();
}

void UQuestSubsystem::ApplyInputMode(APlayerController* PlayerController, bool bUIVisible)
{
	if (!IsValid(PlayerController))
	{
		return;
	}

	if (bUIVisible)
	{
		bSavedShowMouseCursor = PlayerController->bShowMouseCursor;
		bSavedIgnoreMoveInput = PlayerController->IsMoveInputIgnored();
		bSavedIgnoreLookInput = PlayerController->IsLookInputIgnored();

		PlayerController->bShowMouseCursor = true;
		//PlayerController->SetIgnoreMoveInput(true);    // 禁止移动
		PlayerController->SetIgnoreLookInput(true);

		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerController->SetInputMode(InputMode);
	}
	else
	{
		PlayerController->bShowMouseCursor = bSavedShowMouseCursor;
		PlayerController->SetIgnoreMoveInput(bSavedIgnoreMoveInput);
		PlayerController->SetIgnoreLookInput(bSavedIgnoreLookInput);
		PlayerController->SetInputMode(FInputModeGameOnly());
	}
}

void UQuestSubsystem::SetQuestUIContext(UInputMappingContext* InContext)
{
	if (bUIContextRegistered)
	{
		SetUIContextRegistered(CachedPlayerController, false);
	}
	QuestUIContext = InContext;
}

UInputMappingContext* UQuestSubsystem::ResolveUIContext()
{
	if (IsValid(QuestUIContext))
	{
		return QuestUIContext;
	}

	QuestUIContext = LoadObject<UInputMappingContext>(nullptr, DefaultQuestUIContext);
	if (!QuestUIContext)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Quest] IMC_QuestUI not found, UI-only keys fall back to the gameplay contexts."));
	}
	return QuestUIContext;
}

void UQuestSubsystem::SetUIContextRegistered(APlayerController* PlayerController, bool bRegister)
{
	if (bRegister == bUIContextRegistered)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = IsValid(PlayerController) ? PlayerController->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer
		? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()
		: nullptr;
	if (!InputSubsystem)
	{
		return;
	}

	UInputMappingContext* Context = ResolveUIContext();
	if (!Context)
	{
		return;
	}

	if (bRegister)
	{
		// Higher priority than the gameplay contexts (0) so the UI keys win while the panel is open.
		// The default options ignore keys that are already held, which avoids an immediate re-trigger.
		InputSubsystem->AddMappingContext(Context, QuestUIContextPriority);
	}
	else
	{
		InputSubsystem->RemoveMappingContext(Context);
	}
	bUIContextRegistered = bRegister;
}

void UQuestSubsystem::ReportQuestEvent(EAstroObjectiveType EventType, FName TargetId, int32 Count)
{
	AAstroQuestManagerBase* Manager = EnsureQuestManager(nullptr, ActiveImplementation);
	if (!Manager)
	{
		return;
	}

	FText Feedback;
	Manager->ReportEvent(EventType, TargetId, FMath::Max(1, Count), Feedback);
	if (IsQuestUIVisible())
	{
		QuestWidget->RefreshAll();
	}
}

bool UQuestSubsystem::AcceptQuest(FName QuestId)
{
	AAstroQuestManagerBase* Manager = EnsureQuestManager(nullptr, ActiveImplementation);
	if (!Manager)
	{
		return false;
	}

	FText Feedback;
	const bool bAccepted = Manager->AcceptQuest(QuestId, Feedback);
	if (IsQuestUIVisible())
	{
		QuestWidget->RefreshAll();
	}
	return bAccepted;
}

bool UQuestSubsystem::ClaimQuestReward(FName QuestId)
{
	AAstroQuestManagerBase* Manager = EnsureQuestManager(nullptr, ActiveImplementation);
	if (!Manager)
	{
		return false;
	}

	FText Feedback;
	const bool bClaimed = Manager->ClaimReward(QuestId, Feedback);
	if (IsQuestUIVisible())
	{
		QuestWidget->RefreshAll();
	}
	return bClaimed;
}

void UQuestSubsystem::ResetQuests()
{
	// Ensure the manager exists first, so a reset pressed before the UI was ever opened
	// still builds a fresh quest state instead of silently doing nothing.
	AAstroQuestManagerBase* Manager = EnsureQuestManager(nullptr, ActiveImplementation);
	if (!Manager)
	{
		return;
	}

	Manager->ResetAllQuests();
	if (IsQuestUIVisible())
	{
		QuestWidget->RefreshAll();
	}
}

void UQuestSubsystem::Initialize(FSubsystemCollectionBase& collection)
{
	Super::Initialize(collection);
	GetGameInstance()->GetOnPawnControllerChanged().AddDynamic(this, &ThisClass::pawnChanged);
	collection.InitializeDependency<UDemoMessageSubsystem>();
	GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>()->messages.AddUObject(this, &ThisClass::receive);
}

void UQuestSubsystem::Deinitialize()
{
	unbindConditions();
	GetGameInstance()->GetOnPawnControllerChanged().RemoveDynamic(this, &ThisClass::pawnChanged);
	if (auto* bus = GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>())
		bus->messages.RemoveAll(this);
	Super::Deinitialize();
}

void UQuestSubsystem::storeProgress(const TArray<FAstroQuestRuntime>& state)
{
	travelState = state;
	if (!state.IsEmpty())
	{
		unbindConditions();
		SetUIContextRegistered(CachedPlayerController, false);
		if (IsValid(QuestWidget))
			QuestWidget->RemoveFromParent();
		QuestWidget = nullptr;
		CachedPlayerController = nullptr;
		QuestManager = nullptr;
	}
}

void UQuestSubsystem::restoreProgress(TArray<FAstroQuestRuntime>& state) const
{
	for (auto& runtime : state)
	{
		const auto* saved = travelState.FindByPredicate([&](const auto& item) { return item.QuestId == runtime.QuestId; });
		if (saved && saved->Progress.Num() == runtime.Progress.Num())
			runtime = *saved;
	}
}

void UQuestSubsystem::receive(FGameplayTag event, APawn* player, AActor* target, FName targetId)
{
	if (!player || player->GetWorld() != GetWorld())
		return;
	auto* manager = Cast<ADemoQuestManager>(EnsureQuestManager());
	if (!manager)
		return;
	manager->SetOwner(player->GetController());
	manager->acceptEvent(event, targetId);
	if (event == FGameplayTag::RequestGameplayTag(TEXT("Event.Dialog.Completed")))
		ReportQuestEvent(EAstroObjectiveType::Talk, targetId);
	else if (event == FGameplayTag::RequestGameplayTag(TEXT("Event.Item.PickedUp")))
		ReportQuestEvent(EAstroObjectiveType::Collect, targetId);
	else if (event == FGameplayTag::RequestGameplayTag(TEXT("Event.Combat.EnemyKilled")))
		manager->enemyKilled(target, targetId);
	if (IsQuestUIVisible())
		QuestWidget->RefreshAll();
}

void UQuestSubsystem::pawnChanged(APawn* pawn, AController* controller)
{
	auto* pc = Cast<APlayerController>(controller);
	if (!pawn || !pc || !pc->IsLocalController() || !pawn->HasAuthority())
		return;

	// Wait for possession, ability initialization and level restoration after travel.
	pawn->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
		[this, weakPawn = TWeakObjectPtr<APawn>(pawn)]()
	{
		if (weakPawn.IsValid() && weakPawn->GetWorld() == GetWorld())
			bindConditions(weakPawn.Get());
	}));
}

void UQuestSubsystem::bindConditions(APawn* pawn)
{
	auto* pc = GetGameInstance()->GetFirstLocalPlayerController();
	if (!pc || pc->GetPawn() != pawn)
		return;
	unbindConditions();
	observedStory = UPlayerStorySubsystem::from(pc);
	if (observedStory.IsValid())
		observedStory->flagsChanged.AddUObject(this, &ThisClass::conditionsChanged);
	observedASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn);
	if (observedASC.IsValid())
		observedASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetLevelAttribute())
			.AddUObject(this, &ThisClass::levelChanged);
	if (auto* manager = EnsureQuestManager())
	{
		manager->SetOwner(pc);
		conditionsChanged();
	}
}

void UQuestSubsystem::unbindConditions()
{
	if (observedStory.IsValid())
		observedStory->flagsChanged.RemoveAll(this);
	if (observedASC.IsValid())
		observedASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetLevelAttribute()).RemoveAll(this);
	observedStory.Reset();
	observedASC.Reset();
}

void UQuestSubsystem::levelChanged(const FOnAttributeChangeData& change)
{
	if (change.NewValue != change.OldValue)
		conditionsChanged();
}

void UQuestSubsystem::conditionsChanged()
{
	if (auto* manager = Cast<ADemoQuestManager>(QuestManager))
	{
		manager->updateAvailability();
		if (IsQuestUIVisible())
			QuestWidget->RefreshAll();
	}
}
