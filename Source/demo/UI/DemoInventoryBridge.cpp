#include "DemoInventoryBridge.h"
#include "InventoryDataAsset.h"

#include "AstroInventoryManagerBase.h"
#include "AstroInventoryManagerCpp.h"
#include "AstroInventoryWidget.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace DemoInventoryBridge
{
	static const TCHAR* InventoryWidgetPath = TEXT("/AstroInventory/UI/WBP_InventoryPanel.WBP_InventoryPanel_C");
	static const TCHAR* InventoryManagerPath = TEXT("/AstroInventory/Blueprint/BP_InventoryManager.BP_InventoryManager_C");
}

// ---------------------------------------------------------------------------
// UDemoInventorySubsystem
// ---------------------------------------------------------------------------

UWorld* UDemoInventorySubsystem::GetTickableGameObjectWorld() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetWorld() : nullptr;
}

TStatId UDemoInventorySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDemoInventorySubsystem, STATGROUP_Tickables);
}

void UDemoInventorySubsystem::EnsureInventoryWidget()
{
	if (InventoryWidget)
	{
		return;
	}

	APlayerController* PlayerController = CachedPlayerController.Get();
	if (!PlayerController)
	{
		return;
	}

	if (!Manager)
	{
		UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}

		UClass* ManagerClass = LoadClass<AAstroInventoryManagerBase>(nullptr, DemoInventoryBridge::InventoryManagerPath);
		EAstroInventoryImplementation Implementation = EAstroInventoryImplementation::Blueprint;
		if (!ManagerClass)
		{
			ManagerClass = AAstroInventoryManagerCpp::StaticClass();
			Implementation = EAstroInventoryImplementation::NativeCpp;
		}

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Manager = World->SpawnActor<AAstroInventoryManagerBase>(ManagerClass, SpawnParameters);
		if (!Manager)
		{
			UE_LOG(LogTemp, Error, TEXT("[DemoInventory] 无法生成背包 Manager"));
			return;
		}
		const UInventoryDataAsset* config = LoadObject<UInventoryDataAsset>(nullptr,
			TEXT("/Game/GameplayAbilitySystem/Data/Inventory/DA_Inventory.DA_Inventory"));
		if (!config)
		{
			Manager->InitializeDemo();
		}
		else if (!config->initializeManager(*Manager))
		{
			Manager->Destroy();
			Manager = nullptr;
			return;
		}
		CachedImplementation = Implementation;
	}

	UClass* WidgetClass = LoadClass<UAstroInventoryWidget>(nullptr, DemoInventoryBridge::InventoryWidgetPath);
	if (!WidgetClass)
	{
		WidgetClass = UAstroInventoryWidget::StaticClass();
	}

	InventoryWidget = CreateWidget<UAstroInventoryWidget>(PlayerController, WidgetClass);
	if (!InventoryWidget)
	{
		UE_LOG(LogTemp, Error, TEXT("[DemoInventory] 无法创建背包面板"));
		return;
	}

	InventoryWidget->SetManager(Manager, CachedImplementation);
	InventoryWidget->SetVisibility(ESlateVisibility::Collapsed);
	InventoryWidget->AddToViewport(100);
}

void UDemoInventorySubsystem::ApplyUIInputMode(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		return;
	}

	PlayerController->bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PlayerController->SetInputMode(InputMode);
}

void UDemoInventorySubsystem::ApplyGameplayInputMode(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		return;
	}

	PlayerController->bShowMouseCursor = false;
	PlayerController->SetInputMode(FInputModeGameOnly());
}

void UDemoInventorySubsystem::OpenInventory(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		PlayerController = CachedPlayerController.Get();
	}
	if (!PlayerController)
	{
		return;
	}

	CachedPlayerController = PlayerController;
	EnsureInventoryWidget();
	if (!InventoryWidget)
	{
		return;
	}

	InventoryWidget->OpenPanel();
	ApplyUIInputMode(PlayerController);
	bInventoryOpen = true;
}

void UDemoInventorySubsystem::CloseInventory(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		PlayerController = CachedPlayerController.Get();
	}

	if (InventoryWidget)
	{
		InventoryWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	ApplyGameplayInputMode(PlayerController);
	bInventoryOpen = false;
}

void UDemoInventorySubsystem::ToggleInventory(APlayerController* PlayerController)
{
	if (bInventoryOpen)
	{
		CloseInventory(PlayerController);
	}
	else
	{
		OpenInventory(PlayerController);
	}
}

void UDemoInventorySubsystem::Tick(float DeltaTime)
{
	if (!bInventoryOpen)
	{
		return;
	}

	// 面板自带的关闭按钮只会把自己隐藏，这里补上输入模式回收。
	if (InventoryWidget && InventoryWidget->GetVisibility() == ESlateVisibility::Collapsed)
	{
		CloseInventory(CachedPlayerController.Get());
	}
}

void UDemoInventorySubsystem::Deinitialize()
{
	if (InventoryWidget)
	{
		InventoryWidget->RemoveFromParent();
		InventoryWidget = nullptr;
	}
	if (Manager)
	{
		Manager->Destroy();
		Manager = nullptr;
	}
	ApplyGameplayInputMode(CachedPlayerController.Get());
	CachedPlayerController = nullptr;
	bInventoryOpen = false;

	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// UDemoInventoryLibrary
// ---------------------------------------------------------------------------

namespace DemoInventoryBridge
{
	static UDemoInventorySubsystem* GetSubsystem(APlayerController* PlayerController)
	{
		if (!PlayerController)
		{
			return nullptr;
		}

		UGameInstance* GameInstance = PlayerController->GetGameInstance();
		return GameInstance ? GameInstance->GetSubsystem<UDemoInventorySubsystem>() : nullptr;
	}
}

void UDemoInventoryLibrary::OpenInventory(APlayerController* PlayerController)
{
	if (UDemoInventorySubsystem* Subsystem = DemoInventoryBridge::GetSubsystem(PlayerController))
	{
		Subsystem->OpenInventory(PlayerController);
	}
}

void UDemoInventoryLibrary::CloseInventory(APlayerController* PlayerController)
{
	if (UDemoInventorySubsystem* Subsystem = DemoInventoryBridge::GetSubsystem(PlayerController))
	{
		Subsystem->CloseInventory(PlayerController);
	}
}

void UDemoInventoryLibrary::ToggleInventory(APlayerController* PlayerController)
{
	if (UDemoInventorySubsystem* Subsystem = DemoInventoryBridge::GetSubsystem(PlayerController))
	{
		Subsystem->ToggleInventory(PlayerController);
	}
}

bool UDemoInventoryLibrary::IsInventoryOpen(APlayerController* PlayerController)
{
	if (UDemoInventorySubsystem* Subsystem = DemoInventoryBridge::GetSubsystem(PlayerController))
	{
		return Subsystem->IsInventoryOpen();
	}
	return false;
}
