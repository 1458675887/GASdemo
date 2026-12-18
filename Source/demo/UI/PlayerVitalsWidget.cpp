#include "PlayerVitalsWidget.h"
#include "../GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "GameFramework/Pawn.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	TArray<FGameplayAttribute> vitalAttributes()
	{
		using Stats = UBasicAttributeSet;
		return {Stats::GetHealthAttribute(), Stats::GetMaxHealthAttribute(), Stats::GetShieldAttribute(),
			Stats::GetMaxShieldAttribute(), Stats::GetStaminaAttribute(), Stats::GetMaxStaminaAttribute()};
	}
}

void UPlayerVitalsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (WidgetTree && WidgetTree->RootWidget)
		WidgetTree->RootWidget->SetVisibility(ESlateVisibility::Hidden);
	asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwningPlayerPawn());
	if (asc.IsValid())
		for (const auto& attribute : vitalAttributes())
			asc->GetGameplayAttributeValueChangeDelegate(attribute).AddUObject(this, &ThisClass::changed);
	refresh();
}

void UPlayerVitalsWidget::NativeDestruct()
{
	if (asc.IsValid())
		for (const auto& attribute : vitalAttributes())
			asc->GetGameplayAttributeValueChangeDelegate(attribute).RemoveAll(this);
	asc.Reset();
	Super::NativeDestruct();
}

void UPlayerVitalsWidget::changed(const FOnAttributeChangeData&)
{
	refresh();
}

void UPlayerVitalsWidget::refresh()
{
	const auto* stats = asc.IsValid() ? asc->GetSet<UBasicAttributeSet>() : nullptr;
	if (!stats)
		return;
	const auto fraction = [](float value, float maximum)
	{
		return maximum > 0 ? FMath::Clamp(value / maximum, 0.f, 1.f) : 0.f;
	};
	healthRatio = fraction(stats->GetHealth(), stats->GetMaxHealth());
	shieldRatio = fraction(stats->GetShield(), stats->GetMaxShield());
	staminaRatio = fraction(stats->GetStamina(), stats->GetMaxStamina());
	healthText = FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(stats->GetHealth()), FMath::CeilToInt(stats->GetMaxHealth()));
	InvalidateLayoutAndVolatility();
}

int32 UPlayerVitalsWidget::NativePaint(const FPaintArgs& args, const FGeometry& geometry, const FSlateRect& cullingRect,
	FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const
{
	const int32 base = Super::NativePaint(args, geometry, cullingRect, elements, layer, style, enabled);
	const auto size = geometry.GetLocalSize();
	const float width = size.X;
	const float center = size.Y * .34f;
	if (width < 48.f)
		return base;
	TArray<FSlateVertex> vertices;
	TArray<SlateIndex> indices;
	auto strip = [&](float x, float y, float length, float height, FLinearColor color)
	{
		if (length < .2f)
			return;
		const float bevel = FMath::Min(height * .42f, length * .5f);
		const float half = height * .5f;
		const SlateIndex first = vertices.Num();
		for (const auto p : {FVector2f(x,y), FVector2f(x+bevel,y-half), FVector2f(x+length-bevel,y-half),
			FVector2f(x+length,y), FVector2f(x+length-bevel,y+half), FVector2f(x+bevel,y+half)})
			vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(geometry.GetAccumulatedRenderTransform(),
				p, FVector2f(.5f,.5f), color.ToFColor(true)));
		for (int i = 1; i <= 4; ++i)
		{
			indices.Add(first);
			indices.Add(first+i);
			indices.Add(first+i+1);
		}
	};
	const FLinearColor ink(.004f,.005f,.009f);
	auto track = [&](float y, float h, float fraction, FLinearColor tint)
	{
		strip(0, y+1, width, h+2, FLinearColor(0,0,0,.45f));
		strip(0, y, width, h, ink);
		strip(3, y, width-6, h-5, FLinearColor(.022f,.028f,.045f));
		strip(3, y, (width-6)*fraction, h-5, tint);
	};
	track(center, 18.f, healthRatio, healthTint);
	strip(3, center, (width-6)*shieldRatio, 13.f, shieldTint);
	track(center+25.f, 12.f, staminaRatio, staminaTint);
	const auto* brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	FSlateDrawElement::MakeCustomVerts(elements, base+1, brush->GetRenderingResource(FVector2f(1,1),1.f),
		vertices, indices, nullptr, 0, 0);

	const auto label = IsDesignTime() ? FString(TEXT("100 / 100")) : healthText;
	auto font = FCoreStyle::GetDefaultFontStyle(TEXT("BoldItalic"), 19);
	font.OutlineSettings.OutlineSize = 3;
	font.OutlineSettings.OutlineColor = ink;
	auto measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f extent(measure->Measure(label, font));
	const FVector2f offset((width-extent.X)*.5f, center-extent.Y*.5f);
	FSlateDrawElement::MakeText(elements, base+2, geometry.ToPaintGeometry(extent, FSlateLayoutTransform(offset)),
		label, font, ESlateDrawEffect::None, FLinearColor(.86f,.87f,.89f));
	return base+2;
}
