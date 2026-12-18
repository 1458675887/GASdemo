#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DemoSaveMenu.generated.h"

class UDemoSaveSubsystem;
class SBox;

UCLASS()
class DEMO_API UDemoSaveMenu : public UUserWidget
{
    GENERATED_BODY()
public:
    void setup(UDemoSaveSubsystem* source, bool readMode);
    void refresh(const FString& message);
    virtual void ReleaseSlateResources(bool releaseChildren) override;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& geometry,const FKeyEvent& key) override;
private:
    enum class EAction { None, Save, Load, Delete };
    TWeakObjectPtr<UDemoSaveSubsystem> saves;
    TSharedPtr<SBox> body;
    int32 selection = 0;
    bool reading = false;
    EAction confirm = EAction::None;
    FString feedback;
    void switchTo(bool load);
    void selectSlot(int32 index);
    void accept();
    void cancel();
    void drawMenu();
    TSharedRef<SWidget> makeRow(int32 index, int32 newest);
};
