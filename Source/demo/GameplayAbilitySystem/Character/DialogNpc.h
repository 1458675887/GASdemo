#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DialogDataAsset.h"
#include "DialogNpc.generated.h"

class APawn;
class UAnimationAsset;
class UCapsuleComponent;
class UDialogDataAsset;
class USkeletalMeshComponent;
class USphereComponent;
class UWidgetComponent;

UCLASS()
class DEMO_API ADialogNpc : public AActor
{
	GENERATED_BODY()

public:
	ADialogNpc();

	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	static AActor* tryStartNpcDialogue(APawn* player, TSubclassOf<AActor> managerClass);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float deltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
	static ADialogNpc* findNearestNpc(const APawn& player);
	bool isInRange(const APawn& player) const;
	void closeDialogue();

	UFUNCTION()
	void onDialogueEnded();

	UFUNCTION()
	void onDialogueNodeChanged(int32 index);

	UFUNCTION()
	void onChoiceSelected(int32 index);

	TArray<FDemoDialogNode> session;
	int32 currentNode = INDEX_NONE;
	FName sessionTarget;

	UPROPERTY(VisibleAnywhere, Category = "NPC")
	TObjectPtr<UCapsuleComponent> capsule;

	UPROPERTY(VisibleAnywhere, Category = "NPC")
	TObjectPtr<USkeletalMeshComponent> characterMesh;

	UPROPERTY(VisibleAnywhere, Category = "Dialogue")
	TObjectPtr<USphereComponent> interactionRange;

	UPROPERTY(VisibleAnywhere, Category = "Dialogue")
	TObjectPtr<UWidgetComponent> dialoguePrompt;

	UPROPERTY(EditAnywhere, Category = "NPC")
	TObjectPtr<UAnimationAsset> idleAnimation;

	UPROPERTY(EditAnywhere, Category = "Dialogue")
	FText promptText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDialogDataAsset> dialogData;

	TWeakObjectPtr<APawn> activePlayer;
	TWeakObjectPtr<AActor> activeManager;
};
