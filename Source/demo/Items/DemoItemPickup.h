#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Styling/SlateBrush.h"
#include "DemoItemPickup.generated.h"

UCLASS(Blueprintable)
class DEMO_API ADemoItemPickup : public AActor
{
	GENERATED_BODY()
public:
	ADemoItemPickup();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot", meta=(ExposeOnSpawn=true))
	TObjectPtr<class UDemoItemDefinition> item;

	static void interact(APawn* player);

protected:
	virtual void BeginPlay() override;
	virtual void NotifyActorBeginOverlap(AActor* other) override;
	virtual void NotifyActorEndOverlap(AActor* other) override;

private:
	UPROPERTY(VisibleAnywhere, Category="Loot")
	TObjectPtr<class USphereComponent> range;
	UPROPERTY(VisibleAnywhere, Category="Loot")
	TObjectPtr<class UWidgetComponent> marker;
	UPROPERTY()
	FSlateBrush icon;
	TSharedPtr<class STextBlock> prompt;
	void showPrompt(const FText& text);
};
