#include "DemoNavigationLibrary.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace DemoNavigation
{
	static UNavigationSystemV1* GetNavSystem(UObject* WorldContextObject)
	{
		if (!WorldContextObject)
		{
			return nullptr;
		}
		return UNavigationSystemV1::GetCurrent(WorldContextObject->GetWorld());
	}
}

bool UDemoNavigationLibrary::IsNavigationReady(UObject* WorldContextObject)
{
	UNavigationSystemV1* NavSys = DemoNavigation::GetNavSystem(WorldContextObject);
	if (!NavSys)
	{
		return false;
	}

	// 只读地看一眼有没有已经生成好的导航数据，不会顺手创建一份空的。
	return NavSys->GetDefaultNavDataInstance() != nullptr;
}

bool UDemoNavigationLibrary::ProjectPointToNavigation(UObject* WorldContextObject, FVector Location, FVector QueryExtent, FVector& OutProjectedLocation)
{
	UNavigationSystemV1* NavSys = DemoNavigation::GetNavSystem(WorldContextObject);
	if (!NavSys)
	{
		return false;
	}

	FNavLocation Projected;
	// 传 0 的话会收缩成一个点，几乎一定投射失败，所以兜底用「无限大范围」。
	const FVector Extent = QueryExtent.IsNearlyZero() ? FVector(INVALID_NAVEXTENT) : QueryExtent;
	if (!NavSys->ProjectPointToNavigation(Location, Projected, Extent))
	{
		return false;
	}

	OutProjectedLocation = Projected.Location;
	return true;
}

bool UDemoNavigationLibrary::GetPathToLocation(UObject* WorldContextObject, FVector StartLocation, FVector EndLocation, TArray<FVector>& OutPathPoints)
{
	OutPathPoints.Reset();

	UNavigationSystemV1* NavSys = DemoNavigation::GetNavSystem(WorldContextObject);
	if (!NavSys)
	{
		return false;
	}

	UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(
		WorldContextObject, StartLocation, EndLocation, nullptr);
	if (!Path || Path->PathPoints.Num() < 2)
	{
		return false;
	}

	OutPathPoints = Path->PathPoints;
	return true;
}

bool UDemoNavigationLibrary::GetPathToActor(UObject* WorldContextObject, FVector StartLocation, AActor* GoalActor, TArray<FVector>& OutPathPoints)
{
	OutPathPoints.Reset();

	if (!GoalActor)
	{
		return false;
	}

	UNavigationSystemV1* NavSys = DemoNavigation::GetNavSystem(WorldContextObject);
	if (!NavSys)
	{
		return false;
	}

	UNavigationPath* Path = NavSys->FindPathToActorSynchronously(
		WorldContextObject, StartLocation, GoalActor);
	if (!Path || Path->PathPoints.Num() < 2)
	{
		return false;
	}

	OutPathPoints = Path->PathPoints;
	return true;
}

float UDemoNavigationLibrary::GetPathLengthToLocation(UObject* WorldContextObject, FVector StartLocation, FVector EndLocation)
{
	UNavigationSystemV1* NavSys = DemoNavigation::GetNavSystem(WorldContextObject);
	if (!NavSys)
	{
		return -1.f;
	}

	UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(
		WorldContextObject, StartLocation, EndLocation, nullptr);
	if (!Path || Path->PathPoints.Num() < 2)
	{
		return -1.f;
	}

	return static_cast<float>(Path->GetPathLength());
}

bool UDemoNavigationLibrary::GetRandomReachablePoint(UObject* WorldContextObject, FVector Origin, float Radius, FVector& OutLocation)
{
	UNavigationSystemV1* NavSys = DemoNavigation::GetNavSystem(WorldContextObject);
	if (!NavSys)
	{
		return false;
	}

	FNavLocation Result;
	if (!NavSys->GetRandomReachablePointInRadius(Origin, Radius, Result))
	{
		return false;
	}

	OutLocation = Result.Location;
	return true;
}

AActor* UDemoNavigationLibrary::FindNearestActor(UObject* WorldContextObject, FVector Origin, const TArray<AActor*>& Candidates, float MaxDistance, AActor* IgnoreActor)
{
	AActor* Best = nullptr;
	float BestDistSq = MaxDistance > 0.f ? FMath::Square(MaxDistance) : TNumericLimits<float>::Max();

	for (AActor* Candidate : Candidates)
	{
		if (!IsValid(Candidate) || Candidate == IgnoreActor)
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}

	return Best;
}

AActor* UDemoNavigationLibrary::FindNearestActorWithTag(UObject* WorldContextObject, FVector Origin, FName Tag, float MaxDistance, AActor* IgnoreActor)
{
	if (!WorldContextObject || Tag.IsNone())
	{
		return nullptr;
	}

	TArray<AActor*> Candidates;
	UGameplayStatics::GetAllActorsWithTag(WorldContextObject, Tag, Candidates);
	return FindNearestActor(WorldContextObject, Origin, Candidates, MaxDistance, IgnoreActor);
}

AActor* UDemoNavigationLibrary::FindNearestActorOfClass(UObject* WorldContextObject, FVector Origin, TSubclassOf<AActor> ActorClass, float MaxDistance, AActor* IgnoreActor)
{
	if (!WorldContextObject || !ActorClass)
	{
		return nullptr;
	}

	TArray<AActor*> Candidates;
	UGameplayStatics::GetAllActorsOfClass(WorldContextObject, ActorClass, Candidates);
	return FindNearestActor(WorldContextObject, Origin, Candidates, MaxDistance, IgnoreActor);
}

TArray<AActor*> UDemoNavigationLibrary::FindActorsWithTag(UObject* WorldContextObject, FName Tag)
{
	TArray<AActor*> Result;
	if (WorldContextObject && !Tag.IsNone())
	{
		UGameplayStatics::GetAllActorsWithTag(WorldContextObject, Tag, Result);
	}
	return Result;
}

bool UDemoNavigationLibrary::GetPathToNearestActorWithTag(UObject* WorldContextObject, FVector StartLocation, FName Tag, float SearchRadius, AActor* IgnoreActor, TArray<FVector>& OutPathPoints, AActor*& OutGoalActor)
{
	OutPathPoints.Reset();
	OutGoalActor = FindNearestActorWithTag(WorldContextObject, StartLocation, Tag, SearchRadius, IgnoreActor);
	if (!OutGoalActor)
	{
		return false;
	}

	return GetPathToActor(WorldContextObject, StartLocation, OutGoalActor, OutPathPoints);
}
