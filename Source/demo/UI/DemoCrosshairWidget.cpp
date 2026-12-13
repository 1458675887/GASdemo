#include "DemoCrosshairWidget.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"

TSharedRef<SWidget> UDemoCrosshairWidget::RebuildWidget()
{
	if (GetRootWidget())
	{
		return Super::RebuildWidget();
	}

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(size).HeightOverride(lineThickness)
			[
				SNew(SImage).Image(WhiteBrush)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(lineThickness).HeightOverride(size)
			[
				SNew(SImage).Image(WhiteBrush)
			]
		];
}
