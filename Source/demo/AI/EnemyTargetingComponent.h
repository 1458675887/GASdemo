#pragma once

#include "Components/ActorComponent.h"
#include "EnemyTargetingComponent.generated.h"

class AAIController;

UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class DEMO_API UEnemyTargetingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnemyTargetingComponent();

	UPROPERTY(EditAnywhere, Category = "Targeting", meta = (ClampMin = "0.05", Units = "s"))
	float selectionInterval = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Targeting", meta = (ClampMin = "0.0", Units = "s"))
	float loseSightGrace = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Targeting", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float switchDistanceRatio = 0.75f;

	UFUNCTION(BlueprintPure, Category = "Combat|Targeting", meta = (DefaultToSelf = "enemy"))
	static AActor* getSelectedAttackTarget(const AActor* enemy);

	static bool IsLivePlayer(AActor* Actor);
	void UpdateSelection(AAIController& Controller);
	void DrawAwareness(const TCHAR* StateName) const;
	AActor* GetCurrentTarget() const;
	bool HasSight() const { return bHasSight; }
	bool HasSeenPlayer() const { return bHasSeenPlayer; }
	void SetBudgetGranted(bool bGranted) { bChaseBudgetGranted = bGranted; }
	bool IsChaseBudgetGranted() const { return bChaseBudgetGranted; }
	bool HasArrivedAtLKP() const { return bArrivedAtLKP; }
	void SetArrivedAtLKP(bool bArrived) { bArrivedAtLKP = bArrived; }
	bool IsWithinSightGrace() const;
	FVector GetLastSeenLocation() const { return lastKnownLocation; }
	FVector GetHomeLocation() const { return homeLocation; }
	FVector GetLastSeenNavLocation() const { return LastSeenNavLocation; }
	FVector GetHomeNavLocation() const { return HomeNavLocation; }
	bool LockAttackTarget(AActor* Target);
	void UnlockAttackTarget();
	void ResetSelection();

protected:
	virtual void InitializeComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Awareness")
	FVector homeLocation = FVector::ZeroVector;

	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Awareness")
	FVector lastKnownLocation = FVector::ZeroVector;

	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Awareness")
	bool bHasSeenPlayer = false;

	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Awareness")
	bool bHasSight = false;

	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Awareness")
	bool bArrivedAtLKP = false;

	TWeakObjectPtr<AActor> CurrentTarget;
	TWeakObjectPtr<AActor> LockedTarget;
	FVector HomeNavLocation = FVector::ZeroVector;
	FVector LastSeenNavLocation = FVector::ZeroVector;
	double LastSeenTime = 0.0;
	double NextSelectionTime = 0.0;
	bool bCapturedHome = false;
	bool bAttackLocked = false;
	bool bChaseBudgetGranted = true;
};
