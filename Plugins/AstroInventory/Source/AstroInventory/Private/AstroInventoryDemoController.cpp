#include "AstroInventoryDemoController.h"

#include "AstroInventoryManagerBase.h"
#include "AstroInventoryManagerCpp.h"
#include "AstroInventoryWidget.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"

AAstroInventoryDemoController::AAstroInventoryDemoController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AAstroInventoryDemoController::BeginPlay()
{
	Super::BeginPlay();

	UClass* ManagerClass = nullptr;
	if (Implementation == EAstroInventoryImplementation::Blueprint)
	{
		ManagerClass = BlueprintManagerClass.Get();
		if (!ManagerClass)
		{
			ManagerClass = LoadClass<AAstroInventoryManagerBase>(nullptr, TEXT("/AstroInventory/Blueprint/BP_InventoryManager.BP_InventoryManager_C"));
		}
	}
	if (!ManagerClass)
	{
		ManagerClass = AAstroInventoryManagerCpp::StaticClass();
		Implementation = EAstroInventoryImplementation::NativeCpp;
	}

	ActiveManager = GetWorld()->SpawnActor<AAstroInventoryManagerBase>(ManagerClass);
	if (!ActiveManager)
	{
		UE_LOG(LogTemp, Error, TEXT("[AstroInventory] Failed to spawn manager"));
		return;
	}
	ActiveManager->InitializeDemo();

	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}

	UClass* WidgetClass = InventoryWidgetClass ? InventoryWidgetClass.Get() : UAstroInventoryWidget::StaticClass();
	InventoryWidget = CreateWidget<UAstroInventoryWidget>(PlayerController, WidgetClass);
	if (InventoryWidget)
	{
		InventoryWidget->SetManager(ActiveManager, Implementation);
		InventoryWidget->AddToViewport(100);
	}

	PlayerController->bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	PlayerController->SetInputMode(InputMode);
}

void AAstroInventoryDemoController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (InventoryWidget && InventoryWidget->GetVisibility() == ESlateVisibility::Collapsed)
	{
		if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
		{
			if (PlayerController->WasInputKeyJustPressed(EKeys::SpaceBar))
			{
				InventoryWidget->OpenPanel();
			}
		}
	}
}
