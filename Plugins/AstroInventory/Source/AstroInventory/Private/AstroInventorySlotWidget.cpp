#include "AstroInventorySlotWidget.h"

#include "AstroInventoryManagerBase.h"
#include "AstroInventoryWidget.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Input/Reply.h"

void UAstroInventorySlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SlotSize"));
	SizeBox->SetWidthOverride(96.0f);
	SizeBox->SetHeightOverride(88.0f);
	WidgetTree->RootWidget = SizeBox;

	RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SlotBorder"));
	RootBorder->SetPadding(FMargin(5.0f));
	if (UTexture2D* SlotTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AstroInventory/UI/Textures/bg_slot.bg_slot")))
	{
		RootBorder->SetBrushFromTexture(SlotTexture);
	}
	RootBorder->SetBrushColor(FLinearColor::White);
	SizeBox->AddChild(RootBorder);

	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SlotOverlay"));
	RootBorder->AddChild(Overlay);

	IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ItemIcon"));
	IconImage->SetDesiredSizeOverride(FVector2D(66.0f, 66.0f));
	UOverlaySlot* IconSlot = Overlay->AddChildToOverlay(IconImage);
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetVerticalAlignment(VAlign_Center);

	CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CountText"));
	CountText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	CountText->SetShadowOffset(FVector2D(1.0f, 1.0f));
	CountText->SetShadowColorAndOpacity(FLinearColor::Black);
	FSlateFontInfo CountFont = CountText->GetFont();
	CountFont.Size = 14;
	CountText->SetFont(CountFont);
	UOverlaySlot* CountSlot = Overlay->AddChildToOverlay(CountText);
	CountSlot->SetPadding(FMargin(0.0f, 0.0f, 2.0f, 2.0f));
	CountSlot->SetHorizontalAlignment(HAlign_Right);
	CountSlot->SetVerticalAlignment(VAlign_Bottom);

	StockText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StockText"));
	StockText->SetColorAndOpacity(FSlateColor(FLinearColor(0.74f, 0.78f, 0.9f, 1.0f)));
	FSlateFontInfo StockFont = StockText->GetFont();
	StockFont.Size = 11;
	StockText->SetFont(StockFont);
	UOverlaySlot* StockSlot = Overlay->AddChildToOverlay(StockText);
	StockSlot->SetPadding(FMargin(2.0f));
	StockSlot->SetHorizontalAlignment(HAlign_Left);
	StockSlot->SetVerticalAlignment(VAlign_Top);

	RarityBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RarityBar"));
	UOverlaySlot* RaritySlot = Overlay->AddChildToOverlay(RarityBar);
	RaritySlot->SetPadding(FMargin(2.0f, 0.0f, 2.0f, 0.0f));
	RaritySlot->SetHorizontalAlignment(HAlign_Fill);
	RaritySlot->SetVerticalAlignment(VAlign_Bottom);
	RarityBar->SetDesiredSizeScale(FVector2D(1.0f, 0.08f));

	SetVisibility(ESlateVisibility::Visible);
}

void UAstroInventorySlotWidget::Configure(UAstroInventoryWidget* InOwner, const FAstroDisplaySlot& InData, bool bInShopSlot)
{
	OwnerWidget = InOwner;
	Data = InData;
	bShopSlot = bInShopSlot;
	RefreshAppearance();
}

void UAstroInventorySlotWidget::RefreshAppearance()
{
	if (!RootBorder)
	{
		return;
	}

	const bool bSelected = OwnerWidget && !Data.bEmpty && OwnerWidget->IsSlotSelected(Data.Item.ItemId, bShopSlot);
	const TCHAR* BackgroundPath = bSelected
		? TEXT("/AstroInventory/UI/Textures/bg_slot_selected.bg_slot_selected")
		: TEXT("/AstroInventory/UI/Textures/bg_slot.bg_slot");
	if (UTexture2D* SlotTexture = LoadObject<UTexture2D>(nullptr, BackgroundPath))
	{
		RootBorder->SetBrushFromTexture(SlotTexture);
	}
	RootBorder->SetBrushColor(Data.bEmpty ? FLinearColor(0.78f, 0.82f, 0.95f, 0.72f) : FLinearColor::White);

	if (Data.bEmpty)
	{
		IconImage->SetVisibility(ESlateVisibility::Hidden);
		CountText->SetText(FText::GetEmpty());
		StockText->SetText(FText::GetEmpty());
		StockText->SetVisibility(ESlateVisibility::Collapsed);
		RarityBar->SetVisibility(ESlateVisibility::Hidden);
		SetToolTipText(FText::GetEmpty());
		return;
	}

	IconImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	RarityBar->SetVisibility(ESlateVisibility::HitTestInvisible);
	RarityBar->SetBrushColor(AAstroInventoryManagerBase::GetRarityColor(Data.Item.Rarity));

	if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *AAstroInventoryManagerBase::GetIconAssetPath(Data.Item.IconName)))
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(64.0f, 64.0f);
		IconImage->SetBrush(Brush);
	}

	CountText->SetText(Data.Quantity > 1 ? FText::AsNumber(Data.Quantity) : FText::GetEmpty());
	StockText->SetText(FText::GetEmpty());
	StockText->SetVisibility(ESlateVisibility::Collapsed);
	SetToolTipText(FText::GetEmpty());
}

FReply UAstroInventorySlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}

	if (OwnerWidget && !Data.bEmpty)
	{
		OwnerWidget->HandleSlotClicked(Data, bShopSlot);
	}
	if (OwnerWidget && !bShopSlot && OwnerWidget->CanDragInventorySlots())
	{
		return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
	}
	return FReply::Handled();
}

void UAstroInventorySlotWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	if (!Data.bEmpty && !bShopSlot && OwnerWidget && OwnerWidget->CanDragInventorySlots())
	{
		UDragDropOperation* Operation = NewObject<UDragDropOperation>();
		Operation->Payload = this;
		Operation->Pivot = EDragPivot::CenterCenter;
		OutOperation = Operation;
	}
}

bool UAstroInventorySlotWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UAstroInventorySlotWidget* Source = InOperation ? Cast<UAstroInventorySlotWidget>(InOperation->Payload) : nullptr;
	if (!OwnerWidget || !Source || bShopSlot || Source->IsShopSlot() || !OwnerWidget->CanDragInventorySlots())
	{
		return false;
	}
	OwnerWidget->HandleSlotDropped(Source->GetDataIndex(), Data.SlotIndex);
	return true;
}
