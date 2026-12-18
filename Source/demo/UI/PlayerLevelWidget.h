#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerLevelWidget.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;

UCLASS(Abstract, Blueprintable)
class DEMO_API UPlayerLevelWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void bindAttributes(UAbilitySystemComponent* owner);
    void showGain(int32 amount);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<class UButton> resetButton;
    UPROPERTY(Transient)
    TObjectPtr<class UTextBlock> resetLabel;
    FTimerHandle confirmation;
    bool confirming = false;
    UFUNCTION()
    void requestReset();
    void clearConfirmation();
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> levelText;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> progressText;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UTextBlock> gainText;
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<class UProgressBar> progressBar;

    UPROPERTY(EditDefaultsOnly, Category="Experience", meta=(ClampMin="0.1"))
    float gainDuration = 5.f;

    TWeakObjectPtr<UAbilitySystemComponent> asc;
    TWeakObjectPtr<UUserWidget> talents;
    FTimerHandle timeout;
    void changed(const FOnAttributeChangeData& data);
    void refresh();
    void expire();
    void updateVisibility(ESlateVisibility ignored = ESlateVisibility::Visible);
    void added(UWidget* widget, ULocalPlayer* local);
    void removed(UWidget* widget);
};
