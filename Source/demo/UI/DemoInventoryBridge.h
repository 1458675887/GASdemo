#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AstroInventoryTypes.h"
#include "DemoInventoryBridge.generated.h"

class AAstroInventoryManagerBase;
class UDemoInventoryPanel;
class APlayerController;

/**
 * 背包 / 商店的系统级入口。
 * 负责按需创建 AstroInventory 的 Manager 与 WBP_InventoryPanel，并处理好输入模式与鼠标光标。
 */
UCLASS()
class DEMO_API UDemoInventorySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void OpenInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void CloseInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void ToggleInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void ToggleBackpack(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "Demo Inventory")
	bool IsBackpackOpen() const;

	UFUNCTION(BlueprintPure, Category = "Demo Inventory")
	bool IsInventoryOpen() const { return bInventoryOpen; }

	virtual void Deinitialize() override;
	int32 walletGold();
	bool captureSave(class UDemoSaveGame& data);
	void stageSave(const class UDemoSaveGame& data);
	UFUNCTION(BlueprintPure, Category="Demo Inventory")
	int32 itemCount(FName id);
	bool addItem(FName id, int32 quantity);
	bool consumeOne(FName id, TFunctionRef<bool()> apply);

	bool tryGrantReward(const struct FAstroQuestReward& reward, TFunctionRef<bool()> grantExperience, FText& feedback);

private:
	void ensureManager();
	TArray<FAstroInventorySlot>* liveSlots();
	bool consuming = false;
	UFUNCTION()
	void onManagerEnd(AActor* actor, EEndPlayReason::Type reason);
	int32 travelGold = INDEX_NONE;
	UPROPERTY()
	TArray<FAstroInventorySlot> travelSlots;
	UPROPERTY()
	TArray<FAstroShopEntry> travelShop;
	void showPanel(APlayerController* controller, bool backpack);
	UDemoInventoryPanel* ensurePanel(APlayerController* controller, bool backpack);
	void ApplyUIInputMode(APlayerController* PlayerController);
	void ApplyGameplayInputMode(APlayerController* PlayerController);

	UPROPERTY()
	TObjectPtr<AAstroInventoryManagerBase> Manager;

	UPROPERTY()
	TObjectPtr<UDemoInventoryPanel> InventoryWidget;

	UPROPERTY()
	TObjectPtr<UDemoInventoryPanel> shopPanel;

	UPROPERTY()
	TObjectPtr<UDemoInventoryPanel> backpackPanel;

	TWeakObjectPtr<APlayerController> CachedPlayerController;

	bool bInventoryOpen = false;
};

/** 给蓝图用的便捷入口，内部转发到 UDemoInventorySubsystem。 */
UCLASS()
class DEMO_API UDemoInventoryLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static void OpenInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static void CloseInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static void ToggleInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static bool IsInventoryOpen(APlayerController* PlayerController);
};
