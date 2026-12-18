#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "DemoInventoryToast.generated.h"

UCLASS(Abstract, Blueprintable)
class DEMO_API UDemoInventoryToast : public UUserWidget
{
    GENERATED_BODY()

public:
    void showMessage(const FText& text, bool success);
    void clearMessage();

private:
    FTimerHandle timeout;

    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> messageText;
};
