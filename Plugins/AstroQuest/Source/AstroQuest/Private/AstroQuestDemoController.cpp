#include "AstroQuestDemoController.h"

#include "AstroQuestManagerBase.h"
#include "AstroQuestManagerCpp.h"
#include "AstroQuestWidget.h"
#include "AstroQuestScene.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

AAstroQuestDemoController::AAstroQuestDemoController()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FClassFinder<UAstroQuestWidget> View(TEXT("/AstroQuest/UI/WBP_Quest"));
	QuestWidgetClass = View.Class; // 保存资产引用，打包时收集正式界面。
}

void AAstroQuestDemoController::BeginPlay()
{
	Super::BeginPlay();
	if (!bAutoStartDemo)
	{
		UE_LOG(LogTemp, Display, TEXT("[AstroQuest] Auto Start Demo disabled; waiting for external integration."));
		return;
	}

	// 验收切换：Details → Implementation。运行中改无效，必须停掉再 Play。
	// Blueprint → BP_QuestManager 图表自己写状态机
	// Native C++ → AAstroQuestManagerCpp 自己写状态机
	// 蓝图缺失时明确报错，避免隐藏交付问题。
	UClass* ManagerClass = nullptr;
	if (Implementation == EAstroQuestImplementation::Blueprint)
	{
		ManagerClass = BlueprintManagerClass.Get();
		if (!ManagerClass)
		{
			ManagerClass = LoadClass<AAstroQuestManagerBase>(nullptr, TEXT("/AstroQuest/Blueprint/BP_QuestManagerV2.BP_QuestManagerV2_C"));
		}
		if (!ManagerClass)
		{
			UE_LOG(LogTemp, Error, TEXT("[AstroQuest] Missing BP_QuestManagerV2 asset"));
			return;
		}
	}
	if (!ManagerClass)
	{
		ManagerClass = AAstroQuestManagerCpp::StaticClass();
		Implementation = EAstroQuestImplementation::NativeCpp;
	}

	ActiveManager = GetWorld()->SpawnActor<AAstroQuestManagerBase>(ManagerClass);
	if (!ActiveManager)
	{
		UE_LOG(LogTemp, Error, TEXT("[AstroQuest] 无法创建任务管理器"));
		return;
	}

	// 两套实现都走这个 NativeEvent。cpp 在 AAstroQuestManagerCpp 里填数据，蓝图在 Event Initialize Demo 里填。
	ActiveManager->InitializeDemo();
	// 检查初始化结果；不通过 C++ 自动填表掩盖蓝图执行失败。
	ActiveManager->EnsureDemoData();
	UE_LOG(LogTemp, Display, TEXT("[AstroQuest] Demo 管理器 class=%s gold=%d visible=%d"),
		*ActiveManager->GetClass()->GetName(),
		ActiveManager->QueryGold(),
		ActiveManager->QueryVisibleQuests(EAstroQuestCategory::Main).Num() + ActiveManager->QueryVisibleQuests(EAstroQuestCategory::Side).Num());

	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController)
	{
		return;
	}
	CachedPlayerController = PlayerController;
	bPreviousShowMouseCursor = PlayerController->bShowMouseCursor;
	bPreviousIgnoreMoveInput = PlayerController->IsMoveInputIgnored();
	bPreviousIgnoreLookInput = PlayerController->IsLookInputIgnored();

	// 没有 WBP 时用 C++ 搭的 UAstroQuestWidget。有自定义 Widget Class 就用自定义的。
	UClass* WidgetClass = QuestWidgetClass ? QuestWidgetClass.Get() : LoadClass<UAstroQuestWidget>(nullptr,TEXT("/AstroQuest/UI/WBP_Quest.WBP_Quest_C"));
	if(!WidgetClass){UE_LOG(LogTemp,Error,TEXT("Missing WBP_Quest"));return;}
	QuestWidget = CreateWidget<UAstroQuestWidget>(PlayerController, WidgetClass);
	if (QuestWidget)
	{
		QuestWidget->SetManager(ActiveManager, Implementation);
		QuestWidget->AddToViewport(100);
		// 首次 SetManager 发生在 Widget 进入视口前；再刷新一次确保 ScrollBox
		// 已完成布局后卡片仍然可见，避免只显示侧栏标题而没有内容。
		QuestWidget->RefreshAll();
	}

	PlayerController->bShowMouseCursor = true;
	PlayerController->SetIgnoreMoveInput(true);
	PlayerController->SetIgnoreLookInput(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(InputMode);
	Scene=GetWorld()->SpawnActor<AAstroQuestScene>();
	if (Scene) Scene->Initialize(QuestWidget, ActiveManager);
}

void AAstroQuestDemoController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Scene)) Scene->Destroy();
	if (QuestWidget) QuestWidget->RemoveFromParent();
	if (IsValid(ActiveManager)) ActiveManager->Destroy();
	if (CachedPlayerController)
	{
		CachedPlayerController->bShowMouseCursor = bPreviousShowMouseCursor;
		CachedPlayerController->SetIgnoreMoveInput(bPreviousIgnoreMoveInput);
		CachedPlayerController->SetIgnoreLookInput(bPreviousIgnoreLookInput);
		FInputModeGameOnly GameOnly;
		CachedPlayerController->SetInputMode(GameOnly);
	}
	Super::EndPlay(EndPlayReason);
}

void AAstroQuestDemoController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (QuestWidget)
	{
		QuestWidget->TickWorld(DeltaSeconds);
	}
}
