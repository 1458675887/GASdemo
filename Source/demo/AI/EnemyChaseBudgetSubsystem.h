#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "EnemyChaseBudgetSubsystem.generated.h"

class UEnemyTargetingComponent;

UCLASS(Config=Game)
class DEMO_API UEnemyChaseBudgetSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void RegisterComponent(UEnemyTargetingComponent* Component);
	void UnregisterComponent(UEnemyTargetingComponent* Component);

	UFUNCTION(BlueprintPure, Category="Enemy Chase Budget", meta=(WorldContext="WorldContextObject"))
	static UEnemyChaseBudgetSubsystem* get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category="Enemy Chase Budget")
	bool isBudgetGranted(const AActor* Enemy) const;

	UFUNCTION(BlueprintPure, Category="Enemy Chase Budget")
	int32 getActiveChaserCount() const { return ActiveChaserCount; }

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Enemy Chase Budget", meta=(ClampMin="1", UIMax="64"))
	int32 maxActiveChasers = 14;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Enemy Chase Budget", meta=(ClampMin="0.05", Units="s"))
	float updateInterval = 0.25f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Enemy Chase Budget", meta=(ClampMin="0", Units="s"))
	float grantHoldTime = 2.0f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Enemy Chase Budget", meta=(ClampMin="0", Units="cm"))
	float revokeDistancePadding = 300.0f;

	UPROPERTY(Config, EditAnywhere, Category="Enemy Chase Budget")
	TArray<FName> unlimitedMaps = { TEXT("L_Level4") };

private:
	void Evaluate();
	void UpdateUnlimitedGrants();

	TArray<TWeakObjectPtr<UEnemyTargetingComponent>> Components;
	TMap<TWeakObjectPtr<UEnemyTargetingComponent>, double> GrantedAt;
	float Elapsed = 0.0f;
	int32 ActiveChaserCount = 0;
	bool bUnlimited = false;
};
