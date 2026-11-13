#include "AstroInventoryManagerBase.h"

#define LOCTEXT_NAMESPACE "AstroInventory"

AAstroInventoryManagerBase::AAstroInventoryManagerBase()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AAstroInventoryManagerBase::InitializeDemo_Implementation()
{
}

int32 AAstroInventoryManagerBase::GetGold_Implementation() const
{
	return 0;
}

TArray<FAstroDisplaySlot> AAstroInventoryManagerBase::GetShopDisplaySlots_Implementation(EAstroItemCategory Filter) const
{
	return {};
}

TArray<FAstroDisplaySlot> AAstroInventoryManagerBase::GetInventoryDisplaySlots_Implementation(EAstroItemCategory Filter) const
{
	return {};
}

bool AAstroInventoryManagerBase::FindItem_Implementation(FName ItemId, FAstroItemDefinition& Item) const
{
	return false;
}

bool AAstroInventoryManagerBase::BuyItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback)
{
	Feedback = LOCTEXT("NotImplemented", "当前实现未提供购买逻辑");
	return false;
}

bool AAstroInventoryManagerBase::SellItem_Implementation(FName ItemId, int32 Quantity, FText& Feedback)
{
	Feedback = LOCTEXT("NotImplementedSell", "当前实现未提供出售逻辑");
	return false;
}

bool AAstroInventoryManagerBase::SwapSlots_Implementation(int32 FromIndex, int32 ToIndex, FText& Feedback)
{
	Feedback = LOCTEXT("NotImplementedSwap", "当前实现未提供交换逻辑");
	return false;
}

void AAstroInventoryManagerBase::SortInventory_Implementation(FText& Feedback)
{
	Feedback = LOCTEXT("NotImplementedSort", "当前实现未提供整理逻辑");
}

FAstroItemDefinition AAstroInventoryManagerBase::MakeItem(
	FName ItemId,
	const TCHAR* Name,
	const TCHAR* Description,
	EAstroItemCategory Category,
	EAstroItemRarity Rarity,
	int32 BuyPrice,
	int32 SellPrice,
	int32 MaxStack,
	FName IconName,
	const TCHAR* Stats)
{
	FAstroItemDefinition Item;
	Item.ItemId = ItemId;
	Item.DisplayName = FText::FromString(Name);
	Item.Description = FText::FromString(Description);
	Item.Category = Category;
	Item.Rarity = Rarity;
	Item.BuyPrice = BuyPrice;
	Item.SellPrice = SellPrice;
	Item.MaxStack = MaxStack;
	Item.IconName = IconName;
	Item.Stats = FText::FromString(Stats);
	return Item;
}

TArray<FAstroItemDefinition> AAstroInventoryManagerBase::GetDefaultCatalog()
{
	return {
		MakeItem("sword_iron", TEXT("铁剑"), TEXT("一把普通的铁剑，新手冒险者的标配。"), EAstroItemCategory::Weapon, EAstroItemRarity::Common, 100, 50, 1, "icon_item_sword_iron", TEXT("攻击 +15")),
		MakeItem("sword_steel", TEXT("钢剑"), TEXT("精炼钢打造的利剑，削铁如泥。"), EAstroItemCategory::Weapon, EAstroItemRarity::Uncommon, 300, 150, 1, "icon_item_sword_steel", TEXT("攻击 +35")),
		MakeItem("shield_wood", TEXT("木盾"), TEXT("木头做的盾牌，聊胜于无。"), EAstroItemCategory::Armor, EAstroItemRarity::Common, 80, 40, 1, "icon_item_shield_wood", TEXT("防御 +10")),
		MakeItem("armor_iron", TEXT("铁甲"), TEXT("坚固的铁制铠甲，能抵御大部分物理攻击。"), EAstroItemCategory::Armor, EAstroItemRarity::Uncommon, 500, 250, 1, "icon_item_armor_iron", TEXT("防御 +40")),
		MakeItem("armor_leather", TEXT("皮甲"), TEXT("轻便的皮革护甲，行动灵活。"), EAstroItemCategory::Armor, EAstroItemRarity::Common, 150, 75, 1, "icon_item_armor_leather", TEXT("防御 +20")),
		MakeItem("potion_hp", TEXT("生命药水"), TEXT("喝下后恢复 50 点生命值。冒险必备。"), EAstroItemCategory::Potion, EAstroItemRarity::Common, 30, 15, 99, "icon_item_potion_hp", TEXT("恢复 HP +50")),
		MakeItem("potion_mp", TEXT("魔法药水"), TEXT("喝下后恢复 30 点魔力值。法师的好伙伴。"), EAstroItemCategory::Potion, EAstroItemRarity::Common, 50, 25, 99, "icon_item_potion_mp", TEXT("恢复 MP +30")),
		MakeItem("ore_iron", TEXT("铁矿石"), TEXT("从矿脉中开采的铁矿石，可用于锻造装备。"), EAstroItemCategory::Material, EAstroItemRarity::Common, 20, 10, 99, "icon_item_ore_iron", TEXT("")),
		MakeItem("wood", TEXT("木材"), TEXT("普通的木材，建造和制作的基础材料。"), EAstroItemCategory::Material, EAstroItemRarity::Common, 15, 8, 99, "icon_item_wood", TEXT(""))
	};
}

TArray<FAstroShopEntry> AAstroInventoryManagerBase::GetDefaultShopEntries()
{
	return {
		{ "sword_iron", 3 },
		{ "sword_steel", 1 },
		{ "shield_wood", 5 },
		{ "armor_iron", 1 },
		{ "armor_leather", 2 },
		{ "potion_hp", -1 },
		{ "potion_mp", -1 },
		{ "ore_iron", -1 },
		{ "wood", -1 }
	};
}

TArray<FAstroInventorySlot> AAstroInventoryManagerBase::GetDefaultInventorySlots(int32 SlotCount)
{
	TArray<FAstroInventorySlot> Slots;
	Slots.SetNum(FMath::Max(3, SlotCount));
	Slots[0] = { "potion_hp", 5 };
	Slots[1] = { "wood", 10 };
	Slots[2] = { "ore_iron", 8 };
	return Slots;
}

bool AAstroInventoryManagerBase::FindCatalogItem(const TArray<FAstroItemDefinition>& InCatalog, FName ItemId, FAstroItemDefinition& Item)
{
	if (const FAstroItemDefinition* Found = InCatalog.FindByPredicate([ItemId](const FAstroItemDefinition& Candidate)
	{
		return Candidate.ItemId == ItemId;
	}))
	{
		Item = *Found;
		return true;
	}
	return false;
}

bool AAstroInventoryManagerBase::FindShopEntryData(const TArray<FAstroShopEntry>& InShopEntries, FName ItemId, int32& EntryIndex, FAstroShopEntry& Entry)
{
	for (int32 Index = 0; Index < InShopEntries.Num(); ++Index)
	{
		if (InShopEntries[Index].ItemId == ItemId)
		{
			EntryIndex = Index;
			Entry = InShopEntries[Index];
			return true;
		}
	}
	EntryIndex = INDEX_NONE;
	return false;
}

int32 AAstroInventoryManagerBase::CountInventoryItem(const TArray<FAstroInventorySlot>& InSlots, FName ItemId)
{
	int32 Total = 0;
	for (const FAstroInventorySlot& Slot : InSlots)
	{
		if (Slot.ItemId == ItemId)
		{
			Total += Slot.Quantity;
		}
	}
	return Total;
}

bool AAstroInventoryManagerBase::CanStoreInventoryItem(const TArray<FAstroItemDefinition>& InCatalog, const TArray<FAstroInventorySlot>& InSlots, FName ItemId, int32 Quantity)
{
	FAstroItemDefinition Item;
	if (Quantity <= 0 || !FindCatalogItem(InCatalog, ItemId, Item))
	{
		return false;
	}

	int32 Capacity = 0;
	for (const FAstroInventorySlot& Slot : InSlots)
	{
		if (Slot.IsEmpty())
		{
			Capacity += Item.MaxStack;
		}
		else if (Slot.ItemId == ItemId)
		{
			Capacity += FMath::Max(0, Item.MaxStack - Slot.Quantity);
		}
		if (Capacity >= Quantity)
		{
			return true;
		}
	}
	return false;
}

bool AAstroInventoryManagerBase::StoreInventoryItem(TArray<FAstroInventorySlot>& InSlots, const TArray<FAstroItemDefinition>& InCatalog, FName ItemId, int32 Quantity)
{
	FAstroItemDefinition Item;
	if (!CanStoreInventoryItem(InCatalog, InSlots, ItemId, Quantity) || !FindCatalogItem(InCatalog, ItemId, Item))
	{
		return false;
	}

	int32 Remaining = Quantity;
	for (FAstroInventorySlot& Slot : InSlots)
	{
		if (Slot.ItemId == ItemId && Slot.Quantity < Item.MaxStack)
		{
			const int32 Added = FMath::Min(Remaining, Item.MaxStack - Slot.Quantity);
			Slot.Quantity += Added;
			Remaining -= Added;
			if (Remaining == 0)
			{
				return true;
			}
		}
	}

	for (FAstroInventorySlot& Slot : InSlots)
	{
		if (Slot.IsEmpty())
		{
			const int32 Added = FMath::Min(Remaining, Item.MaxStack);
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

bool AAstroInventoryManagerBase::RemoveInventoryItem(TArray<FAstroInventorySlot>& InSlots, FName ItemId, int32 Quantity)
{
	if (Quantity <= 0 || CountInventoryItem(InSlots, ItemId) < Quantity)
	{
		return false;
	}

	int32 Remaining = Quantity;
	for (int32 Index = InSlots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FAstroInventorySlot& Slot = InSlots[Index];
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

bool AAstroInventoryManagerBase::SetShopEntryStock(TArray<FAstroShopEntry>& InShopEntries, int32 EntryIndex, int32 NewStock)
{
	if (!InShopEntries.IsValidIndex(EntryIndex))
	{
		return false;
	}
	InShopEntries[EntryIndex].Stock = NewStock;
	return true;
}

bool AAstroInventoryManagerBase::SwapInventorySlotData(TArray<FAstroInventorySlot>& InSlots, int32 FromIndex, int32 ToIndex)
{
	if (!InSlots.IsValidIndex(FromIndex) || !InSlots.IsValidIndex(ToIndex) || FromIndex == ToIndex)
	{
		return false;
	}
	InSlots.Swap(FromIndex, ToIndex);
	return true;
}

void AAstroInventoryManagerBase::SortInventorySlotData(TArray<FAstroInventorySlot>& InSlots, const TArray<FAstroItemDefinition>& InCatalog, int32 MaxSlots)
{
	TArray<FAstroInventorySlot> Occupied;
	for (const FAstroInventorySlot& Slot : InSlots)
	{
		if (!Slot.IsEmpty())
		{
			Occupied.Add(Slot);
		}
	}

	auto FindItem = [&InCatalog](FName ItemId) -> const FAstroItemDefinition*
	{
		return InCatalog.FindByPredicate([ItemId](const FAstroItemDefinition& Item)
		{
			return Item.ItemId == ItemId;
		});
	};
	Occupied.Sort([&FindItem](const FAstroInventorySlot& A, const FAstroInventorySlot& B)
	{
		const FAstroItemDefinition* ItemA = FindItem(A.ItemId);
		const FAstroItemDefinition* ItemB = FindItem(B.ItemId);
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

	InSlots.SetNum(FMath::Max(3, MaxSlots));
	for (FAstroInventorySlot& Slot : InSlots)
	{
		Slot = {};
	}
	for (int32 Index = 0; Index < Occupied.Num() && Index < InSlots.Num(); ++Index)
	{
		InSlots[Index] = Occupied[Index];
	}
}

TArray<FAstroDisplaySlot> AAstroInventoryManagerBase::BuildShopDisplaySlots(const TArray<FAstroItemDefinition>& InCatalog, const TArray<FAstroShopEntry>& InShopEntries, EAstroItemCategory Filter)
{
	TArray<FAstroDisplaySlot> Result;
	for (int32 Index = 0; Index < InShopEntries.Num(); ++Index)
	{
		const FAstroShopEntry& Entry = InShopEntries[Index];
		FAstroItemDefinition Item;
		if (Entry.Stock == 0 || !FindCatalogItem(InCatalog, Entry.ItemId, Item) ||
			(Filter != EAstroItemCategory::All && Item.Category != Filter))
		{
			continue;
		}
		FAstroDisplaySlot Display;
		Display.SlotIndex = Index;
		Display.Item = Item;
		Display.Quantity = Entry.Stock;
		Display.Stock = Entry.Stock;
		Display.bEmpty = false;
		Result.Add(Display);
	}
	return Result;
}

TArray<FAstroDisplaySlot> AAstroInventoryManagerBase::BuildInventoryDisplaySlots(const TArray<FAstroItemDefinition>& InCatalog, const TArray<FAstroInventorySlot>& InSlots, EAstroItemCategory Filter)
{
	TArray<FAstroDisplaySlot> Result;
	for (int32 Index = 0; Index < InSlots.Num(); ++Index)
	{
		const FAstroInventorySlot& Slot = InSlots[Index];
		FAstroItemDefinition Item;
		const bool bHasItem = !Slot.IsEmpty() && FindCatalogItem(InCatalog, Slot.ItemId, Item);
		if (Filter != EAstroItemCategory::All && (!bHasItem || Item.Category != Filter))
		{
			continue;
		}
		FAstroDisplaySlot Display;
		Display.SlotIndex = Index;
		Display.bEmpty = !bHasItem;
		if (bHasItem)
		{
			Display.Item = Item;
			Display.Quantity = Slot.Quantity;
		}
		Result.Add(Display);
	}
	return Result;
}

FLinearColor AAstroInventoryManagerBase::GetRarityColor(EAstroItemRarity Rarity)
{
	switch (Rarity)
	{
	case EAstroItemRarity::Uncommon: return FLinearColor(0.22f, 0.82f, 0.35f, 1.0f);
	case EAstroItemRarity::Rare: return FLinearColor(0.22f, 0.52f, 1.0f, 1.0f);
	case EAstroItemRarity::Epic: return FLinearColor(0.68f, 0.35f, 1.0f, 1.0f);
	case EAstroItemRarity::Legendary: return FLinearColor(1.0f, 0.56f, 0.16f, 1.0f);
	default: return FLinearColor(0.78f, 0.82f, 0.9f, 1.0f);
	}
}

FText AAstroInventoryManagerBase::GetCategoryLabel(EAstroItemCategory Category)
{
	switch (Category)
	{
	case EAstroItemCategory::Weapon: return LOCTEXT("Weapon", "武器");
	case EAstroItemCategory::Armor: return LOCTEXT("Armor", "防具");
	case EAstroItemCategory::Potion: return LOCTEXT("Potion", "药水");
	case EAstroItemCategory::Material: return LOCTEXT("Material", "材料");
	default: return LOCTEXT("All", "全部");
	}
}

FString AAstroInventoryManagerBase::GetIconAssetPath(FName IconName)
{
	return FString::Printf(TEXT("/AstroInventory/UI/Textures/%s.%s"), *IconName.ToString(), *IconName.ToString());
}

#undef LOCTEXT_NAMESPACE
