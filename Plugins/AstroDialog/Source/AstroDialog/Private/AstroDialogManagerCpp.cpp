#include "AstroDialogManagerCpp.h"

#include "Blueprint/UserWidget.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace AstroDialogWidgetNames
{
    // C++ 通过这些名称查找 WBP_DialogPanel 中的控件。
    // 修改 UMG 控件名时，需要同步修改这里的常量。
    const FName SpeakerName(TEXT("SpeakerName"));
    const FName DialogText(TEXT("DialogText"));
    const FName Subtitle(TEXT("Subtitle"));
    const FName BranchBadge(TEXT("BranchBadge"));
    const FName ChoicePanel(TEXT("ChoicePanel"));
    const FName ContinueArrow(TEXT("ContinueArrow"));
    const FName AvatarLeft(TEXT("AvatarLeft"));
    const FName AvatarRight(TEXT("AvatarRight"));
    const FName AdvanceButton(TEXT("AdvanceButton"));
}

AAstroDialogManagerCpp::AAstroDialogManagerCpp()
{
    PrimaryActorTick.bCanEverTick = false;

    // 使用插件虚拟路径加载共享 UI。这样用户复制插件后无需重新配置引用。
    static ConstructorHelpers::FClassFinder<UUserWidget> WidgetClass(
        TEXT("/AstroDialog/UI/WBP_DialogPanel"));
    if (WidgetClass.Succeeded())
    {
        DialogWidgetClass = WidgetClass.Class;
    }

    // 蓝图和 C++ 两套实现共用同一组音频资源，便于对照逻辑差异。
    static ConstructorHelpers::FObjectFinder<USoundBase> BgmAsset(
        TEXT("/AstroDialog/Audio/S_DialogBGM.S_DialogBGM"));
    static ConstructorHelpers::FObjectFinder<USoundBase> ClickAsset(
        TEXT("/AstroDialog/Audio/S_DialogClick.S_DialogClick"));
    static ConstructorHelpers::FObjectFinder<USoundBase> TypingAsset(
        TEXT("/AstroDialog/Audio/S_DialogTyping.S_DialogTyping"));

    BackgroundMusic = BgmAsset.Object;
    ClickSound = ClickAsset.Object;
    TypingSound = TypingAsset.Object;
}

void AAstroDialogManagerCpp::BeginPlay()
{
    Super::BeginPlay();
    BuildDemoDialog();
    StartDialog();
}

void AAstroDialogManagerCpp::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // Timer 和 2D 音频不依赖 Tick，Actor 销毁时需要显式释放。
    GetWorldTimerManager().ClearTimer(TypingTimer);
    if (BackgroundMusicComponent)
    {
        BackgroundMusicComponent->Stop();
    }
    if (DialogWidget)
    {
        DialogWidget->RemoveFromParent();
    }
    Super::EndPlay(EndPlayReason);
}

void AAstroDialogManagerCpp::StartDialog()
{
    if (!DialogWidgetClass)
    {
        UE_LOG(LogTemp, Error, TEXT("AstroDialog C++: Dialog widget class is not configured."));
        return;
    }

    // Widget 只创建一次。结束后再次点击时会复用同一个实例重新开始。
    if (!DialogWidget)
    {
        DialogWidget = CreateWidget<UUserWidget>(GetWorld(), DialogWidgetClass);
        if (!DialogWidget)
        {
            UE_LOG(LogTemp, Error, TEXT("AstroDialog C++: Failed to create the dialog widget."));
            return;
        }
        DialogWidget->AddToViewport();
        BindWidgetEvents();

        // 运行时覆盖版本标识，让录屏和调试时能明确区分当前实现。
        if (UTextBlock* Subtitle = FindTextBlock(AstroDialogWidgetNames::Subtitle))
        {
            Subtitle->SetText(FText::FromString(TEXT("NATIVE C++ EDITION  |  CODE DRIVEN FLOW")));
        }
        if (UTextBlock* BranchBadge = FindTextBlock(AstroDialogWidgetNames::BranchBadge))
        {
            BranchBadge->SetText(FText::FromString(TEXT("UE 5.8  /  Native C++")));
        }
    }

    // 避免重复开始对话时叠加多条背景音乐。
    if (!BackgroundMusicComponent && BackgroundMusic)
    {
        BackgroundMusicComponent = UGameplayStatics::SpawnSound2D(
            this, BackgroundMusic, 0.35f, 1.0f, 0.0f, nullptr, false, false);
    }

    // 对话需要鼠标选择分支，同时保留游戏输入。
    if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0))
    {
        PlayerController->bShowMouseCursor = true;
        FInputModeGameAndUI InputMode;
        InputMode.SetHideCursorDuringCapture(false);
        PlayerController->SetInputMode(InputMode);
    }

    OnDialogStarted.Broadcast();
    ShowNode(0);
}

void AAstroDialogManagerCpp::ShowNode(const int32 NodeId)
{
    // INDEX_NONE 或越界都视为流程结束，调用方无需单独处理终点。
    if (!Nodes.IsValidIndex(NodeId) || !DialogWidget)
    {
        EndDialog();
        return;
    }

    // 切换节点时重置打字机状态，先渲染头像和空文本，再启动循环计时器。
    GetWorldTimerManager().ClearTimer(TypingTimer);
    CurrentNodeId = NodeId;
    FullLine = Nodes[NodeId].Content.ToString();
    VisibleCharacterCount = 0;
    bIsTyping = true;
    RenderCurrentNode();
    OnNodeChanged.Broadcast(NodeId);

    GetWorldTimerManager().SetTimer(
        TypingTimer, this, &AAstroDialogManagerCpp::TypeNextCharacter, TypingInterval, true);
}

void AAstroDialogManagerCpp::Advance()
{
    PlayClickSound();

    if (CurrentNodeId == INDEX_NONE)
    {
        ShowNode(0);
        return;
    }

    // 同一个按钮承担两种操作：打字中先补全，完成后才推进节点。
    if (bIsTyping)
    {
        FinishTyping();
        return;
    }

    const FAstroDialogNode& Node = Nodes[CurrentNodeId];
    // 分支节点必须由选项按钮推进，防止点击面板绕过玩家选择。
    if (!Node.Choices.IsEmpty())
    {
        return;
    }

    if (Nodes.IsValidIndex(Node.NextNodeId))
    {
        ShowNode(Node.NextNodeId);
    }
    else
    {
        EndDialog();
    }
}

void AAstroDialogManagerCpp::SelectChoice(const int32 ChoiceIndex)
{
    // 打字未完成时禁用选项，避免 UI 尚未展示却能提前触发分支。
    if (!Nodes.IsValidIndex(CurrentNodeId) || bIsTyping)
    {
        return;
    }

    const FAstroDialogNode& Node = Nodes[CurrentNodeId];
    if (!Node.Choices.IsValidIndex(ChoiceIndex))
    {
        return;
    }

    PlayClickSound();
    OnChoiceSelected.Broadcast(CurrentNodeId, ChoiceIndex);
    ShowNode(Node.Choices[ChoiceIndex].TargetNodeId);
}

void AAstroDialogManagerCpp::FinishTyping()
{
    if (!DialogWidget || !Nodes.IsValidIndex(CurrentNodeId))
    {
        return;
    }

    // 补全文本后才显示选项或继续箭头，保证交互状态与画面一致。
    GetWorldTimerManager().ClearTimer(TypingTimer);
    bIsTyping = false;
    VisibleCharacterCount = FullLine.Len();
    if (UTextBlock* DialogText = FindTextBlock(AstroDialogWidgetNames::DialogText))
    {
        DialogText->SetText(FText::FromString(FullLine));
    }
    RenderChoices(Nodes[CurrentNodeId]);
}

void AAstroDialogManagerCpp::EndDialog()
{
    GetWorldTimerManager().ClearTimer(TypingTimer);
    bIsTyping = false;
    CurrentNodeId = INDEX_NONE;

    // Demo 保留 Widget，并显示重新开始提示；实际项目也可以直接 RemoveFromParent。
    if (UTextBlock* Speaker = FindTextBlock(AstroDialogWidgetNames::SpeakerName))
    {
        Speaker->SetText(FText::FromString(TEXT("系统")));
    }
    if (UTextBlock* DialogText = FindTextBlock(AstroDialogWidgetNames::DialogText))
    {
        DialogText->SetText(FText::FromString(TEXT("对话结束，点击对话框重新开始")));
    }
    if (UVerticalBox* ChoicePanel = FindChoicePanel())
    {
        ChoicePanel->SetVisibility(ESlateVisibility::Collapsed);
    }
    if (UImage* ContinueArrow = FindImage(AstroDialogWidgetNames::ContinueArrow))
    {
        ContinueArrow->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    OnDialogEnded.Broadcast();
}

void AAstroDialogManagerCpp::HandleChoice0()
{
    SelectChoice(0);
}

void AAstroDialogManagerCpp::HandleChoice1()
{
    SelectChoice(1);
}

void AAstroDialogManagerCpp::HandleChoice2()
{
    SelectChoice(2);
}

void AAstroDialogManagerCpp::BindWidgetEvents()
{
    // Clear 后再绑定，确保复用 Widget 时不会重复注册同一个回调。
    if (UButton* AdvanceButton = FindButton(AstroDialogWidgetNames::AdvanceButton))
    {
        AdvanceButton->OnClicked.Clear();
        AdvanceButton->OnClicked.AddDynamic(this, &AAstroDialogManagerCpp::Advance);
    }
    if (UButton* Button = FindButton(TEXT("ChoiceButton0")))
    {
        Button->OnClicked.Clear();
        Button->OnClicked.AddDynamic(this, &AAstroDialogManagerCpp::HandleChoice0);
    }
    if (UButton* Button = FindButton(TEXT("ChoiceButton1")))
    {
        Button->OnClicked.Clear();
        Button->OnClicked.AddDynamic(this, &AAstroDialogManagerCpp::HandleChoice1);
    }
    if (UButton* Button = FindButton(TEXT("ChoiceButton2")))
    {
        Button->OnClicked.Clear();
        Button->OnClicked.AddDynamic(this, &AAstroDialogManagerCpp::HandleChoice2);
    }
}

void AAstroDialogManagerCpp::TypeNextCharacter()
{
    if (!bIsTyping || !DialogWidget)
    {
        return;
    }

    // 每次计时器回调只增加一个字符，形成最简单直观的打字机效果。
    ++VisibleCharacterCount;
    if (UTextBlock* DialogText = FindTextBlock(AstroDialogWidgetNames::DialogText))
    {
        DialogText->SetText(FText::FromString(FullLine.Left(VisibleCharacterCount)));
    }

    // 每两个字符播放一次短音效，减少高语速文本中的声音堆叠。
    if (TypingSound && VisibleCharacterCount % 2 == 0)
    {
        UGameplayStatics::PlaySound2D(this, TypingSound, 0.12f);
    }

    if (VisibleCharacterCount >= FullLine.Len())
    {
        FinishTyping();
    }
}

void AAstroDialogManagerCpp::RenderCurrentNode()
{
    const FAstroDialogNode& Node = Nodes[CurrentNodeId];
    if (UTextBlock* Speaker = FindTextBlock(AstroDialogWidgetNames::SpeakerName))
    {
        Speaker->SetText(Node.Speaker);
    }
    if (UTextBlock* DialogText = FindTextBlock(AstroDialogWidgetNames::DialogText))
    {
        DialogText->SetText(FText::GetEmpty());
    }
    if (UVerticalBox* ChoicePanel = FindChoicePanel())
    {
        ChoicePanel->SetVisibility(ESlateVisibility::Collapsed);
    }
    if (UImage* ContinueArrow = FindImage(AstroDialogWidgetNames::ContinueArrow))
    {
        ContinueArrow->SetVisibility(ESlateVisibility::Collapsed);
    }

    // 当前说话者保持全亮，另一侧降低亮度和透明度。
    const FLinearColor ActiveColor(1.0f, 1.0f, 1.0f, 1.0f);
    const FLinearColor InactiveColor(0.42f, 0.48f, 0.58f, 0.72f);
    if (UImage* LeftAvatar = FindImage(AstroDialogWidgetNames::AvatarLeft))
    {
        LeftAvatar->SetColorAndOpacity(Node.bSpeakerOnLeft ? ActiveColor : InactiveColor);
    }
    if (UImage* RightAvatar = FindImage(AstroDialogWidgetNames::AvatarRight))
    {
        RightAvatar->SetColorAndOpacity(Node.bSpeakerOnLeft ? InactiveColor : ActiveColor);
    }
}

void AAstroDialogManagerCpp::RenderChoices(const FAstroDialogNode& Node)
{
    // Demo 的 UMG 固定预留三个按钮；不存在的选项通过 Collapsed 隐藏且不占布局。
    for (int32 ChoiceIndex = 0; ChoiceIndex < 3; ++ChoiceIndex)
    {
        SetChoice(ChoiceIndex, Node.Choices.IsValidIndex(ChoiceIndex) ? &Node.Choices[ChoiceIndex] : nullptr);
    }

    if (UVerticalBox* ChoicePanel = FindChoicePanel())
    {
        ChoicePanel->SetVisibility(Node.Choices.IsEmpty()
            ? ESlateVisibility::Collapsed
            : ESlateVisibility::Visible);
    }
    if (UImage* ContinueArrow = FindImage(AstroDialogWidgetNames::ContinueArrow))
    {
        ContinueArrow->SetVisibility(Node.Choices.IsEmpty()
            ? ESlateVisibility::HitTestInvisible
            : ESlateVisibility::Collapsed);
    }
}

void AAstroDialogManagerCpp::SetChoice(const int32 ChoiceIndex, const FAstroDialogChoice* Choice)
{
    // 控件采用 ChoiceButton0 / ChoiceText0 的命名约定，避免为三个按钮写重复代码。
    const FName ButtonName(*FString::Printf(TEXT("ChoiceButton%d"), ChoiceIndex));
    const FName TextName(*FString::Printf(TEXT("ChoiceText%d"), ChoiceIndex));
    const ESlateVisibility Visibility = Choice ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;

    if (UButton* Button = FindButton(ButtonName))
    {
        Button->SetVisibility(Visibility);
    }
    if (UTextBlock* Text = FindTextBlock(TextName))
    {
        Text->SetText(Choice ? Choice->Text : FText::GetEmpty());
    }
}

void AAstroDialogManagerCpp::PlayClickSound() const
{
    if (ClickSound)
    {
        UGameplayStatics::PlaySound2D(this, ClickSound, 0.65f);
    }
}

UTextBlock* AAstroDialogManagerCpp::FindTextBlock(const FName Name) const
{
    return DialogWidget ? Cast<UTextBlock>(DialogWidget->GetWidgetFromName(Name)) : nullptr;
}

UButton* AAstroDialogManagerCpp::FindButton(const FName Name) const
{
    return DialogWidget ? Cast<UButton>(DialogWidget->GetWidgetFromName(Name)) : nullptr;
}

UImage* AAstroDialogManagerCpp::FindImage(const FName Name) const
{
    return DialogWidget ? Cast<UImage>(DialogWidget->GetWidgetFromName(Name)) : nullptr;
}

UVerticalBox* AAstroDialogManagerCpp::FindChoicePanel() const
{
    return DialogWidget ? Cast<UVerticalBox>(DialogWidget->GetWidgetFromName(AstroDialogWidgetNames::ChoicePanel)) : nullptr;
}

void AAstroDialogManagerCpp::BuildDemoDialog()
{
    // 为了让示例插件开箱即用，这里直接构造一张小型对话图。
    // 生产项目可保留播放流程，只将本函数替换为 DataAsset、DataTable 或 JSON 加载器。
    // NextNodeId 负责线性连接，Choices 中的 TargetNodeId 负责分支跳转。
    Nodes.Reset();
    Nodes.SetNum(9);

    Nodes[0] = {FText::FromString(TEXT("旅行者")), FText::FromString(TEXT("你好，请问这里是风之谷吗？我在地图上找了很久，终于到了这个地方。")), true, 1, {}};
    Nodes[1] = {FText::FromString(TEXT("守卫")), FText::FromString(TEXT("欢迎来到风之谷，旅行者。你是第一次来这里吧？")), false, 2, {}};
    Nodes[2] = {FText::FromString(TEXT("旅行者")), FText::FromString(TEXT("是的，第一次来。我听说这里有一个古老的遗迹……")), true, 3, {}};
    Nodes[3] = {FText::FromString(TEXT("守卫")), FText::FromString(TEXT("你说的是北边森林里的那个？那地方可不太安全。你打算怎么做？")), false, INDEX_NONE,
        {{FText::FromString(TEXT("我想去探索遗迹")), 4},
         {FText::FromString(TEXT("太危险了，我再想想")), 6},
         {FText::FromString(TEXT("能告诉我更多关于遗迹的事吗？")), 7}}};
    Nodes[4] = {FText::FromString(TEXT("守卫")), FText::FromString(TEXT("你很勇敢！不过我劝你做好准备再去。这把旧剑送给你，路上小心。")), false, 5, {}};
    Nodes[5] = {FText::FromString(TEXT("旅行者")), FText::FromString(TEXT("谢谢你的好意！我会小心的。那我出发了！")), true, INDEX_NONE, {}};
    Nodes[6] = {FText::FromString(TEXT("守卫")), FText::FromString(TEXT("也好，安全第一。你可以先在村子里休息，了解一下情况再做决定。")), false, INDEX_NONE, {}};
    Nodes[7] = {FText::FromString(TEXT("守卫")), FText::FromString(TEXT("据说那个遗迹是上古文明留下的，里面藏着强大的魔法道具。但是最近有怪物出没，很多冒险者都没能回来……")), false, 8, {}};
    Nodes[8] = {FText::FromString(TEXT("旅行者")), FText::FromString(TEXT("听起来确实很危险，但也很有吸引力……")), true, INDEX_NONE,
        {{FText::FromString(TEXT("了解了，我决定去探索！")), 4},
         {FText::FromString(TEXT("还是算了，我先去别的地方看看")), 6}}};
}
