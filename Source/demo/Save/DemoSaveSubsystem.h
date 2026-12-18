#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DemoSaveSubsystem.generated.h"

class UDemoSaveGame;
class UDemoSaveMenu;

UCLASS()
class DEMO_API UDemoSaveSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 slotCount = 3;
    void bindInput(class UEnhancedInputComponent* input, APlayerController* pc);
    void open(bool loading);
    void close();
    void save(int32 index);
    void load(int32 index);
    void erase(int32 index);
    void preparePlayer(APlayerController* pc);
    void finishRestore(APawn* pawn);
    const UDemoSaveGame* slot(int32 index) const;
    bool occupied(int32 index) const;
    bool usingBackup(int32 index) const { return recovered.IsValidIndex(index) && recovered[index]; }
    bool busy() const { return writing || pending != nullptr; }
    static FString mapLabel(const FString& map);
    virtual void Deinitialize() override;
private:
    UPROPERTY(Transient) TObjectPtr<UDemoSaveMenu> menu;
    UPROPERTY(Transient) TArray<TObjectPtr<UDemoSaveGame>> slots;
    UPROPERTY(Transient) TObjectPtr<UDemoSaveGame> pending;
    UPROPERTY(Transient) TObjectPtr<class UInputMappingContext> context;
    TWeakObjectPtr<APawn> loadingPawn;
    TArray<bool> existing;
    TArray<bool> recovered;
    bool writing = false;
    bool pausedHere = false;
    void scan();
    void status(const FString& message);
    void writeComplete(bool success);
    UDemoSaveGame* capture(APlayerController* pc);
};
