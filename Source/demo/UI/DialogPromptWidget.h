#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DialogPromptWidget.generated.h"

UCLASS()
class DEMO_API UDialogPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	FText promptText;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
