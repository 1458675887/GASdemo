#include "InventoryDataAsset.h"

#include "AstroInventoryManagerBase.h"
#include "UObject/UnrealType.h"

bool UInventoryDataAsset::initializeManager(AAstroInventoryManagerBase& manager) const
{
	if (maxSlots < 1 || maxSlots > 24 || initialGold < 0 || inventorySlots.Num() > maxSlots || shopEntries.Num() > 24)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: invalid gold, shop size or inventory capacity"), *GetName());
		return false;
	}

	TMap<FName, int32> stackLimits;
	for (const FAstroItemDefinition& item : catalog)
	{
		if (item.ItemId.IsNone() || stackLimits.Contains(item.ItemId) || item.MaxStack < 1 ||
			item.BuyPrice < 0 || item.SellPrice < 0)
		{
			UE_LOG(LogTemp, Error, TEXT("%s: invalid or duplicate catalog item %s"), *GetName(), *item.ItemId.ToString());
			return false;
		}
		stackLimits.Add(item.ItemId, item.MaxStack);
	}

	TSet<FName> listedItems;
	for (const FAstroShopEntry& entry : shopEntries)
	{
		if (!stackLimits.Contains(entry.ItemId) || listedItems.Contains(entry.ItemId) || entry.Stock < -1)
		{
			UE_LOG(LogTemp, Error, TEXT("%s: invalid shop entry %s"), *GetName(), *entry.ItemId.ToString());
			return false;
		}
		listedItems.Add(entry.ItemId);
	}

	for (const FAstroInventorySlot& slot : inventorySlots)
	{
		if (slot.ItemId.IsNone() && slot.Quantity == 0)
		{
			continue;
		}
		if (slot.Quantity <= 0 || slot.Quantity > stackLimits.FindRef(slot.ItemId))
		{
			UE_LOG(LogTemp, Error, TEXT("%s: invalid starting stack %s"), *GetName(), *slot.ItemId.ToString());
			return false;
		}
	}

	// The plugin BP and native managers expose the same reflected runtime fields.
	UClass* type = manager.GetClass();
	FIntProperty* gold = FindFProperty<FIntProperty>(type, TEXT("Gold"));
	FIntProperty* startingGold = FindFProperty<FIntProperty>(type, TEXT("InitialGold"));
	FIntProperty* capacity = FindFProperty<FIntProperty>(type, TEXT("MaxSlots"));
	auto findArray = [type](FName name, UScriptStruct* expected) -> FArrayProperty*
	{
		FArrayProperty* array = FindFProperty<FArrayProperty>(type, name);
		FStructProperty* inner = array ? CastField<FStructProperty>(array->Inner) : nullptr;
		return inner && inner->Struct == expected ? array : nullptr;
	};
	FArrayProperty* items = findArray(TEXT("Catalog"), FAstroItemDefinition::StaticStruct());
	FArrayProperty* shop = findArray(TEXT("ShopEntries"), FAstroShopEntry::StaticStruct());
	FArrayProperty* slots = findArray(TEXT("InventorySlots"), FAstroInventorySlot::StaticStruct());
	if (!gold || !startingGold || !capacity || !items || !shop || !slots)
	{
		UE_LOG(LogTemp, Error, TEXT("Incompatible AstroInventory manager %s"), *type->GetName());
		return false;
	}

	gold->SetPropertyValue_InContainer(&manager, initialGold);
	startingGold->SetPropertyValue_InContainer(&manager, initialGold);
	capacity->SetPropertyValue_InContainer(&manager, maxSlots);
	items->CopyCompleteValue(items->ContainerPtrToValuePtr<void>(&manager), &catalog);
	shop->CopyCompleteValue(shop->ContainerPtrToValuePtr<void>(&manager), &shopEntries);
	auto& runtimeSlots = *slots->ContainerPtrToValuePtr<TArray<FAstroInventorySlot>>(&manager);
	runtimeSlots = inventorySlots;
	runtimeSlots.SetNum(maxSlots);
	return true;
}
