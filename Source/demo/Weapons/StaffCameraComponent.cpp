#include "StaffCameraComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Abilities/GameplayAbility.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/UnrealType.h"
#include "WeaponDataAsset.h"
#include "../Quest/QuestSubsystem.h"
#include "../UI/DemoCrosshairWidget.h"
#include "../UI/DemoInventoryBridge.h"
#include "../UI/DemoMapWidget.h"

namespace
{
	const FName StaffItemId(TEXT("Weapon.Magic.Staff"));
	const TCHAR* DialogWidgetClassPath = TEXT("/AstroDialog/UI/WBP_DialogPanel.WBP_DialogPanel_C");
}

UStaffCameraComponent::UStaffCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	crosshairWidgetClass = UDemoCrosshairWidget::StaticClass();
}

void UStaffCameraComponent::BeginPlay()
{
	Super::BeginPlay();

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		SetComponentTickEnabled(false);
		return;
	}

	for (UActorComponent* Component : Pawn->GetComponents())
	{
		if (Component->GetFName() == TEXT("CameraBoom"))
		{
			CameraBoom = Cast<USpringArmComponent>(Component);
		}
		else if (Component->GetFName() == TEXT("WeaponsManagerComponent"))
		{
			WeaponManager = Component;
		}
	}
	if (!CameraBoom.IsValid() || !WeaponManager.IsValid())
	{
		SetComponentTickEnabled(false);
		return;
	}

	CameraBoom->AddTickPrerequisiteComponent(this);
	const UClass* ManagerClass = WeaponManager->GetClass();
	EquippedWeaponProperty = FindFProperty<FObjectPropertyBase>(ManagerClass, TEXT("EquippedWeapon"));
	WeaponChangedProperty = FindFProperty<FMulticastDelegateProperty>(ManagerClass, TEXT("OnWeaponChanged"));
	const FName Callback = GET_FUNCTION_NAME_CHECKED(UStaffCameraComponent, onWeaponChanged);
	if (WeaponChangedProperty && WeaponChangedProperty->SignatureFunction &&
		WeaponChangedProperty->SignatureFunction->IsSignatureCompatibleWith(FindFunctionChecked(Callback)))
	{
		WeaponChangedDelegate.BindUFunction(this, Callback);
		WeaponChangedProperty->AddDelegate(WeaponChangedDelegate, WeaponManager.Get(),
			WeaponChangedProperty->ContainerPtrToValuePtr<void>(WeaponManager.Get()));
	}
	RefreshEquippedWeapon();

	if (const IAbilitySystemInterface* AbilityOwner = Cast<IAbilitySystemInterface>(Pawn))
	{
		AbilitySystem = AbilityOwner->GetAbilitySystemComponent();
	}
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
	{
		ASC->AbilityActivatedCallbacks.AddUObject(this, &ThisClass::OnAbilityActivated);
		ASC->AbilityEndedCallbacks.AddUObject(this, &ThisClass::OnAbilityEnded);
		bChannelActive = IsChannelAbilityActive();
		DeadTag = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
		DeadTagHandle = ASC->RegisterGameplayTagEvent(DeadTag).AddUObject(this, &ThisClass::OnDeadTagChanged);
		bCancelChannel = ASC->HasMatchingGameplayTag(DeadTag);
	}

	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		Viewport->OnWidgetAdded.AddUObject(this, &ThisClass::AddDialogWidget);
		Viewport->OnWidgetRemoved.AddUObject(this, &ThisClass::RemoveDialogWidget);
		TArray<UUserWidget*> ExistingWidgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, ExistingWidgets, UUserWidget::StaticClass(), true);
		for (UUserWidget* Widget : ExistingWidgets)
		{
			AddDialogWidget(Widget, Widget->GetOwningLocalPlayer());
		}
	}
}

void UStaffCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (WeaponManager.IsValid() && WeaponChangedDelegate.IsBound())
	{
		WeaponChangedProperty->RemoveDelegate(WeaponChangedDelegate, WeaponManager.Get(),
			WeaponChangedProperty->ContainerPtrToValuePtr<void>(WeaponManager.Get()));
	}
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
	{
		ASC->AbilityActivatedCallbacks.RemoveAll(this);
		ASC->AbilityEndedCallbacks.RemoveAll(this);
		ASC->UnregisterGameplayTagEvent(DeadTagHandle, DeadTag);
	}
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		Viewport->OnWidgetAdded.RemoveAll(this);
		Viewport->OnWidgetRemoved.RemoveAll(this);
	}
	UpdateCrosshair(nullptr);
	if (USpringArmComponent* Boom = CameraBoom.Get())
	{
		Boom->RemoveTickPrerequisiteComponent(this);
		if (bControlsCamera)
		{
			Boom->TargetArmLength = normalArmLength;
			Boom->SocketOffset.Z = normalOffsetZ;
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UStaffCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	RefreshEquippedWeapon();
	if (bCancelChannel)
	{
		bCancelChannel = false;
		if (bChannelActive)
		{
			CancelChannelAbility();
		}
	}

	const APawn* Pawn = CastChecked<APawn>(GetOwner());
	APlayerController* Player = Cast<APlayerController>(Pawn->GetController());
	if (!Player || !Player->IsLocalController())
	{
		UpdateCrosshair(nullptr);
		if (bControlsCamera && CameraBoom.IsValid())
		{
			UpdateCamera(DeltaTime, EStaffCameraState::Normal);
		}
		return;
	}

	if (CameraBoom.IsValid())
	{
		EStaffCameraState DesiredState = EStaffCameraState::Normal;
		if (bIsStaffEquipped && bChannelActive)
		{
			DesiredState = EStaffCameraState::StaffChannel;
		}
		else if (bIsStaffEquipped || !bAimOnlyWithStaff)
		{
			DesiredState = EStaffCameraState::StaffAim;
		}
		UpdateCamera(DeltaTime, DesiredState);
		UpdateCrosshair(Player);
	}
}

void UStaffCameraComponent::onWeaponChanged()
{
	RefreshEquippedWeapon(true);
}

void UStaffCameraComponent::RefreshEquippedWeapon(bool bForce)
{
	AActor* CurrentWeapon = nullptr;
	if (EquippedWeaponProperty && WeaponManager.IsValid())
	{
		CurrentWeapon = Cast<AActor>(EquippedWeaponProperty->GetObjectPropertyValue_InContainer(WeaponManager.Get()));
	}
	if (!IsValid(CurrentWeapon))
	{
		CurrentWeapon = nullptr;
	}
	if (!bForce && !EquippedWeapon.IsStale() && EquippedWeapon.Get() == CurrentWeapon)
	{
		return;
	}

	EquippedWeapon = CurrentWeapon;
	const UWeaponDataAsset* Data = UWeaponDataAsset::FindForWeaponActor(CurrentWeapon);
	const bool bNewStaff = Data && Data->ItemId == StaffItemId;
	bCancelChannel |= bIsStaffEquipped && !bNewStaff;
	bIsStaffEquipped = bNewStaff;
}

bool UStaffCameraComponent::IsChannelAbility(const UGameplayAbility* Ability) const
{
	static const FGameplayTag AoeAttackTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.AOEAttack"));
	return Ability && Ability->GetAssetTags().HasTag(AoeAttackTag);
}

bool UStaffCameraComponent::IsChannelAbilityActive() const
{
	const UAbilitySystemComponent* ASC = AbilitySystem.Get();
	return ASC && ASC->GetActivatableAbilities().ContainsByPredicate([this](const FGameplayAbilitySpec& Spec)
	{
		return Spec.IsActive() && IsChannelAbility(Spec.Ability);
	});
}

void UStaffCameraComponent::OnAbilityActivated(UGameplayAbility* Ability)
{
	if (IsChannelAbility(Ability))
	{
		bChannelActive = true;
		bCancelChannel |= AbilitySystem->HasMatchingGameplayTag(DeadTag);
	}
}

void UStaffCameraComponent::OnAbilityEnded(UGameplayAbility* Ability)
{
	if (IsChannelAbility(Ability))
	{
		bChannelActive = IsChannelAbilityActive();
	}
}

void UStaffCameraComponent::OnDeadTagChanged(FGameplayTag, int32 NewCount)
{
	bCancelChannel |= NewCount > 0;
}

void UStaffCameraComponent::CancelChannelForBladeEquip()
{
	if (bChannelActive && AbilitySystem.IsValid() && !AbilitySystem->HasMatchingGameplayTag(DeadTag))
	{
		CancelChannelAbility();
	}
}

void UStaffCameraComponent::CancelChannelAbility()
{
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
	{
		TArray<FGameplayAbilitySpecHandle> Handles;
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive() && IsChannelAbility(Spec.Ability))
			{
				Handles.Add(Spec.Handle);
			}
		}
		for (const FGameplayAbilitySpecHandle Handle : Handles)
		{
			ASC->CancelAbilityHandle(Handle);
		}
	}
}

void UStaffCameraComponent::UpdateCamera(float DeltaTime, EStaffCameraState NewState)
{
	USpringArmComponent* Boom = CameraBoom.Get();
	FVector2D Target(normalArmLength, normalOffsetZ);
	if (NewState == EStaffCameraState::StaffAim)
	{
		Target = FVector2D(aimArmLength, aimOffsetZ);
	}
	else if (NewState == EStaffCameraState::StaffChannel)
	{
		Target = FVector2D(channelArmLength, channelOffsetZ);
	}

	if (!bControlsCamera || Target != TransitionTo)
	{
		TransitionFrom = FVector2D(Boom->TargetArmLength, Boom->SocketOffset.Z);
		TransitionTo = Target;
		TransitionElapsed = 0.0f;
	}
	cameraState = NewState;
	bControlsCamera = true;

	const float Duration = FMath::Max(transitionDuration, 0.01f);
	TransitionElapsed = FMath::Min(TransitionElapsed + DeltaTime, Duration);
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, TransitionElapsed / Duration);
	const FVector2D Current = FMath::Lerp(TransitionFrom, TransitionTo, Alpha);
	Boom->TargetArmLength = Current.X;
	Boom->SocketOffset.Z = Current.Y;
}

void UStaffCameraComponent::setPanelOpen(FName panelId, bool bOpen)
{
	if (bOpen)
	{
		OpenPanels.Add(panelId);
	}
	else
	{
		OpenPanels.Remove(panelId);
	}
}

void UStaffCameraComponent::AddDialogWidget(UWidget* Widget, ULocalPlayer*)
{
	UUserWidget* UserWidget = Cast<UUserWidget>(Widget);
	if (UserWidget && UserWidget->GetWorld() == GetWorld() && UserWidget->GetClass()->GetPathName() == DialogWidgetClassPath)
	{
		DialogWidgets.AddUnique(UserWidget);
	}
}

void UStaffCameraComponent::RemoveDialogWidget(UWidget* Widget)
{
	DialogWidgets.RemoveAll([Widget](const TWeakObjectPtr<UUserWidget>& Candidate)
	{
		return !Candidate.IsValid() || Candidate.Get() == Widget;
	});
}

bool UStaffCameraComponent::IsPanelOpen(APlayerController& Player) const
{
	if (Player.bShowMouseCursor || !OpenPanels.IsEmpty() || UDemoInventoryLibrary::IsInventoryOpen(&Player))
	{
		return true;
	}
	if (const UGameInstance* GameInstance = Player.GetGameInstance())
	{
		const UQuestSubsystem* Quests = GameInstance->GetSubsystem<UQuestSubsystem>();
		const UDemoMapSubsystem* Map = GameInstance->GetSubsystem<UDemoMapSubsystem>();
		if ((Quests && Quests->IsQuestUIVisible()) || (Map && Map->IsMapPanelOpen()))
		{
			return true;
		}
	}
	return DialogWidgets.ContainsByPredicate([&Player](const TWeakObjectPtr<UUserWidget>& Entry)
	{
		const UUserWidget* Widget = Entry.Get();
		return Widget && Widget->IsVisible() && (!Widget->GetOwningPlayer() || Widget->GetOwningPlayer() == &Player);
	});
}

void UStaffCameraComponent::UpdateCrosshair(APlayerController* Player)
{
	if (Crosshair && (!Player || Crosshair->GetOwningPlayer() != Player))
	{
		Crosshair->RemoveFromParent();
		Crosshair = nullptr;
	}
	if (!Player)
	{
		return;
	}

	const bool bDead = AbilitySystem.IsValid() && AbilitySystem->HasMatchingGameplayTag(DeadTag);
	const bool bShow = cameraState == EStaffCameraState::StaffAim && !bDead && !IsPanelOpen(*Player);
	if (bShow && !Crosshair && crosshairWidgetClass)
	{
		Crosshair = CreateWidget<UUserWidget>(Player, crosshairWidgetClass);
		if (Crosshair && !Crosshair->AddToPlayerScreen(10))
		{
			Crosshair = nullptr;
		}
	}
	if (Crosshair)
	{
		Crosshair->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}
