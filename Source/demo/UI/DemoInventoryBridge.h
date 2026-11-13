#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "AstroInventoryTypes.h"
#include "DemoInventoryBridge.generated.h"

class AAstroInventoryManagerBase;
class UAstroInventoryWidget;
class APlayerController;

/**
 * 背包 / 商店的系统级入口。
 * 负责按需创建 AstroInventory 的 Manager 与 WBP_InventoryPanel，并处理好输入模式与鼠标光标。
 */
UCLASS()
class DEMO_API UDemoInventorySubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void OpenInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void CloseInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory")
	void ToggleInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "Demo Inventory")
	bool IsInventoryOpen() const { return bInventoryOpen; }

	// FTickableGameObject：仅用于捕捉面板内部关闭按钮（它只把自己设为 Collapsed）。
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bInventoryOpen; }
	virtual UWorld* GetTickableGameObjectWorld() const override;

	virtual void Deinitialize() override;

private:
	void EnsureInventoryWidget();
	void ApplyUIInputMode(APlayerController* PlayerController);
	void ApplyGameplayInputMode(APlayerController* PlayerController);

	UPROPERTY()
	TObjectPtr<AAstroInventoryManagerBase> Manager;

	UPROPERTY()
	TObjectPtr<UAstroInventoryWidget> InventoryWidget;

	TWeakObjectPtr<APlayerController> CachedPlayerController;

	EAstroInventoryImplementation CachedImplementation = EAstroInventoryImplementation::Blueprint;
	bool bInventoryOpen = false;
};

/** 给蓝图用的便捷入口，内部转发到 UDemoInventorySubsystem。 */
UCLASS()
class DEMO_API UDemoInventoryLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static void OpenInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static void CloseInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static void ToggleInventory(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "Demo Inventory", meta = (DefaultToSelf = "PlayerController"))
	static bool IsInventoryOpen(APlayerController* PlayerController);
};
