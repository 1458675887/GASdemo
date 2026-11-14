#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DemoNavigationLibrary.generated.h"

class AActor;
class UNavigationQueryFilter;

/**
 * 单地图寻路的蓝图工具集。
 *
 * 只做「同一张关卡里的导航网格寻路」：
 *   - 路径查询（到坐标 / 到某个 Actor，例如敌人）
 *   - 目标搜索（按 Tag / 按类找最近的目标）
 *   - 导航点投射、随机可达点
 *
 * 依赖关卡里存在 NavMeshBoundsVolume（或开了导航网格的寻路体积），
 * 没有的话所有查询都会返回失败，可用 IsNavigationReady 先判断。
 */
UCLASS()
class DEMO_API UDemoNavigationLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 当前世界是否已经生成了可用的导航数据。 */
	UFUNCTION(BlueprintPure, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static bool IsNavigationReady(UObject* WorldContextObject);

	/** 把任意坐标投射到最近的导航网格上。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static bool ProjectPointToNavigation(UObject* WorldContextObject, FVector Location, FVector QueryExtent, FVector& OutProjectedLocation);

	/** 查询 A 到 B 的路径点（含起点与终点）。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static bool GetPathToLocation(UObject* WorldContextObject, FVector StartLocation, FVector EndLocation, TArray<FVector>& OutPathPoints);

	/** 查询到某个 Actor（例如敌人）的路径点。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static bool GetPathToActor(UObject* WorldContextObject, FVector StartLocation, AActor* GoalActor, TArray<FVector>& OutPathPoints);

	/** 路径总长度，查询失败返回 -1。 */
	UFUNCTION(BlueprintPure, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static float GetPathLengthToLocation(UObject* WorldContextObject, FVector StartLocation, FVector EndLocation);

	/** 在原点附近找一个可达的导航点（游荡/巡逻用）。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static bool GetRandomReachablePoint(UObject* WorldContextObject, FVector Origin, float Radius, FVector& OutLocation);

	/** 找最近的、带指定 Tag 的 Actor（排除 IgnoreActor 和它自己）。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static AActor* FindNearestActorWithTag(UObject* WorldContextObject, FVector Origin, FName Tag, float MaxDistance, AActor* IgnoreActor);

	/** 找最近的、属于某个类的 Actor。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static AActor* FindNearestActorOfClass(UObject* WorldContextObject, FVector Origin, TSubclassOf<AActor> ActorClass, float MaxDistance, AActor* IgnoreActor);

	/** 找所有带指定 Tag 的 Actor。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static TArray<AActor*> FindActorsWithTag(UObject* WorldContextObject, FName Tag);

	/** 找最近目标并返回它的路径（一步到位：搜索 + 寻路）。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Navigation", meta = (WorldContext = "WorldContextObject"))
	static bool GetPathToNearestActorWithTag(UObject* WorldContextObject, FVector StartLocation, FName Tag, float SearchRadius, AActor* IgnoreActor, TArray<FVector>& OutPathPoints, AActor*& OutGoalActor);

private:
	static AActor* FindNearestActor(UObject* WorldContextObject, FVector Origin, const TArray<AActor*>& Candidates, float MaxDistance, AActor* IgnoreActor);
};
