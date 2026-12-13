#pragma once

#include "CoreMinimal.h"
#include "AstroInventoryTypes.h"
#include "Engine/DataAsset.h"
#include "InventoryDataAsset.generated.h"

class AAstroInventoryManagerBase;

UCLASS(BlueprintType)
class DEMO_API UInventoryDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "0"))
	int32 initialGold = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "1", ClampMax = "24"))
	int32 maxSlots = 24;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (TitleProperty = "DisplayName"))
	TArray<FAstroItemDefinition> catalog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (TitleProperty = "ItemId", ToolTip = "Stock -1 means unlimited stock."))
	TArray<FAstroShopEntry> shopEntries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (TitleProperty = "ItemId", ToolTip = "Array index is the starting slot. Remaining slots are empty."))
	TArray<FAstroInventorySlot> inventorySlots;

	bool initializeManager(AAstroInventoryManagerBase& manager) const;
};
