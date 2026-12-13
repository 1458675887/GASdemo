#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "AstroQuestRowBinder.generated.h"

class UAstroQuestWidget;

/** 卡片按钮回调。UButton::OnClicked 只能绑 UFUNCTION。 */
UCLASS()
class UAstroQuestRowBinder : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UAstroQuestWidget> Owner;

	FName QuestId;

	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleAccept();

	UFUNCTION()
	void HandleClaim();
};
