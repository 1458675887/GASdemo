#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroQuestScene.generated.h"
class UAstroQuestWidget;
class AAstroQuestManagerBase;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class ACameraActor;

/** 仅负责示例场景、移动和交互检测；任务状态仍交由蓝图/C++管理器处理。 */
UCLASS()
class ASTROQUEST_API AAstroQuestScene : public AActor
{
    GENERATED_BODY()
public:
    AAstroQuestScene();
    UFUNCTION(CallInEditor) void BuildDesignTimeArt();
    UPROPERTY(EditDefaultsOnly, Category="Astro Quest") TSubclassOf<AActor> VisualClass;
    void Initialize(UAstroQuestWidget* UI, AAstroQuestManagerBase* Logic);
    virtual void Tick(float Delta) override;
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() TObjectPtr<AActor> VisualActor;
    UStaticMeshComponent* Shape(UStaticMesh* Mesh,FVector P,FVector Scale,FLinearColor Color,USceneComponent* Parent=nullptr);
    USceneComponent* Robot(FVector P,FLinearColor Accent);
    void BuildCamp();
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TObjectPtr<USceneComponent> Player;
    UPROPERTY() TObjectPtr<ACameraActor> Camera;
    UPROPERTY() TObjectPtr<AActor> PreviousView;
    UPROPERTY() TObjectPtr<AActor> HiddenPawn;
    bool bWasHidden=false;
    UPROPERTY() TObjectPtr<APlayerController> PC;
    UPROPERTY() TObjectPtr<UAstroQuestWidget> Widget;
    UPROPERTY() TObjectPtr<AAstroQuestManagerBase> Manager;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pickups;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PlayerLegs;
    TArray<FName> ItemIds;
    TArray<bool> Collected;
    TArray<FVector> NpcPositions;
    TArray<FName> NpcIds;
    TArray<FText> NpcNames;
    TArray<FBox> Buildings;
    float WalkTime=0;
    bool bShowcase=false;
    int32 ShowcaseStep=0;
    float ShowcaseWait=15;
};
