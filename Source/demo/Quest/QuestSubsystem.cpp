// Fill out your copyright notice in the Description page of Project Settings.

#include "QuestSubsystem.h"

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
	if (IsValid(QuestManager))
	{
		return QuestManager;
	}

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
		QuestWidget->SetManager(QuestManager, ActiveImplementation);
	}

	QuestWidget->AddToViewport(50);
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
