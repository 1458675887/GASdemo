#include "DemoItemPickup.h"
#include "DemoItemDefinition.h"
#include "../UI/DemoInventoryBridge.h"
#include "../Story/DemoMessageSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

ADemoItemPickup::ADemoItemPickup()
{
	range = CreateDefaultSubobject<USphereComponent>(TEXT("PickupRange"));
	SetRootComponent(range);
	range->InitSphereRadius(190.f);
	range->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	range->SetCollisionResponseToAllChannels(ECR_Ignore);
	range->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	range->SetCanEverAffectNavigation(false);
	marker = CreateDefaultSubobject<UWidgetComponent>(TEXT("PickupMarker"));
	marker->SetupAttachment(range);
	marker->SetWidgetSpace(EWidgetSpace::Screen);
	marker->SetDrawAtDesiredSize(true);
	marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADemoItemPickup::BeginPlay()
{
	Super::BeginPlay();
	if (!item)
	{
		Destroy();
		return;
	}
	icon.SetResourceObject(item->icon);
	icon.ImageType = ESlateBrushImageType::FullColor;
	icon.ImageSize = FVector2D(34,34);
	marker->SetSlateWidget(SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[SNew(SImage).Image(&icon)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,4)
		[SAssignNew(prompt, STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
			.ColorAndOpacity(FLinearColor(1,.87f,.5f)).ShadowOffset(FVector2D(2,2)).ShadowColorAndOpacity(FLinearColor::Black)]);
	auto* pc = GetGameInstance()->GetFirstLocalPlayerController();
	if (pc && pc->GetPawn() && range->IsOverlappingActor(pc->GetPawn()))
		NotifyActorBeginOverlap(pc->GetPawn());
}

void ADemoItemPickup::showPrompt(const FText& text)
{
	if (prompt)
		prompt->SetText(text);
}

void ADemoItemPickup::NotifyActorBeginOverlap(AActor* other)
{
	Super::NotifyActorBeginOverlap(other);
	const auto* pawn = Cast<APawn>(other);
	if (item && pawn && pawn->IsPlayerControlled() && pawn->IsLocallyControlled())
		showPrompt(FText::Format(NSLOCTEXT("Items","Pickup","[E] 拾取 {0}"), item->displayName));
}

void ADemoItemPickup::NotifyActorEndOverlap(AActor* other)
{
	Super::NotifyActorEndOverlap(other);
	const auto* pawn = Cast<APawn>(other);
	if (pawn && pawn->IsPlayerControlled() && pawn->IsLocallyControlled())
		showPrompt(FText::GetEmpty());
}

void ADemoItemPickup::interact(APawn* player)
{
	auto* pc = Cast<APlayerController>(player->GetController());
	if (!pc || !pc->IsLocalController() || pc->bShowMouseCursor || !player->HasAuthority())
		return;
	TArray<AActor*> nearby;
	player->GetOverlappingActors(nearby, StaticClass());
	ADemoItemPickup* closest = nullptr;
	for (AActor* actor : nearby)
	{
		auto* drop = Cast<ADemoItemPickup>(actor);
		if (IsValid(drop) && drop->item && (!closest || drop->GetSquaredDistanceTo(player) < closest->GetSquaredDistanceTo(player)))
			closest = drop;
	}
	if (!closest)
		return;
	auto* bag = player->GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>();
	if (bag->addItem(closest->item->itemId, 1))
	{
		player->GetGameInstance()->GetSubsystem<UDemoMessageSubsystem>()->publish(
			FGameplayTag::RequestGameplayTag(TEXT("Event.Item.PickedUp")), player, closest, closest->item->itemId);
		closest->Destroy();
	}
	else
		closest->showPrompt(NSLOCTEXT("Items","NoSpace","背包已满，整理后按 E 拾取"));
}
