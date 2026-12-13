#pragma once

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/ScriptDelegates.h"
#include "StaffCameraComponent.generated.h"

class APlayerController;
class FMulticastDelegateProperty;
class FObjectPropertyBase;
class UAbilitySystemComponent;
class UGameplayAbility;
class USpringArmComponent;
class UUserWidget;
class UWidget;
class ULocalPlayer;

UENUM(BlueprintType)
enum class EStaffCameraState : uint8
{
	Normal,
	StaffAim,
	StaffChannel
};

UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class DEMO_API UStaffCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStaffCameraComponent();

	void CancelChannelForBladeEquip();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera|Normal", meta = (ClampMin = "0"))
	float normalArmLength = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera|Normal")
	float normalOffsetZ = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera|Aim", meta = (ClampMin = "0"))
	float aimArmLength = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera|Aim")
	float aimOffsetZ = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera|Channel", meta = (ClampMin = "0"))
	float channelArmLength = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera|Channel")
	float channelOffsetZ = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera", meta = (ClampMin = "0.01", Units = "s"))
	float transitionDuration = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Staff Camera")
	bool bAimOnlyWithStaff = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Staff Camera|Crosshair")
	TSubclassOf<UUserWidget> crosshairWidgetClass;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Staff Camera")
	EStaffCameraState cameraState = EStaffCameraState::Normal;

	UFUNCTION(BlueprintCallable, Category = "Staff Camera|Crosshair")
	void setPanelOpen(FName panelId, bool bOpen);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void onWeaponChanged();

	void RefreshEquippedWeapon(bool bForce = false);
	void OnAbilityActivated(UGameplayAbility* Ability);
	void OnAbilityEnded(UGameplayAbility* Ability);
	void OnDeadTagChanged(FGameplayTag Tag, int32 NewCount);
	bool IsChannelAbility(const UGameplayAbility* Ability) const;
	bool IsChannelAbilityActive() const;
	void CancelChannelAbility();
	void UpdateCamera(float DeltaTime, EStaffCameraState NewState);
	void AddDialogWidget(UWidget* Widget, ULocalPlayer* LocalPlayer);
	void RemoveDialogWidget(UWidget* Widget);
	bool IsPanelOpen(APlayerController& Player) const;
	void UpdateCrosshair(APlayerController* Player);

	TWeakObjectPtr<USpringArmComponent> CameraBoom;
	TWeakObjectPtr<UActorComponent> WeaponManager;
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	TWeakObjectPtr<AActor> EquippedWeapon;
	const FObjectPropertyBase* EquippedWeaponProperty = nullptr;
	const FMulticastDelegateProperty* WeaponChangedProperty = nullptr;
	FScriptDelegate WeaponChangedDelegate;
	FGameplayTag DeadTag;
	FDelegateHandle DeadTagHandle;
	TSet<FName> OpenPanels;
	TArray<TWeakObjectPtr<UUserWidget>> DialogWidgets;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> Crosshair;

	FVector2D TransitionFrom = FVector2D::ZeroVector;
	FVector2D TransitionTo = FVector2D::ZeroVector;
	float TransitionElapsed = 0.0f;
	bool bIsStaffEquipped = false;
	bool bChannelActive = false;
	bool bCancelChannel = false;
	bool bControlsCamera = false;
};
