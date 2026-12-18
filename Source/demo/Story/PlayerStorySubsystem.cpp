#include "PlayerStorySubsystem.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

UPlayerStorySubsystem* UPlayerStorySubsystem::from(APlayerController* controller)
{
	return controller ? ULocalPlayer::GetSubsystem<UPlayerStorySubsystem>(controller->GetLocalPlayer()) : nullptr;
}

bool UPlayerStorySubsystem::matches(const FGameplayTagContainer& required, const FGameplayTagContainer& blocked) const
{
	return flags.HasAllExact(required) && !flags.HasAnyExact(blocked);
}

void UPlayerStorySubsystem::setStoryFlag(FGameplayTag flag, bool enabled)
{
	if (!flag.IsValid() || flags.HasTagExact(flag) == enabled)
		return;
	if (enabled)
		flags.AddTag(flag);
	else
		flags.RemoveTag(flag);
	flagsChanged.Broadcast();
}

void UPlayerStorySubsystem::changeFlags(const FGameplayTagContainer& add, const FGameplayTagContainer& remove)
{
	if (add.IsEmpty() && remove.IsEmpty())
		return;
	const auto before = flags;
	flags.RemoveTags(remove);
	flags.AppendTags(add);
	if (before != flags)
		flagsChanged.Broadcast();
}
