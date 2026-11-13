#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AstroInventoryTypes.h"
#include "AstroInventorySlotWidget.generated.h"

class UAstroInventoryWidget;
class UBorder;
class UImage;
class UTextBlock;

UCLASS()
class ASTROINVENTORY_API UAstroInventorySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Configure(UAstroInventoryWidget* InOwner, const FAstroDisplaySlot& InData, bool bInShopSlot);
	void RefreshSelection() { RefreshAppearance(); }

	int32 GetDataIndex() const { return Data.SlotIndex; }
	bool IsShopSlot() const { return bShopSlot; }

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

private:
	UPROPERTY()
	TObjectPtr<UAstroInventoryWidget> OwnerWidget;

	UPROPERTY()
	TObjectPtr<UBorder> RootBorder;

	UPROPERTY()
	TObjectPtr<UImage> IconImage;

	UPROPERTY()
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StockText;

	UPROPERTY()
	TObjectPtr<UBorder> RarityBar;

	FAstroDisplaySlot Data;
	bool bShopSlot = false;

	void RefreshAppearance();
};
