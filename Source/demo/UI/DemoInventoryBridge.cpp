#include "DemoInventoryBridge.h"
#include "../Save/DemoSaveGame.h"
#include "GameFramework/Pawn.h"
#include "InventoryDataAsset.h"

#include "AstroInventoryManagerBase.h"
#include "AstroInventoryManagerCpp.h"
#include "AstroQuestTypes.h"
#include "UObject/UnrealType.h"
#include "Inventory/DemoInventoryPanel.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace DemoInventoryBridge
{
	static const TCHAR* InventoryWidgetPath = TEXT("/Game/Widgets/Blueprint/Inventory/WBP_InventoryPanel.WBP_InventoryPanel_C");
	static const TCHAR* BackpackWidgetPath = TEXT("/Game/Widgets/Blueprint/Inventory/WBP_Backpack.WBP_Backpack_C");
	static const TCHAR* InventoryManagerPath = TEXT("/AstroInventory/Blueprint/BP_InventoryManager.BP_InventoryManager_C");
}

// ---------------------------------------------------------------------------
// UDemoInventorySubsystem
// ---------------------------------------------------------------------------

void UDemoInventorySubsystem::ensureManager()
{
	if (!IsValid(Manager) || Manager->GetWorld() != GetWorld())
	{
		UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}

		UClass* ManagerClass = LoadClass<AAstroInventoryManagerBase>(nullptr, DemoInventoryBridge::InventoryManagerPath);
		if (!ManagerClass)
		{
			ManagerClass = AAstroInventoryManagerCpp::StaticClass();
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
		Manager->OnEndPlay.AddDynamic(this, &ThisClass::onManagerEnd);
		if (travelGold != INDEX_NONE)
		{
			if (auto* gold = FindFProperty<FIntProperty>(Manager->GetClass(), TEXT("Gold")))
				gold->SetPropertyValue_InContainer(Manager.Get(), travelGold);
			if (auto* slots = FindFProperty<FArrayProperty>(Manager->GetClass(), TEXT("InventorySlots")))
				slots->CopyCompleteValue(slots->ContainerPtrToValuePtr<void>(Manager.Get()), &travelSlots);
			if (auto* shop = FindFProperty<FArrayProperty>(Manager->GetClass(), TEXT("ShopEntries")))
			{
				auto& entries = *shop->ContainerPtrToValuePtr<TArray<FAstroShopEntry>>(Manager.Get());
				for (auto& entry : entries)
					if (const auto* saved = travelShop.FindByPredicate([&](const auto& e){ return entry.ItemId == e.ItemId; }))
						entry.Stock = saved->Stock;
			}
		}
	}
}

bool UDemoInventorySubsystem::captureSave(UDemoSaveGame& data)
{
	auto* slots = liveSlots();
	auto* shop = slots ? FindFProperty<FArrayProperty>(Manager->GetClass(), TEXT("ShopEntries")) : nullptr;
	if (!shop || consuming)
		return false;
	data.gold = Manager->GetGold();
	data.inventory = *slots;
	shop->CopyCompleteValue(&data.shop, shop->ContainerPtrToValuePtr<void>(Manager.Get()));
	return true;
}

void UDemoInventorySubsystem::stageSave(const UDemoSaveGame& data)
{
	travelGold = data.gold;
	travelSlots = data.inventory;
	travelShop = data.shop;
}

void UDemoInventorySubsystem::onManagerEnd(AActor* actor, EEndPlayReason::Type reason)
{
	if (reason != EEndPlayReason::LevelTransition || actor != Manager)
		return;
	travelGold = Manager->GetGold();
	if (auto* shop = FindFProperty<FArrayProperty>(actor->GetClass(), TEXT("ShopEntries")))
		shop->CopyCompleteValue(&travelShop, shop->ContainerPtrToValuePtr<void>(actor));
	if (auto* slots = FindFProperty<FArrayProperty>(actor->GetClass(), TEXT("InventorySlots")))
		slots->CopyCompleteValue(&travelSlots, slots->ContainerPtrToValuePtr<void>(actor));
	InventoryWidget = nullptr;
	shopPanel = nullptr;
	backpackPanel = nullptr;
	CachedPlayerController.Reset();
	bInventoryOpen = false;
	Manager = nullptr;
}

int32 UDemoInventorySubsystem::walletGold()
{
	ensureManager();
	return IsValid(Manager) ? Manager->GetGold() : 0;
}

bool UDemoInventorySubsystem::tryGrantReward(const FAstroQuestReward& reward, TFunctionRef<bool()> grantExperience, FText& feedback)
{
	if (reward.Gold == 0 && reward.Items.IsEmpty())
		return grantExperience();

	ensureManager();
	if (!IsValid(Manager))
	{
		feedback = NSLOCTEXT("DemoQuest", "InventoryUnavailable", "背包暂不可用，请稍后领取。");
		return false;
	}
	auto* type = Manager->GetClass();
	const auto* gold = FindFProperty<FIntProperty>(type, TEXT("Gold"));
	const auto* slots = FindFProperty<FArrayProperty>(type, TEXT("InventorySlots"));
	const auto* slotType = slots ? CastField<FStructProperty>(slots->Inner) : nullptr;
	if (!gold || !slotType || slotType->Struct != FAstroInventorySlot::StaticStruct() ||
		reward.Gold < 0 || gold->GetPropertyValue_InContainer(Manager.Get()) > MAX_int32 - reward.Gold)
	{
		feedback = NSLOCTEXT("DemoQuest", "InvalidWallet", "背包或金币配置有误。");
		return false;
	}

	// Stage every item before issuing XP or changing the live wallet.
	auto& live = *slots->ContainerPtrToValuePtr<TArray<FAstroInventorySlot>>(Manager.Get());
	auto pending = live;
	for (const auto& item : reward.Items)
	{
		FAstroItemDefinition definition;
		if (item.Quantity <= 0 || !Manager->FindItem(item.ItemId, definition) ||
			!AAstroInventoryManagerBase::StoreInventoryItem(pending, {definition}, item.ItemId, item.Quantity))
		{
			feedback = NSLOCTEXT("DemoQuest", "ItemUnavailable", "物品配置无效或背包空间不足，奖励尚未领取。");
			return false;
		}
	}
	if (!grantExperience())
		return false;
	if (!reward.Items.IsEmpty())
		live = MoveTemp(pending);
	gold->SetPropertyValue_InContainer(Manager.Get(), Manager->GetGold() + reward.Gold);
	if (bInventoryOpen && IsValid(InventoryWidget))
		InventoryWidget->refresh();
	return true;
}

UDemoInventoryPanel* UDemoInventorySubsystem::ensurePanel(APlayerController* controller, bool backpack)
{
	ensureManager();
	if (!IsValid(Manager))
		return nullptr;

	auto& panel = backpack ? backpackPanel : shopPanel;
	if (IsValid(panel) && panel->GetOwningPlayer() == controller && panel->IsInViewport())
		return panel.Get();

	const TCHAR* path = backpack ? DemoInventoryBridge::BackpackWidgetPath : DemoInventoryBridge::InventoryWidgetPath;
	auto* type = LoadClass<UDemoInventoryPanel>(nullptr, path);
	if (!type)
	{
		UE_LOG(LogTemp, Error, TEXT("[DemoInventory] Missing %s"), path);
		return nullptr;
	}
	if (IsValid(panel))
		panel->RemoveFromParent();
	panel = CreateWidget<UDemoInventoryPanel>(controller, type);
	if (panel)
	{
		panel->SetVisibility(ESlateVisibility::Collapsed);
		panel->AddToViewport(100);
	}
	return panel.Get();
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
	showPanel(PlayerController, false);
}

bool UDemoInventorySubsystem::IsBackpackOpen() const
{
	return bInventoryOpen && InventoryWidget == backpackPanel;
}

void UDemoInventorySubsystem::ToggleBackpack(APlayerController* PlayerController)
{
	if (!PlayerController || (!bInventoryOpen && PlayerController->bShowMouseCursor))
		return;
	if (IsBackpackOpen())
		CloseInventory(PlayerController);
	else
		showPanel(PlayerController, true);
}

void UDemoInventorySubsystem::showPanel(APlayerController* controller, bool backpack)
{
	if (!controller)
		controller = CachedPlayerController.Get();
	if (!controller || !controller->IsLocalController())
		return;
	auto* panel = ensurePanel(controller, backpack);
	if (!panel)
		return;

	if (IsValid(InventoryWidget) && InventoryWidget != panel)
		InventoryWidget->SetVisibility(ESlateVisibility::Collapsed);
	CachedPlayerController = controller;
	InventoryWidget = panel;
	panel->open(Manager);
	ApplyUIInputMode(controller);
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
	if (bInventoryOpen && !IsBackpackOpen() && (!PlayerController || CachedPlayerController.Get() == PlayerController))
	{
		CloseInventory(PlayerController);
	}
	else
	{
		OpenInventory(PlayerController);
	}
}

void UDemoInventorySubsystem::Deinitialize()
{
	for (auto* panel : {shopPanel.Get(), backpackPanel.Get()})
		if (IsValid(panel))
			panel->RemoveFromParent();
	InventoryWidget = nullptr;
	shopPanel = nullptr;
	backpackPanel = nullptr;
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

TArray<FAstroInventorySlot>* UDemoInventorySubsystem::liveSlots()
{
	ensureManager();
	if (!IsValid(Manager))
		return nullptr;
	auto* slots = FindFProperty<FArrayProperty>(Manager->GetClass(), TEXT("InventorySlots"));
	const auto* type = slots ? CastField<FStructProperty>(slots->Inner) : nullptr;
	return type && type->Struct == FAstroInventorySlot::StaticStruct()
		? slots->ContainerPtrToValuePtr<TArray<FAstroInventorySlot>>(Manager.Get()) : nullptr;
}

int32 UDemoInventorySubsystem::itemCount(FName id)
{
	const auto* slots = liveSlots();
	return slots ? AAstroInventoryManagerBase::CountInventoryItem(*slots, id) : 0;
}

bool UDemoInventorySubsystem::addItem(FName id, int32 quantity)
{
	auto* slots = liveSlots();
	FAstroItemDefinition definition;
	if (consuming || !slots || quantity <= 0 || !Manager->FindItem(id, definition))
		return false;
	auto pending = *slots;
	if (!AAstroInventoryManagerBase::StoreInventoryItem(pending, {definition}, id, quantity))
		return false;
	*slots = MoveTemp(pending);
	if (bInventoryOpen && IsValid(InventoryWidget))
		InventoryWidget->refresh();
	return true;
}

bool UDemoInventorySubsystem::consumeOne(FName id, TFunctionRef<bool()> apply)
{
	auto* slots = liveSlots();
	if (consuming || !slots)
		return false;
	TGuardValue<bool> guard(consuming, true);
	auto pending = *slots;
	if (!AAstroInventoryManagerBase::RemoveInventoryItem(pending, id, 1) || !apply())
		return false;
	*slots = MoveTemp(pending);
	if (bInventoryOpen && IsValid(InventoryWidget))
		InventoryWidget->refresh();
	return true;
}
