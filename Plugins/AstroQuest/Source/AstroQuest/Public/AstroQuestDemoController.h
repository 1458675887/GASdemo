#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroQuestTypes.h"
#include "AstroQuestDemoController.generated.h"

class AAstroQuestManagerBase;
class UAstroQuestWidget;
class APlayerController;
class AAstroQuestScene;

/**
 * Demo 入口。验收时只改 Details → Astro Quest → Implementation，然后重新 Play。
 *
 * 画面是 3D 研究站示例：WASD 移动、E 交互和右侧任务栏。
 * Blueprint：生成 BP_QuestManager，图表自己写状态机。
 * Native C++：生成 AAstroQuestManagerCpp，cpp 自己写状态机。
 * UI 共用 UAstroQuestWidget。
 */
UCLASS(Blueprintable)
class ASTROQUEST_API AAstroQuestDemoController : public AActor
{
	GENERATED_BODY()

public:
	AAstroQuestDemoController();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

public:
	/** 验收只改这一项。运行中改无效，必须停 Play 再开。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Quest", meta = (DisplayName = "Implementation"))
	EAstroQuestImplementation Implementation = EAstroQuestImplementation::NativeCpp;

	/** 演示控制器是否在 BeginPlay 自动创建 UI。正式项目建议关闭，改由自己的入口调用。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Quest", meta = (DisplayName = "Auto Start Demo"))
	bool bAutoStartDemo = true;

	/** 空着会自动加载 /AstroQuest/Blueprint/BP_QuestManagerV2。不要填 C++ 管理器。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Quest")
	TSubclassOf<AAstroQuestManagerBase> BlueprintManagerClass;

	/** 空着就是 C++ 搭的那张 UAstroQuestWidget。两套实现共用，不要给蓝图另绑一张。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Quest")
	TSubclassOf<UAstroQuestWidget> QuestWidgetClass;

private:
	UPROPERTY() TObjectPtr<AAstroQuestScene> Scene;
	UPROPERTY()
	TObjectPtr<AAstroQuestManagerBase> ActiveManager;

	UPROPERTY()
	TObjectPtr<UAstroQuestWidget> QuestWidget;

	UPROPERTY()
	TObjectPtr<APlayerController> CachedPlayerController;
	bool bPreviousShowMouseCursor = false;
	bool bPreviousIgnoreMoveInput = false;
	bool bPreviousIgnoreLookInput = false;
};
