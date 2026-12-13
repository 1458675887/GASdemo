// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/SoftObjectPtr.h"
#include "WeaponDataAsset.generated.h"

class AActor;
class UAnimInstance;
class UGameplayAbility;
class UGameplayEffect;
class UMaterialInterface;
class UStaticMesh;

/**
 * Movement settings applied to the character while this weapon is equipped.
 * Same three dials as the Blueprint struct S_MovementProperties, so the two can be migrated one by one.
 */
USTRUCT(BlueprintType)
struct FWeaponMovementProperties
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	float MaxWalkSpeed = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	bool bOrientRotationToMovement = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	bool bUseControllerDesiredRotation = false;
};

/**
 * Configuration for a single weapon: identity/UI data, visuals and gameplay mechanics.
 *
 * Kept separate from the weapon Actor blueprint so that adding a weapon does not require
 * duplicating a blueprint (and its hit-scan logic). Shop, inventory and the weapons manager
 * all read the same asset.
 *
 * All heavy references are soft. Use the Load* helpers (BlueprintPure) to resolve them on demand,
 * so browsing a shop list does not pull every mesh and ability into memory.
 *
 * Anim layer note:
 *   Prefer AnimLayerClass (Linked Anim Layer). The owning character keeps its own AnimInstance
 *   (player ABP / AI ABP) and only the weapon layer pose is swapped, so several characters can
 *   share one weapon asset without overwriting each other's AnimClass.
 *   AnimClass is the legacy "replace the whole AnimInstance" path and is kept only for the
 *   current S_WeaponConfig flow; remove it once the migration is done.
 */
UCLASS(BlueprintType)
class DEMO_API UWeaponDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------ identity / UI
	/** Stable id used by saves, shop entries and drop tables. Keep it unique and do not rename it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FName ItemId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText Description;

	/** Icon used by the talent tree convention (material). Use LoadIcon() at runtime. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	TSoftObjectPtr<UMaterialInterface> Icon;

	// ------------------------------------------------------------------ presentation
	/**
	 * Weapon actor class used for this weapon (usually BP_Weapon_Base or a subclass).
	 * Components (mesh, trace points, spawn point, sockets) live in that blueprint; the
	 * data asset only says which one to use. Resolve with LoadWeaponActorClass().
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftClassPtr<AActor> WeaponActorClass;

	/**
	 * Optional mesh override. Leave empty to keep whatever mesh the weapon blueprint sets
	 * (data-first, blueprint-fallback). Use LoadWeaponMesh() at runtime.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UStaticMesh> WeaponMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	FName EquippedSocketName;

	/** Optional off-hand mesh socket (shield / second blade). Leave empty when unused. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	FName OffhandSocketName;

	/** Preferred: linked anim layer implementing the weapon pose. Resolve with LoadAnimLayerClass(). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftClassPtr<UAnimInstance> AnimLayerClass;

	/** Legacy: replaces the mesh AnimClass outright. Resolve with LoadAnimClass(). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftClassPtr<UAnimInstance> AnimClass;

	// ------------------------------------------------------------------ mechanics
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics")
	TArray<TSoftClassPtr<UGameplayAbility>> AbilitiesToGrant;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics")
	TArray<TSoftClassPtr<UGameplayEffect>> EffectsToApply;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics")
	FWeaponMovementProperties MovementProperties;

	/** Radius used by the weapon actor hit-scan. Mirrors BP_Weapon_Base::hitScanRadius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics")
	float HitScanRadius = 0.f;

	// ------------------------------------------------------------------ loaders
	/**
	 * Copies this asset's values into the weaponConfig struct of a weapon actor, so the
	 * existing Blueprint equip flow (WeaponsManagerComponent) keeps working unchanged.
	 * The weapon actor needs a WeaponData reference; empty fields are skipped so the
	 * blueprint defaults stay in place.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	static void ApplyWeaponDataToActor(AActor* WeaponActor);

	static const UWeaponDataAsset* FindForWeaponActor(const AActor* WeaponActor);
	static AActor* FindEquippedWeaponActor(const AActor* Character);
	static const UWeaponDataAsset* FindForEquippedWeapon(const AActor* Character);

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	TSubclassOf<AActor> LoadWeaponActorClass() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	UStaticMesh* LoadWeaponMesh() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	UMaterialInterface* LoadIcon() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	TSubclassOf<UAnimInstance> LoadAnimLayerClass() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	TSubclassOf<UAnimInstance> LoadAnimClass() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	TArray<TSubclassOf<UGameplayAbility>> LoadAbilitiesToGrant() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Load")
	TArray<TSubclassOf<UGameplayEffect>> LoadEffectsToApply() const;
};
