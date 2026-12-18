#include "DemoSaveSubsystem.h"
#include "DemoSaveGame.h"
#include "DemoSaveMenu.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "../GameplayAbilitySystem/Level/PlayerLevelComponent.h"
#include "../Story/PlayerStorySubsystem.h"
#include "../Quest/QuestSubsystem.h"
#include "../UI/DemoInventoryBridge.h"
#include "../Items/DemoItemSubsystem.h"
#include "../Items/DemoItemDefinition.h"
#include "../Weapons/WeaponDataAsset.h"
#include "AstroQuestManagerBase.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Async/Async.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"

namespace
{
    FString filename(int32 index)
    {
        return FPaths::ProjectSavedDir()/TEXT("SaveGames")/FString::Printf(TEXT("Demo_%02d.sav"),index+1);
    }

    // Each slot keeps one previous generation until a replacement is safely on disk.
    UDemoSaveGame* readFile(const FString& path)
    {
        const int64 size = IFileManager::Get().FileSize(*path);
        TArray<uint8> bytes;
        if (size < 16 || size > 4*1024*1024 || !FFileHelper::LoadFileToArray(bytes,*path) || bytes.Num()!=size)
            return nullptr;
        uint32 stored;
        FMemory::Memcpy(&stored,bytes.GetData()+bytes.Num()-sizeof(stored),sizeof(stored));
        bytes.SetNum(bytes.Num()-sizeof(stored),EAllowShrinking::No);
        if (FCrc::MemCrc32(bytes.GetData(),bytes.Num())!=stored)
            return nullptr;
        return Cast<UDemoSaveGame>(UGameplayStatics::LoadGameFromMemory(bytes));
    }

    bool commitFile(const FString& path,const TArray<uint8>& bytes,bool keepBackup)
    {
        auto& files = IFileManager::Get();
        const FString tmp = path+TEXT(".tmp");
        const FString bak = path+TEXT(".bak");
        if (!FFileHelper::SaveArrayToFile(bytes,*tmp))
            return false;
        if (!keepBackup && files.FileExists(*path) && !files.Move(*bak,*path,true))
        {
            files.Delete(*tmp);
            return false;
        }
        if (files.Move(*path,*tmp,true))
            return true;
        if (!files.FileExists(*path) && files.FileExists(*bak))
            files.Move(*path,*bak);
        files.Delete(*tmp);
        return false;
    }

    FName weaponId(APawn* pawn)
    {
        for (auto* component : pawn->GetComponents())
        {
            if (!component || component->GetFName()!=TEXT("WeaponsManagerComponent"))
                continue;
            auto* equipped = FindFProperty<FObjectPropertyBase>(component->GetClass(),TEXT("EquippedWeapon"));
            auto* actor = equipped ? Cast<AActor>(equipped->GetObjectPropertyValue_InContainer(component)) : nullptr;
            if (const auto* item = UWeaponDataAsset::FindForWeaponActor(actor))
                return item->ItemId;
        }
        return NAME_None;
    }

    FString currentMap(UWorld* world)
    {
        return UWorld::RemovePIEPrefix(world->GetOutermost()->GetName());
    }
}

FString UDemoSaveSubsystem::mapLabel(const FString& map)
{
    if (map==TEXT("/Game/Maps/L_Start")) return TEXT("起点营地");
    if (map==TEXT("/Game/ThirdPerson/Lvl_ThirdPerson")) return TEXT("关卡 1");
    if (map==TEXT("/Game/Maps/L_Level2")) return TEXT("关卡 2");
    if (map==TEXT("/Game/Maps/L_Level3")) return TEXT("关卡 3");
    if (map==TEXT("/Game/Maps/L_Level4")) return TEXT("关卡 4");
    return FPackageName::GetShortName(map);
}

void UDemoSaveSubsystem::bindInput(UEnhancedInputComponent* input,APlayerController* pc)
{
    if (!pc->HasAuthority() || !pc->IsLocalController())
        return;
    for (bool loading : {false,true})
    {
        const auto* action = LoadObject<UInputAction>(nullptr,loading ?
            TEXT("/Game/GameplayAbilitySystem/Input/IA_LoadGame.IA_LoadGame") :
            TEXT("/Game/GameplayAbilitySystem/Input/IA_SaveGame.IA_SaveGame"));
        if (action)
            input->BindAction(action,ETriggerEvent::Started,this,&ThisClass::open,loading);
    }
}

void UDemoSaveSubsystem::open(bool loading)
{
    auto* pc = GetGameInstance()->GetFirstLocalPlayerController();
    if (!pc || !pc->GetPawn() || !pc->HasAuthority() || menu || busy() ||
        pc->bShowMouseCursor || UGameplayStatics::IsGamePaused(pc))
        return;
    scan();
    menu = CreateWidget<UDemoSaveMenu>(pc,UDemoSaveMenu::StaticClass());
    if (!menu)
        return;
    menu->setup(this,loading);
    menu->AddToViewport(1000);
    pausedHere = UGameplayStatics::SetGamePaused(pc,true);
    pc->bShowMouseCursor = true;
    pc->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(menu->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
}

void UDemoSaveSubsystem::close()
{
    if (!menu || writing)
        return;
    auto* pc = menu->GetOwningPlayer();
    menu->RemoveFromParent();
    menu = nullptr;
    if (pc)
    {
        pc->bShowMouseCursor = false;
        pc->SetInputMode(FInputModeGameOnly());
        pc->FlushPressedKeys();
        if (pausedHere)
            UGameplayStatics::SetGamePaused(pc,false);
    }
    pausedHere=false;
    slots.Reset();
    existing.Reset();
}

void UDemoSaveSubsystem::Deinitialize()
{
    if (menu) menu->RemoveFromParent();
    menu=nullptr;
    pending=nullptr;
    Super::Deinitialize();
}

void UDemoSaveSubsystem::scan()
{
    slots.Reset();
    existing.Reset();
    recovered.Reset();
    for (int32 i=0;i<slotCount;++i)
    {
        const FString path=filename(i);
        const FString backup=path+TEXT(".bak");
        auto* data=readFile(path);
        const bool fallback=!data && FPaths::FileExists(backup);
        if (fallback) data=readFile(backup);
        recovered.Add(fallback && data);
        existing.Add(FPaths::FileExists(path)||FPaths::FileExists(backup));
        slots.Add(data && data->version==UDemoSaveGame::currentVersion ? data : nullptr);
    }
}

const UDemoSaveGame* UDemoSaveSubsystem::slot(int32 index) const
{
    return slots.IsValidIndex(index)? slots[index].Get():nullptr;
}

bool UDemoSaveSubsystem::occupied(int32 index) const
{
    return existing.IsValidIndex(index) && existing[index];
}

void UDemoSaveSubsystem::status(const FString& message)
{
    if (menu) menu->refresh(message);
}

UDemoSaveGame* UDemoSaveSubsystem::capture(APlayerController* pc)
{
    APawn* pawn=pc ? pc->GetPawn() : nullptr;
    auto* levels=pawn ? pawn->FindComponentByClass<UPlayerLevelComponent>() : nullptr;
    auto* story=UPlayerStorySubsystem::from(pc);
    auto* asc=pawn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn) : nullptr;
    auto* stats=asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
    if (!story || !levels || !stats || stats->GetHealth()<=0 || !levels->snapshotTalents())
        return nullptr;
    auto* data=NewObject<UDemoSaveGame>();
    auto* quests=GetGameInstance()->GetSubsystem<UQuestSubsystem>()->EnsureQuestManager();
    if (!quests || !GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>()->captureSave(*data))
        return nullptr;
    data->version=UDemoSaveGame::currentVersion;
    data->savedAt=FDateTime::UtcNow();
    data->map=currentMap(pawn->GetWorld());
    data->position=pawn->GetActorLocation();
    data->facing=pawn->GetActorRotation();
    data->view=pc->GetControlRotation();
    data->weapon=weaponId(pawn);
    data->health=stats->GetHealth();
    data->stamina=stats->GetStamina();
    data->shield=stats->GetShield();
    data->level=story->level;
    data->experience=story->experience;
    data->storyFlags=story->flags;
    data->talentPoints=story->talentPoints;
    for (const auto& pair : story->talentPurchases)
        data->talents.Add(FSoftObjectPath(pair.Key.Get()),pair.Value);
    data->quests=quests->Runtimes;
    return data;
}

void UDemoSaveSubsystem::save(int32 index)
{
    if (!menu || busy() || !slots.IsValidIndex(index)) return;
    auto* data=capture(menu->GetOwningPlayer());
    TArray<uint8> bytes;
    if (!data || !UGameplayStatics::SaveGameToMemory(data,bytes))
    {
        status(TEXT("当前无法保存，请在角色存活且初始化完成后再试。"));
        return;
    }
    const uint32 checksum=FCrc::MemCrc32(bytes.GetData(),bytes.Num());
    bytes.Append(reinterpret_cast<const uint8*>(&checksum),sizeof(checksum));
    writing=true;
    status(TEXT("正在写入存档…"));
    Async(EAsyncExecution::ThreadPool,[weak=TWeakObjectPtr<UDemoSaveSubsystem>(this),
        path=filename(index),keepBackup=recovered[index],bytes=MoveTemp(bytes)]()
    {
        const bool ok=commitFile(path,bytes,keepBackup);
        AsyncTask(ENamedThreads::GameThread,[weak,ok]()
        {
            if (weak.IsValid()) weak->writeComplete(ok);
        });
    });
}

void UDemoSaveSubsystem::writeComplete(bool success)
{
    writing=false;
    scan();
    status(success ? TEXT("保存成功") : TEXT("写入失败，请检查磁盘空间及目录权限。"));
}

void UDemoSaveSubsystem::erase(int32 index)
{
    if (!menu || busy() || !occupied(index)) return;
    const FString path=filename(index);
    auto& files=IFileManager::Get();
    const bool ok=files.Delete(*(path+TEXT(".bak"))) && files.Delete(*path);
    scan();
    status(ok ? TEXT("存档已删除") : TEXT("删除失败，请检查文件权限。"));
}

void UDemoSaveSubsystem::load(int32 index)
{
    if (!menu || busy() || !slot(index)) return;
    if (GetWorld()->GetNumPlayerControllers()>1)
    {
        status(TEXT("当前有其他玩家在线，无法重新载入单人存档。"));
        return;
    }
    auto* data=slots[index].Get();
    bool valid=data->map.StartsWith(TEXT("/Game/")) && FPackageName::DoesPackageExist(data->map)
        && data->health>0 && data->level>0 && data->talentPoints>=0 && data->gold>=0
        && !data->position.ContainsNaN() && !data->view.ContainsNaN() && !data->facing.ContainsNaN();
    auto* items=GetGameInstance()->GetSubsystem<UDemoItemSubsystem>();
    for (const auto& row : data->inventory)
    {
        if (row.IsEmpty()) continue;
        auto* def=items->findItem(row.ItemId);
        valid &= def && row.Quantity<=def->maxStack;
    }
    for (const auto& pair : data->talents)
        valid &= pair.Value>0 && pair.Value<=1000 &&
            pair.Key.GetLongPackageName().StartsWith(TEXT("/Game/GameplayAbilitySystem/Talents/")) &&
            pair.Key.TryLoad()!=nullptr;
    if (!valid)
    {
        status(TEXT("地图或角色数据与当前版本不兼容，未读取。"));
        return;
    }
    pending=data;
    close();
    UGameplayStatics::OpenLevel(GetWorld(),FName(*data->map));
}

// Consume the snapshot after the previous world's EndPlay exports, before the new pawn restores XP.
void UDemoSaveSubsystem::preparePlayer(APlayerController* pc)
{
    if (!pending || loadingPawn.IsValid()) return;
    auto* story=UPlayerStorySubsystem::from(pc);
    if (!story || currentMap(pc->GetWorld())!=pending->map)
    {
        pending=nullptr;
        return;
    }
    loadingPawn=pc->GetPawn();
    story->flags=pending->storyFlags;
    story->level=pending->level;
    story->experience=pending->experience;
    story->talentPoints=pending->talentPoints;
    story->talentPurchases.Reset();
    for (const auto& pair : pending->talents)
        if (auto* asset=pair.Key.TryLoad())
            story->talentPurchases.Add(asset,pair.Value);
    GetGameInstance()->GetSubsystem<UQuestSubsystem>()->storeProgress(pending->quests);
    GetGameInstance()->GetSubsystem<UDemoInventorySubsystem>()->stageSave(*pending);
}

void UDemoSaveSubsystem::finishRestore(APawn* pawn)
{
    // The local player's input mappings are ready after possession and BeginPlay.
    auto* pc=Cast<APlayerController>(pawn->GetController());
    if (pc && pc->HasAuthority() && pc->IsLocalController())
    {
        auto* input=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(pc->GetLocalPlayer());
        context=LoadObject<UInputMappingContext>(nullptr,TEXT("/Game/GameplayAbilitySystem/Input/IMC_SaveGame.IMC_SaveGame"));
        if (input && context && !input->HasMappingContext(context))
            input->AddMappingContext(context,1);
    }
    if (!pending || loadingPawn.Get()!=pawn) return;
    auto* asc=UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn);
    auto* stats=asc ? asc->GetSet<UBasicAttributeSet>() : nullptr;
    if (stats)
    {
        asc->SetNumericAttributeBase(UBasicAttributeSet::GetHealthAttribute(),FMath::Min(pending->health,stats->GetMaxHealth()));
        asc->SetNumericAttributeBase(UBasicAttributeSet::GetStaminaAttribute(),FMath::Min(pending->stamina,stats->GetMaxStamina()));
        asc->SetNumericAttributeBase(UBasicAttributeSet::GetShieldAttribute(),FMath::Min(pending->shield,stats->GetMaxShield()));
    }
    if (pawn->TeleportTo(pending->position,pending->facing) && pc)
        pc->SetControlRotation(pending->view);
    if (asc && !pending->weapon.IsNone() && weaponId(pawn)!=pending->weapon)
    {
        FGameplayEventData event;
        event.EventTag=FGameplayTag::RequestGameplayTag(TEXT("Event.ActivateAbility.EquipWeapon"));
        event.Instigator=pawn;
        event.Target=pawn;
        const FName equipTag=pending->weapon==TEXT("Weapon.Magic.Staff") ? FName(TEXT("Weapon.Ranged.Staff")) : pending->weapon;
        event.TargetTags.AddTag(FGameplayTag::RequestGameplayTag(equipTag,false));
        if (!event.TargetTags.IsEmpty())
            asc->HandleGameplayEvent(event.EventTag,&event);
    }
    loadingPawn.Reset();
    pending=nullptr;
}

