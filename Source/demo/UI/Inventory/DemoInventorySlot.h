#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "DemoInventorySlot.generated.h"

UCLASS(Abstract, Blueprintable)
class DEMO_API UDemoInventorySlot : public UUserWidget
{
    GENERATED_BODY()

public:
    void configure(class UDemoInventoryPanel* owner, const FAstroDisplaySlot& value, bool shop);
    void mark(bool active);
    const FAstroDisplaySlot& item() const { return data; }
    bool isShop() const { return fromShop; }
    UTexture2D* texture() const;

protected:
    virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    virtual void NativeOnDragDetected(const FGeometry&, const FPointerEvent&, UDragDropOperation*&) override;
    virtual bool NativeOnDrop(const FGeometry&, const FDragDropEvent&, UDragDropOperation*) override;

private:
    TWeakObjectPtr<class UDemoInventoryPanel> panel;
    FAstroDisplaySlot data;
    bool fromShop = false;

    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UImage> icon;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> quantity;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UBorder> rarity;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UBorder> highlight;
};
