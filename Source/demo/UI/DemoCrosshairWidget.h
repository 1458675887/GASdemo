#pragma once

#include "Blueprint/UserWidget.h"
#include "DemoCrosshairWidget.generated.h"

UCLASS()
class DEMO_API UDemoCrosshairWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "1"))
	float size = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "1"))
	float lineThickness = 2.0f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
