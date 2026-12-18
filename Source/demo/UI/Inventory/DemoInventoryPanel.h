#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "DemoInventoryPanel.generated.h"

UCLASS(Abstract, Blueprintable)
class DEMO_API UDemoInventoryPanel : public UUserWidget
{
    GENERATED_BODY()

public:
    void open(class AAstroInventoryManagerBase* source);
    void refresh();
    void selectItem(class UDemoInventorySlot* cell);
    void swapItems(int32 from, int32 to);
    bool isBackpack() const { return !shopGrid; }
    bool canDrag() const { return bagFilter == EAstroItemCategory::All; }

protected:
    virtual void NativeOnInitialized() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<class AAstroInventoryManagerBase> manager;
    UPROPERTY(EditDefaultsOnly, Category="Inventory")
    TObjectPtr<class USoundBase> buySound;
    UPROPERTY(EditDefaultsOnly, Category="Inventory")
    TObjectPtr<class USoundBase> sellSound;
    UPROPERTY(EditDefaultsOnly, Category="Inventory")
    TObjectPtr<class USoundBase> failSound;

    EAstroItemCategory shopFilter = EAstroItemCategory::All;
    EAstroItemCategory bagFilter = EAstroItemCategory::All;
    TWeakObjectPtr<class UDemoInventorySlot> selected;
    void filter(bool shop, EAstroItemCategory category);
    void fill(class UUniformGridPanel* grid, const TArray<FAstroDisplaySlot>& items, bool shop);
    void feedback(const FText& message, bool success, bool selling = false);
    UFUNCTION()
    void trade();
    UFUNCTION()
    void sortItems();
    UFUNCTION()
    void closePanel();

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<class UUniformGridPanel> shopGrid;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UUniformGridPanel> bagGrid;
    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<class UHorizontalBox> shopTabs;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UHorizontalBox> bagTabs;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UDemoItemDetail> detail;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UDemoInventoryToast> toast;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> goldText;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UButton> sortButton;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UButton> closeButton;
};
