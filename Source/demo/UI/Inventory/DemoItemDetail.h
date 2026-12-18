#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "DemoItemDetail.generated.h"

UCLASS(Abstract, Blueprintable)
class DEMO_API UDemoItemDetail : public UUserWidget
{
    GENERATED_BODY()

public:
    void showItem(const class UDemoInventorySlot* cell, bool backpack);
    class UButton* button() const { return actionButton; }

    FSimpleDelegate useRequested;
    FAnchorData actionLayout;
protected:
    virtual void NativeOnInitialized() override;
private:
    UPROPERTY(Transient)
    TObjectPtr<UButton> useButton;
    UFUNCTION()
    void requestUse();
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> itemName;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> description;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> stats;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> price;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> actionLabel;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UImage> preview;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UButton> actionButton;
};
