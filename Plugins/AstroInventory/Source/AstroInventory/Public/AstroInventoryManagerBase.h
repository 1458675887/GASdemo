#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroInventoryTypes.h"
#include "AstroInventoryManagerBase.generated.h"

UCLASS(Abstract, Blueprintable)
class ASTROINVENTORY_API AAstroInventoryManagerBase : public AActor
{
	GENERATED_BODY()

public:
	AAstroInventoryManagerBase();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Inventory")
	void InitializeDemo();
	virtual void InitializeDemo_Implementation();

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Inventory")
	int32 GetGold() const;
	virtual int32 GetGold_Implementation() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Inventory")
	TArray<FAstroDisplaySlot> GetShopDisplaySlots(EAstroItemCategory Filter) const;
	virtual TArray<FAstroDisplaySlot> GetShopDisplaySlots_Implementation(EAstroItemCategory Filter) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Inventory")
	TArray<FAstroDisplaySlot> GetInventoryDisplaySlots(EAstroItemCategory Filter) const;
	virtual TArray<FAstroDisplaySlot> GetInventoryDisplaySlots_Implementation(EAstroItemCategory Filter) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Inventory")
	bool FindItem(FName ItemId, FAstroItemDefinition& Item) const;
	virtual bool FindItem_Implementation(FName ItemId, FAstroItemDefinition& Item) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Inventory")
	bool BuyItem(FName ItemId, int32 Quantity, FText& Feedback);
	virtual bool BuyItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Inventory")
	bool SellItem(FName ItemId, int32 Quantity, FText& Feedback);
	virtual bool SellItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Inventory")
	bool SwapSlots(int32 FromIndex, int32 ToIndex, FText& Feedback);
	virtual bool SwapSlots_Implementation(int32 FromIndex, int32 ToIndex, FText& Feedback);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Inventory")
	void SortInventory(FText& Feedback);
	virtual void SortInventory_Implementation(FText& Feedback);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Demo Data")
	static TArray<FAstroItemDefinition> GetDefaultCatalog();

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Demo Data")
	static TArray<FAstroShopEntry> GetDefaultShopEntries();

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Demo Data")
	static TArray<FAstroInventorySlot> GetDefaultInventorySlots(int32 SlotCount = 24);

	// 下面这些节点只处理数据容器，让 Blueprint 图表专注购买、出售等业务流程。
	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Blueprint Helpers")
	static bool FindCatalogItem(const TArray<FAstroItemDefinition>& InCatalog, FName ItemId, FAstroItemDefinition& Item);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Blueprint Helpers")
	static bool FindShopEntryData(const TArray<FAstroShopEntry>& InShopEntries, FName ItemId, int32& EntryIndex, FAstroShopEntry& Entry);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Blueprint Helpers")
	static int32 CountInventoryItem(const TArray<FAstroInventorySlot>& InSlots, FName ItemId);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Blueprint Helpers")
	static bool CanStoreInventoryItem(const TArray<FAstroItemDefinition>& InCatalog, const TArray<FAstroInventorySlot>& InSlots, FName ItemId, int32 Quantity);

	UFUNCTION(BlueprintCallable, Category = "Astro Inventory|Blueprint Helpers")
	static bool StoreInventoryItem(UPARAM(ref) TArray<FAstroInventorySlot>& InSlots, const TArray<FAstroItemDefinition>& InCatalog, FName ItemId, int32 Quantity);

	UFUNCTION(BlueprintCallable, Category = "Astro Inventory|Blueprint Helpers")
	static bool RemoveInventoryItem(UPARAM(ref) TArray<FAstroInventorySlot>& InSlots, FName ItemId, int32 Quantity);

	UFUNCTION(BlueprintCallable, Category = "Astro Inventory|Blueprint Helpers")
	static bool SetShopEntryStock(UPARAM(ref) TArray<FAstroShopEntry>& InShopEntries, int32 EntryIndex, int32 NewStock);

	UFUNCTION(BlueprintCallable, Category = "Astro Inventory|Blueprint Helpers")
	static bool SwapInventorySlotData(UPARAM(ref) TArray<FAstroInventorySlot>& InSlots, int32 FromIndex, int32 ToIndex);

	UFUNCTION(BlueprintCallable, Category = "Astro Inventory|Blueprint Helpers")
	static void SortInventorySlotData(UPARAM(ref) TArray<FAstroInventorySlot>& InSlots, const TArray<FAstroItemDefinition>& InCatalog, int32 MaxSlots);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Blueprint Helpers")
	static TArray<FAstroDisplaySlot> BuildShopDisplaySlots(const TArray<FAstroItemDefinition>& InCatalog, const TArray<FAstroShopEntry>& InShopEntries, EAstroItemCategory Filter);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Blueprint Helpers")
	static TArray<FAstroDisplaySlot> BuildInventoryDisplaySlots(const TArray<FAstroItemDefinition>& InCatalog, const TArray<FAstroInventorySlot>& InSlots, EAstroItemCategory Filter);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Presentation")
	static FLinearColor GetRarityColor(EAstroItemRarity Rarity);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Presentation")
	static FText GetCategoryLabel(EAstroItemCategory Category);

	UFUNCTION(BlueprintPure, Category = "Astro Inventory|Presentation")
	static FString GetIconAssetPath(FName IconName);

protected:
	static FAstroItemDefinition MakeItem(
		FName ItemId,
		const TCHAR* Name,
		const TCHAR* Description,
		EAstroItemCategory Category,
		EAstroItemRarity Rarity,
		int32 BuyPrice,
		int32 SellPrice,
		int32 MaxStack,
		FName IconName,
		const TCHAR* Stats);
};
