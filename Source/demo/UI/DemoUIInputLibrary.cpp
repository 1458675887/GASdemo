#include "DemoUIInputLibrary.h"
#include "Blueprint/UserWidget.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"

bool UDemoUIInputLibrary::matchesActionKey(UUserWidget* widget, const FKeyEvent& event, const UInputAction* action)
{
    if (!widget || !action || event.IsRepeat())
        return false;
    auto* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(widget->GetOwningLocalPlayer());
    return input && input->QueryKeysMappedToAction(action).Contains(event.GetKey());
}
