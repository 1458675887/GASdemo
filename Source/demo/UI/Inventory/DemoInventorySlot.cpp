#include "DemoInventorySlot.h"
#include "DemoInventoryPanel.h"
#include "AstroInventoryManagerBase.h"
#include "../../Items/DemoItemSubsystem.h"
#include "../../Items/DemoItemDefinition.h"
#include "Engine/GameInstance.h"
#include "Blueprint/DragDropOperation.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Engine/Texture2D.h"

void UDemoInventorySlot::configure(UDemoInventoryPanel* owner, const FAstroDisplaySlot& value, bool shop)
{
    panel = owner;
    fromShop = shop;
    const bool iconChanged = data.bEmpty != value.bEmpty || data.Item.ItemId != value.Item.ItemId;
    data = value;
    mark(false);
    const auto visibility = data.bEmpty ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible;
    icon->SetVisibility(visibility);
    rarity->SetVisibility(visibility);
    const auto& itemInfo = data.Item;
    if (iconChanged)
    {
        const auto* item = data.bEmpty ? nullptr : GetGameInstance()->GetSubsystem<UDemoItemSubsystem>()->findItem(itemInfo.ItemId);
        icon->SetBrushFromTexture(item ? item->icon.Get() : nullptr);
    }
    rarity->SetBrushColor(AAstroInventoryManagerBase::GetRarityColor(itemInfo.Rarity));
    const int32 count = shop ? data.Stock : data.Quantity;
    quantity->SetText(!data.bEmpty && (shop ? count >= 0 : count > 1) ? FText::AsNumber(count) : FText::GetEmpty());
    SetToolTipText(data.bEmpty ? FText::GetEmpty() : itemInfo.DisplayName);
}

UTexture2D* UDemoInventorySlot::texture() const
{
    return Cast<UTexture2D>(icon->GetBrush().GetResourceObject());
}

void UDemoInventorySlot::mark(bool active)
{
    highlight->SetVisibility(active ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

FReply UDemoInventorySlot::NativeOnMouseButtonDown(const FGeometry& geometry, const FPointerEvent& mouse)
{
    if (mouse.GetEffectingButton() != EKeys::LeftMouseButton || data.bEmpty || !panel.IsValid())
        return Super::NativeOnMouseButtonDown(geometry, mouse);
    panel->selectItem(this);
    if (!fromShop && panel->canDrag())
        return FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
    return FReply::Handled();
}

void UDemoInventorySlot::NativeOnDragDetected(const FGeometry&, const FPointerEvent&, UDragDropOperation*& op)
{
    if (fromShop || data.bEmpty || !panel.IsValid() || !panel->canDrag())
        return;
    op = NewObject<UDragDropOperation>();
    op->Payload = this;
    op->Pivot = EDragPivot::CenterCenter;
    auto* image = NewObject<UImage>(op);
    image->SetBrushFromTexture(texture());
    image->SetDesiredSizeOverride(FVector2D(56,56));
    image->SetVisibility(ESlateVisibility::HitTestInvisible);
    op->DefaultDragVisual = image;
}

bool UDemoInventorySlot::NativeOnDrop(const FGeometry&, const FDragDropEvent&, UDragDropOperation* op)
{
    auto* source = op ? Cast<UDemoInventorySlot>(op->Payload) : nullptr;
    if (!source || source == this || fromShop || source->fromShop || !panel.IsValid() ||
        source->panel != panel || !panel->canDrag() || data.SlotIndex < 0 || source->data.SlotIndex < 0)
        return false;
    panel->swapItems(source->data.SlotIndex, data.SlotIndex);
    return true;
}
