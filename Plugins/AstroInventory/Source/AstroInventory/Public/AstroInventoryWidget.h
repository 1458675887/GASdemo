#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "AstroInventoryWidget.generated.h"

class AAstroInventoryManagerBase;
class UAudioComponent;
class UButton;
class UHorizontalBox;
class UImage;
class UOverlay;
class UTextBlock;
class UUniformGridPanel;

UCLASS(BlueprintType)
class ASTROINVENTORY_API UAstroInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetManager(AAstroInventoryManagerBase* InManager, EAstroInventoryImplementation InImplementation);
	void OpenPanel();
	void RefreshAll();

	void HandleSlotClicked(const FAstroDisplaySlot& DisplaySlot, bool bFromShop);
	void HandleSlotDropped(int32 FromIndex, int32 ToIndex);
	bool CanDragInventorySlots() const { return InventoryFilter == EAstroItemCategory::All; }
	bool IsSlotSelected(FName ItemId, bool bFromShop) const { return SelectedItemId == ItemId && bSelectedFromShop == bFromShop; }

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY()
	TObjectPtr<AAstroInventoryManagerBase> Manager;

	UPROPERTY()
	TObjectPtr<UUniformGridPanel> ShopGrid;

	UPROPERTY()
	TObjectPtr<UUniformGridPanel> InventoryGrid;

	UPROPERTY()
	TObjectPtr<UTextBlock> GoldText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ImplementationText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailNameText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailDescriptionText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailStatsText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailPriceText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ActionButtonText;

	UPROPERTY()
	TObjectPtr<UButton> ActionButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> ToastText;

	UPROPERTY()
	TObjectPtr<UOverlay> ToastOverlay;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> ShopTabButtons;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> InventoryTabButtons;

	EAstroInventoryImplementation Implementation = EAstroInventoryImplementation::Blueprint;
	EAstroItemCategory ShopFilter = EAstroItemCategory::All;
	EAstroItemCategory InventoryFilter = EAstroItemCategory::All;
	FName SelectedItemId;
	bool bSelectedFromShop = true;
	FTimerHandle ToastTimer;

	void BuildLayout();
	UButton* BuildTabButton(UHorizontalBox* Parent, const FText& Label);
	void RefreshShopGrid();
	void RefreshInventoryGrid();
	void RefreshTabs();
	void RefreshDetail();
	void SelectShopCategory(EAstroItemCategory Category);
	void SelectInventoryCategory(EAstroItemCategory Category);
	void ShowToast(const FText& Message, bool bSuccess);
	void PlayFeedbackSound(bool bSuccess, bool bSelling = false);

	UFUNCTION() void OnShopAll();
	UFUNCTION() void OnShopWeapon();
	UFUNCTION() void OnShopArmor();
	UFUNCTION() void OnShopPotion();
	UFUNCTION() void OnShopMaterial();
	UFUNCTION() void OnInventoryAll();
	UFUNCTION() void OnInventoryWeapon();
	UFUNCTION() void OnInventoryArmor();
	UFUNCTION() void OnInventoryPotion();
	UFUNCTION() void OnInventoryMaterial();
	UFUNCTION() void OnSortClicked();
	UFUNCTION() void OnActionClicked();
	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void HideToast();
};
