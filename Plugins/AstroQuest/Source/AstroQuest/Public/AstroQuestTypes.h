#pragma once

#include "CoreMinimal.h"
#include "AstroQuestTypes.generated.h"

/**
 * 任务系统用哪一套实现。
 * Demo 控制器 Details 里切换后直接 Play，不用改代码。
 */
UENUM(BlueprintType)
enum class EAstroQuestImplementation : uint8
{
	Blueprint UMETA(DisplayName = "Blueprint"),
	NativeCpp UMETA(DisplayName = "Native C++")
};

/** 主线 / 支线，只影响列表筛选和显示，不影响状态机。 */
UENUM(BlueprintType)
enum class EAstroQuestCategory : uint8
{
	Main UMETA(DisplayName = "主线"),
	Side UMETA(DisplayName = "支线")
};

/**
 * 单个任务的生命周期。
 * Locked → Available → InProgress → Completed → Claimed
 * 前置任务领奖后，依赖它的任务才会从 Locked 变成 Available。
 */
UENUM(BlueprintType)
enum class EAstroQuestStatus : uint8
{
	Locked UMETA(DisplayName = "未解锁"),
	Available UMETA(DisplayName = "可接取"),
	InProgress UMETA(DisplayName = "进行中"),
	Completed UMETA(DisplayName = "已完成"),
	Claimed UMETA(DisplayName = "已领取")
};

/**
 * 目标类型。游戏里拾取、对话、走进触发器时，把对应类型和 TargetId 上报给任务管理器。
 */
UENUM(BlueprintType)
enum class EAstroObjectiveType : uint8
{
	Collect UMETA(DisplayName = "收集"),
	Kill UMETA(DisplayName = "消灭"),
	Talk UMETA(DisplayName = "对话"),
	Reach UMETA(DisplayName = "到达")
};

/** 一条任务目标。TargetId 必须和上报事件时的 Id 完全一致。 */
USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	EAstroObjectiveType Type = EAstroObjectiveType::Talk;

	/** Collect=物品Id，Talk=NPC Id，Reach=地点Id，Kill=敌人Id。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName TargetId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest", meta = (ClampMin = "1"))
	int32 TargetCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText Description;
};

/** 物品奖励。Demo 只发金币/经验，数组留给正式项目进背包。 */
USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestRewardItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText ItemName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest", meta = (ClampMin = "1"))
	int32 Quantity = 1;
};

USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestReward
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Gold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Exp = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FAstroQuestRewardItem> Items;
};

/** 静态任务定义。Demo 内置一份，实际项目可换成 JSON / DataTable。 */
USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FText QuestName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	EAstroQuestCategory Category = EAstroQuestCategory::Main;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FAstroQuestObjective> Objectives;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FAstroQuestReward Rewards;

	/** 空表示无前置，开局即可接。非空时前置任务必须已领取。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName PrerequisiteQuestId;

	/** 发布这个任务的 NPC，用来判断该和谁对话、按钮显示哪条线。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName GiverNpcId;
};

/** 运行时进度。Progress 下标对应 Definition.Objectives。 */
USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestRuntime
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	FName QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	EAstroQuestStatus Status = EAstroQuestStatus::Available;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<int32> Progress;
};

/** 列表和详情共用的展示结构，避免 UI 自己去拼状态字。 */
USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestDisplay
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FAstroQuestDefinition Definition;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FAstroQuestRuntime Runtime;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText StatusText;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FText ProgressText;
};

/**
 * 一套任务运行时数据，存在 Base 的 Gold / Exp / Quests / Runtimes 上。
 * cpp 和蓝图都改这份数据，UI 只读它。验收时只换 Implementation，玩法必须一致。
 */
USTRUCT(BlueprintType)
struct ASTROQUEST_API FAstroQuestState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Gold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	int32 Exp = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FAstroQuestDefinition> Quests;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest")
	TArray<FAstroQuestRuntime> Runtimes;
};
