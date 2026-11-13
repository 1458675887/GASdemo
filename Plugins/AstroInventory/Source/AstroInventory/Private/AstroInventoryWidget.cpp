#include "AstroInventoryWidget.h"

#include "AstroInventoryManagerBase.h"
#include "AstroInventorySlotWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace AstroInventoryUI
{
	static constexpr int32 GridColumns = 6;
	static const FLinearColor PanelColor(0.025f, 0.035f, 0.075f, 0.98f);
	static const FLinearColor AreaColor(0.035f, 0.05f, 0.105f, 0.96f);
	static const FLinearColor TextColor(0.91f, 0.93f, 1.0f, 1.0f);
	static const FLinearColor MutedColor(0.61f, 0.66f, 0.79f, 1.0f);
	static const FLinearColor AccentColor(0.20f, 0.38f, 0.82f, 1.0f);
	static const FLinearColor SelectedColor(0.26f, 0.48f, 0.96f, 1.0f);
	static const FLinearColor PurpleColor(0.40f, 0.23f, 0.76f, 1.0f);

	UTextBlock* MakeText(UWidgetTree* Tree, const FName Name, const FText& Text, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Widget = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Widget->SetText(Text);
		Widget->SetColorAndOpacity(FSlateColor(Color));
		FSlateFontInfo Font = Widget->GetFont();
		Font.Size = Size;
		Widget->SetFont(Font);
		return Widget;
	}

	void SetButtonVisual(UButton* Button, const FLinearColor& Color)
	{
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.TintColor = FSlateColor(Color);
		Style.Normal.DrawAs = ESlateBrushDrawType::RoundedBox;
		Style.Hovered = Style.Normal;
		Style.Pressed = Style.Normal;
		Style.Pressed.TintColor = FSlateColor(Color * 0.82f);
		Button->SetStyle(Style);
	}
}

void UAstroInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildLayout();
}

void UAstroInventoryWidget::SetManager(AAstroInventoryManagerBase* InManager, EAstroInventoryImplementation InImplementation)
{
	Manager = InManager;
	Implementation = InImplementation;
	SelectedItemId = NAME_None;
	if (ImplementationText)
	{
		ImplementationText->SetText(Implementation == EAstroInventoryImplementation::Blueprint
			? NSLOCTEXT("AstroInventory", "BlueprintVersion", "Blueprint 版本")
			: NSLOCTEXT("AstroInventory", "CppVersion", "Native C++ 版本"));
	}
	RefreshAll();
}

void UAstroInventoryWidget::OpenPanel()
{
	SetVisibility(ESlateVisibility::Visible);
	RefreshAll();
}

void UAstroInventoryWidget::BuildLayout()
{
	using namespace AstroInventoryUI;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Root;

	UBorder* ScreenDim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ScreenDim"));
	ScreenDim->SetBrushColor(FLinearColor(0.004f, 0.006f, 0.014f, 0.72f));
	UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(ScreenDim);
	DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	DimSlot->SetOffsets(FMargin(0.0f));

	UScaleBox* PanelScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("PanelScale"));
	PanelScale->SetStretch(EStretch::ScaleToFit);
	PanelScale->SetStretchDirection(EStretchDirection::Both);
	UCanvasPanelSlot* PanelCanvasSlot = Root->AddChildToCanvas(PanelScale);
	PanelCanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	PanelCanvasSlot->SetOffsets(FMargin(28.0f, 24.0f, -28.0f, -24.0f));

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetWidthOverride(1440.0f);
	PanelSize->SetHeightOverride(820.0f);
	PanelScale->AddChild(PanelSize);

	UBorder* MainPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MainPanel"));
	MainPanel->SetPadding(FMargin(28.0f, 24.0f));
	if (UTexture2D* MainTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AstroInventory/UI/Textures/bg_shop_main.bg_shop_main")))
	{
		MainPanel->SetBrushFromTexture(MainTexture);
	}
	MainPanel->SetBrushColor(FLinearColor::White);
	PanelSize->AddChild(MainPanel);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Content"));
	MainPanel->AddChild(Content);

	USizeBox* HeaderSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HeaderSize"));
	HeaderSize->SetHeightOverride(72.0f);
	Content->AddChildToVerticalBox(HeaderSize);

	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Header"));
	HeaderSize->AddChild(Header);
	UTextBlock* Title = MakeText(WidgetTree, TEXT("Title"), NSLOCTEXT("AstroInventory", "ShopName", "村庄杂货铺"), 29, TextColor);
	UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(Title);
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	ImplementationText = MakeText(WidgetTree, TEXT("ImplementationText"), FText::GetEmpty(), 15, FLinearColor(0.58f, 0.75f, 1.0f, 1.0f));
	UHorizontalBoxSlot* ImplementationSlot = Header->AddChildToHorizontalBox(ImplementationText);
	ImplementationSlot->SetPadding(FMargin(12.0f, 0.0f, 26.0f, 0.0f));
	ImplementationSlot->SetVerticalAlignment(VAlign_Center);

	UImage* CoinIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("CoinIcon"));
	CoinIcon->SetDesiredSizeOverride(FVector2D(31.0f, 31.0f));
	if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/AstroInventory/UI/Textures/icon_coin.icon_coin")))
	{
		CoinIcon->SetBrushFromTexture(Texture, true);
	}
	UHorizontalBoxSlot* CoinSlot = Header->AddChildToHorizontalBox(CoinIcon);
	CoinSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
	CoinSlot->SetVerticalAlignment(VAlign_Center);

	GoldText = MakeText(WidgetTree, TEXT("GoldText"), FText::AsNumber(0), 26, TextColor);
	UHorizontalBoxSlot* GoldSlot = Header->AddChildToHorizontalBox(GoldText);
	GoldSlot->SetPadding(FMargin(0.0f, 0.0f, 18.0f, 0.0f));
	GoldSlot->SetVerticalAlignment(VAlign_Center);

	UButton* CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseButton"));
	SetButtonVisual(CloseButton, FLinearColor(0.17f, 0.20f, 0.30f, 1.0f));
	CloseButton->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnCloseClicked);
	UTextBlock* CloseText = MakeText(WidgetTree, TEXT("CloseText"), FText::FromString(TEXT("×")), 27, TextColor);
	CloseText->SetJustification(ETextJustify::Center);
	CloseButton->AddChild(CloseText);
	UHorizontalBoxSlot* CloseSlot = Header->AddChildToHorizontalBox(CloseButton);
	CloseSlot->SetPadding(FMargin(8.0f));
	CloseSlot->SetVerticalAlignment(VAlign_Center);

	UHorizontalBox* MainColumns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("MainColumns"));
	UVerticalBoxSlot* ColumnsSlot = Content->AddChildToVerticalBox(MainColumns);
	ColumnsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ColumnsSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));

	auto BuildArea = [this](UHorizontalBox* Parent, const TCHAR* Name, bool bShop)
	{
		UBorder* AreaBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(Name));
		AreaBorder->SetPadding(FMargin(20.0f, 18.0f));
		if (UTexture2D* AreaTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AstroInventory/UI/Textures/bg_area_panel.bg_area_panel")))
		{
			AreaBorder->SetBrushFromTexture(AreaTexture);
		}
		AreaBorder->SetBrushColor(FLinearColor::White);
		UHorizontalBoxSlot* AreaSlot = Parent->AddChildToHorizontalBox(AreaBorder);
		AreaSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AreaSlot->SetPadding(bShop ? FMargin(0.0f, 0.0f, 10.0f, 0.0f) : FMargin(10.0f, 0.0f, 0.0f, 0.0f));

		UVerticalBox* AreaContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), FName(FString(Name) + TEXT("Content")));
		AreaBorder->AddChild(AreaContent);

		UTextBlock* AreaTitle = MakeText(
			WidgetTree,
			FName(FString(Name) + TEXT("Title")),
			bShop ? NSLOCTEXT("AstroInventory", "ShopAreaTitle", "商店") : NSLOCTEXT("AstroInventory", "InventoryAreaTitle", "背包"),
			21,
			TextColor);
		UVerticalBoxSlot* AreaTitleSlot = AreaContent->AddChildToVerticalBox(AreaTitle);
		AreaTitleSlot->SetPadding(FMargin(4.0f, 0.0f, 0.0f, 12.0f));

		UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(FString(Name) + TEXT("Tabs")));
		UVerticalBoxSlot* TabsSlot = AreaContent->AddChildToVerticalBox(Tabs);
		TabsSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 18.0f));
		TabsSlot->SetHorizontalAlignment(HAlign_Center);

		TArray<TObjectPtr<UButton>>& Buttons = bShop ? ShopTabButtons : InventoryTabButtons;
		Buttons.Add(BuildTabButton(Tabs, NSLOCTEXT("AstroInventory", "TabAll", "全部")));
		Buttons.Add(BuildTabButton(Tabs, NSLOCTEXT("AstroInventory", "TabWeapon", "武器")));
		Buttons.Add(BuildTabButton(Tabs, NSLOCTEXT("AstroInventory", "TabArmor", "防具")));
		Buttons.Add(BuildTabButton(Tabs, NSLOCTEXT("AstroInventory", "TabPotion", "药水")));
		Buttons.Add(BuildTabButton(Tabs, NSLOCTEXT("AstroInventory", "TabMaterial", "材料")));

		if (!bShop)
		{
			UButton* SortButton = BuildTabButton(Tabs, NSLOCTEXT("AstroInventory", "Sort", "整理"));
			AstroInventoryUI::SetButtonVisual(SortButton, AstroInventoryUI::PurpleColor);
			SortButton->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnSortClicked);
		}

		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass(), FName(FString(Name) + TEXT("Grid")));
		Grid->SetMinDesiredSlotWidth(96.0f);
		Grid->SetMinDesiredSlotHeight(88.0f);
		UVerticalBoxSlot* GridSlot = AreaContent->AddChildToVerticalBox(Grid);
		GridSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		GridSlot->SetHorizontalAlignment(HAlign_Center);
		GridSlot->SetVerticalAlignment(VAlign_Center);
		if (bShop)
		{
			ShopGrid = Grid;
		}
		else
		{
			InventoryGrid = Grid;
		}
	};

	BuildArea(MainColumns, TEXT("ShopArea"), true);
	BuildArea(MainColumns, TEXT("InventoryArea"), false);

	UBorder* DetailBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DetailBorder"));
	if (UTexture2D* DetailTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AstroInventory/UI/Textures/bg_detail_bar.bg_detail_bar")))
	{
		DetailBorder->SetBrushFromTexture(DetailTexture);
	}
	DetailBorder->SetBrushColor(FLinearColor::White);
	DetailBorder->SetPadding(FMargin(18.0f, 12.0f));
	UVerticalBoxSlot* DetailSlot = Content->AddChildToVerticalBox(DetailBorder);
	DetailSlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 0.0f));
	DetailSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));

	UHorizontalBox* DetailRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("DetailRow"));
	DetailBorder->AddChild(DetailRow);
	UVerticalBox* DetailTexts = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetailTexts"));
	UHorizontalBoxSlot* DetailTextsSlot = DetailRow->AddChildToHorizontalBox(DetailTexts);
	DetailTextsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	DetailNameText = MakeText(WidgetTree, TEXT("DetailName"), NSLOCTEXT("AstroInventory", "ChooseItem", "选择一个物品查看详情"), 22, TextColor);
	DetailTexts->AddChildToVerticalBox(DetailNameText);
	DetailDescriptionText = MakeText(WidgetTree, TEXT("DetailDescription"), FText::GetEmpty(), 15, MutedColor);
	DetailDescriptionText->SetAutoWrapText(true);
	DetailTexts->AddChildToVerticalBox(DetailDescriptionText)->SetPadding(FMargin(0.0f, 5.0f));
	DetailStatsText = MakeText(WidgetTree, TEXT("DetailStats"), FText::GetEmpty(), 16, FLinearColor(0.60f, 0.82f, 1.0f, 1.0f));
	DetailTexts->AddChildToVerticalBox(DetailStatsText);

	UVerticalBox* DetailAction = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DetailAction"));
	UHorizontalBoxSlot* DetailActionSlot = DetailRow->AddChildToHorizontalBox(DetailAction);
	DetailActionSlot->SetPadding(FMargin(24.0f, 0.0f, 0.0f, 0.0f));
	DetailActionSlot->SetHorizontalAlignment(HAlign_Right);
	DetailPriceText = MakeText(WidgetTree, TEXT("DetailPrice"), FText::GetEmpty(), 19, TextColor);
	DetailPriceText->SetJustification(ETextJustify::Right);
	DetailAction->AddChildToVerticalBox(DetailPriceText);

	USizeBox* ActionSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ActionSize"));
	ActionSize->SetWidthOverride(170.0f);
	ActionSize->SetHeightOverride(48.0f);
	DetailAction->AddChildToVerticalBox(ActionSize)->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	ActionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ActionButton"));
	SetButtonVisual(ActionButton, FLinearColor(0.12f, 0.62f, 0.26f, 1.0f));
	ActionButton->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnActionClicked);
	ActionSize->AddChild(ActionButton);
	ActionButtonText = MakeText(WidgetTree, TEXT("ActionButtonText"), NSLOCTEXT("AstroInventory", "Buy", "购买"), 18, FLinearColor::White);
	ActionButtonText->SetJustification(ETextJustify::Center);
	ActionButton->AddChild(ActionButtonText);
	ActionButton->SetIsEnabled(false);

	ToastOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ToastOverlay"));
	UCanvasPanelSlot* ToastCanvasSlot = Root->AddChildToCanvas(ToastOverlay);
	ToastCanvasSlot->SetAnchors(FAnchors(0.5f, 0.16f));
	ToastCanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ToastCanvasSlot->SetSize(FVector2D(460.0f, 62.0f));
	UBorder* ToastBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ToastBorder"));
	ToastBorder->SetPadding(FMargin(20.0f, 10.0f));
	if (UTexture2D* ToastTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AstroInventory/UI/Textures/bg_toast.bg_toast")))
	{
		ToastBorder->SetBrushFromTexture(ToastTexture);
	}
	ToastBorder->SetBrushColor(FLinearColor::White);
	ToastOverlay->AddChildToOverlay(ToastBorder);
	ToastText = MakeText(WidgetTree, TEXT("ToastText"), FText::GetEmpty(), 18, TextColor);
	ToastText->SetJustification(ETextJustify::Center);
	ToastBorder->AddChild(ToastText);
	ToastOverlay->SetVisibility(ESlateVisibility::Hidden);

	ShopTabButtons[0]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnShopAll);
	ShopTabButtons[1]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnShopWeapon);
	ShopTabButtons[2]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnShopArmor);
	ShopTabButtons[3]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnShopPotion);
	ShopTabButtons[4]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnShopMaterial);
	InventoryTabButtons[0]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnInventoryAll);
	InventoryTabButtons[1]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnInventoryWeapon);
	InventoryTabButtons[2]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnInventoryArmor);
	InventoryTabButtons[3]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnInventoryPotion);
	InventoryTabButtons[4]->OnClicked.AddDynamic(this, &UAstroInventoryWidget::OnInventoryMaterial);
}

UButton* UAstroInventoryWidget::BuildTabButton(UHorizontalBox* Parent, const FText& Label)
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(88.0f);
	Size->SetHeightOverride(40.0f);
	UHorizontalBoxSlot* SizeSlot = Parent->AddChildToHorizontalBox(Size);
	SizeSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));

	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	AstroInventoryUI::SetButtonVisual(Button, FLinearColor(0.09f, 0.12f, 0.23f, 1.0f));
	Size->AddChild(Button);
	UTextBlock* Text = AstroInventoryUI::MakeText(WidgetTree, NAME_None, Label, 16, AstroInventoryUI::TextColor);
	Text->SetJustification(ETextJustify::Center);
	Button->AddChild(Text);
	return Button;
}

void UAstroInventoryWidget::RefreshAll()
{
	if (!Manager || !GoldText)
	{
		return;
	}
	GoldText->SetText(FText::AsNumber(Manager->GetGold()));
	RefreshShopGrid();
	RefreshInventoryGrid();
	RefreshTabs();
	RefreshDetail();
}

void UAstroInventoryWidget::RefreshShopGrid()
{
	if (!Manager || !ShopGrid)
	{
		return;
	}
	ShopGrid->ClearChildren();
	TArray<FAstroDisplaySlot> Slots = Manager->GetShopDisplaySlots(ShopFilter);
	for (int32 Index = 0; Index < 24; ++Index)
	{
		FAstroDisplaySlot Data;
		if (Slots.IsValidIndex(Index))
		{
			Data = Slots[Index];
		}
		UAstroInventorySlotWidget* SlotWidget = CreateWidget<UAstroInventorySlotWidget>(GetOwningPlayer(), UAstroInventorySlotWidget::StaticClass());
		SlotWidget->Configure(this, Data, true);
		UUniformGridSlot* GridSlot = ShopGrid->AddChildToUniformGrid(SlotWidget, Index / AstroInventoryUI::GridColumns, Index % AstroInventoryUI::GridColumns);
		GridSlot->SetHorizontalAlignment(HAlign_Center);
		GridSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UAstroInventoryWidget::RefreshInventoryGrid()
{
	if (!Manager || !InventoryGrid)
	{
		return;
	}
	InventoryGrid->ClearChildren();
	TArray<FAstroDisplaySlot> Slots = Manager->GetInventoryDisplaySlots(InventoryFilter);
	for (int32 Index = 0; Index < 24; ++Index)
	{
		FAstroDisplaySlot Data;
		if (Slots.IsValidIndex(Index))
		{
			Data = Slots[Index];
		}
		else
		{
			Data.SlotIndex = INDEX_NONE;
		}
		UAstroInventorySlotWidget* SlotWidget = CreateWidget<UAstroInventorySlotWidget>(GetOwningPlayer(), UAstroInventorySlotWidget::StaticClass());
		SlotWidget->Configure(this, Data, false);
		UUniformGridSlot* GridSlot = InventoryGrid->AddChildToUniformGrid(SlotWidget, Index / AstroInventoryUI::GridColumns, Index % AstroInventoryUI::GridColumns);
		GridSlot->SetHorizontalAlignment(HAlign_Center);
		GridSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UAstroInventoryWidget::RefreshTabs()
{
	auto Apply = [](const TArray<TObjectPtr<UButton>>& Buttons, EAstroItemCategory Selected)
	{
		const TArray<EAstroItemCategory> Categories = {
			EAstroItemCategory::All,
			EAstroItemCategory::Weapon,
			EAstroItemCategory::Armor,
			EAstroItemCategory::Potion,
			EAstroItemCategory::Material
		};
		for (int32 Index = 0; Index < Buttons.Num() && Index < Categories.Num(); ++Index)
		{
			AstroInventoryUI::SetButtonVisual(Buttons[Index], Categories[Index] == Selected
				? AstroInventoryUI::SelectedColor
				: FLinearColor(0.09f, 0.12f, 0.23f, 1.0f));
		}
	};
	Apply(ShopTabButtons, ShopFilter);
	Apply(InventoryTabButtons, InventoryFilter);
}

void UAstroInventoryWidget::RefreshDetail()
{
	if (!Manager || SelectedItemId.IsNone())
	{
		DetailNameText->SetText(NSLOCTEXT("AstroInventory", "ChooseItem", "选择一个物品查看详情"));
		DetailDescriptionText->SetText(FText::GetEmpty());
		DetailStatsText->SetText(FText::GetEmpty());
		DetailPriceText->SetText(FText::GetEmpty());
		ActionButton->SetIsEnabled(false);
		return;
	}

	FAstroItemDefinition Item;
	if (!Manager->FindItem(SelectedItemId, Item))
	{
		SelectedItemId = NAME_None;
		RefreshDetail();
		return;
	}

	DetailNameText->SetText(Item.DisplayName);
	DetailNameText->SetColorAndOpacity(FSlateColor(AAstroInventoryManagerBase::GetRarityColor(Item.Rarity)));
	DetailDescriptionText->SetText(Item.Description);
	DetailStatsText->SetText(Item.Stats);
	DetailPriceText->SetText(FText::Format(
		bSelectedFromShop ? NSLOCTEXT("AstroInventory", "BuyPrice", "{0} 金币") : NSLOCTEXT("AstroInventory", "SellPrice", "出售获得 {0} 金币"),
		FText::AsNumber(bSelectedFromShop ? Item.BuyPrice : Item.SellPrice)));
	ActionButtonText->SetText(bSelectedFromShop ? NSLOCTEXT("AstroInventory", "Buy", "购买") : NSLOCTEXT("AstroInventory", "Sell", "出售"));
	AstroInventoryUI::SetButtonVisual(ActionButton, bSelectedFromShop
		? FLinearColor(0.12f, 0.62f, 0.26f, 1.0f)
		: FLinearColor(0.72f, 0.28f, 0.18f, 1.0f));
	ActionButton->SetIsEnabled(true);
}

void UAstroInventoryWidget::HandleSlotClicked(const FAstroDisplaySlot& DisplaySlot, bool bFromShop)
{
	if (DisplaySlot.bEmpty)
	{
		return;
	}
	SelectedItemId = DisplaySlot.Item.ItemId;
	bSelectedFromShop = bFromShop;
	for (UWidget* Child : ShopGrid->GetAllChildren())
	{
		if (UAstroInventorySlotWidget* SlotWidget = Cast<UAstroInventorySlotWidget>(Child))
		{
			SlotWidget->RefreshSelection();
		}
	}
	for (UWidget* Child : InventoryGrid->GetAllChildren())
	{
		if (UAstroInventorySlotWidget* SlotWidget = Cast<UAstroInventorySlotWidget>(Child))
		{
			SlotWidget->RefreshSelection();
		}
	}
	RefreshDetail();
}

void UAstroInventoryWidget::HandleSlotDropped(int32 FromIndex, int32 ToIndex)
{
	if (!Manager || FromIndex == INDEX_NONE || ToIndex == INDEX_NONE)
	{
		return;
	}
	FText Feedback;
	const bool bSuccess = Manager->SwapSlots(FromIndex, ToIndex, Feedback);
	ShowToast(Feedback, bSuccess);
	PlayFeedbackSound(bSuccess);
	RefreshAll();
}

void UAstroInventoryWidget::SelectShopCategory(EAstroItemCategory Category)
{
	ShopFilter = Category;
	RefreshShopGrid();
	RefreshTabs();
}

void UAstroInventoryWidget::SelectInventoryCategory(EAstroItemCategory Category)
{
	InventoryFilter = Category;
	RefreshInventoryGrid();
	RefreshTabs();
}

void UAstroInventoryWidget::ShowToast(const FText& Message, bool bSuccess)
{
	if (!ToastOverlay || !ToastText)
	{
		return;
	}
	ToastText->SetText(Message);
	ToastText->SetColorAndOpacity(FSlateColor(bSuccess
		? FLinearColor(0.52f, 1.0f, 0.66f, 1.0f)
		: FLinearColor(1.0f, 0.48f, 0.42f, 1.0f)));
	ToastOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	GetWorld()->GetTimerManager().ClearTimer(ToastTimer);
	GetWorld()->GetTimerManager().SetTimer(ToastTimer, this, &UAstroInventoryWidget::HideToast, 1.5f, false);
}

void UAstroInventoryWidget::PlayFeedbackSound(bool bSuccess, bool bSelling)
{
	const TCHAR* Path = bSuccess
		? (bSelling ? TEXT("/AstroInventory/Audio/sfx_sell.sfx_sell") : TEXT("/AstroInventory/Audio/sfx_buy.sfx_buy"))
		: TEXT("/AstroInventory/Audio/sfx_fail.sfx_fail");
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, Path))
	{
		UGameplayStatics::PlaySound2D(this, Sound, 0.65f);
	}
}

void UAstroInventoryWidget::OnShopAll() { SelectShopCategory(EAstroItemCategory::All); }
void UAstroInventoryWidget::OnShopWeapon() { SelectShopCategory(EAstroItemCategory::Weapon); }
void UAstroInventoryWidget::OnShopArmor() { SelectShopCategory(EAstroItemCategory::Armor); }
void UAstroInventoryWidget::OnShopPotion() { SelectShopCategory(EAstroItemCategory::Potion); }
void UAstroInventoryWidget::OnShopMaterial() { SelectShopCategory(EAstroItemCategory::Material); }
void UAstroInventoryWidget::OnInventoryAll() { SelectInventoryCategory(EAstroItemCategory::All); }
void UAstroInventoryWidget::OnInventoryWeapon() { SelectInventoryCategory(EAstroItemCategory::Weapon); }
void UAstroInventoryWidget::OnInventoryArmor() { SelectInventoryCategory(EAstroItemCategory::Armor); }
void UAstroInventoryWidget::OnInventoryPotion() { SelectInventoryCategory(EAstroItemCategory::Potion); }
void UAstroInventoryWidget::OnInventoryMaterial() { SelectInventoryCategory(EAstroItemCategory::Material); }

void UAstroInventoryWidget::OnSortClicked()
{
	if (!Manager)
	{
		return;
	}
	FText Feedback;
	Manager->SortInventory(Feedback);
	ShowToast(Feedback, true);
	RefreshAll();
}

void UAstroInventoryWidget::OnActionClicked()
{
	if (!Manager || SelectedItemId.IsNone())
	{
		return;
	}
	FText Feedback;
	const bool bSelling = !bSelectedFromShop;
	const bool bSuccess = bSelectedFromShop
		? Manager->BuyItem(SelectedItemId, 1, Feedback)
		: Manager->SellItem(SelectedItemId, 1, Feedback);
	ShowToast(Feedback, bSuccess);
	PlayFeedbackSound(bSuccess, bSelling);
	RefreshAll();
}

void UAstroInventoryWidget::OnCloseClicked()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

void UAstroInventoryWidget::HideToast()
{
	if (ToastOverlay)
	{
		ToastOverlay->SetVisibility(ESlateVisibility::Hidden);
	}
}
