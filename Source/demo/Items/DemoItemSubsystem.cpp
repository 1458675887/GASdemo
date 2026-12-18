#include "DemoItemSubsystem.h"
#include "DemoItemDefinition.h"
#include "DemoItemRegistry.h"
#include "DemoItemPickup.h"
#include "DemoUseItemAbility.h"
#include "../Story/DemoMessageSubsystem.h"
#include "../UI/DemoInventoryBridge.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "AbilitySystemGlobals.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

void UDemoItemSubsystem::Initialize(FSubsystemCollectionBase& collection)
{
	Super::Initialize(collection);
	collection.InitializeDependency<UDemoMessageSubsystem>();
	registry = LoadObject<UDemoItemRegistry>(nullptr, TEXT("/Game/GameplayAbilitySystem/Data/Items/DA_ItemRegistry.DA_ItemRegistry"));
	if (!registry)
	{
		UE_LOG(LogTemp, Error, TEXT("DA_ItemRegistry is missing"));
		return;
	}
	for (UDemoItemDefinition* item : registry->definitions)
		if (item)
			items.Add(item->itemId, item);
	GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>()->messages.AddUObject(this, &ThisClass::onMessage);
}

void UDemoItemSubsystem::Deinitialize()
{
	if (auto* bus = GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>())
		bus->messages.RemoveAll(this);
	Super::Deinitialize();
}

UDemoItemDefinition* UDemoItemSubsystem::findItem(FName id) const
{
	return items.FindRef(id);
}

bool UDemoItemSubsystem::useItem(APawn* player, FName id, FText& feedback)
{
	feedback = NSLOCTEXT("Items","Unavailable","当前无法使用该物品");
	auto* item = findItem(id);
	if (!item || !item->canUse() || !IsValid(player) || !player->HasAuthority() ||
		player->GetController() != GetGameInstance()->GetFirstLocalPlayerController())
		return false;
	auto* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(player);
	const auto* stats = asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
	if (!stats || stats->GetHealth() <= 0)
		return false;
	if (stats->GetHealth() >= stats->GetMaxHealth())
	{
		feedback = NSLOCTEXT("Items","Full","生命值已满");
		return false;
	}
	auto* inventory = GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>();
	const int32 before = inventory->itemCount(id);
	if (before <= 0)
		return false;
	const float health = stats->GetHealth();
	FGameplayAbilitySpec spec(UDemoUseItemAbility::StaticClass(), 1, INDEX_NONE, item);
	asc->GiveAbilityAndActivateOnce(spec);
	if (inventory->itemCount(id) != before - 1)
		return false;
	feedback = FText::Format(NSLOCTEXT("Items","Healed","生命值 +{0}"), FText::AsNumber(stats->GetHealth() - health));
	return true;
}

void UDemoItemSubsystem::onMessage(FGameplayTag event, APawn* player, AActor* target, FName id)
{
	if (event != FGameplayTag::RequestGameplayTag(TEXT("Event.Combat.EnemyKilled")) || !target || !registry->enemyDrop)
		return;
	FVector origin = target->GetActorLocation();
	FHitResult hit;
	FCollisionQueryParams query;
	query.AddIgnoredActor(target);
	query.AddIgnoredActor(player);
	if (target->GetWorld()->LineTraceSingleByChannel(hit, origin, origin - FVector(0,0,500), ECC_WorldStatic, query))
		origin = hit.ImpactPoint + FVector(0,0,42);
	auto* drop = target->GetWorld()->SpawnActorDeferred<ADemoItemPickup>(ADemoItemPickup::StaticClass(),
		FTransform(origin), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (drop)
	{
		drop->item = registry->enemyDrop;
		drop->FinishSpawning(FTransform(origin));
	}
}
