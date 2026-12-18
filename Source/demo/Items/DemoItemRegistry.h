#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DemoItemRegistry.generated.h"

UCLASS(BlueprintType)
class DEMO_API UDemoItemRegistry : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Items")
	TArray<TObjectPtr<class UDemoItemDefinition>> definitions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	TObjectPtr<class UDemoItemDefinition> enemyDrop;
};
