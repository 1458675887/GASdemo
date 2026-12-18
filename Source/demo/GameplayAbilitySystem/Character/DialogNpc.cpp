#include "DialogNpc.h"
#include "../../Items/DemoItemPickup.h"
#include "DialogDataAsset.h"

#include "../../UI/DialogPromptWidget.h"
#include "../../Story/DemoMessageSubsystem.h"
#include "../../Story/PlayerStorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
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
	if (!npc)
	{
		ADemoItemPickup::interact(player);
		return nullptr;
	}
	if (npc->activeManager.IsValid())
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
	auto* story = UPlayerStorySubsystem::from(controller);
	const auto* entry = npc->dialogData && story ? npc->dialogData->selectEntry(*story) : nullptr;
	npc->session.Reset();
	npc->sessionTarget = entry ? entry->questTargetId : NAME_None;
	if (entry && !entry->applyTo(*manager, *story, npc->session))
	{
		manager->Destroy();
		return nullptr;
	}
	manager->FinishSpawning(npc->GetActorTransform());
	if (IsValid(manager))
	{
		npc->activePlayer = player;
		npc->activeManager = manager;
		npc->currentNode = INDEX_NONE;
		npc->onDialogueNodeChanged(0);
		if (auto* changed = FindFProperty<FMulticastDelegateProperty>(manager->GetClass(), TEXT("OnNodeChanged")))
		{
			FScriptDelegate handler;
			handler.BindUFunction(npc, GET_FUNCTION_NAME_CHECKED(ADialogNpc, onDialogueNodeChanged));
			changed->AddDelegate(handler, manager, changed->ContainerPtrToValuePtr<void>(manager));
		}
		if (auto* selected = FindFProperty<FMulticastDelegateProperty>(manager->GetClass(), TEXT("OnChoiceSelected")))
		{
			FScriptDelegate handler;
			handler.BindUFunction(npc, GET_FUNCTION_NAME_CHECKED(ADialogNpc, onChoiceSelected));
			selected->AddDelegate(handler, manager, selected->ContainerPtrToValuePtr<void>(manager));
		}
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
	// Walking away or destroying the NPC cancels the session before EndDialog broadcasts.
	activePlayer.Reset();
	activeManager.Reset();
	if (IsValid(manager))
	{
		if (UFunction* endDialogue = manager->FindFunction(TEXT("EndDialog")))
		{
			manager->ProcessEvent(endDialogue, nullptr);
		}
	}
}

void ADialogNpc::onDialogueNodeChanged(int32 index)
{
	// EndDialog clears CurrentNodeId before notifying listeners.
	if (session.IsValidIndex(index))
		currentNode = index;
	else if (index == session.Num() && activeManager.IsValid())
	{
		// ShowNode starts its typing timer after this callback. End on the next tick.
		const auto manager = activeManager;
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, manager]()
		{
			if (manager.IsValid() && activeManager == manager)
				closeDialogue();
		}));
	}
}

void ADialogNpc::onChoiceSelected(int32 index)
{
	APawn* player = activePlayer.Get();
	if (!player || !isInRange(*player) || !session.IsValidIndex(currentNode) ||
		!session[currentNode].choices.IsValidIndex(index))
		return;
	const auto event = session[currentNode].choices[index].eventTag;
	if (event.IsValid())
		GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>()->publish(event, player, this, sessionTarget);
}

void ADialogNpc::onDialogueEnded()
{
	APawn* player = activePlayer.Get();
	AActor* manager = activeManager.Get();
	activePlayer.Reset();
	activeManager.Reset();
	if (!player || !manager || !player->IsLocallyControlled() || !isInRange(*player) ||
		!session.IsValidIndex(currentNode))
		return;

	const FDemoDialogNode node = session[currentNode];
	auto* story = UPlayerStorySubsystem::from(Cast<APlayerController>(player->GetController()));
	if (!story || node.nextId != INDEX_NONE || !node.choices.IsEmpty())
		return;

	story->changeFlags(node.addStoryTags, node.removeStoryTags);
	auto* bus = GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>();
	if (!sessionTarget.IsNone())
		bus->publish(FGameplayTag::RequestGameplayTag(TEXT("Event.Dialog.Completed")), player, this, sessionTarget);
	if (node.finishEvent.IsValid())
		bus->publish(node.finishEvent, player, this, sessionTarget);
}
