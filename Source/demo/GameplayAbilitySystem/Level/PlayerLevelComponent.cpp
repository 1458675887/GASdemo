#include "PlayerLevelComponent.h"
#include "../../Save/DemoSaveSubsystem.h"
#include "../../Story/PlayerStorySubsystem.h"
#include "ExperienceRewardEffect.h"
#include "PlayerLevelRow.h"
#include "../AttributeSets/BasicAttributeSet.h"
#include "../../UI/PlayerLevelWidget.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"
#include "TimerManager.h"
#include "Engine/World.h"

UPlayerLevelComponent::UPlayerLevelComponent()
{
    SetIsReplicatedByDefault(true);
}

void UPlayerLevelComponent::BeginPlay()
{
    Super::BeginPlay();
    if (GetOwner()->HasAuthority())
        resolveExperience(0.f);
    if (auto* pawn = Cast<APawn>(GetOwner()))
    {
        pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::controllerChanged);
        controllerChanged(pawn, nullptr, pawn->GetController());
    }
}

void UPlayerLevelComponent::EndPlay(const EEndPlayReason::Type reason)
{
    saveTalents();
    if (auto* pawn = Cast<APawn>(GetOwner()))
        pawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::controllerChanged);
    if (bar)
    {
        bar->RemoveFromParent();
        bar = nullptr;
    }
    Super::EndPlay(reason);
}

void UPlayerLevelComponent::controllerChanged(APawn* pawn, AController* previous, AController* next)
{
    if (bar)
    {
        bar->RemoveFromParent();
        bar = nullptr;
    }
    auto* pc = Cast<APlayerController>(next);
    if (pawn->HasAuthority() && !restored && pc && pc->IsLocalController())
    {
        if (auto* story = UPlayerStorySubsystem::from(pc))
        {
            if (auto* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn))
            {
                restored = true;
                pawn->GetGameInstance()->GetSubsystem<UDemoSaveSubsystem>()->preparePlayer(pc);
                progressOwner = story;
                GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::restoreTalents);
                asc->SetNumericAttributeBase(UBasicAttributeSet::GetLevelAttribute(), story->level);
                asc->SetNumericAttributeBase(UBasicAttributeSet::GetExperienceAttribute(), story->experience);
                resolveExperience(0.f);
            }
        }
    }
    if (!pc || !pc->IsLocalController() || !widgetClass)
        return;
    bar = CreateWidget<UPlayerLevelWidget>(pc, widgetClass);
    if (bar)
    {
        bar->bindAttributes(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn));
        bar->AddToViewport(160);
    }
}

int32 UPlayerLevelComponent::threshold(int32 level) const
{
    if (!levelTable || levelTable->GetRowStruct() != FPlayerLevelRow::StaticStruct())
        return 0;
    const auto* row = levelTable->FindRow<FPlayerLevelRow>(FName(*FString::FromInt(level)), TEXT("Player level"), false);
    return row ? FMath::Max(0, row->requiredExperience) : 0;
}

bool UPlayerLevelComponent::grantExperience(int32 amount)
{
    if (!GetOwner()->HasAuthority() || amount <= 0)
        return false;
    auto* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    const auto* stats = asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
    if (!stats || threshold(int32(stats->GetLevel())) <= 0)
        return false;
    auto spec = asc->MakeOutgoingSpec(UExperienceRewardEffect::StaticClass(), 1.f, asc->MakeEffectContext());
    if (!spec.IsValid())
        return false;
    spec.Data->SetSetByCallerMagnitude(UExperienceRewardEffect::amountName, float(amount));
    return asc->ApplyGameplayEffectSpecToSelf(*spec.Data.Get()).WasSuccessfullyApplied();
}

bool UPlayerLevelComponent::awardPoints(int32 count)
{
    // Reuse the existing replicated Blueprint balance and its local notification.
    for (UActorComponent* component : GetOwner()->GetComponents())
    {
        if (!component || component->GetFName() != TEXT("TalentTreeComponent"))
            continue;
        auto* points = FindFProperty<FIntProperty>(component->GetClass(), TEXT("PointsAvailable"));
        auto* notify = component->FindFunction(TEXT("OnRep_PointsAvailable"));
        if (!points || !notify || notify->ParmsSize != 0)
            return false;
        const int32 before = points->GetPropertyValue_InContainer(component);
        points->SetPropertyValue_InContainer(component, before + count);
        component->ProcessEvent(notify, nullptr);
        return true;
    }
    return false;
}

void UPlayerLevelComponent::resolveExperience(float gained)
{
    auto* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (!GetOwner()->HasAuthority() || !asc)
        return;
    auto* stats = asc->GetSet<UBasicAttributeSet>();
    if (!stats)
        return;

    const int32 initial = int32(stats->GetLevel());
    int32 level = initial;
    float xp = stats->GetExperience();
    int32 cost = threshold(level);
    const bool showGain = gained > 0.f && cost > 0;
    while (cost > 0 && xp >= cost)
    {
        xp -= cost;
        cost = threshold(++level);
    }
    if (cost == 0)
        xp = 0.f;
    if (level != initial)
    {
        if (!awardPoints(level - initial))
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot award talent points on %s"), *GetNameSafe(GetOwner()));
            return;
        }
        asc->SetNumericAttributeBase(UBasicAttributeSet::GetLevelAttribute(), level);
    }
    if (stats->GetMaxExperience() != cost)
        asc->SetNumericAttributeBase(UBasicAttributeSet::GetMaxExperienceAttribute(), cost);
    if (xp != stats->GetExperience())
        asc->SetNumericAttributeBase(UBasicAttributeSet::GetExperienceAttribute(), xp);
    if (restored)
    {
        auto* pawn = CastChecked<APawn>(GetOwner());
        if (auto* story = UPlayerStorySubsystem::from(Cast<APlayerController>(pawn->GetController())))
        {
            story->level = level;
            story->experience = xp;
        }
    }
    if (showGain)
        clientExperienceGained(FMath::RoundToInt(gained));
}

void UPlayerLevelComponent::clientExperienceGained_Implementation(int32 amount)
{
    if (bar)
        bar->showGain(amount);
}
