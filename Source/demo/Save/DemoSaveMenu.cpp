#include "DemoSaveMenu.h"
#include "DemoSaveGame.h"
#include "DemoSaveSubsystem.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor gold=FLinearColor::FromSRGBColor(FColor(251,208,136));
    const FLinearColor ink=FLinearColor::FromSRGBColor(FColor(18,24,35));
    const FLinearColor muted=FLinearColor::FromSRGBColor(FColor(164,179,197));
    const FLinearColor light=FLinearColor::FromSRGBColor(FColor(241,243,249));
    const FLinearColor coral=FLinearColor::FromSRGBColor(FColor(255,146,146));

    const FSlateBrush* panel(bool accent=false)
    {
        static const FSlateRoundedBoxBrush normal(FLinearColor::White,10.f);
        static const FSlateRoundedBoxBrush selected(FLinearColor::White,10.f,gold,1.6f);
        return accent ? &selected : &normal;
    }

    TSharedRef<SWidget> label(const FString& value,int32 size,FLinearColor color,bool bold=false)
    {
        return SNew(STextBlock).Text(FText::FromString(value))
            .Font(FCoreStyle::GetDefaultFontStyle(bold?TEXT("Bold"):TEXT("Regular"),size))
            .ColorAndOpacity(color);
    }

    TSharedRef<SWidget> button(TSharedRef<SWidget> content,TFunction<void()> action,
        FLinearColor color,bool selected=false,bool enabled=true)
    {
        TSharedPtr<SButton> control;
        auto surface=SNew(SBorder).BorderImage(panel(selected)).BorderBackgroundColor(color)
            .Padding(FMargin(19,10)).VAlign(VAlign_Center)[content];
        SAssignNew(control,SButton).ButtonStyle(FCoreStyle::Get(),TEXT("NoBorder"))
            .IsEnabled(enabled).IsFocusable(false).ContentPadding(0)
            .ClickMethod(EButtonClickMethod::PreciseClick)
            .Cursor(EMouseCursor::Hand)
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill)
            .OnClicked_Lambda([action=MoveTemp(action)](){ action(); return FReply::Handled(); })
            [surface];
        surface->SetBorderBackgroundColor(TAttribute<FSlateColor>::CreateLambda(
            [weak=TWeakPtr<SButton>(control),color]() -> FSlateColor
            {
                auto widget=weak.Pin();
                if (!widget || !widget->IsHovered()) return color;
                return FMath::Lerp(color,FLinearColor::White,widget->IsPressed()?.04f:.12f);
            }));
        return control.ToSharedRef();
    }

    TSharedRef<SWidget> pill(const FString& name,TFunction<void()> action,bool primary=false,bool enabled=true)
    {
        return SNew(SBox).HeightOverride(50).MinDesiredWidth(122)
          [button(SNew(SBox).HAlign(HAlign_Center)[label(name,16,primary?ink:light,true)],
            MoveTemp(action),primary?gold:FLinearColor(.048f,.064f,.094f),false,enabled)];
    }
}

void UDemoSaveMenu::setup(UDemoSaveSubsystem* source,bool readMode)
{
    saves=source;
    reading=readMode;
    SetIsFocusable(true);
    for (int32 i=0;i<source->slotCount;++i)
        if (auto* data=source->slot(i); data && (!source->slot(selection) || data->savedAt>source->slot(selection)->savedAt))
            selection=i;
    if (!reading)
        for (int32 i=0;i<source->slotCount;++i)
            if (!source->occupied(i)) { selection=i; break; }
}

TSharedRef<SWidget> UDemoSaveMenu::RebuildWidget()
{
    auto root=SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(.002f,.005f,.012f,.76f)).Padding(26)
        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
          [SAssignNew(body,SBox).WidthOverride(1020).HeightOverride(586)]];
    drawMenu();
    return root;
}

void UDemoSaveMenu::ReleaseSlateResources(bool releaseChildren)
{
    Super::ReleaseSlateResources(releaseChildren);
    body.Reset();
}

void UDemoSaveMenu::refresh(const FString& message)
{
    feedback=message;
    confirm=EAction::None;
    drawMenu();
}

void UDemoSaveMenu::switchTo(bool load)
{
    if (saves->busy()) return;
    reading=load;
    refresh({});
}

void UDemoSaveMenu::selectSlot(int32 index)
{
    if (saves->busy()) return;
    selection=index;
    refresh({});
}

void UDemoSaveMenu::cancel()
{
    if (saves->busy()) return;
    if (confirm!=EAction::None) refresh({});
    else saves->close();
}

void UDemoSaveMenu::accept()
{
    if (saves->busy()) return;
    if (confirm==EAction::Delete) { saves->erase(selection); return; }
    if (reading && !saves->slot(selection)) return;
    if (confirm==EAction::None && (reading || saves->occupied(selection)))
    {
        confirm=reading?EAction::Load:EAction::Save;
        drawMenu();
        return;
    }
    if (reading) saves->load(selection);
    else saves->save(selection);
}

FReply UDemoSaveMenu::NativeOnPreviewKeyDown(const FGeometry&,const FKeyEvent& event)
{
    if (!saves.IsValid() || event.IsRepeat() || saves->busy()) return FReply::Handled();
    const auto key=event.GetKey();
    if (key==EKeys::Escape || key==EKeys::BackSpace) cancel();
    else if (key==EKeys::J || key==EKeys::K)
    {
        if (reading==(key==EKeys::K)) cancel();
        else switchTo(!reading);
    }
    else if (key==EKeys::Up || key==EKeys::Down)
        selectSlot((selection+(key==EKeys::Up?2:1))%UDemoSaveSubsystem::slotCount);
    else if (key==EKeys::Enter) accept();
    else if (key==EKeys::Delete && saves->occupied(selection))
    {
        confirm=EAction::Delete;
        drawMenu();
    }
    return FReply::Handled();
}

TSharedRef<SWidget> UDemoSaveMenu::makeRow(int32 index,int32 newest)
{
    const bool active=index==selection;
    auto* data=saves->slot(index);
    const bool broken=!data && saves->occupied(index);
    FString heading=data?UDemoSaveSubsystem::mapLabel(data->map):
        (broken?TEXT("存档损坏或版本不兼容"):TEXT("空存档位"));
    FString details=data?FString::Printf(TEXT("等级 %d     /     经验 %d     /     金币 %d"),
        data->level,FMath::FloorToInt(data->experience),data->gold):
        (broken?TEXT("可覆盖或删除此记录"):reading?TEXT("暂无可读取的记录"):TEXT("选择此位置保存当前进度"));
    FString date=data?(data->savedAt+(FDateTime::Now()-FDateTime::UtcNow())).ToString(TEXT("%Y.%m.%d    %H:%M:%S")):FString();
    FString badge=saves->usingBackup(index)?TEXT("已恢复备份"):index==newest?TEXT("最近保存"):TEXT("");
    auto row=SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3,0,25,0)
        [label(FString::Printf(TEXT("%02d"),index+1),27,active?gold:muted,true)]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight()[label(heading,19,broken?coral:light,true)]
          +SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0)[label(details,13,muted)]]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [SNew(SVerticalBox)
          +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[label(badge,13,gold,true)]
          +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,7,0,0)[label(date,13,muted)]];
    return SNew(SBox).HeightOverride(105)
        [button(row,[this,index](){selectSlot(index);},active?FLinearColor(.085f,.081f,.083f):FLinearColor(.031f,.043f,.065f),active)];
}

void UDemoSaveMenu::drawMenu()
{
    if (!body || !saves.IsValid()) return;
    int32 newest=INDEX_NONE;
    auto side=SNew(SVerticalBox);
    side->AddSlot().AutoHeight().Padding(18,8,0,0)[label(TEXT("冒险记录"),24,light,true)];
    side->AddSlot().AutoHeight().Padding(19,5,0,42)[label(TEXT("ARCHIVE    /    03"),12,gold,true)];
    for (bool load : {false,true})
    {
        const bool chosen=load==reading;
        auto line=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[label(load?TEXT("读取游戏"):TEXT("保存游戏"),17,chosen?ink:light,true)]
            +SHorizontalBox::Slot().AutoWidth()[label(load?TEXT("K"):TEXT("J"),16,chosen?ink:muted,true)];
        side->AddSlot().AutoHeight().Padding(0,0,0,10)
            [SNew(SBox).HeightOverride(58)[button(line,[this,load](){switchTo(load);},chosen?gold:FLinearColor(.033f,.046f,.066f))]];
    }
    side->AddSlot().FillHeight(1)[SNullWidget::NullWidget];
    side->AddSlot().AutoHeight().Padding(14,0,0,16)[label(TEXT("↑ ↓  选择    Enter  确认"),12,muted)];
    side->AddSlot().AutoHeight()[pill(TEXT("返回游戏"),[this](){saves->close();},false,!saves->busy())];
    auto main=SNew(SVerticalBox);
    main->AddSlot().AutoHeight()[label(reading?TEXT("读取游戏"):TEXT("保存游戏"),25,light,true)];
    main->AddSlot().AutoHeight().Padding(0,6,0,20)
        [label(reading?TEXT("读取后将重新载入关卡，未保存的进度将丢失。"):TEXT("手动存档  /  保存角色、物品、任务与当前所在位置"),14,muted)];
    for (int32 i=0;i<saves->slotCount;++i)
        if (auto* data=saves->slot(i); data && (newest<0 || data->savedAt>saves->slot(newest)->savedAt)) newest=i;
    for (int32 i=0;i<saves->slotCount;++i)
        main->AddSlot().AutoHeight().Padding(0,0,0,10)[makeRow(i,newest)];
    const bool asking=confirm!=EAction::None;
    FString message=feedback;
    if (asking)
    {
        const TCHAR* warning=confirm==EAction::Delete?TEXT("永久删除存档 %02d 及其备份？"):
            confirm==EAction::Load?TEXT("读取存档 %02d？当前未保存的进度会丢失。"):TEXT("确认使用当前进度覆盖存档 %02d？");
        message=FString(warning).Replace(TEXT("%02d"),*FString::Printf(TEXT("%02d"),selection+1));
    }
    main->AddSlot().FillHeight(1).VAlign(VAlign_Center)[label(message,14,asking?coral:gold)];
    auto footer=SNew(SHorizontalBox);
    if (asking)
        footer->AddSlot().AutoWidth()[pill(TEXT("取消"),[this](){cancel();})];
    else if (saves->occupied(selection))
        footer->AddSlot().AutoWidth()[pill(TEXT("删除存档"),[this](){confirm=EAction::Delete;drawMenu();},false,!saves->busy())];
    footer->AddSlot().FillWidth(1)[SNullWidget::NullWidget];
    const FString action=asking?(confirm==EAction::Delete?TEXT("确认删除"):reading?TEXT("确认读取"):TEXT("确认覆盖")):
        (reading?TEXT("读取存档"):saves->occupied(selection)?TEXT("覆盖存档"):TEXT("新建存档"));
    footer->AddSlot().AutoWidth()[pill(action,[this](){accept();},true,
        !saves->busy() && (!reading || saves->slot(selection)||confirm==EAction::Delete))];
    main->AddSlot().AutoHeight()[footer];
    body->SetContent(SNew(SBorder).BorderImage(panel()).BorderBackgroundColor(ink).Padding(12)
        [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(238)
            [SNew(SBorder).BorderImage(panel()).BorderBackgroundColor(FLinearColor(.009f,.014f,.024f)).Padding(FMargin(14,22))[side]]]
        +SHorizontalBox::Slot().FillWidth(1).Padding(30,16,20,22)[main]]);
}

