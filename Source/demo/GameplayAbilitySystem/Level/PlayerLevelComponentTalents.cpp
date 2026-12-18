#include "PlayerLevelComponent.h"
#include "../../Save/DemoSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "../../Story/PlayerStorySubsystem.h"
#include "../AttributeSets/BasicAttributeSet.h"
#include "../Character/BasePlayerCharacter.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
    // BP struct members have generated GUID suffixes.
    template<class T>
    T* member(UStruct* type, const FString& name)
    {
        for (TFieldIterator<T> it(type); it; ++it)
            if (it->GetName() == name || it->GetName().StartsWith(name + TEXT("_")))
                return *it;
        return nullptr;
    }

    struct FTalentList
    {
        UObject* tree;
        FIntProperty* points;
        FArrayProperty* entries;
        FObjectProperty* talent = nullptr;
        FIntProperty* level = nullptr;

        explicit FTalentList(UObject* component) : tree(component),
            points(FindFProperty<FIntProperty>(tree->GetClass(), TEXT("PointsAvailable"))),
            entries(FindFProperty<FArrayProperty>(tree->GetClass(), TEXT("GrantedTalent")))
        {
            if (auto* row = entries ? CastField<FStructProperty>(entries->Inner) : nullptr)
            {
                talent = member<FObjectProperty>(row->Struct, TEXT("Talent"));
                level = member<FIntProperty>(row->Struct, TEXT("Level"));
            }
        }

        bool valid() const { return points && entries && talent && level; }
        int32 balance() const { return points->GetPropertyValue_InContainer(tree); }
        void setBalance(int32 value) const { points->SetPropertyValue_InContainer(tree,value); }
        void notify() const
        {
            tree->ProcessEvent(tree->FindFunctionChecked(TEXT("OnRep_GrantedTalent")),nullptr);
            tree->ProcessEvent(tree->FindFunctionChecked(TEXT("OnRep_PointsAvailable")),nullptr);
        }

        void read(TMap<TObjectPtr<UObject>,int32>& result) const
        {
            result.Reset();
            FScriptArrayHelper_InContainer list(entries,tree);
            for (int32 i=0; i<list.Num(); ++i)
            {
                auto* row = list.GetRawPtr(i);
                if (auto* asset = talent->GetObjectPropertyValue_InContainer(row))
                    result.Add(asset,level->GetPropertyValue_InContainer(row));
            }
        }

        void invoke(FName name, UObject* asset) const
        {
            UFunction* fn = tree->FindFunctionChecked(name);
            FStructOnScope params(fn);
            auto* input = FindFProperty<FObjectProperty>(fn,TEXT("Talent"));
            if (!input)
                return;
            input->SetObjectPropertyValue_InContainer(params.GetStructMemory(),asset);
            tree->ProcessEvent(fn,params.GetStructMemory());
        }

        // Only revoke handles recorded by the talent tree. Leave startup and equipment grants intact.
        template<class Handle>
        bool extract(FName name, const TCHAR* field, const TSet<UObject*>& revoked, TArray<Handle>& out, bool commit) const
        {
            auto* prop = FindFProperty<FMapProperty>(tree->GetClass(),name);
            auto* key = prop ? CastField<FObjectProperty>(prop->KeyProp) : nullptr;
            auto* value = prop ? CastField<FStructProperty>(prop->ValueProp) : nullptr;
            auto* array = value ? member<FArrayProperty>(value->Struct,field) : nullptr;
            auto* handle = array ? CastField<FStructProperty>(array->Inner) : nullptr;
            if (!key || !handle || handle->Struct != Handle::StaticStruct())
                return false;
            FScriptMapHelper_InContainer map(prop,tree);
            for (int32 i=map.GetMaxIndex()-1; i>=0; --i)
            {
                if (!map.IsValidIndex(i) || !revoked.Contains(key->GetObjectPropertyValue(map.GetKeyPtr(i))))
                    continue;
                if (commit)
                    map.RemoveAt(i);
                else
                    out.Append(*array->ContainerPtrToValuePtr<TArray<Handle>>(map.GetValuePtr(i)));
            }
            return true;
        }
    };
}

void UPlayerLevelComponent::restoreTalents()
{
    if (!progressOwner.IsValid() || talentsReady)
        return;
    for (auto* component : GetOwner()->GetComponents())
        if (component && component->GetFName()==TEXT("TalentTreeComponent"))
            talentTree=component;
    if (!talentTree.IsValid())
        return;
    FTalentList list(talentTree.Get());
    if (!list.valid())
        return;
    // BeginPlay has granted the pawn's free ranks. Replay purchases using the existing server path.
    list.read(freeRanks);
    auto& saved = *progressOwner.Get();
    if (saved.talentPoints >= 0)
    {
        int32 budget = saved.talentPoints;
        for (const auto& rank : saved.talentPurchases)
            budget += rank.Value;
        list.setBalance(budget);
        for (const auto& rank : saved.talentPurchases)
        {
            for (int32 i=0; i<rank.Value; ++i)
            {
                const int32 before = list.balance();
                list.invoke(TEXT("Srvr_SpendPointOnTalent"),rank.Key);
                if (list.balance() >= before)
                    break;
            }
        }
        list.notify();
    }
    talentsReady = true;
    if (auto* pawn = Cast<APawn>(GetOwner()))
        pawn->GetGameInstance()->GetSubsystem<UDemoSaveSubsystem>()->finishRestore(pawn);
}

void UPlayerLevelComponent::saveTalents()
{
    if (!talentsReady || !progressOwner.IsValid() || !talentTree.IsValid())
        return;
    FTalentList list(talentTree.Get());
    auto& saved = *progressOwner.Get();
    saved.talentPoints = list.balance();
    list.read(saved.talentPurchases);
    for (auto it=saved.talentPurchases.CreateIterator(); it; ++it)
    {
        it.Value() -= freeRanks.FindRef(it.Key());
        if (it.Value()<=0)
            it.RemoveCurrent();
    }
}

bool UPlayerLevelComponent::resetTalents()
{
    if (!GetOwner()->HasAuthority() || !talentsReady || !talentTree.IsValid() || !progressOwner.IsValid())
        return false;
    auto* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (!asc || asc->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag(TEXT("State.Dead"))))
        return false;
    FTalentList list(talentTree.Get());
    FScriptArrayHelper_InContainer rows(list.entries,list.tree);
    int32 refund = 0;
    TSet<UObject*> revoked;
    for (int32 i=0; i<rows.Num(); ++i)
    {
        auto* row = rows.GetRawPtr(i);
        UObject* asset = list.talent->GetObjectPropertyValue_InContainer(row);
        const int32 base = freeRanks.FindRef(asset);
        refund += FMath::Max(0,list.level->GetPropertyValue_InContainer(row)-base);
        if (base==0)
            revoked.Add(asset);
    }
    if (refund==0)
        return true;
    TArray<FGameplayAbilitySpecHandle> abilities;
    TArray<FActiveGameplayEffectHandle> effects;
    auto collect = [&](bool commit)
    {
        return list.extract(TEXT("AbilityHandlesAppliedByTalent"),TEXT("AbilitySpecHandles"),revoked,abilities,commit)
            && list.extract(TEXT("EffectHandlesAppliedByTalent"),TEXT("GameplayEffectHandles"),revoked,effects,commit);
    };
    if (!collect(false))
        return false;
    collect(true);
    for (const auto& handle : abilities)
        asc->CancelAbilityHandle(handle);
    if (auto* character = Cast<ABasePlayerCharacter>(GetOwner()))
        character->RemoveAbilities(abilities);
    else
        for (const auto& handle : abilities)
            asc->ClearAbility(handle);
    for (const auto& handle : effects)
        asc->RemoveActiveGameplayEffect(handle);

    for (int32 i=rows.Num()-1; i>=0; --i)
    {
        auto* row = rows.GetRawPtr(i);
        UObject* asset = list.talent->GetObjectPropertyValue_InContainer(row);
        if (revoked.Contains(asset))
        {
            rows.RemoveValues(i);
            continue;
        }
        const int32 base = freeRanks.FindRef(asset);
        if (list.level->GetPropertyValue_InContainer(row)!=base)
        {
            list.level->SetPropertyValue_InContainer(row,base);
            list.invoke(TEXT("SetLevelOfAbilitiesGrantedByTalent"),asset);
            list.invoke(TEXT("SetLevelOfEffectsAppliedByTalent"),asset);
        }
    }
    if (auto* stats=asc->GetSet<UBasicAttributeSet>())
    {
        if (stats->GetHealth()>stats->GetMaxHealth())
            asc->SetNumericAttributeBase(UBasicAttributeSet::GetHealthAttribute(),stats->GetMaxHealth());
        if (stats->GetShield()>stats->GetMaxShield())
            asc->SetNumericAttributeBase(UBasicAttributeSet::GetShieldAttribute(),stats->GetMaxShield());
    }
    list.setBalance(list.balance()+refund);
    list.notify();
    saveTalents();
    return true;
}
