#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PlayerLevelComponent.generated.h"

class UDataTable;
class UPlayerLevelWidget;

UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class DEMO_API UPlayerLevelComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPlayerLevelComponent();

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Level", meta=(RequiredAssetDataTags="RowStructure=/Script/demo.PlayerLevelRow"))
    TObjectPtr<UDataTable> levelTable;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Level")
    TSubclassOf<UPlayerLevelWidget> widgetClass;

    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Level")
    bool grantExperience(int32 amount);

    void resolveExperience(float gained);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Talents")
    bool resetTalents();
    bool snapshotTalents()
    {
        if (!talentsReady || !progressOwner.IsValid() || !talentTree.IsValid())
            return false;
        saveTalents();
        return true;
    }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;

private:
    bool restored = false;
    bool talentsReady = false;
    TWeakObjectPtr<class UPlayerStorySubsystem> progressOwner;
    TWeakObjectPtr<UActorComponent> talentTree;
    UPROPERTY(Transient)
    TMap<TObjectPtr<UObject>, int32> freeRanks;
    void restoreTalents();
    void saveTalents();
    UPROPERTY(Transient)
    TObjectPtr<UPlayerLevelWidget> bar;
    UFUNCTION()
    void controllerChanged(APawn* pawn, AController* previous, AController* next);
    UFUNCTION(Client, Reliable)
    void clientExperienceGained(int32 amount);
    int32 threshold(int32 level) const;
    bool awardPoints(int32 count);
};
