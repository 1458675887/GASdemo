#include "PlayerLevelWidget.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"
#include "../GameplayAbilitySystem/Level/PlayerLevelComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/Pawn.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
    TArray<FGameplayAttribute> levelAttributes()
    {
        return {UBasicAttributeSet::GetLevelAttribute(), UBasicAttributeSet::GetExperienceAttribute(),
            UBasicAttributeSet::GetMaxExperienceAttribute()};
    }
}

void UPlayerLevelWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    auto* canvas = CastChecked<UCanvasPanel>(WidgetTree->RootWidget);
    canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    resetButton = WidgetTree->ConstructWidget<UButton>();
    resetLabel = WidgetTree->ConstructWidget<UTextBlock>();
    auto font = progressText->GetFont();
    font.Size = 17;
    font.OutlineSettings.OutlineSize = 1;
    resetLabel->SetFont(font);
    resetLabel->SetJustification(ETextJustify::Center);
    resetButton->AddChild(resetLabel);
    const FLinearColor rose(.91f,.14f,.31f);
    FButtonStyle style = resetButton->GetStyle();
    style.SetNormal(FSlateRoundedBoxBrush(FLinearColor(.026f,.018f,.029f,.97f),19.f,rose,2.f))
        .SetHovered(FSlateRoundedBoxBrush(FLinearColor(.45f,.045f,.12f),19.f,rose,2.f))
        .SetPressed(FSlateRoundedBoxBrush(FLinearColor(.21f,.025f,.06f),19.f,rose,2.f));
    resetButton->SetStyle(style);
    resetButton->SetClickMethod(EButtonClickMethod::PreciseClick);
    resetButton->OnClicked.AddDynamic(this,&ThisClass::requestReset);
    resetButton->SetToolTipText(NSLOCTEXT("PlayerLevel","Refund","退还已投入的天赋点，保留初始天赋。"));
    auto* slot = canvas->AddChildToCanvas(resetButton);
    slot->SetAnchors(FAnchors(.5f,0.f));
    slot->SetPosition(FVector2D(290,26));
    slot->SetSize(FVector2D(148,46));
    clearConfirmation();
}

void UPlayerLevelWidget::clearConfirmation()
{
    confirming = false;
    if (GetWorld())
        GetWorld()->GetTimerManager().ClearTimer(confirmation);
    resetLabel->SetText(NSLOCTEXT("PlayerLevel","Reset","重置天赋"));
}

void UPlayerLevelWidget::requestReset()
{
    if (!talents.IsValid() || !talents->IsVisible() || !GetOwningPlayerPawn())
        return;
    // The tree owns the UI-only close action. The level strip is a separate viewport widget.
    talents->SetUserFocus(GetOwningPlayer());
    auto& timers = GetWorld()->GetTimerManager();
    if (confirming)
    {
        auto* level = GetOwningPlayerPawn()->FindComponentByClass<UPlayerLevelComponent>();
        clearConfirmation();
        resetLabel->SetText(level && level->resetTalents()
            ? NSLOCTEXT("PlayerLevel","Done","已重置") : NSLOCTEXT("PlayerLevel","Failed","暂不可用"));
    }
    else
    {
        confirming = true;
        resetLabel->SetText(NSLOCTEXT("PlayerLevel","Confirm","确认重置？"));
    }
    timers.SetTimer(confirmation,this,&ThisClass::clearConfirmation,3.f,false);
}

void UPlayerLevelWidget::bindAttributes(UAbilitySystemComponent* owner)
{
    asc = owner;
}

void UPlayerLevelWidget::NativeConstruct()
{
    Super::NativeConstruct();
    if (asc.IsValid())
        for (auto attribute : levelAttributes())
            asc->GetGameplayAttributeValueChangeDelegate(attribute).AddUObject(this, &ThisClass::changed);
    if (auto* viewport = UGameViewportSubsystem::Get())
    {
        viewport->OnWidgetAdded.AddUObject(this, &ThisClass::added);
        viewport->OnWidgetRemoved.AddUObject(this, &ThisClass::removed);
    }
    refresh();
    expire();
}

void UPlayerLevelWidget::NativeDestruct()
{
    if (asc.IsValid())
        for (auto attribute : levelAttributes())
            asc->GetGameplayAttributeValueChangeDelegate(attribute).RemoveAll(this);
    if (auto* viewport = UGameViewportSubsystem::Get())
    {
        viewport->OnWidgetAdded.RemoveAll(this);
        viewport->OnWidgetRemoved.RemoveAll(this);
    }
    if (talents.IsValid())
        talents->OnNativeVisibilityChanged.RemoveAll(this);
    talents.Reset();
    if (auto* world = GetWorld())
    {
        world->GetTimerManager().ClearTimer(timeout);
        world->GetTimerManager().ClearTimer(confirmation);
    }
    Super::NativeDestruct();
}

void UPlayerLevelWidget::changed(const FOnAttributeChangeData&)
{
    refresh();
}

void UPlayerLevelWidget::refresh()
{
    const auto* stats = asc.IsValid() ? asc->GetSet<UBasicAttributeSet>() : nullptr;
    if (!stats)
        return;
    const int32 xp = FMath::FloorToInt(stats->GetExperience());
    const int32 cost = FMath::RoundToInt(stats->GetMaxExperience());
    levelText->SetText(FText::AsNumber(int32(stats->GetLevel())));
    progressText->SetText(cost > 0 ? FText::FromString(FString::Printf(TEXT("%d/%d"), xp, cost)) :
        NSLOCTEXT("PlayerLevel", "Max", "MAX"));
    progressBar->SetPercent(cost > 0 ? FMath::Clamp(float(xp)/cost, 0.f, 1.f) : 1.f);
}

void UPlayerLevelWidget::showGain(int32 amount)
{
    gainText->SetText(FText::Format(NSLOCTEXT("PlayerLevel","Gain","+{0}"), FText::AsNumber(amount)));
    GetWorld()->GetTimerManager().SetTimer(timeout, this, &ThisClass::expire, gainDuration, false);
    updateVisibility();
}

void UPlayerLevelWidget::expire()
{
    gainText->SetText(FText::GetEmpty());
    updateVisibility();
}

void UPlayerLevelWidget::updateVisibility(ESlateVisibility)
{
    const bool panelOpen = talents.IsValid() && talents->IsVisible();
    if (!panelOpen)
        clearConfirmation();
    resetButton->SetVisibility(panelOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    SetVisibility(panelOpen ? ESlateVisibility::SelfHitTestInvisible :
        (gainText->GetText().IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible));
}

void UPlayerLevelWidget::added(UWidget* widget, ULocalPlayer* local)
{
    auto* panel = Cast<UUserWidget>(widget);
    if (!panel || panel->GetClass()->GetFName() != TEXT("W_TalentTree_C") || panel->GetWorld() != GetWorld() ||
        (local && local != GetOwningLocalPlayer()) ||
        (panel->GetOwningPlayer() && panel->GetOwningPlayer() != GetOwningPlayer()))
        return;
    if (talents.IsValid())
        talents->OnNativeVisibilityChanged.RemoveAll(this);
    talents = panel;
    panel->OnNativeVisibilityChanged.AddUObject(this, &ThisClass::updateVisibility);
    updateVisibility();
}

void UPlayerLevelWidget::removed(UWidget* widget)
{
    if (talents.Get() == widget)
    {
        talents->OnNativeVisibilityChanged.RemoveAll(this);
        talents.Reset();
        updateVisibility();
    }
}
