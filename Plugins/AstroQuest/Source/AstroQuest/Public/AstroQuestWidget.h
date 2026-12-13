#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroQuestTypes.h"
#include "AstroQuestWidget.generated.h"

class AAstroQuestManagerBase;
class UAstroQuestRowBinder;
class UButton;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UScrollBox;
class UVerticalBox;
class UWidget;

/** 3D 场景采集事件的临时数据；不包含任务状态，状态由管理器维护。 */
USTRUCT()
struct FAstroQuestWorldActor
{
    GENERATED_BODY()
    FName Id;
    FText DisplayName;
    bool bCollected = false;
};
/** 两套逻辑共用的任务日志。场景只上报事件，界面只读取状态与触发接取/领奖。 */
UCLASS(BlueprintType)
class ASTROQUEST_API UAstroQuestWidget : public UUserWidget
{
	GENERATED_BODY()

public:
    // Row spacing is editable in the task log Widget Blueprint defaults.
    UPROPERTY(EditDefaultsOnly, Category="Layout") FMargin RowPadding = FMargin(0, 0, 0, 14);
    UFUNCTION(CallInEditor,Category="Authoring") void BuildDesignTimeLayout();
    UPROPERTY(EditDefaultsOnly,Category="UI") TSubclassOf<UUserWidget> QuestCardClass;
	UAstroQuestWidget(const FObjectInitializer& ObjectInitializer);

	void SetManager(AAstroQuestManagerBase* InManager, EAstroQuestImplementation InImplementation);
	void RefreshAll();
	void InteractFromWorld(FName Id, const FText& Name) { InteractWithNpc(Id, Name); }
	bool CollectFromWorld(FName Id);
	void SetInteractionHint(const FText& Text);
	void ResetFromWorld() { OnResetClicked(); }
	void HandleSelect(FName QuestId);
	void HandleAcceptId(FName QuestId);
	void HandleClaimId(FName QuestId);

	/** DemoController 每帧转进来。UMG 纯 C++ 的 NativeTick 不一定会跑。 */
	void TickWorld(float DeltaSeconds);

protected:
	virtual void NativeOnInitialized() override;

private:
	void BuildLayout();
	void BuildSidebar(UCanvasPanel* Root);
	void BuildHud(UCanvasPanel* Root);
	void RebuildList();
	void RefreshHud();
	void SetToast(const FText& Text);
	void PlaySfx(const TCHAR* Path);

	bool TryAccept(FName QuestId);
	bool TryClaim(FName QuestId);
	void InteractWithNpc(FName NpcId, const FText& NpcName);
	void CollectItem(FAstroQuestWorldActor& Item);
	bool HasActiveCollectObjective(FName ItemId) const;

	TArray<FAstroQuestDisplay> GetAllVisible() const;


	UFUNCTION()
	void OnResetClicked();

	UPROPERTY()
	TObjectPtr<AAstroQuestManagerBase> Manager;

	EAstroQuestImplementation Implementation = EAstroQuestImplementation::NativeCpp;
	FName SelectedQuestId;
	float ToastSeconds = 0.0f;



	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCanvasPanel> SidebarPanel;



	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> GoldText;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> InteractionText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ImplementationText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ToastText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> ToastPanel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UVerticalBox> ListBox;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCanvasPanel> ListContent;







	UPROPERTY()
	TArray<TObjectPtr<UAstroQuestRowBinder>> RowBinders;
};
