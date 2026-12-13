#include "AstroQuestWidget.h"
#include "UObject/ConstructorHelpers.h"

#include "AstroQuestManagerBase.h"
#include "AstroQuestRowBinder.h"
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
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "AstroQuest"

namespace AstroQuestUI
{
	static constexpr float SidebarWidth = 420.0f;

	static FLinearColor Hex(const TCHAR* V) { return FLinearColor::FromSRGBColor(FColor::FromHex(V)); }
	static const FLinearColor TextColor = Hex(TEXT("F2F0EB"));
	static const FLinearColor GoldColor = Hex(TEXT("C1B5ED"));
	static const FLinearColor MutedColor = Hex(TEXT("929CA4"));
	static const FLinearColor TitleColor = TextColor;

	UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const FText& Text, int32 Size, const FLinearColor& Color, bool bWrap = false)
	{
		UTextBlock* Widget = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Widget->SetText(Text);
		Widget->SetColorAndOpacity(FSlateColor(Color));
		FSlateFontInfo Font = Widget->GetFont();
		Font.Size = Size;
		Widget->SetFont(Font);
		// 姓名板、状态、标题都是短中文。默认不许换行，否则「研究员」会拆成两行。
		Widget->SetAutoWrapText(bWrap);
		return Widget;
	}

	FLinearColor StatusColor(EAstroQuestStatus Status)
	{
		switch (Status)
		{
		case EAstroQuestStatus::Available: return AstroQuestUI::Hex(TEXT("78DCD1"));
		case EAstroQuestStatus::InProgress: return AstroQuestUI::Hex(TEXT("C1B5ED"));
		case EAstroQuestStatus::Completed: return AstroQuestUI::Hex(TEXT("78DCD1"));
		case EAstroQuestStatus::Claimed: return FLinearColor(0.45f, 0.45f, 0.45f);
		default: return FLinearColor::White;
		}
	}

	FLinearColor CardBg(EAstroQuestStatus Status)
	{
		switch (Status)
		{
		case EAstroQuestStatus::Available: return AstroQuestUI::Hex(TEXT("242B30"));
		case EAstroQuestStatus::InProgress: return AstroQuestUI::Hex(TEXT("292833"));
		case EAstroQuestStatus::Completed: return AstroQuestUI::Hex(TEXT("263B3A"));
		case EAstroQuestStatus::Claimed: return AstroQuestUI::Hex(TEXT("202529"));
		default: return FLinearColor(0.10f, 0.10f, 0.10f, 0.80f);
		}
	}

}

UAstroQuestWidget::UAstroQuestWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
    static ConstructorHelpers::FClassFinder<UUserWidget> UI(TEXT("/AstroQuest/UI/WBP_QuestCard"));QuestCardClass=UI.Class;
}

void UAstroQuestWidget::NativeOnInitialized(){
Super::NativeOnInitialized();
SetVisibility(ESlateVisibility::SelfHitTestInvisible);
SidebarPanel=Cast<UCanvasPanel>(GetWidgetFromName(TEXT("SidebarPanel")));
GoldText=Cast<UTextBlock>(GetWidgetFromName(TEXT("GoldText")));
InteractionText=Cast<UTextBlock>(GetWidgetFromName(TEXT("InteractionText")));
ImplementationText=Cast<UTextBlock>(GetWidgetFromName(TEXT("ImplementationText")));
ToastText=Cast<UTextBlock>(GetWidgetFromName(TEXT("ToastText")));
ToastPanel=Cast<UWidget>(GetWidgetFromName(TEXT("ToastPanel")));
ListBox=Cast<UVerticalBox>(GetWidgetFromName(TEXT("ListBox")));
ListContent=Cast<UCanvasPanel>(GetWidgetFromName(TEXT("ListContent")));
}
void UAstroQuestWidget::BuildDesignTimeLayout(){
#if WITH_EDITOR
BuildLayout();
#endif
}

void UAstroQuestWidget::SetManager(AAstroQuestManagerBase* InManager, EAstroQuestImplementation InImplementation)
{
	Manager = InManager;
	Implementation = InImplementation;
	if (ImplementationText)
	{
		ImplementationText->SetText(Implementation == EAstroQuestImplementation::Blueprint
			? LOCTEXT("BpVer", "Blueprint 版本")
			: LOCTEXT("CppVer", "Native C++ 版本"));
	}
	RefreshAll();
}

#if WITH_EDITOR
void UAstroQuestWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	BuildHud(Root);
	BuildSidebar(Root);
}

void UAstroQuestWidget::BuildHud(UCanvasPanel* Root)
{
	using namespace AstroQuestUI;

	UBorder* GoldPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GoldPanel"));
	GoldPanel->SetBrushColor(AstroQuestUI::Hex(TEXT("1B2026")));
	GoldPanel->SetPadding(FMargin(15.0f, 8.0f));
	GoldText = MakeText(WidgetTree, TEXT("GoldHud"), LOCTEXT("Gold0", "金币: 0"), 30, GoldColor);
	GoldPanel->AddChild(GoldText);
	if (UCanvasPanelSlot* GoldSlot = Root->AddChildToCanvas(GoldPanel))
	{
		GoldSlot->SetAnchors(FAnchors(0.0f, 0.0f));
		GoldSlot->SetPosition(FVector2D(20.0f, 20.0f));
		GoldSlot->SetAutoSize(true);
		GoldSlot->SetZOrder(50);
	}

	ImplementationText = MakeText(WidgetTree, TEXT("ImplHud"), FText::GetEmpty(), 16, MutedColor);
	if (UCanvasPanelSlot* ImplSlot = Root->AddChildToCanvas(ImplementationText))
	{
		ImplSlot->SetAnchors(FAnchors(0.0f, 0.0f));
		ImplSlot->SetPosition(FVector2D(26.0f, 104.0f));
		ImplSlot->SetAutoSize(true);
		ImplSlot->SetZOrder(50);
	}

	UBorder* Tips = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TipsPanel"));
	Tips->SetBrushColor(AstroQuestUI::Hex(TEXT("1B2026")));
	Tips->SetPadding(FMargin(16.0f, 8.0f));
	Tips->AddChild(MakeText(WidgetTree, TEXT("TipsText"),
		LOCTEXT("Tips", "WASD 移动   ·   E 交互   ·   R 重置"), 24, MutedColor));
	if (UCanvasPanelSlot* TipsSlot = Root->AddChildToCanvas(Tips))
	{
		TipsSlot->SetAnchors(FAnchors(0.5f, 1.0f));
		TipsSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		TipsSlot->SetPosition(FVector2D(-SidebarWidth * 0.5f, -20.0f));
		TipsSlot->SetAutoSize(true);
		TipsSlot->SetZOrder(50);
	}

	InteractionText = MakeText(WidgetTree, TEXT("Interaction"), FText::GetEmpty(), 24, GoldColor);
	if (auto* HintSlot = Root->AddChildToCanvas(InteractionText)) {
		HintSlot->SetAnchors(FAnchors(.5f,1));HintSlot->SetAlignment(FVector2D(.5f,1));HintSlot->SetPosition(FVector2D(-SidebarWidth*.5f,-86));HintSlot->SetAutoSize(true);
	}
	UBorder* Toast = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ToastPanel"));
	Toast->SetBrushColor(AstroQuestUI::Hex(TEXT("253B3B")));
	Toast->SetPadding(FMargin(20.0f, 10.0f));
	ToastText = MakeText(WidgetTree, TEXT("Toast"), FText::GetEmpty(), 28, AstroQuestUI::Hex(TEXT("F2F0EB")), false);
	Toast->AddChild(ToastText);
	ToastPanel = Toast;
	// 没内容时必须藏起来。AutoSize 空 Border 还会剩一块有颜色的占位，就是村子上方那个色块。
	Toast->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ToastSlot = Root->AddChildToCanvas(Toast))
	{
		ToastSlot->SetAnchors(FAnchors(0.5f, 0.0f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 0.0f));
		ToastSlot->SetPosition(FVector2D(-SidebarWidth * 0.5f, 60.0f));
		ToastSlot->SetAutoSize(true);
		ToastSlot->SetZOrder(60);
	}
}

void UAstroQuestWidget::BuildSidebar(UCanvasPanel* Root)
{
	using namespace AstroQuestUI;

	// 侧栏用 Canvas 绝对定位。不要 Border→VerticalBox(Fill)，运行时高度会变成 0。
	SidebarPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Sidebar"));
	if (UCanvasPanelSlot* SideSlot = Root->AddChildToCanvas(SidebarPanel))
	{
		// UE 5.8 在运行时对“同一右侧锚点 + 负 LeftOffset”会把宽度算成 0。
		// 用右上角固定宽度，避免侧栏父 Canvas 变成 0 宽，任务卡随之全部不可见。
		SideSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 1.0f));
		SideSlot->SetAlignment(FVector2D(1.0f, 0.0f));
		SideSlot->SetPosition(FVector2D::ZeroVector);
		SideSlot->SetSize(FVector2D(SidebarWidth, 0.0f));
		SideSlot->SetAutoSize(false);
		SideSlot->SetZOrder(40);
	}

	if (UImage* SideBg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SideBg")))
	{
		SideBg->SetColorAndOpacity(AstroQuestUI::Hex(TEXT("1B2026")));
		if (UCanvasPanelSlot* BgSlot = SidebarPanel->AddChildToCanvas(SideBg))
		{
			BgSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			BgSlot->SetOffsets(FMargin(0.0f));
			BgSlot->SetZOrder(0);
		}
	}

	UTextBlock* Title = MakeText(WidgetTree, TEXT("SideTitle"), LOCTEXT("QuestTitle", "任务日志"), 34, TitleColor);
	if (UCanvasPanelSlot* TitleSlot = SidebarPanel->AddChildToCanvas(Title))
	{
		TitleSlot->SetAnchors(FAnchors(0.0f, 0.0f));
		TitleSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		TitleSlot->SetPosition(FVector2D(16.0f, 12.0f));
		TitleSlot->SetSize(FVector2D(380.0f, 40.0f));
		TitleSlot->SetAutoSize(false);
		TitleSlot->SetZOrder(1);
	}

	// 卡片交给 VerticalBox 自动撑高和纵向排布，不再手算每张卡的高度。
	// 侧栏本身已经使用固定宽度，VerticalBox 在这里不会再出现首帧 0 宽。
	ListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Cards"));
	ListContent = nullptr;
	UScrollBox* Scroller = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("QuestScroll"));
	Scroller->AddChild(ListBox);
	if (UCanvasPanelSlot* ListSlot = SidebarPanel->AddChildToCanvas(Scroller))
	{
		ListSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		ListSlot->SetOffsets(FMargin(12.0f, 76.0f, 12.0f, 12.0f));
		ListSlot->SetZOrder(1);
	}
}

#endif
void UAstroQuestWidget::TickWorld(float DeltaSeconds)
{
	if (ToastSeconds > 0.0f)
	{
		ToastSeconds -= DeltaSeconds;
		if (ToastSeconds <= 0.0f)
		{
			if (ToastText)
			{
				ToastText->SetText(FText::GetEmpty());
			}
			if (ToastPanel)
			{
				ToastPanel->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
}

void UAstroQuestWidget::RefreshAll()
{
	RefreshHud();
	RebuildList();

}

void UAstroQuestWidget::RefreshHud()
{
	if (GoldText && Manager)
	{
		GoldText->SetText(FText::Format(LOCTEXT("GoldFmt", "金币  {0}"), Manager->QueryGold()));
	}
}

TArray<FAstroQuestDisplay> UAstroQuestWidget::GetAllVisible() const
{
	TArray<FAstroQuestDisplay> Displays;
	if (!Manager)
	{
		return Displays;
	}
	// UI 读取共享数据结构，两种实现使用同一布局。
	Displays.Append(Manager->QueryVisibleQuests(EAstroQuestCategory::Main));
	Displays.Append(Manager->QueryVisibleQuests(EAstroQuestCategory::Side));
	return Displays;
}

void UAstroQuestWidget::RebuildList()
{
    if(!ListBox||!Manager||!QuestCardClass)return;
    ListBox->ClearChildren();RowBinders.Reset();
    // 卡片外观全部来自 WBP_QuestCard；此处仅实例化资产和填充任务数据。
    for(const auto& Entry:GetAllVisible())
    {
        auto Card=CreateWidget<UUserWidget>(GetOwningPlayer(),QuestCardClass);if(!Card)continue;
        auto SetText=[&](const TCHAR* Name,const FText& Value){if(auto T=Cast<UTextBlock>(Card->GetWidgetFromName(Name)))T->SetText(Value);};
        SetText(TEXT("QuestName"),Entry.Definition.QuestName);SetText(TEXT("StatusText"),Entry.StatusText);
        FString Objectives;
        for(int32 I=0;I<Entry.Definition.Objectives.Num();++I)
        {
            const auto& O=Entry.Definition.Objectives[I];int32 Count=Entry.Runtime.Progress.IsValidIndex(I)?Entry.Runtime.Progress[I]:0;
            if(I>0)Objectives+=TEXT("\n");
            Objectives+=FString::Printf(TEXT("%s %s  %d/%d"),Count>=O.TargetCount?TEXT("✓"):TEXT("·"),*O.Description.ToString(),Count,O.TargetCount);
        }
        SetText(TEXT("ObjectivesText"),FText::FromString(Objectives));
        SetText(TEXT("RewardText"),FText::Format(LOCTEXT("CardReward","{0} 金币    {1} 经验"),Entry.Definition.Rewards.Gold,Entry.Definition.Rewards.Exp));
        auto Action=Cast<UButton>(Card->GetWidgetFromName(TEXT("ActionButton")));
        const bool Accept=Entry.Runtime.Status==EAstroQuestStatus::Available,Claim=Entry.Runtime.Status==EAstroQuestStatus::Completed;
        if(Action)
        {
            Action->SetVisibility(Accept||Claim?ESlateVisibility::Visible:ESlateVisibility::Collapsed);
            if(auto Label=Card->GetWidgetFromName(TEXT("ActionLabel")))Label->SetVisibility(Accept||Claim?ESlateVisibility::HitTestInvisible:ESlateVisibility::Collapsed);
            SetText(TEXT("ActionLabel"),Accept?LOCTEXT("CardAccept","接取任务"):LOCTEXT("CardClaim","领取奖励"));
            auto Binder=NewObject<UAstroQuestRowBinder>(this);Binder->Owner=this;Binder->QuestId=Entry.Definition.QuestId;RowBinders.Add(Binder);
            if(Accept)Action->OnClicked.AddDynamic(Binder,&UAstroQuestRowBinder::HandleAccept);
            else if(Claim)Action->OnClicked.AddDynamic(Binder,&UAstroQuestRowBinder::HandleClaim);
        }
        ListBox->AddChildToVerticalBox(Card)->SetPadding(RowPadding);
    }
}

void UAstroQuestWidget::SetToast(const FText& Text)
{
	if (Text.IsEmpty())
	{
		if (ToastPanel)
		{
			ToastPanel->SetVisibility(ESlateVisibility::Collapsed);
		}
		ToastSeconds = 0.0f;
		return;
	}
	if (ToastText)
	{
		ToastText->SetText(Text);
	}
	if (ToastPanel)
	{
		ToastPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	ToastSeconds = 2.2f;
}

void UAstroQuestWidget::PlaySfx(const TCHAR* Path)
{
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, Path))
	{
		if (UWorld* World = GetWorld())
		{
			UGameplayStatics::PlaySound2D(World, Sound);
		}
	}
}

void UAstroQuestWidget::HandleSelect(FName QuestId)
{
	SelectedQuestId = QuestId;
	PlaySfx(TEXT("/AstroQuest/Audio/sfx_click.sfx_click"));
	RefreshAll();
}

bool UAstroQuestWidget::TryAccept(FName QuestId)
{
	if (!Manager)
	{
		return false;
	}
	// UI 只使用管理器接口，不直接修改任务状态。
	FText Feedback;
	const bool bOk = Manager->ExecuteAccept(QuestId, Feedback);
	if (bOk)
	{
		PlaySfx(TEXT("/AstroQuest/Audio/sfx_accept.sfx_accept"));
		SetToast(LOCTEXT("Accepted", "任务已接取！"));
	}
	else
	{
		SetToast(Feedback);
	}
	RefreshAll();
	return bOk;
}

bool UAstroQuestWidget::TryClaim(FName QuestId)
{
	if (!Manager)
	{
		return false;
	}
	FText Feedback;
	const bool bOk = Manager->ExecuteClaim(QuestId, Feedback);
	if (bOk)
	{
		PlaySfx(TEXT("/AstroQuest/Audio/sfx_claim.sfx_claim"));
		SetToast(LOCTEXT("Claimed", "奖励已领取！"));
	}
	else
	{
		SetToast(Feedback);
	}
	RefreshAll();
	return bOk;
}

void UAstroQuestWidget::HandleAcceptId(FName QuestId)
{
	PlaySfx(TEXT("/AstroQuest/Audio/sfx_click.sfx_click"));
	TryAccept(QuestId);
}

void UAstroQuestWidget::HandleClaimId(FName QuestId)
{
	PlaySfx(TEXT("/AstroQuest/Audio/sfx_click.sfx_click"));
	TryClaim(QuestId);
}

void UAstroQuestWidget::InteractWithNpc(FName NpcId, const FText& NpcName)
{
	if (!Manager)
	{
		return;
	}

	// Unity NPCController.OnInteract：先领奖，再上报对话，再接新任务。
	const TArray<FAstroQuestDisplay> Displays = GetAllVisible();
	for (const FAstroQuestDisplay& Entry : Displays)
	{
		if (Entry.Definition.GiverNpcId == NpcId && Entry.Runtime.Status == EAstroQuestStatus::Completed)
		{
			TryClaim(Entry.Definition.QuestId);
			return;
		}
	}

	FText Feedback;
	Manager->ExecuteReport(EAstroObjectiveType::Talk, NpcId, 1, Feedback);
	PlaySfx(TEXT("/AstroQuest/Audio/sfx_click.sfx_click"));

	const FText NoProgress = AAstroQuestManagerBase::MakeNoProgressText();
	if (Feedback.EqualTo(NoProgress))
	{
		// 样本任务：对话目标已经 1/1、采集还是 2/3 时，按 E 并不是没任务，只是还差东西。
		FString Remain;
		for (const FAstroQuestDisplay& Entry : GetAllVisible())
		{
			if (Entry.Definition.GiverNpcId != NpcId || Entry.Runtime.Status != EAstroQuestStatus::InProgress)
			{
				continue;
			}
			for (int32 Index = 0; Index < Entry.Definition.Objectives.Num(); ++Index)
			{
				const FAstroQuestObjective& Obj = Entry.Definition.Objectives[Index];
				const int32 Current = Entry.Runtime.Progress.IsValidIndex(Index) ? Entry.Runtime.Progress[Index] : 0;
				if (Current < Obj.TargetCount)
				{
					if (!Remain.IsEmpty())
					{
						Remain += TEXT("，");
					}
					Remain += FString::Printf(TEXT("%s %d/%d"), *Obj.Description.ToString(), Current, Obj.TargetCount);
				}
			}
		}
		SetToast(Remain.IsEmpty()
			? Feedback
			: FText::Format(LOCTEXT("StillNeed", "还需要：{0}"), FText::FromString(Remain)));
	}
	else if (!Feedback.IsEmpty())
	{
		SetToast(Feedback);
	}

	for (const FAstroQuestDisplay& Entry : GetAllVisible())
	{
		if (Entry.Definition.GiverNpcId == NpcId && Entry.Runtime.Status == EAstroQuestStatus::Available)
		{
			TryAccept(Entry.Definition.QuestId);
			return;
		}
	}

	RefreshAll();
	UE_LOG(LogTemp, Log, TEXT("[AstroQuest] 玩家与 %s 交互"), *NpcName.ToString());
}

void UAstroQuestWidget::CollectItem(FAstroQuestWorldActor& Item)
{
	// 正式项目：改成物品 Actor 重叠回调，仍然只报 Collect + Item.Id，不要改 Runtime。
	if (!Manager || Item.bCollected || !HasActiveCollectObjective(Item.Id))
	{
		return;
	}
	Item.bCollected = true;

	FText Feedback;
	Manager->ExecuteReport(EAstroObjectiveType::Collect, Item.Id, 1, Feedback);
	PlaySfx(TEXT("/AstroQuest/Audio/sfx_pickup.sfx_pickup"));
	SetToast(FText::Format(LOCTEXT("Picked", "拾取了 {0}"), Item.DisplayName));
	RefreshAll();
}

bool UAstroQuestWidget::HasActiveCollectObjective(FName ItemId) const
{
	if (!Manager)
	{
		return false;
	}
	for (const FAstroQuestDisplay& Entry : GetAllVisible())
	{
		if (Entry.Runtime.Status != EAstroQuestStatus::InProgress)
		{
			continue;
		}
		for (int32 Index = 0; Index < Entry.Definition.Objectives.Num(); ++Index)
		{
			const FAstroQuestObjective& Objective = Entry.Definition.Objectives[Index];
			const int32 Current = Entry.Runtime.Progress.IsValidIndex(Index) ? Entry.Runtime.Progress[Index] : 0;
			if (Objective.Type == EAstroObjectiveType::Collect && Objective.TargetId == ItemId && Current < Objective.TargetCount)
			{
				return true;
			}
		}
	}
	return false;
}

void UAstroQuestWidget::OnResetClicked()
{
	if (!Manager)
	{
		return;
	}
	Manager->ExecuteReset();
	SelectedQuestId = NAME_None;
	SetToast(LOCTEXT("ResetDone", "已重置全部任务"));
	RefreshAll();
}

#undef LOCTEXT_NAMESPACE

void UAstroQuestWidget::SetInteractionHint(const FText& Text) { if(InteractionText)InteractionText->SetText(Text); }
bool UAstroQuestWidget::CollectFromWorld(FName Id) {
    if(!HasActiveCollectObjective(Id))return false;
    FAstroQuestWorldActor Item;Item.Id=Id;Item.DisplayName=FText::FromString(Id==TEXT("herb")?TEXT("样本"):TEXT("零件"));
    CollectItem(Item);return Item.bCollected;
}
