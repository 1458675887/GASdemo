#pragma once

#include "CoreMinimal.h"
#include "AstroInventoryTypes.generated.h"

UENUM(BlueprintType)
enum class EAstroInventoryImplementation : uint8
{
	Blueprint UMETA(DisplayName = "Blueprint"),
	NativeCpp UMETA(DisplayName = "Native C++")
};

UENUM(BlueprintType)
enum class EAstroItemCategory : uint8
{
	Weapon UMETA(DisplayName = "武器"),
	Armor UMETA(DisplayName = "防具"),
	Potion UMETA(DisplayName = "药水"),
	Material UMETA(DisplayName = "材料"),
	All = 255 UMETA(DisplayName = "全部")
};

UENUM(BlueprintType)
enum class EAstroItemRarity : uint8
{
	Common UMETA(DisplayName = "普通"),
	Uncommon UMETA(DisplayName = "优秀"),
	Rare UMETA(DisplayName = "稀有"),
	Epic UMETA(DisplayName = "史诗"),
	Legendary UMETA(DisplayName = "传说")
};

USTRUCT(BlueprintType)
struct ASTROINVENTORY_API FAstroItemDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EAstroItemCategory Category = EAstroItemCategory::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EAstroItemRarity Rarity = EAstroItemRarity::Common;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = "0"))
	int32 BuyPrice = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = "0"))
	int32 SellPrice = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item", meta = (ClampMin = "1"))
	int32 MaxStack = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FName IconName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText Stats;
};

USTRUCT(BlueprintType)
struct ASTROINVENTORY_API FAstroInventorySlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0"))
	int32 Quantity = 0;

	bool IsEmpty() const
	{
		return ItemId.IsNone() || Quantity <= 0;
	}
};

USTRUCT(BlueprintType)
struct ASTROINVENTORY_API FAstroShopEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shop", meta = (ClampMin = "-1"))
	int32 Stock = -1;
};

USTRUCT(BlueprintType)
struct ASTROINVENTORY_API FAstroDisplaySlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	int32 SlotIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FAstroItemDefinition Item;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	int32 Stock = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	bool bEmpty = true;
};
