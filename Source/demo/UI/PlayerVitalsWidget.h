#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerVitalsWidget.generated.h"

UCLASS(Abstract, Blueprintable)
class DEMO_API UPlayerVitalsWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	UPROPERTY(EditDefaultsOnly, Category="Vitals")
	FLinearColor healthTint = FLinearColor::White;
	UPROPERTY(EditDefaultsOnly, Category="Vitals")
	FLinearColor shieldTint = FLinearColor(.002f, .79f, 1.f);
	UPROPERTY(EditDefaultsOnly, Category="Vitals")
	FLinearColor staminaTint = FLinearColor(.07036f, 1.f, .177888f);

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual int32 NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& cullingRect,
		FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const override;

private:
	TWeakObjectPtr<class UAbilitySystemComponent> asc;
	void changed(const struct FOnAttributeChangeData& change);
	void refresh();
	float healthRatio = 0.f;
	float shieldRatio = 0.f;
	float staminaRatio = 0.f;
	FString healthText;
};
