#include "DemoTeleportPoint.h"

#include "Components/ArrowComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

ADemoTeleportPoint::ADemoTeleportPoint()
{
	sphereCollision = CreateDefaultSubobject<USphereComponent>(TEXT("SphereCollision"));
	SetRootComponent(sphereCollision);
	sphereCollision->InitSphereRadius(120.0f);
	sphereCollision->SetCollisionProfileName(TEXT("Trigger"));
	sphereCollision->SetGenerateOverlapEvents(true);

	arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	arrow->SetupAttachment(sphereCollision);

	destinationLabel = CreateDefaultSubobject<UWidgetComponent>(TEXT("DestinationLabel"));
	destinationLabel->SetupAttachment(sphereCollision);
	destinationLabel->SetRelativeLocation(FVector(0.0, 0.0, 155.0));
	destinationLabel->SetDrawAtDesiredSize(true);
	destinationLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	destinationLabel->SetCollisionResponseToAllChannels(ECR_Ignore);
	destinationLabel->SetGenerateOverlapEvents(false);
}

void ADemoTeleportPoint::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() != NM_DedicatedServer)
	{
		destinationLabel->SetSlateWidget(
			SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(4.f)
			[
				SNew(STextBlock)
				.Text(displayName)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 32))
				.WrapTextAt(440.f)
				.Justification(ETextJustify::Center)
				.ShadowOffset(FVector2D(2.0, 2.0))
				.ShadowColorAndOpacity(FLinearColor::Black)
			]);
	}

	if (HasAuthority())
	{
		sphereCollision->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::onTriggerOverlap);
	}
}

void ADemoTeleportPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(TravelTimer);
	Super::EndPlay(EndPlayReason);
}

void ADemoTeleportPoint::onTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bHasTriggered || targetLevelName.IsNone() || !IsValid(OtherActor))
	{
		return;
	}

	if (bRequirePlayerOnly)
	{
		const APawn* Pawn = Cast<APawn>(OtherActor);
		if (!Pawn || !Pawn->IsPlayerControlled() || (playerPawnClass && !Pawn->IsA(playerPawnClass)))
		{
			return;
		}
	}

	bHasTriggered = true;
	sphereCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (triggerDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(TravelTimer, this, &ThisClass::OpenTarget, triggerDelay, false);
	}
	else
	{
		OpenTarget();
	}
}

void ADemoTeleportPoint::OpenTarget()
{
	UGameplayStatics::OpenLevel(this, targetLevelName);
}
