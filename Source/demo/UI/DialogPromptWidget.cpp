#include "DialogPromptWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> UDialogPromptWidget::RebuildWidget()
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
		.BorderBackgroundColor(FLinearColor(0.025f, 0.025f, 0.025f, 0.9f))
		.Padding(FMargin(14.f, 7.f))
		.Visibility(EVisibility::HitTestInvisible)
		[
			SNew(STextBlock)
			.Text(promptText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 26))
			.ColorAndOpacity(FSlateColor(FLinearColor::White))
		];
}
