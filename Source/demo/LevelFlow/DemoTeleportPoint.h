#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DemoTeleportPoint.generated.h"

class AController;
class APawn;
class UArrowComponent;
class UPrimitiveComponent;
class USphereComponent;
class UWidgetComponent;

UCLASS(Blueprintable)
class DEMO_API ADemoTeleportPoint : public AActor
{
	GENERATED_BODY()

public:
	ADemoTeleportPoint();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void onTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void OpenTarget();

	UPROPERTY(VisibleAnywhere, Category="Teleport")
	TObjectPtr<USphereComponent> sphereCollision;

	UPROPERTY(VisibleAnywhere, Category="Teleport")
	TObjectPtr<UArrowComponent> arrow;

	UPROPERTY(VisibleAnywhere, Category="Teleport")
	TObjectPtr<UWidgetComponent> destinationLabel;

	UPROPERTY(EditAnywhere, Category="Teleport")
	FName targetLevelName;

	UPROPERTY(EditAnywhere, Category="Teleport")
	FText displayName;

	UPROPERTY(EditAnywhere, Category="Teleport")
	bool bRequirePlayerOnly = true;

	UPROPERTY(EditAnywhere, Category="Teleport", meta=(EditCondition="bRequirePlayerOnly"))
	TSubclassOf<APawn> playerPawnClass;

	UPROPERTY(EditAnywhere, Category="Teleport", meta=(ClampMin="0.0", Units="s"))
	float triggerDelay = 0.2f;

	bool bHasTriggered = false;
	FTimerHandle TravelTimer;
};
