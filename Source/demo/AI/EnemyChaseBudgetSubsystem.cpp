#include "EnemyChaseBudgetSubsystem.h"

#include "DrawDebugHelpers.h"
#include "EnemyTargetingComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	TAutoConsoleVariable<int32> CVarEnemyChaseBudgetDebug(TEXT("demo.EnemyChaseBudget.Debug"), 0,
		TEXT("Draw the enemy chase budget grants."));
	TAutoConsoleVariable<int32> CVarEnemyChaseBudgetMax(TEXT("demo.EnemyChaseBudget.MaxActive"), -1,
		TEXT("Override the enemy chase budget. Negative uses the subsystem setting."));
	TAutoConsoleVariable<int32> CVarEnemyChaseBudgetEnable(TEXT("demo.EnemyChaseBudget.Enable"), 1,
		TEXT("Enable the enemy chase budget."));

	int32 GetBudgetLimit(int32 DefaultLimit)
	{
		const int32 Override = CVarEnemyChaseBudgetMax.GetValueOnGameThread();
		return Override >= 0 ? Override : FMath::Max(1, DefaultLimit);
	}

	struct FCandidate
	{
		UEnemyTargetingComponent* Component;
		double Distance;
		bool bGranted = false;
	};
}

bool UEnemyChaseBudgetSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void UEnemyChaseBudgetSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const FName MapName(*UGameplayStatics::GetCurrentLevelName(&InWorld, true));
	bUnlimited = unlimitedMaps.Contains(MapName);
	if (bUnlimited)
	{
		UpdateUnlimitedGrants();
	}
}

TStatId UEnemyChaseBudgetSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEnemyChaseBudgetSubsystem, STATGROUP_Tickables);
}

UEnemyChaseBudgetSubsystem* UEnemyChaseBudgetSubsystem::get(const UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UEnemyChaseBudgetSubsystem>() : nullptr;
}

bool UEnemyChaseBudgetSubsystem::isBudgetGranted(const AActor* Enemy) const
{
	const UEnemyTargetingComponent* Component = IsValid(Enemy) ? Enemy->FindComponentByClass<UEnemyTargetingComponent>() : nullptr;
	return !Component || Component->IsChaseBudgetGranted();
}

void UEnemyChaseBudgetSubsystem::RegisterComponent(UEnemyTargetingComponent* Component)
{
	if (IsValid(Component) && IsValid(Component->GetOwner()) && Component->GetOwner()->HasAuthority())
	{
		Components.AddUnique(Component);
		const bool bEnabled = CVarEnemyChaseBudgetEnable.GetValueOnGameThread() != 0;
		Component->SetBudgetGranted(bUnlimited || !bEnabled || Components.Num() <= GetBudgetLimit(maxActiveChasers));
		if (bUnlimited)
		{
			ActiveChaserCount = Components.Num();
		}
	}
}

void UEnemyChaseBudgetSubsystem::UnregisterComponent(UEnemyTargetingComponent* Component)
{
	Components.Remove(Component);
	if (bUnlimited)
	{
		ActiveChaserCount = Components.Num();
	}
	else if (GrantedAt.Remove(Component) > 0)
	{
		--ActiveChaserCount;
	}
}

void UEnemyChaseBudgetSubsystem::Tick(float DeltaTime)
{
	Elapsed += DeltaTime;
	const float Interval = FMath::Max(0.05f, updateInterval);
	if (Elapsed >= Interval)
	{
		Elapsed = FMath::Fmod(Elapsed, Interval);
		if (bUnlimited)
		{
			UpdateUnlimitedGrants();
		}
		else
		{
			Evaluate();
		}
	}
}

void UEnemyChaseBudgetSubsystem::UpdateUnlimitedGrants()
{
	Components.RemoveAll([](const auto& Entry) { return !Entry.IsValid(); });
	ActiveChaserCount = Components.Num();
	for (const auto& Entry : Components)
	{
		UEnemyTargetingComponent* Component = Entry.Get();
		Component->SetBudgetGranted(true);
#if ENABLE_DRAW_DEBUG
		if (CVarEnemyChaseBudgetDebug.GetValueOnGameThread() != 0 && IsValid(Component->GetOwner()))
		{
			DrawDebugSphere(GetWorld(), Component->GetOwner()->GetActorLocation(), 55.0f, 10,
				FColor::Green, false, updateInterval);
		}
#endif
	}
}

void UEnemyChaseBudgetSubsystem::Evaluate()
{
	Components.RemoveAll([](const auto& Entry) { return !Entry.IsValid(); });
	const bool bEnabled = CVarEnemyChaseBudgetEnable.GetValueOnGameThread() != 0;
	const int32 Limit = GetBudgetLimit(maxActiveChasers);
	const bool bCanAdmitAll = Components.Num() <= Limit;
	const double Now = GetWorld()->GetTimeSeconds();
	TArray<FCandidate> Candidates;
	Candidates.Reserve(Components.Num());
	for (const auto& Entry : Components)
	{
		UEnemyTargetingComponent* Component = Entry.Get();
		const AActor* Owner = Component->GetOwner();
		Component->SetBudgetGranted(!bEnabled || bCanAdmitAll);
		if (IsValid(Owner) && Component->HasSeenPlayer())
		{
			Candidates.Add({Component, FVector::Dist(Owner->GetActorLocation(), Component->GetLastSeenLocation())});
		}
	}

	if (bEnabled && Candidates.Num() > Limit)
	{
		Candidates.StableSort([](const FCandidate& A, const FCandidate& B) { return A.Distance < B.Distance; });
		int32 Granted = 0;
		for (FCandidate& Candidate : Candidates)
		{
			if (Granted < Limit && GrantedAt.Contains(Candidate.Component))
			{
				Candidate.bGranted = true;
				++Granted;
			}
		}
		for (FCandidate& Candidate : Candidates)
		{
			if (Granted == Limit)
			{
				break;
			}
			if (!Candidate.bGranted)
			{
				Candidate.bGranted = true;
				++Granted;
			}
		}

		// An outside incumbent can keep its seat without increasing the cap.
		int32 Outside = Candidates.Num() - 1;
		for (int32 Index = 0; Index < Limit; ++Index)
		{
			FCandidate& Challenger = Candidates[Index];
			if (Challenger.bGranted)
			{
				continue;
			}
			for (; Outside >= Limit; --Outside)
			{
				FCandidate& Incumbent = Candidates[Outside];
				const double* Since = GrantedAt.Find(Incumbent.Component);
				if (Incumbent.bGranted && Since && Now - *Since >= grantHoldTime &&
					Incumbent.Distance - Challenger.Distance >= revokeDistancePadding)
				{
					Incumbent.bGranted = false;
					Challenger.bGranted = true;
					--Outside;
					break;
				}
			}
		}
	}
	else
	{
		for (FCandidate& Candidate : Candidates)
		{
			Candidate.bGranted = true;
		}
	}

	TMap<TWeakObjectPtr<UEnemyTargetingComponent>, double> NewGrants;
	for (const FCandidate& Candidate : Candidates)
	{
		Candidate.Component->SetBudgetGranted(Candidate.bGranted);
		if (Candidate.bGranted)
		{
			const double* Since = bEnabled ? GrantedAt.Find(Candidate.Component) : nullptr;
			NewGrants.Add(Candidate.Component, Since ? *Since : Now);
		}
#if ENABLE_DRAW_DEBUG
		if (CVarEnemyChaseBudgetDebug.GetValueOnGameThread() != 0)
		{
			DrawDebugSphere(GetWorld(), Candidate.Component->GetOwner()->GetActorLocation(), 55.0f, 10,
				Candidate.bGranted ? FColor::Green : FColor(130, 130, 130), false, updateInterval);
		}
#endif
	}
	ActiveChaserCount = NewGrants.Num();
	GrantedAt = bEnabled ? MoveTemp(NewGrants) : decltype(GrantedAt)();
}
