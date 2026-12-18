#include "DemoLevelFlowSubsystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

bool UDemoLevelFlowSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDemoLevelFlowSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const FName MapName(*UGameplayStatics::GetCurrentLevelName(&InWorld));
	bBlockEnemyFriendlyFire = noEnemyFriendlyFireMaps.Contains(MapName);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	bInvincibleLevel = MapName != startMapName && invincibleMaps.Contains(MapName);
	bWipeFlowEnabled = !startMapName.IsNone() && MapName != startMapName && wipeFlowMaps.Contains(MapName);
	if (bWipeFlowEnabled)
	{
		DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
	}
	InvincibleTag = FGameplayTag::RequestGameplayTag(TEXT("State.Invincible"));
	FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &ThisClass::OnPlayerLogin);
	FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this, &ThisClass::OnPlayerLogout);
	for (auto It = InWorld.GetPlayerControllerIterator(); It; ++It)
	{
		TrackPlayer(It->Get());
	}
}

void UDemoLevelFlowSubsystem::Deinitialize()
{
	FGameModeEvents::OnGameModePostLoginEvent().RemoveAll(this);
	FGameModeEvents::OnGameModeLogoutEvent().RemoveAll(this);
	GetWorld()->GetTimerManager().ClearTimer(ReturnTimer);

	for (auto& Entry : Players)
	{
		if (APlayerController* Player = Entry.Key.Get())
		{
			Player->GetOnNewPawnNotifier().Remove(Entry.Value.PawnChangedHandle);
		}
		// The ASC is destroyed during travel. Removing the loose tag also covers pawn replacement.
		ClearPlayerAbilityBinding(Entry.Value);
	}
	Players.Reset();

	Super::Deinitialize();
}

void UDemoLevelFlowSubsystem::OnPlayerLogin(AGameModeBase* GameMode, APlayerController* Player)
{
	if (GameMode->GetWorld() == GetWorld())
	{
		TrackPlayer(Player);
	}
}

void UDemoLevelFlowSubsystem::OnPlayerLogout(AGameModeBase* GameMode, AController* Controller)
{
	if (GameMode->GetWorld() != GetWorld())
	{
		return;
	}

	APlayerController* Player = Cast<APlayerController>(Controller);
	FPlayerBinding Binding;
	if (Player && Players.RemoveAndCopyValue(Player, Binding))
	{
		Player->GetOnNewPawnNotifier().Remove(Binding.PawnChangedHandle);
		ClearPlayerAbilityBinding(Binding);
		UpdateReturnTimer();
	}
}

void UDemoLevelFlowSubsystem::TrackPlayer(APlayerController* Player)
{
	if (!IsValid(Player) || Players.Contains(Player))
	{
		return;
	}

	FPlayerBinding& Binding = Players.Add(Player);
	Binding.PawnChangedHandle = Player->GetOnNewPawnNotifier().AddUObject(
		this, &ThisClass::OnPawnChanged, TWeakObjectPtr<APlayerController>(Player));
	OnPawnChanged(Player->GetPawn(), Player);
}

void UDemoLevelFlowSubsystem::OnPawnChanged(APawn* Pawn, TWeakObjectPtr<APlayerController> Player)
{
	FPlayerBinding* Binding = Players.Find(Player);
	if (!Binding)
	{
		return;
	}

	ClearPlayerAbilityBinding(*Binding);
	if (UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn))
	{
		Binding->AbilitySystem = AbilitySystem;
		if (InvincibleTag.IsValid() && AbilitySystem->IsOwnerActorAuthoritative())
		{
			if (bInvincibleLevel)
			{
				AbilitySystem->AddLooseGameplayTag(InvincibleTag, 1, EGameplayTagReplicationState::TagOnly);
			}
			else
			{
				AbilitySystem->RemoveLooseGameplayTag(InvincibleTag, 1, EGameplayTagReplicationState::TagOnly);
			}
		}
		if (bWipeFlowEnabled)
		{
			Binding->DeadTagHandle = AbilitySystem->RegisterGameplayTagEvent(DeadTag, EGameplayTagEventType::NewOrRemoved)
				.AddUObject(this, &ThisClass::OnDeadTagChanged);
		}
	}
	UpdateReturnTimer();
}

void UDemoLevelFlowSubsystem::ClearPlayerAbilityBinding(FPlayerBinding& Binding)
{
	if (UAbilitySystemComponent* AbilitySystem = Binding.AbilitySystem.Get())
	{
		if (Binding.DeadTagHandle.IsValid())
		{
			AbilitySystem->UnregisterGameplayTagEvent(Binding.DeadTagHandle, DeadTag, EGameplayTagEventType::NewOrRemoved);
		}
		if (bInvincibleLevel && InvincibleTag.IsValid() && AbilitySystem->IsOwnerActorAuthoritative())
		{
			AbilitySystem->RemoveLooseGameplayTag(InvincibleTag, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	Binding.AbilitySystem.Reset();
	Binding.DeadTagHandle.Reset();
}

void UDemoLevelFlowSubsystem::OnDeadTagChanged(const FGameplayTag Tag, int32 Count)
{
	UpdateReturnTimer();
}

bool UDemoLevelFlowSubsystem::IsPartyWiped() const
{
	bool bHasPlayerPawn = false;
	for (const auto& Entry : Players)
	{
		const APlayerController* Player = Entry.Key.Get();
		if (!Player || !IsValid(Player->GetPawn()))
		{
			continue;
		}

		bHasPlayerPawn = true;
		const UAbilitySystemComponent* AbilitySystem = Entry.Value.AbilitySystem.Get();
		if (!AbilitySystem || !AbilitySystem->HasMatchingGameplayTag(DeadTag))
		{
			return false;
		}
	}
	return bHasPlayerPawn;
}

void UDemoLevelFlowSubsystem::UpdateReturnTimer()
{
	if (!bWipeFlowEnabled)
	{
		return;
	}
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (!IsPartyWiped())
	{
		Timers.ClearTimer(ReturnTimer);
	}
	else if (!Timers.TimerExists(ReturnTimer))
	{
		if (respawnDelay > 0.0f)
		{
			Timers.SetTimer(ReturnTimer, this, &ThisClass::ReturnToStartIfWiped, respawnDelay, false);
		}
		else
		{
			ReturnTimer = Timers.SetTimerForNextTick(this, &ThisClass::ReturnToStartIfWiped);
		}
	}
}

void UDemoLevelFlowSubsystem::ReturnToStartIfWiped()
{
	if (IsPartyWiped())
	{
		UGameplayStatics::OpenLevel(GetWorld(), startMapName);
	}
}
