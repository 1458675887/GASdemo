#include "DemoInventoryToast.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"

void UDemoInventoryToast::showMessage(const FText& text, bool success)
{
    messageText->SetText(text);
    messageText->SetColorAndOpacity(FSlateColor(success ? FLinearColor(.53f,1,.77f) : FLinearColor(1,.36f,.26f)));
    SetVisibility(ESlateVisibility::HitTestInvisible);
    GetWorld()->GetTimerManager().SetTimer(timeout, this, &ThisClass::clearMessage, 1.5f, false);
}

void UDemoInventoryToast::clearMessage()
{
    GetWorld()->GetTimerManager().ClearTimer(timeout);
    SetVisibility(ESlateVisibility::Collapsed);
}
