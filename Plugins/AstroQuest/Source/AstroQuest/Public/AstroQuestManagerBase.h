#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroQuestTypes.h"
#include "AstroQuestManagerBase.generated.h"

/**
 * 任务管理器抽象基类。
 *
 * Blueprint 子类（BP_QuestManagerV2）和 Native C++ 子类（AAstroQuestManagerCpp）
 * 实现同一套 BlueprintNativeEvent。UI 只依赖这套接口，所以两套实现共用一张 UMG。
 *
 * 下面的静态 Helper 只处理数组和状态判断，让蓝图图表专注「接取 / 上报 / 领奖」流程。
 */
UCLASS(Abstract, Blueprintable)
class ASTROQUEST_API AAstroQuestManagerBase : public AActor
{
	GENERATED_BODY()

public:
	AAstroQuestManagerBase();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Quest")
	void InitializeDemo();
	virtual void InitializeDemo_Implementation();

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Quest")
	int32 GetGold() const;
	virtual int32 GetGold_Implementation() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Quest")
	int32 GetExp() const;
	virtual int32 GetExp_Implementation() const;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Quest")
	TArray<FAstroQuestDisplay> GetVisibleQuests(EAstroQuestCategory Filter) const;
	virtual TArray<FAstroQuestDisplay> GetVisibleQuests_Implementation(EAstroQuestCategory Filter) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Astro Quest")
	bool FindQuest(FName QuestId, FAstroQuestDisplay& OutDisplay) const;
	virtual bool FindQuest_Implementation(FName QuestId, FAstroQuestDisplay& OutDisplay) const;

	/** 状态必须是 Available。成功后变成 InProgress。 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Quest")
	bool AcceptQuest(FName QuestId, FText& Feedback);
	virtual bool AcceptQuest_Implementation(FName QuestId, FText& Feedback);

	/** 状态必须是 Completed。发金币/经验后变成 Claimed，并解锁后置任务。 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Quest")
	bool ClaimReward(FName QuestId, FText& Feedback);
	virtual bool ClaimReward_Implementation(FName QuestId, FText& Feedback);

	/**
	 * 游戏世界对接点：拾取、对话、走进触发器时调用。
	 * 只会推进 InProgress 任务里 Type + TargetId 匹配、且尚未满额的目标。
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Quest")
	void ReportEvent(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback);
	virtual void ReportEvent_Implementation(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Astro Quest")
	void ResetAllQuests();
	virtual void ResetAllQuests_Implementation();

	/** Query 读取共享数据；Execute 通过标准 NativeEvent 分派到独立的蓝图或 C++ 逻辑。 */
	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Integration")
	void EnsureDemoData();
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Integration")
	int32 QueryGold() const;
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Integration")
	TArray<FAstroQuestDisplay> QueryVisibleQuests(EAstroQuestCategory Filter) const;
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Integration")
	bool QueryFindQuest(FName QuestId, FAstroQuestDisplay& OutDisplay) const;
	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Integration")
	bool ExecuteAccept(FName QuestId, FText& Feedback);
	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Integration")
	bool ExecuteClaim(FName QuestId, FText& Feedback);
	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Integration")
	void ExecuteReport(EAstroObjectiveType EventType, FName TargetId, int32 Count, FText& Feedback);
	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Integration")
	void ExecuteReset();

	/** 示例定义：两步主线与一项独立支线。蓝图和 C++ 共用静态配置。 */
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Demo Data")
	static TArray<FAstroQuestDefinition> GetDefaultQuests();

	/** 按 QuestId 查静态定义。图表里不要手写 ForEach。 */
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static bool FindQuestDefinition(const TArray<FAstroQuestDefinition>& InQuests, FName QuestId, FAstroQuestDefinition& OutQuest);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static bool AreAllObjectivesComplete(const FAstroQuestDefinition& Quest, const FAstroQuestRuntime& Runtime);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeStatusText(EAstroQuestStatus Status);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeProgressText(const FAstroQuestDefinition& Quest, const FAstroQuestRuntime& Runtime);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FAstroQuestRuntime MakeInitialRuntime(const FAstroQuestDefinition& Quest);

	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Blueprint Helpers")
	static void UnlockDependentQuests(UPARAM(ref) TArray<FAstroQuestRuntime>& InRuntimes, const TArray<FAstroQuestDefinition>& InQuests, FName CompletedQuestId);

	/** 图表用：开局按任务表生成运行时进度，有前置的先 Locked。 */
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static TArray<FAstroQuestRuntime> BuildInitialRuntimes(const TArray<FAstroQuestDefinition>& InQuests);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static bool FindRuntimeIndex(const TArray<FAstroQuestRuntime>& InRuntimes, FName QuestId, int32& OutIndex);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FAstroQuestRuntime GetRuntimeAt(const TArray<FAstroQuestRuntime>& InRuntimes, int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Blueprint Helpers")
	static void SetRuntimeAt(UPARAM(ref) TArray<FAstroQuestRuntime>& InRuntimes, int32 Index, FAstroQuestRuntime Runtime);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static EAstroQuestStatus GetRuntimeStatus(const FAstroQuestRuntime& Runtime);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static bool IsRuntimeStatus(const FAstroQuestRuntime& Runtime, EAstroQuestStatus Status);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FAstroQuestRuntime SetRuntimeStatus(FAstroQuestRuntime Runtime, EAstroQuestStatus Status);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FAstroQuestDisplay MakeQuestDisplay(const FAstroQuestDefinition& Quest, const FAstroQuestRuntime& Runtime);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText GetQuestName(const FAstroQuestDefinition& Quest);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static int32 GetRewardGold(const FAstroQuestDefinition& Quest);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static int32 GetRewardExp(const FAstroQuestDefinition& Quest);

	/** 图表里做金币/经验加法。不要去调 KismetMathLibrary，生成脚本会空指针。 */
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static int32 AddInt32(int32 A, int32 B);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static bool IsPositiveInt(int32 Value);

	/** 只做列表过滤和拼字。接取/领奖不要走这个。 */
	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static TArray<FAstroQuestDisplay> BuildVisibleDisplays(const TArray<FAstroQuestDefinition>& InQuests, const TArray<FAstroQuestRuntime>& InRuntimes, EAstroQuestCategory Filter);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static bool FindQuestDisplay(const TArray<FAstroQuestDefinition>& InQuests, const TArray<FAstroQuestRuntime>& InRuntimes, FName QuestId, FAstroQuestDisplay& OutDisplay);

	/**
	 * 图表里的上报用：推进进行中任务里匹配的目标。
	 * cpp 的 ReportEvent 自己写循环，不调用这个，保证两套逻辑独立。
	 */
	UFUNCTION(BlueprintCallable, Category = "Astro Quest|Blueprint Helpers")
	static void AdvanceMatchingObjectives(UPARAM(ref) TArray<FAstroQuestRuntime>& InRuntimes, const TArray<FAstroQuestDefinition>& InQuests, EAstroObjectiveType EventType, FName TargetId, int32 Count, int32& OutUpdated, int32& OutCompletedNow);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeAcceptOkText(FText QuestName);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeAcceptFailText(FText QuestName);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeClaimOkText(int32 Gold, int32 Exp);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeClaimFailText(FText QuestName);

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeMissingQuestText();

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeNoProgressText();

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeEventCompleteText();

	UFUNCTION(BlueprintPure, Category = "Astro Quest|Blueprint Helpers")
	static FText MakeEventProgressText();

	/** 两种实现写入同一套数据结构，UI 与具体实现解耦。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Astro Quest|Runtime")
	int32 InitialGold = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Astro Quest|Runtime")
	int32 Gold = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Astro Quest|Runtime")
	int32 Exp = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Astro Quest|Runtime")
	TArray<FAstroQuestDefinition> Quests;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Astro Quest|Runtime")
	TArray<FAstroQuestRuntime> Runtimes;

};
