#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DemoItemSubsystem.generated.h"

UCLASS()
class DEMO_API UDemoItemSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category="Items")
	class UDemoItemDefinition* findItem(FName id) const;

	UFUNCTION(BlueprintCallable, Category="Items", BlueprintAuthorityOnly)
	bool useItem(APawn* player, FName id, FText& feedback);

	const class UDemoItemRegistry* getRegistry() const { return registry; }

private:
	UPROPERTY()
	TObjectPtr<class UDemoItemRegistry> registry;
	UPROPERTY()
	TMap<FName,TObjectPtr<class UDemoItemDefinition>> items;
	void onMessage(FGameplayTag event, APawn* player, AActor* target, FName id);
};
