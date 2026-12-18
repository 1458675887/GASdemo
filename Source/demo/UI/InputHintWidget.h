#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InputHintWidget.generated.h"

class UInputHintDataAsset;

UCLASS()
class DEMO_API UInputHintWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual int32 NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& cullingRect,
        FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UInputHintDataAsset> data;

    enum class EPanel { Gameplay, Shop, Backpack, Talents, WorldMap, Quests, Dialog, Save };
    TMap<TWeakObjectPtr<UUserWidget>, EPanel> panels;
    EPanel current = EPanel::Gameplay;
    TMap<const class UInputAction*, FKey> mappedKeys;
    UFUNCTION()
    void updateKeys();
    void added(UWidget* widget, ULocalPlayer* player);
    void removed(UWidget* widget);
    void refresh(ESlateVisibility visibility = ESlateVisibility::Visible);
};
