// Fill out your copyright notice in the Description page of Project Settings.

#include "WeaponDataAsset.h"

#include "Abilities/GameplayAbility.h"
#include "Animation/AnimInstance.h"
#include "Components/ActorComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInterface.h"
#include "UObject/FieldIterator.h"
#include "UObject/UnrealType.h"

TSubclassOf<AActor> UWeaponDataAsset::LoadWeaponActorClass() const
{
	return TSubclassOf<AActor>(WeaponActorClass.LoadSynchronous());
}

UStaticMesh* UWeaponDataAsset::LoadWeaponMesh() const
{
	return WeaponMesh.LoadSynchronous();
}

UMaterialInterface* UWeaponDataAsset::LoadIcon() const
{
	return Icon.LoadSynchronous();
}

TSubclassOf<UAnimInstance> UWeaponDataAsset::LoadAnimLayerClass() const
{
	return TSubclassOf<UAnimInstance>(AnimLayerClass.LoadSynchronous());
}

TSubclassOf<UAnimInstance> UWeaponDataAsset::LoadAnimClass() const
{
	return TSubclassOf<UAnimInstance>(AnimClass.LoadSynchronous());
}

TArray<TSubclassOf<UGameplayAbility>> UWeaponDataAsset::LoadAbilitiesToGrant() const
{
	TArray<TSubclassOf<UGameplayAbility>> Loaded;
	Loaded.Reserve(AbilitiesToGrant.Num());
	for (const TSoftClassPtr<UGameplayAbility>& Entry : AbilitiesToGrant)
	{
		if (UClass* AbilityClass = Entry.LoadSynchronous())
		{
			Loaded.Add(AbilityClass);
		}
	}
	return Loaded;
}

TArray<TSubclassOf<UGameplayEffect>> UWeaponDataAsset::LoadEffectsToApply() const
{
	TArray<TSubclassOf<UGameplayEffect>> Loaded;
	Loaded.Reserve(EffectsToApply.Num());
	for (const TSoftClassPtr<UGameplayEffect>& Entry : EffectsToApply)
	{
		if (UClass* EffectClass = Entry.LoadSynchronous())
		{
			Loaded.Add(EffectClass);
		}
	}
	return Loaded;
}

namespace
{
	/**
	 * UStruct::FindPropertyByName only searches the struct's own property link, so a Blueprint
	 * child class never finds variables declared in its parent. Walk the hierarchy ourselves.
	 */
	FProperty* FindPropertyInHierarchy(const UStruct* Struct, FName PropertyName)
	{
		for (const UStruct* Current = Struct; Current; Current = Current->GetSuperStruct())
		{
			if (FProperty* Property = Current->FindPropertyByName(PropertyName))
			{
				return Property;
			}
		}
		return nullptr;
	}

	/**
	 * Blueprint struct members are stored with a generated suffix, for example
	 * "EquippedSocketName_7_F65F037A42E6A094D94C64B9E3006252", so an exact name lookup misses.
	 * Try the exact name first, then fall back to a case-insensitive prefix match.
	 */
	FProperty* FindMember(const UStruct* Struct, const FString& MemberName)
	{
		if (!Struct)
		{
			return nullptr;
		}

		if (FProperty* Exact = FindPropertyInHierarchy(Struct, FName(*MemberName)))
		{
			return Exact;
		}

		const FString Prefix = MemberName + TEXT("_");
		for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::IncludeSuper); It; ++It)
		{
			const FString FieldName = It->GetName();
			if (FieldName.Equals(MemberName, ESearchCase::IgnoreCase) ||
				FieldName.StartsWith(Prefix, ESearchCase::IgnoreCase))
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Sets a numeric property that may be authored as either float or double. */
	void SetNumericProperty(FProperty* Property, void* Address, double Value)
	{
		if (const FDoubleProperty* AsDouble = CastField<FDoubleProperty>(Property))
		{
			AsDouble->SetPropertyValue(Address, Value);
		}
		else if (const FFloatProperty* AsFloat = CastField<FFloatProperty>(Property))
		{
			AsFloat->SetPropertyValue(Address, static_cast<float>(Value));
		}
	}

	/** Reads the weapon actor's own WeaponData reference (hard or soft property). */
	const UWeaponDataAsset* FindWeaponData(const AActor* WeaponActor)
	{
		FProperty* DataProperty = FindMember(WeaponActor->GetClass(), TEXT("weaponData"));
		if (!DataProperty)
		{
			return nullptr;
		}

		if (const FSoftObjectProperty* SoftProperty = CastField<FSoftObjectProperty>(DataProperty))
		{
			return Cast<UWeaponDataAsset>(SoftProperty->LoadObjectPropertyValue(SoftProperty->ContainerPtrToValuePtr<void>(WeaponActor)));
		}
		if (const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(DataProperty))
		{
			return Cast<UWeaponDataAsset>(ObjectProperty->GetObjectPropertyValue(ObjectProperty->ContainerPtrToValuePtr<void>(WeaponActor)));
		}
		return nullptr;
	}
}

const UWeaponDataAsset* UWeaponDataAsset::FindForWeaponActor(const AActor* WeaponActor)
{
	return IsValid(WeaponActor) ? FindWeaponData(WeaponActor) : nullptr;
}

AActor* UWeaponDataAsset::FindEquippedWeaponActor(const AActor* Character)
{
	if (!IsValid(Character))
	{
		return nullptr;
	}

	for (const UActorComponent* Component : Character->GetComponents())
	{
		if (Component->GetFName() == TEXT("WeaponsManagerComponent"))
		{
			const FObjectPropertyBase* WeaponProperty = CastField<FObjectPropertyBase>(
				FindPropertyInHierarchy(Component->GetClass(), TEXT("EquippedWeapon")));
			return WeaponProperty ? Cast<AActor>(WeaponProperty->GetObjectPropertyValue_InContainer(Component)) : nullptr;
		}
	}
	return nullptr;
}

const UWeaponDataAsset* UWeaponDataAsset::FindForEquippedWeapon(const AActor* Character)
{
	return FindForWeaponActor(FindEquippedWeaponActor(Character));
}

void UWeaponDataAsset::ApplyWeaponDataToActor(AActor* WeaponActor)
{
	const UWeaponDataAsset* Data = FindForWeaponActor(WeaponActor);
	if (!Data)
	{
		return;
	}

	FStructProperty* ConfigProperty = CastField<FStructProperty>(FindMember(WeaponActor->GetClass(), TEXT("weaponConfig")));
	if (!ConfigProperty)
	{
		UE_LOG(LogTemp, Warning, TEXT("ApplyWeaponDataToActor: %s has no weaponConfig struct, nothing applied."), *WeaponActor->GetName());
		return;
	}

	void* ConfigAddress = ConfigProperty->ContainerPtrToValuePtr<void>(WeaponActor);
	UScriptStruct* ConfigStruct = ConfigProperty->Struct;

	// Abilities: only overwrite when the asset actually lists some.
	const TArray<TSubclassOf<UGameplayAbility>> Abilities = Data->LoadAbilitiesToGrant();
	if (Abilities.Num() > 0)
	{
		if (const FArrayProperty* AbilitiesProperty = CastField<FArrayProperty>(FindMember(ConfigStruct, TEXT("abilitiesToGrant"))))
		{
			if (const FClassProperty* InnerClassProperty = CastField<FClassProperty>(AbilitiesProperty->Inner))
			{
				FScriptArrayHelper Helper(AbilitiesProperty, AbilitiesProperty->ContainerPtrToValuePtr<void>(ConfigAddress));
				Helper.EmptyValues();
				for (const TSubclassOf<UGameplayAbility>& AbilityClass : Abilities)
				{
					const int32 Index = Helper.AddValue();
					InnerClassProperty->SetPropertyValue(Helper.GetRawPtr(Index), AbilityClass.Get());
				}
			}
		}
	}

	// Equipped socket: S_WeaponConfig stores it as a string, older data may use a name.
	if (!Data->EquippedSocketName.IsNone())
	{
		if (const FStrProperty* SocketProperty = CastField<FStrProperty>(FindMember(ConfigStruct, TEXT("equippedSocketName"))))
		{
			SocketProperty->SetPropertyValue(SocketProperty->ContainerPtrToValuePtr<void>(ConfigAddress), Data->EquippedSocketName.ToString());
		}
		else if (const FNameProperty* SocketNameProperty = CastField<FNameProperty>(FindMember(ConfigStruct, TEXT("equippedSocketName"))))
		{
			SocketNameProperty->SetPropertyValue(SocketNameProperty->ContainerPtrToValuePtr<void>(ConfigAddress), Data->EquippedSocketName);
		}
	}

	// Anim class: only overwrite when set, otherwise the blueprint default stays.
	if (UClass* AnimClass = Data->LoadAnimClass())
	{
		if (const FClassProperty* AnimClassProperty = CastField<FClassProperty>(FindMember(ConfigStruct, TEXT("animClass"))))
		{
			AnimClassProperty->SetPropertyValue(AnimClassProperty->ContainerPtrToValuePtr<void>(ConfigAddress), AnimClass);
		}
	}

	if (const FStructProperty* MovementProperty = CastField<FStructProperty>(FindMember(ConfigStruct, TEXT("movementProperties"))))
	{
		void* MovementAddress = MovementProperty->ContainerPtrToValuePtr<void>(ConfigAddress);
		UScriptStruct* MovementStruct = MovementProperty->Struct;

		if (FProperty* SpeedProperty = FindMember(MovementStruct, TEXT("maxWalkSpeed")))
		{
			SetNumericProperty(SpeedProperty, SpeedProperty->ContainerPtrToValuePtr<void>(MovementAddress), Data->MovementProperties.MaxWalkSpeed);
		}
		if (const FBoolProperty* OrientProperty = CastField<FBoolProperty>(FindMember(MovementStruct, TEXT("orientRotationToMovement"))))
		{
			OrientProperty->SetPropertyValue(OrientProperty->ContainerPtrToValuePtr<void>(MovementAddress), Data->MovementProperties.bOrientRotationToMovement);
		}
		if (const FBoolProperty* ControllerProperty = CastField<FBoolProperty>(FindMember(MovementStruct, TEXT("useControllerDesiredRotation"))))
		{
			ControllerProperty->SetPropertyValue(ControllerProperty->ContainerPtrToValuePtr<void>(MovementAddress), Data->MovementProperties.bUseControllerDesiredRotation);
		}
	}
}
