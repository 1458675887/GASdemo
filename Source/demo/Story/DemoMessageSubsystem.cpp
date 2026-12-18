#include "DemoMessageSubsystem.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UDemoMessageSubsystem::publish(FGameplayTag event, APawn* player, AActor* target, FName targetId)
{
	if (event.IsValid() && IsValid(player) && player->GetController() == GetGameInstance()->GetFirstLocalPlayerController() &&
		player->IsPlayerControlled() && player->HasAuthority())
		messages.Broadcast(event, player, target, targetId);
}

void UDemoMessageSubsystem::reportKill(AActor* victim, const FGameplayEffectContextHandle& context)
{
	if (!victim || !victim->HasAuthority())
		return;
	static const FSoftClassPath enemyPath(TEXT("/Game/GameplayAbilitySystem/Character/BP_Enemy_Base.BP_Enemy_Base_C"));
	const UClass* enemy = enemyPath.ResolveClass();
	if (!enemy || !victim->IsA(enemy))
		return;
	auto* source = context.GetOriginalInstigatorAbilitySystemComponent();
	AActor* actor = source ? source->GetAvatarActor() : context.GetOriginalInstigator();
	APawn* player = Cast<APawn>(actor);
	if (!player && actor)
		player = actor->GetInstigator();
	if (!player && context.GetEffectCauser())
		player = context.GetEffectCauser()->GetInstigator();
	if (player && player != victim && victim->GetGameInstance())
		victim->GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>()->publish(
			FGameplayTag::RequestGameplayTag(TEXT("Event.Combat.EnemyKilled")), player, victim, TEXT("enemy"));
}
