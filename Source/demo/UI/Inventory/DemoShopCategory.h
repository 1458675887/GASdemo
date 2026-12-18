#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "DemoShopCategory.generated.h"

UCLASS(Abstract, Blueprintable)
class DEMO_API UDemoShopCategory : public UUserWidget
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory")
    EAstroItemCategory category = EAstroItemCategory::All;
    DECLARE_DELEGATE_OneParam(FChosen, EAstroItemCategory);
    FChosen chosen;
    void mark(EAstroItemCategory current);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;

private:
    UFUNCTION()
    void choose();

    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UButton> tabButton;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> tabLabel;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UBorder> indicator;
};
