#include "DemoItemDetail.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "../../Items/DemoItemDefinition.h"
#include "../../Items/DemoItemSubsystem.h"
#include "Engine/GameInstance.h"
#include "DemoInventorySlot.h"
#include "AstroInventoryManagerBase.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UDemoItemDetail::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* canvas = CastChecked<UCanvasPanel>(actionButton->GetParent());
    auto* slot = CastChecked<UCanvasPanelSlot>(actionButton->Slot);
    useButton = WidgetTree->ConstructWidget<UButton>();
    useButton->SetStyle(actionButton->GetStyle());
    useButton->SetBackgroundColor(actionButton->GetBackgroundColor());
    auto* label = WidgetTree->ConstructWidget<UTextBlock>();
    label->SetText(NSLOCTEXT("Items","Use","使用"));
    label->SetFont(actionLabel->GetFont());
    label->SetColorAndOpacity(actionLabel->GetColorAndOpacity());
    useButton->AddChild(label);
    actionLayout = slot->GetLayout();
    canvas->AddChildToCanvas(useButton)->SetLayout(actionLayout);
    useButton->SetVisibility(ESlateVisibility::Collapsed);
    useButton->OnClicked.AddDynamic(this, &ThisClass::requestUse);
}

void UDemoItemDetail::requestUse()
{
    useRequested.ExecuteIfBound();
}

void UDemoItemDetail::showItem(const UDemoInventorySlot* cell, bool backpack)
{
    const bool buying = cell && cell->isShop();
    const auto* definition = cell && !buying ?
        GetGameInstance()->GetSubsystem<UDemoItemSubsystem>()->findItem(cell->item().Item.ItemId) : nullptr;
    const bool usable = definition && definition->canUse();
    auto* original = CastChecked<UCanvasPanelSlot>(useButton->Slot);
    auto* trade = CastChecked<UCanvasPanelSlot>(actionButton->Slot);
    auto layout = actionLayout;
    original->SetLayout(actionLayout);
    if (usable)
    {
        const float half = (layout.Offsets.Right - 10.f) * .5f;
        layout.Offsets.Left += half + 10.f;
        layout.Offsets.Right = half;
        original->SetSize(FVector2D(half, layout.Offsets.Bottom));
    }
    trade->SetLayout(layout);
    useButton->SetVisibility(usable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    actionButton->SetIsEnabled(cell != nullptr);
    preview->SetVisibility(cell ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    preview->SetBrushFromTexture(cell ? cell->texture() : nullptr);
    if (!cell)
    {
        itemName->SetText(NSLOCTEXT("DemoInventory","Pick","选择物品"));
        itemName->SetColorAndOpacity(FSlateColor(FLinearColor::White));
        description->SetText(backpack ? NSLOCTEXT("DemoInventory","BagHelp","选择背包中的物品查看详情或出售。") :
            NSLOCTEXT("DemoInventory","Help","选择商店中的物品购买，或选择背包中的物品出售。"));
        stats->SetText(FText::GetEmpty());
        price->SetText(FText::GetEmpty());
        actionLabel->SetText(backpack ? NSLOCTEXT("DemoInventory","Sell","出售") : NSLOCTEXT("DemoInventory","Trade","交易"));
        return;
    }
    const auto& item = cell->item().Item;
    itemName->SetText(item.DisplayName);
    itemName->SetColorAndOpacity(FSlateColor(AAstroInventoryManagerBase::GetRarityColor(item.Rarity)));
    description->SetText(item.Description);
    stats->SetText(item.Stats);
    price->SetText(FText::Format(NSLOCTEXT("DemoInventory","Gold","{0} 金币"), FText::AsNumber(buying ? item.BuyPrice : item.SellPrice)));
    actionLabel->SetText(buying ? NSLOCTEXT("DemoInventory","Buy","购买") : NSLOCTEXT("DemoInventory","Sell","出售"));
}
