#include "DemoInventoryPanel.h"
#include "../../Items/DemoItemSubsystem.h"
#include "Engine/GameInstance.h"
#include "DemoInventorySlot.h"
#include "DemoInventoryToast.h"
#include "DemoShopCategory.h"
#include "DemoItemDetail.h"
#include "../DemoInventoryBridge.h"
#include "AstroInventoryManagerBase.h"
#include "Components/HorizontalBox.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/TextBlock.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UDemoInventoryPanel::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    closeButton->OnClicked.AddDynamic(this, &ThisClass::closePanel);
    sortButton->OnClicked.AddDynamic(this, &ThisClass::sortItems);
    detail->useRequested.BindWeakLambda(this, [this]()
    {
        auto* cell = selected.Get();
        if (!cell || cell->isShop() || cell->item().bEmpty)
            return;
        FText message;
        const bool ok = GetGameInstance()->GetSubsystem<UDemoItemSubsystem>()->useItem(
            GetOwningPlayerPawn(), cell->item().Item.ItemId, message);
        toast->showMessage(message, ok);
    });
    detail->button()->OnClicked.AddDynamic(this, &ThisClass::trade);
    for (auto* tabs : {shopTabs.Get(), bagTabs.Get()})
    {
        if (!tabs)
            continue;
        for (auto* child : tabs->GetAllChildren())
        {
            if (auto* tab = Cast<UDemoShopCategory>(child))
            {
                tab->chosen.BindWeakLambda(this, [this, shop = tabs == shopTabs.Get()](EAstroItemCategory category)
                {
                    filter(shop, category);
                });
            }
        }
    }
}

void UDemoInventoryPanel::open(AAstroInventoryManagerBase* source)
{
    manager = source;
    toast->clearMessage();
    SetVisibility(ESlateVisibility::Visible);
    refresh();
}

void UDemoInventoryPanel::filter(bool shop, EAstroItemCategory category)
{
    (shop ? shopFilter : bagFilter) = category;
    refresh();
}

void UDemoInventoryPanel::fill(UUniformGridPanel* grid, const TArray<FAstroDisplaySlot>& items, bool shop)
{
    const int32 initial = grid->GetChildrenCount();
    if (initial == 0 || !Cast<UDemoInventorySlot>(grid->GetChildAt(0)))
        return;
    for (int32 i = initial; i < items.Num(); ++i)
    {
        UClass* type = grid->GetChildAt(0)->GetClass();
        auto* cell = CreateWidget<UDemoInventorySlot>(GetOwningPlayer(), type);
        if (!cell)
            break;
        grid->AddChildToUniformGrid(cell, i / 6, i % 6);
    }
    for (int32 i = 0; i < grid->GetChildrenCount(); ++i)
    {
        if (auto* cell = Cast<UDemoInventorySlot>(grid->GetChildAt(i)))
        {
            cell->configure(this, items.IsValidIndex(i) ? items[i] : FAstroDisplaySlot(), shop);
            cell->SetVisibility(i < 24 || i < items.Num() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        }
    }
}

void UDemoInventoryPanel::refresh()
{
    if (!IsValid(manager))
        return;
    auto* old = selected.Get();
    const FName id = old ? old->item().Item.ItemId : NAME_None;
    goldText->SetText(FText::AsNumber(manager->GetGold()));
    if (shopGrid)
        fill(shopGrid, manager->GetShopDisplaySlots(shopFilter), true);
    fill(bagGrid, manager->GetInventoryDisplaySlots(bagFilter), false);
    for (auto* tabs : {shopTabs.Get(), bagTabs.Get()})
    {
        if (!tabs)
            continue;
        for (auto* child : tabs->GetAllChildren())
            if (auto* tab = Cast<UDemoShopCategory>(child))
                tab->mark(tabs == shopTabs.Get() ? shopFilter : bagFilter);
    }
    selectItem(old && !old->item().bEmpty && old->item().Item.ItemId == id ? old : nullptr);
}

void UDemoInventoryPanel::selectItem(UDemoInventorySlot* cell)
{
    if (selected.IsValid())
        selected->mark(false);
    selected = cell;
    if (cell)
        cell->mark(true);
    detail->showItem(cell, isBackpack());
}

void UDemoInventoryPanel::feedback(const FText& message, bool success, bool selling)
{
    toast->showMessage(message, success);
    if (auto* sound = (success ? (selling ? sellSound : buySound) : failSound).Get())
        UGameplayStatics::PlaySound2D(this, sound, .65f);
    refresh();
}

void UDemoInventoryPanel::trade()
{
    const auto* cell = selected.Get();
    if (!IsValid(manager) || !cell || cell->item().bEmpty)
        return;
    FText message;
    const FName id = cell->item().Item.ItemId;
    const bool selling = !cell->isShop();
    const bool ok = selling ? manager->SellItem(id, 1, message) : manager->BuyItem(id, 1, message);
    feedback(message, ok, selling);
}

void UDemoInventoryPanel::sortItems()
{
    if (!IsValid(manager))
        return;
    FText message;
    manager->SortInventory(message);
    toast->showMessage(message, true);
    refresh();
}

void UDemoInventoryPanel::swapItems(int32 from, int32 to)
{
    if (!canDrag() || !IsValid(manager))
        return;
    FText message;
    const bool ok = manager->SwapSlots(from, to, message);
    feedback(message, ok);
}

void UDemoInventoryPanel::closePanel()
{
    UDemoInventoryLibrary::CloseInventory(GetOwningPlayer());
}
