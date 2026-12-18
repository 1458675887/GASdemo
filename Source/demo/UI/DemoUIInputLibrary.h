#pragma once

#include "CoreMinimal.h"
#include "Input/Events.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DemoUIInputLibrary.generated.h"

class UInputAction;
class UUserWidget;

UCLASS()
class DEMO_API UDemoUIInputLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="Input|UI", meta=(DefaultToSelf="widget"))
    static bool matchesActionKey(UUserWidget* widget, const FKeyEvent& event, const UInputAction* action);
};
