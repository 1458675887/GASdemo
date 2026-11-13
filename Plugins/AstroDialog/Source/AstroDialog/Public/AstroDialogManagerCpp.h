#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroDialogTypes.h"
#include "AstroDialogManagerCpp.generated.h"

class UAudioComponent;
class UButton;
class UImage;
class USoundBase;
class UTextBlock;
class UUserWidget;
class UVerticalBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAstroDialogSimpleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAstroDialogNodeEvent, int32, NodeId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAstroDialogChoiceEvent, int32, NodeId, int32, ChoiceIndex);

/**
 * Native C++ 版本的对话流程管理器。
 *
 * 该 Actor 负责创建 UMG、维护当前节点、驱动打字机计时器并处理分支选择。
 * UI 和音频与 Blueprint 版本共用，方便逐项对照两套实现。
 */
UCLASS(BlueprintType, Blueprintable)
class ASTRODIALOG_API AAstroDialogManagerCpp : public AActor
{
    GENERATED_BODY()

public:
    AAstroDialogManagerCpp();

    /** 对话 UI 创建成功、准备显示第一个节点时触发。 */
    UPROPERTY(BlueprintAssignable, Category = "Astro Dialog|Events")
    FAstroDialogSimpleEvent OnDialogStarted;

    /** 当前对话到达结束节点时触发。 */
    UPROPERTY(BlueprintAssignable, Category = "Astro Dialog|Events")
    FAstroDialogSimpleEvent OnDialogEnded;

    /** 每次切换到新节点后触发，参数是 Nodes 数组中的节点索引。 */
    UPROPERTY(BlueprintAssignable, Category = "Astro Dialog|Events")
    FAstroDialogNodeEvent OnNodeChanged;

    /** 玩家选择分支后触发，便于外部系统响应任务、奖励等逻辑。 */
    UPROPERTY(BlueprintAssignable, Category = "Astro Dialog|Events")
    FAstroDialogChoiceEvent OnChoiceSelected;

    /** 创建对话 UI，并从第 0 个节点开始。 */
    UFUNCTION(BlueprintCallable, Category = "Astro Dialog")
    void StartDialog();

    /** 切换到指定节点，并重新开始该节点的打字机效果。 */
    UFUNCTION(BlueprintCallable, Category = "Astro Dialog")
    void ShowNode(int32 NodeId);

    /** 第一次调用补全文字，第二次调用进入普通下一节点。 */
    UFUNCTION(BlueprintCallable, Category = "Astro Dialog")
    void Advance();

    /** 选择当前节点的一个分支，并跳转到该选项指定的目标节点。 */
    UFUNCTION(BlueprintCallable, Category = "Astro Dialog")
    void SelectChoice(int32 ChoiceIndex);

    /** 停止计时器并立即显示当前节点的完整文本。 */
    UFUNCTION(BlueprintCallable, Category = "Astro Dialog")
    void FinishTyping();

    /** 结束当前流程并将 UI 置为可重新开始状态。 */
    UFUNCTION(BlueprintCallable, Category = "Astro Dialog")
    void EndDialog();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Blueprint 版本与 C++ 版本共用的对话面板。 */
    UPROPERTY(EditDefaultsOnly, Category = "Astro Dialog|Assets")
    TSubclassOf<UUserWidget> DialogWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category = "Astro Dialog|Assets")
    TObjectPtr<USoundBase> BackgroundMusic;

    UPROPERTY(EditDefaultsOnly, Category = "Astro Dialog|Assets")
    TObjectPtr<USoundBase> ClickSound;

    UPROPERTY(EditDefaultsOnly, Category = "Astro Dialog|Assets")
    TObjectPtr<USoundBase> TypingSound;

    /** 每显示一个字符的间隔秒数。 */
    UPROPERTY(EditAnywhere, Category = "Astro Dialog|Typing", meta = (ClampMin = "0.01"))
    float TypingInterval = 0.035f;

private:
    // UButton 动态委托不能直接携带自定义索引，因此用三个薄封装转发到 SelectChoice。
    UFUNCTION()
    void HandleChoice0();

    UFUNCTION()
    void HandleChoice1();

    UFUNCTION()
    void HandleChoice2();

    void BuildDemoDialog();
    void BindWidgetEvents();
    void TypeNextCharacter();
    void RenderCurrentNode();
    void RenderChoices(const FAstroDialogNode& Node);
    void SetChoice(int32 ChoiceIndex, const FAstroDialogChoice* Choice);
    void PlayClickSound() const;

    UTextBlock* FindTextBlock(FName Name) const;
    UButton* FindButton(FName Name) const;
    UImage* FindImage(FName Name) const;
    UVerticalBox* FindChoicePanel() const;

    /** 运行时创建的共享 UMG 实例。 */
    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> DialogWidget;

    /** SpawnSound2D 返回的组件，用于在 Actor 销毁时主动停止背景音乐。 */
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> BackgroundMusicComponent;

    /** 示例对话图；数组索引就是节点 ID。实际项目可替换为 DataAsset、DataTable 或 JSON。 */
    UPROPERTY(Transient)
    TArray<FAstroDialogNode> Nodes;

    // 打字机状态：FullLine 保存完整文本，VisibleCharacterCount 表示当前已显示字符数。
    FTimerHandle TypingTimer;
    FString FullLine;
    int32 CurrentNodeId = INDEX_NONE;
    int32 VisibleCharacterCount = 0;
    bool bIsTyping = false;
};
