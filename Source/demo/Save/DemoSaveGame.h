#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GameplayTagContainer.h"
#include "AstroInventoryTypes.h"
#include "AstroQuestTypes.h"
#include "DemoSaveGame.generated.h"

UCLASS()
class DEMO_API UDemoSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    static constexpr int32 currentVersion = 1;
    UPROPERTY() int32 version = 0;
    UPROPERTY() FDateTime savedAt;
    UPROPERTY() FString map;
    UPROPERTY() FVector position = FVector::ZeroVector;
    UPROPERTY() FRotator facing = FRotator::ZeroRotator;
    UPROPERTY() FRotator view = FRotator::ZeroRotator;
    UPROPERTY() FName weapon;
    UPROPERTY() float health = 0;
    UPROPERTY() float stamina = 0;
    UPROPERTY() float shield = 0;
    UPROPERTY() int32 level = 1;
    UPROPERTY() float experience = 0;
    UPROPERTY() int32 talentPoints = 0;
    UPROPERTY() TMap<FSoftObjectPath,int32> talents;
    UPROPERTY() FGameplayTagContainer storyFlags;
    UPROPERTY() int32 gold = 0;
    UPROPERTY() TArray<FAstroInventorySlot> inventory;
    UPROPERTY() TArray<FAstroShopEntry> shop;
    UPROPERTY() TArray<FAstroQuestRuntime> quests;
};
