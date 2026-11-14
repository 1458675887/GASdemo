#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "DemoNavAIController.generated.h"

class AActor;

/**
 * 单地图追击用的 AI 控制器。
 *
 * 蓝图侧最省事的用法：
 *   1. 角色蓝图的 AIControllerClass 指到 DemoNavAIController
 *   2. AutoPossessAI 设为「PlacedInWorldOrSpawned」
 * 这样就够了：bAutoChasePlayer 默认开启，敌人会自动追着玩家走（走导航网格寻路）。
 * 不想自动追的实例，把 bAutoChasePlayer 取消勾选即可。
 *
 * 也可以手动调：
 *   ChaseActor(目标Actor) / ChaseNearestActorWithTag("Enemy") / StopChasing()
 *
 * 目标移动时会按 RepathInterval 重新寻路，避免一直沿着老路径走。
 */
UCLASS(Blueprintable)
class DEMO_API ADemoNavAIController : public AAIController
{
	GENERATED_BODY()

public:
	ADemoNavAIController();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** 开始追击指定目标。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Nav")
	void ChaseActor(AActor* Target, float InAcceptanceRadius = -1.f);

	/** 找最近的、带指定 Tag 的目标并追击。返回是否找到了目标。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Nav")
	bool ChaseNearestActorWithTag(FName Tag, float SearchRadius = 4000.f);

	/** 追击玩家 Pawn。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Nav")
	bool ChasePlayer();

	/** 停止追击并中止当前的移动请求。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Nav")
	void StopChasing();

	UFUNCTION(BlueprintPure, Category = "Demo Nav")
	AActor* GetChaseTarget() const { return ChaseTarget.Get(); }

	UFUNCTION(BlueprintPure, Category = "Demo Nav")
	bool IsChasing() const;

	/** 附身时自动追玩家（默认开启；不需要时在实例上取消勾选）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Nav")
	bool bAutoChasePlayer = true;

	/** 追击时的转身速度（度/秒）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Nav", meta = (ClampMin = "0"))
	float TurnRateDegPerSec = 500.f;

	/** 到达目标的判定半径。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Nav", meta = (ClampMin = "0"))
	float AcceptanceRadius = 120.f;

	/** 重新寻路的间隔（秒）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Nav", meta = (ClampMin = "0.05"))
	float RepathInterval = 0.5f;

	/** 目标移动超过这个距离才值得重新寻路。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Nav", meta = (ClampMin = "0"))
	float RepathMoveThreshold = 100.f;

	/** 允许走不完整路径（目标在导航网格外时也能尽量靠近）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Nav")
	bool bAllowPartialPath = true;

private:
	void UpdateFacing(float DeltaSeconds);
	void IssueMoveRequest();
	void HandleRepath();
	void StartRepathTimer();
	void ResetChaseState();

	TWeakObjectPtr<AActor> ChaseTarget;
	FVector LastRequestedTargetLocation = FVector::ZeroVector;
	bool bHasRequestedMove = false;
	FTimerHandle RepathTimerHandle;
	FTimerHandle AutoChaseRetryHandle;
	float CurrentAcceptanceRadius = 0.f;
};
