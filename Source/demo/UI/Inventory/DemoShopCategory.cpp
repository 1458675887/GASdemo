#include "DemoShopCategory.h"
#include "AstroInventoryManagerBase.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UDemoShopCategory::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    tabButton->OnClicked.AddDynamic(this, &ThisClass::choose);
}

void UDemoShopCategory::NativePreConstruct()
{
    Super::NativePreConstruct();
    tabLabel->SetText(AAstroInventoryManagerBase::GetCategoryLabel(category));
}

void UDemoShopCategory::choose()
{
    chosen.ExecuteIfBound(category);
}

void UDemoShopCategory::mark(EAstroItemCategory current)
{
    indicator->SetVisibility(category == current ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    tabLabel->SetRenderOpacity(category == current ? 1.f : .68f);
}
