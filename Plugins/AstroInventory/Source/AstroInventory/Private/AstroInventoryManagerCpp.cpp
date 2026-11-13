#include "AstroInventoryManagerCpp.h"

#define LOCTEXT_NAMESPACE "AstroInventory"

void AAstroInventoryManagerCpp::InitializeDemo_Implementation()
{
	Catalog = GetDefaultCatalog();
	ShopEntries = GetDefaultShopEntries();
	InventorySlots = GetDefaultInventorySlots(MaxSlots);
	Gold = InitialGold;
	UE_LOG(LogTemp, Display, TEXT("[AstroInventory][Native C++] Demo initialized: %d gold, %d slots"), Gold, InventorySlots.Num());
}

int32 AAstroInventoryManagerCpp::GetGold_Implementation() const
{
	return Gold;
}

TArray<FAstroDisplaySlot> AAstroInventoryManagerCpp::GetShopDisplaySlots_Implementation(EAstroItemCategory Filter) const
{
	TArray<FAstroDisplaySlot> Result;
	for (int32 Index = 0; Index < ShopEntries.Num(); ++Index)
	{
		const FAstroShopEntry& Entry = ShopEntries[Index];
		const FAstroItemDefinition* Item = FindItemPtr(Entry.ItemId);
		if (!Item || Entry.Stock == 0 || (Filter != EAstroItemCategory::All && Item->Category != Filter))
		{
			continue;
		}

		FAstroDisplaySlot Display;
		Display.SlotIndex = Index;
		Display.Item = *Item;
		Display.Quantity = Entry.Stock;
		Display.Stock = Entry.Stock;
		Display.bEmpty = false;
		Result.Add(Display);
	}
	return Result;
}

TArray<FAstroDisplaySlot> AAstroInventoryManagerCpp::GetInventoryDisplaySlots_Implementation(EAstroItemCategory Filter) const
{
	TArray<FAstroDisplaySlot> Result;
	for (int32 Index = 0; Index < InventorySlots.Num(); ++Index)
	{
		const FAstroInventorySlot& Slot = InventorySlots[Index];
		const FAstroItemDefinition* Item = Slot.IsEmpty() ? nullptr : FindItemPtr(Slot.ItemId);

		if (Filter != EAstroItemCategory::All)
		{
			if (!Item || Item->Category != Filter)
			{
				continue;
			}
		}

		FAstroDisplaySlot Display;
		Display.SlotIndex = Index;
		Display.bEmpty = Item == nullptr;
		if (Item)
		{
			Display.Item = *Item;
			Display.Quantity = Slot.Quantity;
		}
		Result.Add(Display);
	}
	return Result;
}

bool AAstroInventoryManagerCpp::FindItem_Implementation(FName ItemId, FAstroItemDefinition& Item) const
{
	if (const FAstroItemDefinition* Found = FindItemPtr(ItemId))
	{
		Item = *Found;
		return true;
	}
	return false;
}

bool AAstroInventoryManagerCpp::BuyItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback)
{
	const FAstroItemDefinition* Item = FindItemPtr(ItemId);
	FAstroShopEntry* ShopEntry = FindShopEntry(ItemId);
	if (!Item || !ShopEntry || Quantity <= 0)
	{
		Feedback = LOCTEXT("MissingItem", "物品不存在");
		return false;
	}

	const int32 Cost = Item->BuyPrice * Quantity;
	if (Gold < Cost)
	{
		Feedback = LOCTEXT("NotEnoughGold", "金币不足");
		return false;
	}
	if (ShopEntry->Stock >= 0 && ShopEntry->Stock < Quantity)
	{
		Feedback = LOCTEXT("NotEnoughStock", "库存不足");
		return false;
	}
	if (!CanAddItem(ItemId, Quantity))
	{
		Feedback = LOCTEXT("InventoryFull", "背包已满");
		return false;
	}

	Gold -= Cost;
	if (ShopEntry->Stock >= 0)
	{
		ShopEntry->Stock -= Quantity;
	}
	AddItem(ItemId, Quantity);
	Feedback = FText::Format(LOCTEXT("Bought", "购买成功：{0} x{1}"), Item->DisplayName, Quantity);
	UE_LOG(LogTemp, Display, TEXT("[AstroInventory][Native C++] Bought %s x%d"), *ItemId.ToString(), Quantity);
	return true;
}

bool AAstroInventoryManagerCpp::SellItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback)
{
	const FAstroItemDefinition* Item = FindItemPtr(ItemId);
	if (!Item || Quantity <= 0)
	{
		Feedback = LOCTEXT("MissingSellItem", "物品不存在");
		return false;
	}
	if (CountItem(ItemId) < Quantity)
	{
		Feedback = LOCTEXT("NotEnoughItems", "物品数量不足");
		return false;
	}

	RemoveItem(ItemId, Quantity);
	Gold += Item->SellPrice * Quantity;
	Feedback = FText::Format(LOCTEXT("Sold", "出售成功：{0} x{1}"), Item->DisplayName, Quantity);
	UE_LOG(LogTemp, Display, TEXT("[AstroInventory][Native C++] Sold %s x%d"), *ItemId.ToString(), Quantity);
	return true;
}

bool AAstroInventoryManagerCpp::SwapSlots_Implementation(int32 FromIndex, int32 ToIndex, FText& Feedback)
{
	if (!InventorySlots.IsValidIndex(FromIndex) || !InventorySlots.IsValidIndex(ToIndex) || FromIndex == ToIndex)
	{
		Feedback = LOCTEXT("InvalidSwap", "无法交换这两个格子");
		return false;
	}
	InventorySlots.Swap(FromIndex, ToIndex);
	Feedback = LOCTEXT("Swapped", "物品位置已交换");
	return true;
}

void AAstroInventoryManagerCpp::SortInventory_Implementation(FText& Feedback)
{
	TArray<FAstroInventorySlot> Occupied;
	for (const FAstroInventorySlot& Slot : InventorySlots)
	{
		if (!Slot.IsEmpty())
		{
			Occupied.Add(Slot);
		}
	}

	Occupied.Sort([this](const FAstroInventorySlot& A, const FAstroInventorySlot& B)
	{
		const FAstroItemDefinition* ItemA = FindItemPtr(A.ItemId);
		const FAstroItemDefinition* ItemB = FindItemPtr(B.ItemId);
		if (!ItemA || !ItemB)
		{
			return A.ItemId.LexicalLess(B.ItemId);
		}
		if (ItemA->Category != ItemB->Category)
		{
			return static_cast<uint8>(ItemA->Category) < static_cast<uint8>(ItemB->Category);
		}
		if (ItemA->Rarity != ItemB->Rarity)
		{
			return static_cast<uint8>(ItemA->Rarity) > static_cast<uint8>(ItemB->Rarity);
		}
		return ItemA->DisplayName.ToString() < ItemB->DisplayName.ToString();
	});

	InventorySlots.SetNum(MaxSlots);
	for (FAstroInventorySlot& Slot : InventorySlots)
	{
		Slot = {};
	}
	for (int32 Index = 0; Index < Occupied.Num() && Index < InventorySlots.Num(); ++Index)
	{
		InventorySlots[Index] = Occupied[Index];
	}
	Feedback = LOCTEXT("Sorted", "背包已整理");
}

const FAstroItemDefinition* AAstroInventoryManagerCpp::FindItemPtr(FName ItemId) const
{
	return Catalog.FindByPredicate([ItemId](const FAstroItemDefinition& Item)
	{
		return Item.ItemId == ItemId;
	});
}

FAstroShopEntry* AAstroInventoryManagerCpp::FindShopEntry(FName ItemId)
{
	return ShopEntries.FindByPredicate([ItemId](const FAstroShopEntry& Entry)
	{
		return Entry.ItemId == ItemId;
	});
}

int32 AAstroInventoryManagerCpp::CountItem(FName ItemId) const
{
	int32 Total = 0;
	for (const FAstroInventorySlot& Slot : InventorySlots)
	{
		if (Slot.ItemId == ItemId)
		{
			Total += Slot.Quantity;
		}
	}
	return Total;
}

bool AAstroInventoryManagerCpp::CanAddItem(FName ItemId, int32 Quantity) const
{
	const FAstroItemDefinition* Item = FindItemPtr(ItemId);
	if (!Item || Quantity <= 0)
	{
		return false;
	}

	int32 Capacity = 0;
	for (const FAstroInventorySlot& Slot : InventorySlots)
	{
		if (Slot.IsEmpty())
		{
			Capacity += Item->MaxStack;
		}
		else if (Slot.ItemId == ItemId)
		{
			Capacity += FMath::Max(0, Item->MaxStack - Slot.Quantity);
		}
		if (Capacity >= Quantity)
		{
			return true;
		}
	}
	return false;
}

bool AAstroInventoryManagerCpp::AddItem(FName ItemId, int32 Quantity)
{
	const FAstroItemDefinition* Item = FindItemPtr(ItemId);
	if (!Item || Quantity <= 0)
	{
		return false;
	}

	int32 Remaining = Quantity;
	for (FAstroInventorySlot& Slot : InventorySlots)
	{
		if (Slot.ItemId == ItemId && Slot.Quantity < Item->MaxStack)
		{
			const int32 Added = FMath::Min(Remaining, Item->MaxStack - Slot.Quantity);
			Slot.Quantity += Added;
			Remaining -= Added;
			if (Remaining == 0)
			{
				return true;
			}
		}
	}

	for (FAstroInventorySlot& Slot : InventorySlots)
	{
		if (Slot.IsEmpty())
		{
			const int32 Added = FMath::Min(Remaining, Item->MaxStack);
			Slot.ItemId = ItemId;
			Slot.Quantity = Added;
			Remaining -= Added;
			if (Remaining == 0)
			{
				return true;
			}
		}
	}
	return Remaining == 0;
}

bool AAstroInventoryManagerCpp::RemoveItem(FName ItemId, int32 Quantity)
{
	if (CountItem(ItemId) < Quantity)
	{
		return false;
	}

	int32 Remaining = Quantity;
	for (int32 Index = InventorySlots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FAstroInventorySlot& Slot = InventorySlots[Index];
		if (Slot.ItemId != ItemId)
		{
			continue;
		}
		const int32 Removed = FMath::Min(Remaining, Slot.Quantity);
		Slot.Quantity -= Removed;
		Remaining -= Removed;
		if (Slot.Quantity <= 0)
		{
			Slot = {};
		}
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
