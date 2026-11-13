#pragma once

#include "CoreMinimal.h"
#include "AstroDialogTypes.generated.h"

UENUM(BlueprintType)
enum class EAstroDialogImplementation : uint8
{
    /** 使用 BP_DialogManager 中可视化实现的完整流程。 */
    Blueprint UMETA(DisplayName = "Blueprint"),

    /** 使用 AAstroDialogManagerCpp 中的原生 C++ 实现。 */
    NativeCpp UMETA(DisplayName = "Native C++")
};

/**
 * 一个对话选项。
 * Text 负责显示给玩家，TargetNodeId 指向选择后要跳转的节点索引。
 */
USTRUCT(BlueprintType)
struct ASTRODIALOG_API FAstroDialogChoice
{
    GENERATED_BODY()

    /** 选项按钮上显示的文本。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog")
    FText Text;

    /** 选择该选项后跳转到的节点索引；INDEX_NONE 表示结束对话。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog")
    int32 TargetNodeId = INDEX_NONE;
};

/**
 * 一条完整的对话节点。
 * 普通节点通过 NextNodeId 串联；分支节点通过 Choices 决定后续节点。
 */
USTRUCT(BlueprintType)
struct ASTRODIALOG_API FAstroDialogNode
{
    GENERATED_BODY()

    /** 当前说话者名称。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog")
    FText Speaker;

    /** 当前节点的对话正文。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog", meta = (MultiLine = true))
    FText Content;

    /** true 高亮左侧头像，false 高亮右侧头像。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog")
    bool bSpeakerOnLeft = true;

    /** 无选项时自动推进到的节点索引；INDEX_NONE 表示当前分支结束。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog")
    int32 NextNodeId = INDEX_NONE;

    /** 当前节点可选的分支；非空时必须先选择，Advance 不会直接推进。 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialog")
    TArray<FAstroDialogChoice> Choices;
};
