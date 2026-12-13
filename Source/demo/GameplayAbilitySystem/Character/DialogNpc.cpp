#include "DialogNpc.h"
#include "DialogDataAsset.h"

#include "../../UI/DialogPromptWidget.h"
#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

ADialogNpc::ADialogNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	capsule->InitCapsuleSize(42.f, 96.f);
	capsule->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	SetRootComponent(capsule);

	characterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh"));
	characterMesh->SetupAttachment(capsule);
	characterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	characterMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));

	static const ConstructorHelpers::FObjectFinder<USkeletalMesh> meshAsset(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (meshAsset.Succeeded())
	{
		characterMesh->SetSkeletalMeshAsset(meshAsset.Object);
	}
	static const ConstructorHelpers::FObjectFinder<UAnimationAsset> idleAsset(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	idleAnimation = idleAsset.Object;

	interactionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	interactionRange->SetupAttachment(capsule);
	interactionRange->InitSphereRadius(200.f);
	interactionRange->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	dialoguePrompt = CreateDefaultSubobject<UWidgetComponent>(TEXT("DialoguePrompt"));
	dialoguePrompt->SetupAttachment(capsule);
	dialoguePrompt->SetRelativeLocation(FVector(65.f, 0.f, 82.f));
	dialoguePrompt->SetWidgetSpace(EWidgetSpace::Screen);
	dialoguePrompt->SetDrawAtDesiredSize(true);
	dialoguePrompt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	dialoguePrompt->SetVisibility(false);
	promptText = NSLOCTEXT("Dialogue", "TalkPrompt", "\u6309 E \u5BF9\u8BDD");
}

void ADialogNpc::BeginPlay()
{
	Super::BeginPlay();
	characterMesh->PlayAnimation(idleAnimation, true);

	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}

}

void ADialogNpc::Tick(float deltaSeconds)
{
	Super::Tick(deltaSeconds);
	if (activeManager.IsValid())
	{
		const APawn* player = activePlayer.Get();
		if (!player || !player->IsLocallyControlled() || !isInRange(*player))
		{
			closeDialogue();
		}
	}

	APlayerController* controller = GetWorld()->GetFirstPlayerController();
	const APawn* player = controller && controller->IsLocalController() ? controller->GetPawn() : nullptr;
	const bool showPrompt = player && !activeManager.IsValid() && findNearestNpc(*player) == this;
	if (showPrompt && !dialoguePrompt->GetUserWidgetObject())
	{
		UDialogPromptWidget* widget = CreateWidget<UDialogPromptWidget>(controller);
		if (!widget)
		{
			return;
		}
		widget->promptText = promptText;
		widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		dialoguePrompt->SetOwnerPlayer(controller->GetLocalPlayer());
		dialoguePrompt->SetWidget(widget);
	}
	if (dialoguePrompt->IsVisible() != showPrompt)
	{
		dialoguePrompt->SetVisibility(showPrompt);
	}
}

void ADialogNpc::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	if (endPlayReason == EEndPlayReason::Destroyed || endPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		closeDialogue();
	}
	Super::EndPlay(endPlayReason);
}

AActor* ADialogNpc::tryStartNpcDialogue(APawn* player, TSubclassOf<AActor> managerClass)
{
	APlayerController* controller = IsValid(player) ? Cast<APlayerController>(player->GetController()) : nullptr;
	if (!controller || !controller->IsLocalController() || !managerClass)
	{
		return nullptr;
	}

	UWorld* world = player->GetWorld();
	for (TActorIterator<ADialogNpc> it(world); it; ++it)
	{
		if (it->activePlayer.Get() == player && it->activeManager.IsValid())
		{
			return nullptr;
		}
	}

	ADialogNpc* npc = findNearestNpc(*player);
	if (!npc || npc->activeManager.IsValid())
	{
		return nullptr;
	}

	FActorSpawnParameters parameters;
	parameters.Owner = controller;
	parameters.Instigator = player;
	parameters.bDeferConstruction = true;
	parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* manager = world->SpawnActor<AActor>(managerClass, npc->GetActorTransform(), parameters);
	if (!IsValid(manager))
	{
		return nullptr;
	}
	if (npc->dialogData && !npc->dialogData->applyTo(*manager))
	{
		manager->Destroy();
		return nullptr;
	}
	manager->FinishSpawning(npc->GetActorTransform());
	if (IsValid(manager))
	{
		npc->activePlayer = player;
		npc->activeManager = manager;
		npc->dialoguePrompt->SetVisibility(false);

		if (FMulticastDelegateProperty* ended = FindFProperty<FMulticastDelegateProperty>(
			manager->GetClass(), TEXT("OnDialogEnded")))
		{
			FScriptDelegate handler;
			handler.BindUFunction(npc, GET_FUNCTION_NAME_CHECKED(ADialogNpc, onDialogueEnded));
			ended->AddDelegate(handler, manager, ended->ContainerPtrToValuePtr<void>(manager));
		}
	}
	return manager;
}

ADialogNpc* ADialogNpc::findNearestNpc(const APawn& player)
{
	ADialogNpc* nearest = nullptr;
	double nearestDistance = TNumericLimits<double>::Max();
	for (TActorIterator<ADialogNpc> it(player.GetWorld()); it; ++it)
	{
		const double distance = FVector::DistSquared(it->GetActorLocation(), player.GetActorLocation());
		if (distance < nearestDistance && it->isInRange(player))
		{
			nearest = *it;
			nearestDistance = distance;
		}
	}
	return nearest;
}

bool ADialogNpc::isInRange(const APawn& player) const
{
	return FVector::DistSquared(GetActorLocation(), player.GetActorLocation()) <=
		FMath::Square(interactionRange->GetScaledSphereRadius());
}

void ADialogNpc::closeDialogue()
{
	AActor* manager = activeManager.Get();
	onDialogueEnded();
	if (IsValid(manager))
	{
		if (UFunction* endDialogue = manager->FindFunction(TEXT("EndDialog")))
		{
			manager->ProcessEvent(endDialogue, nullptr);
		}
	}
}

void ADialogNpc::onDialogueEnded()
{
	activePlayer.Reset();
	activeManager.Reset();
}
