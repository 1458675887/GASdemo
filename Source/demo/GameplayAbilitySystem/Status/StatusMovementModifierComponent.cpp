#include "StatusMovementModifierComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UStatusMovementModifierComponent::UStatusMovementModifierComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UStatusMovementModifierComponent::BeginPlay()
{
	Super::BeginPlay();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->GetCharacterMovement())
	{
		return;
	}

	Movement = Character->GetCharacterMovement();
	Movement->AddTickPrerequisiteComponent(this);
	BoundFreezeTag = freezeTag.IsValid() ? freezeTag : FGameplayTag::RequestGameplayTag(TEXT("Status.Frozen"));
	if (BoundFreezeTag.IsValid() && !BindAbilitySystem())
	{
		bRetryAbilitySystem = true;
		SetComponentTickEnabled(true);
	}
}

void UStatusMovementModifierComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get(); ASC && FreezeTagHandle.IsValid())
	{
		ASC->UnregisterGameplayTagEvent(FreezeTagHandle, BoundFreezeTag, EGameplayTagEventType::NewOrRemoved);
	}
	ApplyFreeze(false);
	if (UCharacterMovementComponent* Move = Movement.Get())
	{
		Move->RemoveTickPrerequisiteComponent(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UStatusMovementModifierComponent::TickComponent(
	float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bRetryAbilitySystem)
	{
		bRetryAbilitySystem = false;
		if (!BindAbilitySystem())
		{
			UE_LOG(LogTemp, Warning, TEXT("%s could not bind the freeze modifier: no ability system after BeginPlay."), *GetPathNameSafe(GetOwner()));
		}
		SetComponentTickEnabled(bFrozen);
	}
	if (bFrozen)
	{
		RefreshFrozenSpeed();
	}
}

bool UStatusMovementModifierComponent::BindAbilitySystem()
{
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC)
	{
		return false;
	}

	AbilitySystem = ASC;
	FreezeTagHandle = ASC->RegisterGameplayTagEvent(BoundFreezeTag, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ThisClass::OnFreezeTagChanged);
	ApplyFreeze(ASC->GetGameplayTagCount(BoundFreezeTag) > 0);
	return true;
}

void UStatusMovementModifierComponent::OnFreezeTagChanged(FGameplayTag, int32 Count)
{
	ApplyFreeze(Count > 0);
}

void UStatusMovementModifierComponent::ApplyFreeze(bool bShouldFreeze)
{
	UCharacterMovementComponent* Move = Movement.Get();
	if (!Move || bFrozen == bShouldFreeze)
	{
		return;
	}

	bFrozen = bShouldFreeze;
	SetComponentTickEnabled(bFrozen);
	if (bFrozen)
	{
		BaseWalkSpeed = Move->MaxWalkSpeed;
		BaseCrouchSpeed = Move->MaxWalkSpeedCrouched;
		bScalingCrouch = bAffectCrouchSpeed;
		RefreshFrozenSpeed();
		return;
	}

	Move->MaxWalkSpeed = BaseWalkSpeed;
	if (bScalingCrouch)
	{
		Move->MaxWalkSpeedCrouched = BaseCrouchSpeed;
	}
}

void UStatusMovementModifierComponent::RefreshFrozenSpeed()
{
	UCharacterMovementComponent* Move = Movement.Get();
	if (!Move)
	{
		return;
	}

	const float Multiplier = FMath::Clamp(freezeSpeedMultiplier, 0.05f, 1.0f);
	const float FrozenWalkSpeed = BaseWalkSpeed * Multiplier;
	if (!FMath::IsNearlyEqual(Move->MaxWalkSpeed, FrozenWalkSpeed))
	{
		Move->MaxWalkSpeed = FrozenWalkSpeed;
	}
	const float FrozenCrouchSpeed = BaseCrouchSpeed * Multiplier;
	if (bScalingCrouch && !FMath::IsNearlyEqual(Move->MaxWalkSpeedCrouched, FrozenCrouchSpeed))
	{
		Move->MaxWalkSpeedCrouched = FrozenCrouchSpeed;
	}
}
