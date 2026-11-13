#pragma once

#include "CoreMinimal.h"
#include "AstroInventoryManagerBase.h"
#include "AstroInventoryManagerCpp.generated.h"

UCLASS(BlueprintType)
class ASTROINVENTORY_API AAstroInventoryManagerCpp : public AAstroInventoryManagerBase
{
	GENERATED_BODY()

public:
	virtual void InitializeDemo_Implementation() override;
	virtual int32 GetGold_Implementation() const override;
	virtual TArray<FAstroDisplaySlot> GetShopDisplaySlots_Implementation(EAstroItemCategory Filter) const override;
	virtual TArray<FAstroDisplaySlot> GetInventoryDisplaySlots_Implementation(EAstroItemCategory Filter) const override;
	virtual bool FindItem_Implementation(FName ItemId, FAstroItemDefinition& Item) const override;
	virtual bool BuyItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback) override;
	virtual bool SellItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback) override;
	virtual bool SwapSlots_Implementation(int32 FromIndex, int32 ToIndex, FText& Feedback) override;
	virtual void SortInventory_Implementation(FText& Feedback) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Inventory|Demo", meta = (ClampMin = "1"))
	int32 MaxSlots = 24;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Inventory|Demo", meta = (ClampMin = "0"))
	int32 InitialGold = 1000;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Astro Inventory|Runtime")
	int32 Gold = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Astro Inventory|Runtime")
	TArray<FAstroItemDefinition> Catalog;

	UPROPERTY(VisibleInstanceOnly, Category = "Astro Inventory|Runtime")
	TArray<FAstroShopEntry> ShopEntries;

	UPROPERTY(VisibleInstanceOnly, Category = "Astro Inventory|Runtime")
	TArray<FAstroInventorySlot> InventorySlots;

	const FAstroItemDefinition* FindItemPtr(FName ItemId) const;
	FAstroShopEntry* FindShopEntry(FName ItemId);
	int32 CountItem(FName ItemId) const;
	bool CanAddItem(FName ItemId, int32 Quantity) const;
	bool AddItem(FName ItemId, int32 Quantity);
	bool RemoveItem(FName ItemId, int32 Quantity);
};
