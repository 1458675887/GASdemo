#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DemoMessageSubsystem.generated.h"

UCLASS()
class DEMO_API UDemoMessageSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	DECLARE_MULTICAST_DELEGATE_FourParams(FMessage, FGameplayTag, APawn*, AActor*, FName);
	FMessage messages;

	void publish(FGameplayTag event, APawn* player, AActor* target, FName targetId);
	static void reportKill(AActor* victim, const struct FGameplayEffectContextHandle& context);
};
