#include "InputHintWidget.h"
#include "../Save/DemoSaveMenu.h"
#include "DemoMapWidget.h"
#include "InputHintDataAsset.h"
#include "Inventory/DemoInventoryPanel.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"

TSharedRef<SWidget> UInputHintWidget::RebuildWidget()
{
    return SNew(SBox);
}

void UInputHintWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetVisibility(ESlateVisibility::HitTestInvisible);
    data = LoadObject<UInputHintDataAsset>(nullptr,
        TEXT("/Game/GameplayAbilitySystem/Data/InputHints/DA_InputHints.DA_InputHints"));
    if (auto* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer()))
    {
        input->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::updateKeys);
        updateKeys();
    }
    if (auto* viewport = UGameViewportSubsystem::Get())
    {
        viewport->OnWidgetAdded.AddUObject(this, &ThisClass::added);
        viewport->OnWidgetRemoved.AddUObject(this, &ThisClass::removed);
    }
}

void UInputHintWidget::NativeDestruct()
{
    if (auto* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer()))
    {
        input->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::updateKeys);
    }
    if (auto* viewport = UGameViewportSubsystem::Get())
    {
        viewport->OnWidgetAdded.RemoveAll(this);
        viewport->OnWidgetRemoved.RemoveAll(this);
    }
    for (auto& entry : panels)
    {
        if (auto* widget = entry.Key.Get())
        {
            widget->OnNativeVisibilityChanged.RemoveAll(this);
        }
    }
    panels.Empty();
    current = EPanel::Gameplay;
    Super::NativeDestruct();
}

void UInputHintWidget::updateKeys()
{
    mappedKeys.Reset();
    auto* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer());
    if (!data || !input)
        return;
    for (const auto* list : {&data->gameplay, &data->shop, &data->backpack, &data->talents, &data->worldMap, &data->quests})
    {
        for (const auto& row : *list)
        {
            if (!row.action || mappedKeys.Contains(row.action.Get()))
                continue;
            const auto keys = input->QueryKeysMappedToAction(row.action);
            if (auto* key = keys.FindByPredicate([](const FKey& k) { return !k.IsGamepadKey(); }))
                mappedKeys.Add(row.action.Get(), *key);
        }
    }
    InvalidateLayoutAndVolatility();
}

void UInputHintWidget::added(UWidget* widget, ULocalPlayer* player)
{
    auto* panel = Cast<UUserWidget>(widget);
    if (!panel || panel == this || panel->GetWorld() != GetWorld() ||
        (player && player != GetOwningLocalPlayer()) ||
        (panel->GetOwningPlayer() && panel->GetOwningPlayer() != GetOwningPlayer()))
    {
        return;
    }

    const FName name = panel->GetClass()->GetFName();
    EPanel kind;
    if (const auto* map = Cast<UDemoMapWidget>(panel); map && map->isLargeMap())
        kind = EPanel::WorldMap;
    else if (const auto* inventory = Cast<UDemoInventoryPanel>(panel))
        kind = inventory->isBackpack() ? EPanel::Backpack : EPanel::Shop;
    else if (name == TEXT("W_TalentTree_C"))
        kind = EPanel::Talents;
    else if (name == TEXT("WBP_Quest_C"))
        kind = EPanel::Quests;
    else if (name == TEXT("WBP_DialogPanel_C"))
        kind = EPanel::Dialog;
    else if (panel->IsA<UDemoSaveMenu>())
        kind = EPanel::Save;
    else
        return;

    panels.Add(panel, kind);
    panel->OnNativeVisibilityChanged.AddUObject(this, &ThisClass::refresh);
    refresh();
}

void UInputHintWidget::removed(UWidget* widget)
{
    auto* panel = Cast<UUserWidget>(widget);
    if (panel && panels.Remove(panel))
    {
        panel->OnNativeVisibilityChanged.RemoveAll(this);
        refresh();
    }
}

void UInputHintWidget::refresh(ESlateVisibility)
{
    current = EPanel::Gameplay;
    int32 highest = MIN_int32;
    auto* viewport = UGameViewportSubsystem::Get();
    for (auto& entry : panels)
    {
        auto* panel = entry.Key.Get();
        if (viewport && panel && panel->IsVisible())
        {
            const int32 z = viewport->GetWidgetSlot(panel).ZOrder;
            if (z >= highest)
            {
                highest = z;
                current = entry.Value;
            }
        }
    }
    InvalidateLayoutAndVolatility();
}

int32 UInputHintWidget::NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& cullingRect,
    FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const
{
    const int32 base = Super::NativePaint(args, geometry, cullingRect, elements, layer, style, enabled);
    if (!data || current == EPanel::Dialog || current == EPanel::Save)
        return base;

    const auto& rows = current == EPanel::WorldMap ? data->worldMap :
        current == EPanel::Backpack ? data->backpack : current == EPanel::Shop ? data->shop : current == EPanel::Talents ? data->talents :
        current == EPanel::Quests ? data->quests : data->gameplay;
    if (rows.IsEmpty())
        return base;

    auto measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const auto font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 14);
    const auto bold = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12);
    const auto accent = data->accent;
    const auto ivory = data->textColor;
    const FLinearColor ink(.017f, .016f, .019f, .97f);
    const FLinearColor rim(accent.R, accent.G, accent.B, .52f);

    auto displayKey = [this](const FDemoInputHint& row)
    {
        const auto* mapped = mappedKeys.Find(row.action.Get());
        return mapped ? *mapped : row.key;
    };
    float labelWidth = 0, capWidth = 30;
    for (const auto& row : rows)
    {
        labelWidth = FMath::Max(labelWidth, float(measure->Measure(row.label, font).X));
        const FKey key = displayKey(row);
        if (!key.IsMouseButton())
            capWidth = FMath::Max(capWidth, float(measure->Measure(key.GetDisplayName(), bold).X) + 14);
    }
    const float w = labelWidth + capWidth + 44;
    const float h = 34.f * rows.Num() + 14;
    const FVector2f size(geometry.GetLocalSize());
    const FVector2f inset(data->bottomRightInset);
    const float s = FMath::Min3(data->hintScale, (size.Y - inset.Y) / h, (size.X - inset.X) / w);
    if (s <= 0)
        return base;
    const FVector2f origin(size.X - inset.X - w * s, size.Y - inset.Y - h * s);
    auto rect = [&](float x, float y, float width, float height)
    {
        return geometry.ToPaintGeometry(FVector2f(width, height), FSlateLayoutTransform(s, origin + FVector2f(x,y) * s));
    };
    auto box = [&](int32 z, float x, float y, float width, float height, float radius, FLinearColor fill,
                   FLinearColor border = FLinearColor::Transparent, float stroke = 0.f)
    {
        const FSlateRoundedBoxBrush brush(FLinearColor::White, radius, border, stroke);
        FSlateDrawElement::MakeBox(elements, base+z, rect(x,y,width,height), &brush, ESlateDrawEffect::None, fill);
    };
    auto text = [&](const FText& value, const FSlateFontInfo& face, float x, float y, FLinearColor color)
    {
        FVector2f extent(measure->Measure(value, face));
        FSlateDrawElement::MakeText(elements, base+6, rect(x-extent.X/2,y-extent.Y/2,extent.X,extent.Y),
            value, face, ESlateDrawEffect::None, color);
    };

    box(1, 0, 2, w, h, 9, FLinearColor(0,0,0,.28f));
    box(2, 0, 0, w, h, 9, data->background, rim, 1);
    box(3, 0, 12, 2, h-24, 1, accent);
    const float x = w - 12 - capWidth/2;
    for (int32 i = 0; i < rows.Num(); ++i)
    {
        const auto& row = rows[i];
        const float y = 24 + 34 * i;
        const float tw = measure->Measure(row.label, font).X;
        text(row.label, font, 16 + labelWidth - tw/2, y, ivory);
        const FKey key = displayKey(row);
        const bool scroll = key == EKeys::MouseScrollUp || key == EKeys::MouseScrollDown;
        if (scroll || key == EKeys::LeftMouseButton || key == EKeys::RightMouseButton || key == EKeys::MiddleMouseButton)
        {
            const float mx = scroll ? x-5 : x;
            box(3, mx-9, y-13, 18, 26, 9, ink, ivory, 1.5f);
            if (scroll || key == EKeys::MiddleMouseButton)
                box(4, mx-2, y-10, 4, 10, 2, accent);
            else
                box(4, mx + (key == EKeys::LeftMouseButton ? -7 : 1), y-10, 6, 10, 3, accent);
            box(5, mx-7, y+1, 14, 1, .5f, rim);
            if (scroll)
            {
                const float d = key == EKeys::MouseScrollUp ? -1 : 1;
                TArray<FVector2f> arrow{{x+7,y-2*d},{x+11,y+3*d},{x+15,y-2*d}};
                FSlateDrawElement::MakeLines(elements, base+5, rect(0,0,w,h), MoveTemp(arrow),
                    ESlateDrawEffect::None, accent, true, 2);
            }
        }
        else
        {
            box(3, x-capWidth/2, y-11, capWidth, 26, 5, FLinearColor(.19f,.14f,.07f));
            box(4, x-capWidth/2, y-13, capWidth, 25, 5, ink, rim, 1.25f);
            text(key.GetDisplayName(), bold, x, y-1, accent);
        }
    }
    return base+6;
}
