#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DemoItemDefinition.generated.h"

UENUM(BlueprintType)
enum class EDemoItemKind : uint8 { Weapon, Armor, Potion, Material };

UENUM(BlueprintType)
enum class EDemoItemQuality : uint8 { Common, Uncommon, Rare, Epic, Legendary };

UCLASS(BlueprintType)
class DEMO_API UDemoItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FName itemId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FText displayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(MultiLine=true))
	FText description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TObjectPtr<UTexture2D> icon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	EDemoItemKind category = EDemoItemKind::Material;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	EDemoItemQuality rarity = EDemoItemQuality::Common;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
	int32 maxStack = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Value", meta=(ClampMin="0"))
	int32 buyPrice = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Value", meta=(ClampMin="0"))
	int32 sellPrice = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	FText stats;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Consumption", meta=(ClampMin="0"))
	float healing = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Consumption")
	TSubclassOf<class UDemoHealEffect> useEffect;

	UFUNCTION(BlueprintPure, Category="Item")
	bool canUse() const;
	UFUNCTION(BlueprintPure, Category="Item")
	FText getStats() const;
};
