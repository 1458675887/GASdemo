#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroInventoryTypes.h"
#include "AstroInventoryDemoController.generated.h"

class AAstroInventoryManagerBase;
class UAstroInventoryWidget;

UCLASS(Blueprintable)
class ASTROINVENTORY_API AAstroInventoryDemoController : public AActor
{
	GENERATED_BODY()

public:
	AAstroInventoryDemoController();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Inventory", meta = (DisplayName = "Implementation"))
	EAstroInventoryImplementation Implementation = EAstroInventoryImplementation::Blueprint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Inventory")
	TSubclassOf<AAstroInventoryManagerBase> BlueprintManagerClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Inventory")
	TSubclassOf<UAstroInventoryWidget> InventoryWidgetClass;

private:
	UPROPERTY()
	TObjectPtr<AAstroInventoryManagerBase> ActiveManager;

	UPROPERTY()
	TObjectPtr<UAstroInventoryWidget> InventoryWidget;
};
