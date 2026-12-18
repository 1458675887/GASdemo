#include "DemoMapWidget.h"
#include "InputHintWidget.h"

#include "../AI/EnemyTargetingComponent.h"
#include "../GameplayAbilitySystem/Character/DialogNpc.h"
#include "../LevelFlow/DemoTeleportPoint.h"
#include "AbilitySystemComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

namespace DemoMap
{
	static const TCHAR* MapWidgetPath = TEXT("/Game/Widgets/Blueprint/Map/WBP_Map.WBP_Map_C");

	FVector2D direction(double degrees)
	{
		const double angle = FMath::DegreesToRadians(degrees);
		return FVector2D(FMath::Sin(angle), -FMath::Cos(angle));
	}

	// Batch the dial, silhouettes and markers into one untextured Slate mesh.
	struct FDial
	{
		const FSlateRenderTransform& transform;
		FVector2D center;
		double radius;
		TArray<FSlateVertex> vertices;
		TArray<SlateIndex> indices;

		void vertex(FVector2D p, FColor color)
		{
			vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
				transform, FVector2f(center + p), FVector2f(0.5f, 0.5f), color));
		}

		void polygon(TConstArrayView<FVector2D> points, FColor color)
		{
			const int32 start = vertices.Num();
			for (const FVector2D& p : points)
			{
				vertex(p, color);
			}
			for (int32 i = 2; i < points.Num(); ++i)
			{
				indices.Append({SlateIndex(start), SlateIndex(start + i - 1), SlateIndex(start + i)});
			}
		}

		void arc(FVector2D origin, double inner, double outer, FColor inside, FColor outside,
			double from = 0, double to = 360, int32 steps = 96)
		{
			for (int32 i = 0; i <= steps; ++i)
			{
				const FVector2D axis = direction(FMath::Lerp(from, to, double(i) / steps));
				const int32 base = vertices.Num();
				vertex(origin + axis * inner, inside);
				vertex(origin + axis * outer, outside);
				if (i)
				{
					indices.Append({SlateIndex(base - 2), SlateIndex(base - 1), SlateIndex(base),
						SlateIndex(base), SlateIndex(base - 1), SlateIndex(base + 1)});
				}
			}
		}

		void dot(FVector2D p, double size, FColor color)
		{
			arc(p, 0, size, color, color, 0, 360, 20);
		}

		void stroke(FVector2D a, FVector2D b, double width, FColor color)
		{
			const FVector2D side = (b - a).GetSafeNormal().GetRotated(90) * width * 0.5;
			const FVector2D quad[] = {a + side, b + side, b - side, a - side};
			polygon(quad, color);
		}

		void diamond(FVector2D p, double size, FColor color)
		{
			const FVector2D points[] = {p + FVector2D(0,-size), p + FVector2D(size,0),
				p + FVector2D(0,size), p + FVector2D(-size,0)};
			polygon(points, color);
		}

		// Clip each convex footprint against the inscribed disk, including floors covering the whole dial.
		void footprint(TArray<FVector2D>& points, FColor color)
		{
			if (!points.ContainsByPredicate([this](const FVector2D& p) { return p.SizeSquared() > radius * radius; }))
			{
				polygon(points, color);
				return;
			}
			TArray<FVector2D> clipped;
			for (int32 i = 0; i < 48 && points.Num() >= 3; ++i)
			{
				const FVector2D normal = direction(i * 7.5);
				clipped.Reset();
				FVector2D a = points.Last();
				double da = FVector2D::DotProduct(a, normal) - radius;
				for (const FVector2D& b : points)
				{
					const double db = FVector2D::DotProduct(b, normal) - radius;
					if ((da > 0) != (db > 0))
					{
						clipped.Add(a + (b - a) * (da / (da - db)));
					}
					if (db <= 0)
					{
						clipped.Add(b);
					}
					a = b;
					da = db;
				}
				Swap(points, clipped);
			}
			polygon(points, color);
		}

		void drawMarker(FVector2D p, bool portal, bool npc)
		{
			const FColor ink(17, 18, 30);
			if (!npc && !portal)
			{
				diamond(p, 7, ink);
				diamond(p, 5, FColor(255, 91, 98));
				return;
			}
			const FColor accent = npc ? FColor(255, 116, 176) : FColor(110, 226, 238);
			const double size = npc ? 18 : 13;
			arc(p, 0, size * 1.5, FColor(0,0,0,150), FColor(0,0,0,0), 0, 360, 32);
			diamond(p, size + 2, ink);
			diamond(p, size, accent);
			diamond(p, size - 3.5, ink);
			if (npc)
			{
				dot(p + FVector2D(0,-3), 4, FColor::White);
				arc(p + FVector2D(0,7), 0, 6, FColor::White, FColor::White, -82, 82, 14);
			}
			else
			{
				arc(p, 3, 6, accent, accent, -125, 125, 20);
				stroke(p + FVector2D(-4,5), p + FVector2D(4,5), 2, accent);
			}
		}

		void arrow(double yaw, FVector2D position)
		{
			const FVector2D forward = direction(yaw);
			const FVector2D side(-forward.Y, forward.X);
			arc(position, 0, 30, FColor(255,187,67,100), FColor(255,187,67,0), 0, 360, 36);
			for (double sign : {-1., 1.})
			{
				const FVector2D outline[] = {position + forward * 19, position + side * sign * 15 - forward * 13, position - forward * 8};
				polygon(outline, FColor(34,21,30));
			}
			for (double sign : {-1., 1.})
			{
				const FVector2D face[] = {position + forward * 14, position + side * sign * 11 - forward * 9, position - forward * 5};
				polygon(face, sign < 0 ? FColor(255,245,185) : FColor(255,189,65));
			}
		}
	};
}

void UDemoMapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	PlayerIcon->SetVisibility(ESlateVisibility::Collapsed);
	// Keep the image slot as a transparent wheel target.
	MapImage->SetBrush(FSlateBrush());
	MapImage->SetRenderOpacity(0.f);
	if (UCanvasPanelSlot* slot = Cast<UCanvasPanelSlot>(MapImage->Slot))
	{
		slot->SetAnchors(FAnchors(1, 0));
		slot->SetAlignment(FVector2D(1, 0));
		slot->SetAutoSize(false);
		slot->SetPosition(FVector2D(-MapScreenMargin.X, MapScreenMargin.Y));
		slot->SetSize(FVector2D(diameter, diameter));
	}
	nextSurvey = 0;
	refreshMap();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimerHandle, this, &UDemoMapWidget::refreshMap, 1.f / 30.f, true);
}

void UDemoMapWidget::NativeDestruct()
{
	if (largeMap && GetGameInstance())
	{
		if (UDemoMapSubsystem* maps = GetGameInstance()->GetSubsystem<UDemoMapSubsystem>())
		{
			maps->closePanel();
		}
	}
	if (UWorld* world = GetWorld())
	{
		world->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
	terrain.Reset();
	markers.Reset();
	Super::NativeDestruct();
}

void UDemoMapWidget::CenterOnPlayer()
{
	if (const APawn* pawn = GetOwningPlayerPawn())
	{
		const FVector location = pawn->GetActorLocation();
		panelOrigin = FVector2D(location.Y, -location.X);
	}
	SetZoom(1.f);
}

void UDemoMapWidget::SetZoom(float InZoom)
{
	CurrentZoom = FMath::Clamp(InZoom, FMath::Max(0.2f, MinZoom), FMath::Max(MaxZoom, MinZoom));
	nextSurvey = 0;
	refreshMap();
}

void UDemoMapWidget::SetInputEnabled(bool bEnabled)
{
	if (MapCanvas && MapImage)
	{
		MapCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		MapImage->SetVisibility(bEnabled ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
	}
}

FVector2D UDemoMapWidget::mapCenter(const FGeometry& geometry) const
{
	if (largeMap)
	{
		return geometry.GetLocalSize() * 0.5;
	}
	return FVector2D(geometry.GetLocalSize().X - MapScreenMargin.X - diameter * 0.5, MapScreenMargin.Y + diameter * 0.5);
}

double UDemoMapWidget::mapRadius(const FGeometry& geometry) const
{
	const FVector2D size = geometry.GetLocalSize();
	return largeMap ? FMath::Max(50., FMath::Min(size.X, size.Y) * 0.425) : diameter * 0.5 - 10;
}

double UDemoMapWidget::visibleRange() const
{
	return FMath::Max(100.f, largeMap ? largeMapRadius : viewRadius) / CurrentZoom;
}

FVector2D UDemoMapWidget::worldCenter(const APawn& pawn) const
{
	const FVector location = pawn.GetActorLocation();
	return largeMap ? panelOrigin : FVector2D(location.Y, -location.X);
}

void UDemoMapWidget::configurePanel(const UInputMappingContext& context, TArray<FKey> toggleKeys)
{
	largeMap = true;
	SetIsFocusable(true);
	closeKeys = MoveTemp(toggleKeys);
	closeKeys.AddUnique(EKeys::Escape);
	for (const FEnhancedActionKeyMapping& mapping : context.GetMappings())
	{
		if (mapping.Action && mapping.Action->GetFName() == TEXT("IA_MapPan"))
		{
			dragKey = mapping.Key;
		}
		if (mapping.Action && mapping.Action->GetFName() == TEXT("IA_MapZoom") && mapping.Key == EKeys::MouseWheelAxis)
		{
			wheelEnabled = true;
		}
	}
	CenterOnPlayer();
}

FReply UDemoMapWidget::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D p = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (largeMap)
	{
		const FVector2D offset = p - mapCenter(Geometry);
		const double radius = mapRadius(Geometry);
		if (wheelEnabled && offset.Size() <= radius)
		{
			const double oldRange = visibleRange();
			CurrentZoom = FMath::Clamp(CurrentZoom * FMath::Pow(1.f + ZoomStep, Event.GetWheelDelta()), MinZoom, MaxZoom);
			panelOrigin += offset * ((oldRange - visibleRange()) / radius);
			nextSurvey = 0;
			refreshMap();
		}
		return FReply::Handled();
	}
	if ((p - mapCenter(Geometry)).Size() > diameter * 0.5)
	{
		return FReply::Unhandled();
	}
	SetZoom(CurrentZoom + Event.GetWheelDelta() * ZoomStep);
	return FReply::Handled();
}

FReply UDemoMapWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!largeMap)
	{
		return Super::NativeOnMouseButtonDown(Geometry, Event);
	}
	dragStart = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (Event.GetEffectingButton() == dragKey && (dragStart - mapCenter(Geometry)).Size() <= mapRadius(Geometry))
	{
		dragging = true;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return FReply::Handled();
}

FReply UDemoMapWidget::NativeOnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return largeMap ? NativeOnMouseButtonDown(Geometry, Event) : Super::NativeOnMouseButtonDoubleClick(Geometry, Event);
}

FReply UDemoMapWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!dragging)
	{
		return Super::NativeOnMouseMove(Geometry, Event);
	}
	const FVector2D position = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	panelOrigin -= (position - dragStart) * (visibleRange() / mapRadius(Geometry));
	dragStart = position;
	refreshMap();
	return FReply::Handled();
}

FReply UDemoMapWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (dragging && Event.GetEffectingButton() == dragKey)
	{
		dragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return largeMap ? FReply::Handled() : Super::NativeOnMouseButtonUp(Geometry, Event);
}

void UDemoMapWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	dragging = false;
	Super::NativeOnMouseCaptureLost(Event);
}

FReply UDemoMapWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (largeMap && closeKeys.Contains(Event.GetKey()))
	{
		if (!Event.IsRepeat())
		{
			GetGameInstance()->GetSubsystem<UDemoMapSubsystem>()->closePanel();
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

void UDemoMapWidget::refreshMap()
{
	if (!IsVisible())
	{
		return;
	}
	const APawn* pawn = GetOwningPlayerPawn();
	if (pawn)
	{
		LastPlayerRelative = ConvertWorldToMap(pawn->GetActorLocation());
		const FVector2D surveyed(lastSurvey.Y, -lastSurvey.X);
		if (GetWorld()->GetTimeSeconds() >= nextSurvey || (surveyed - worldCenter(*pawn)).SizeSquared() > FMath::Square(400.))
		{
			collectSurroundings(*pawn);
		}
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UDemoMapWidget::collectSurroundings(const APawn& pawn)
{
	UWorld* world = GetWorld();
	const FVector2D origin = worldCenter(pawn);
	lastSurvey = FVector(-origin.Y, origin.X, pawn.GetActorLocation().Z);
	nextSurvey = world->GetTimeSeconds() + 0.75;
	terrain.Reset();
	markers.Reset();
	const double range = visibleRange() + 450;
	TArray<FOverlapResult> overlaps;
	world->OverlapMultiByObjectType(overlaps, lastSurvey, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeBox(FVector(range, range, 550)), FCollisionQueryParams(SCENE_QUERY_STAT(Minimap), false, &pawn));
	TSet<const UStaticMeshComponent*> seen;
	for (const FOverlapResult& hit : overlaps)
	{
		const UStaticMeshComponent* mesh = Cast<UStaticMeshComponent>(hit.GetComponent());
		if (!mesh || !mesh->IsVisible() || mesh->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || seen.Contains(mesh))
		{
			continue;
		}
		seen.Add(mesh);
		FVector low, high;
		mesh->GetLocalBounds(low, high);
		const FTransform& transform = mesh->GetComponentTransform();
		const FBox bounds = mesh->GetBounds().GetBox();
		if (bounds.Min.Z > lastSurvey.Z + 150 || bounds.Max.Z < lastSurvey.Z - 500)
		{
			continue;
		}
		FFootprint& shape = terrain.AddDefaulted_GetRef();
		shape.top = bounds.Max.Z;
		const double z = (low.Z + high.Z) * 0.5;
		for (const FVector& corner : {FVector(low.X,low.Y,z), FVector(high.X,low.Y,z),
			FVector(high.X,high.Y,z), FVector(low.X,high.Y,z)})
		{
			const FVector position = transform.TransformPosition(corner);
			shape.corners.Add(FVector2D(position.Y, -position.X));
		}
	}
	terrain.Sort([](const FFootprint& a, const FFootprint& b) { return a.top < b.top; });

	for (TActorIterator<ADemoTeleportPoint> it(world); it; ++it)
	{
		markers.Add(*it);
	}
	for (TActorIterator<ADialogNpc> it(world); it; ++it)
	{
		markers.Add(*it);
	}
	for (TActorIterator<APawn> it(world); it; ++it)
	{
		if (*it != &pawn && it->FindComponentByClass<UEnemyTargetingComponent>())
		{
			markers.Add(*it);
		}
	}
}

int32 UDemoMapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const int32 base = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
	const APawn* pawn = GetOwningPlayerPawn();
	if (!pawn)
	{
		return base;
	}

	const FVector location = pawn->GetActorLocation();
	const FVector2D origin = worldCenter(*pawn);
	const FVector2D zero(0,0);
	const double r = mapRadius(Geometry);
	const double scale = r / visibleRange();
	const FVector2D player = (FVector2D(location.Y, -location.X) - origin) * scale;
	DemoMap::FDial dial{Geometry.GetAccumulatedRenderTransform(), mapCenter(Geometry), r, {}, {}};
	if (largeMap)
	{
		const FVector2D half = Geometry.GetLocalSize() * 0.5;
		const FVector2D background[] = {-half, {half.X,-half.Y}, half, {-half.X,half.Y}};
		dial.polygon(background, FColor(6,11,20,222));
		dial.arc(zero, r + 10, r + 12, FColor(127,168,188,140), FColor(127,168,188,0), 0, 360, 192);
	}
	dial.arc(zero, r, r+10, FColor(5,9,19,225), FColor(5,9,19,0));
	dial.arc(zero, 0, r, FColor(19,22,31,246), FColor(10,13,22,228));
	TArray<FVector2D> points;
	for (const FFootprint& shape : terrain)
	{
		points.Reset();
		for (const FVector2D& corner : shape.corners)
		{
			points.Add((corner - origin) * scale);
		}
		const bool raised = shape.top > location.Z - 35;
		dial.footprint(points, raised ? FColor(82,86,96) : FColor(39,43,52));
		if (raised && points.Num() >= 3)
		{
			for (int32 i = 0; i < points.Num(); ++i)
			{
				dial.stroke(points[i], points[(i+1) % points.Num()], 1.4, FColor(156,167,179,110));
			}
		}
	}

	// World-aligned 5 m grid and a softly fading view cone.
	const double step = 500 * scale;
	for (int32 axis = 0; axis < 2; ++axis)
	{
		for (double d = -FMath::Fmod(origin[axis] * scale, step) - FMath::CeilToDouble(r / step) * step; d <= r; d += step)
		{
			if (d < -r) continue;
			const double span = FMath::Sqrt(FMath::Max(0., r*r - d*d));
			if (span < 1) continue;
			const FVector2D a = axis ? FVector2D(span,d) : FVector2D(d,span);
			const FVector2D b = axis ? FVector2D(-span,d) : FVector2D(d,-span);
			dial.stroke(a, b, 1., FColor(183,200,216,22));
		}
	}
	const double yaw = pawn->GetViewRotation().Yaw;
	const double cone = largeMap ? FMath::Min(r * 0.42, r - player.Size()) : r;
	if (cone > 0)
	{
		dial.arc(player, 0, cone, FColor(255,234,170,66), FColor(255,229,167,0), yaw-40, yaw+40, 28);
	}
	dial.arc(zero, r*0.60, r, FColor(6,10,20,0), FColor(6,10,20,155));

	static const FGameplayTag dead = FGameplayTag::RequestGameplayTag(TEXT("State.Dead"));
	for (const TWeakObjectPtr<AActor>& entry : markers)
	{
		const AActor* actor = entry.Get();
		if (!actor || actor->IsHidden()) continue;
		const FVector position = actor->GetActorLocation();
		FVector2D p = (FVector2D(position.Y,-position.X) - origin) * scale;
		const bool portal = actor->IsA<ADemoTeleportPoint>();
		const bool npc = actor->IsA<ADialogNpc>();
		if (largeMap)
		{
			if (p.Size() > r - (npc ? 22. : 16.))
			{
				continue;
			}
		}
		else if (portal || npc)
		{
			const double distance = FMath::Clamp(p.Size(), npc ? 34. : 30., r - (npc ? 22. : 18.));
			p = p.GetSafeNormal() * distance;
		}
		else if (p.Size() > r - 7)
		{
			continue;
		}
		const UAbilitySystemComponent* asc = actor->FindComponentByClass<UAbilitySystemComponent>();
		if (asc && asc->HasMatchingGameplayTag(dead)) continue;
		dial.drawMarker(p, portal, npc);
	}

	dial.arc(zero, r-1, r+4, FColor(13,19,30,250), FColor(21,27,39,240));
	dial.arc(zero, r+2, r+4, FColor(70,89,110,0), FColor(148,170,194,180));
	dial.arc(zero, r+4, r+6, FColor(148,170,194,180), FColor(70,89,110,0));
	dial.arc(zero, r-3, r-1, FColor(133,158,178,0), FColor(133,158,178,140));
	for (int32 i = 0; i < 48; ++i)
	{
		const FVector2D axis = DemoMap::direction(i * 7.5);
		const bool major = i % 6 == 0;
		dial.stroke(axis * (r - (major ? 9 : 5)), axis * (r-1), major ? 3 : 2, FColor(201,217,229,major ? 210 : 100));
	}
	const FVector2D north[] = {{-6,-r+3},{0,-r-6},{6,-r+3}};
	dial.polygon(north, FColor(249,126,114));
	if (player.Size() < r - 18)
	{
		dial.arrow(bRotateIconWithPawn ? pawn->GetActorRotation().Yaw : 0, player);
	}
	const FSlateBrush* white = FCoreStyle::Get().GetBrush("WhiteBrush");
	FSlateDrawElement::MakeCustomVerts(Elements, base+1, white->GetRenderingResource(FVector2f(1,1),1.f),
		dial.vertices, dial.indices, nullptr, 0, 0);
	if (largeMap)
	{
		const FSlateFontInfo font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15);
		const TCHAR* labels[] = {TEXT("N"), TEXT("E"), TEXT("S"), TEXT("W")};
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D pos = dial.center + DemoMap::direction(i * 90.) * (r + 30.) - FVector2D(7, 12);
			FSlateDrawElement::MakeText(Elements, base+2, Geometry.ToPaintGeometry(FVector2f(24,24),
				FSlateLayoutTransform(FVector2f(pos))), FString(labels[i]), font, ESlateDrawEffect::None,
				i == 0 ? FLinearColor(1.f,0.32f,0.25f) : FLinearColor(0.78f,0.85f,0.92f));
		}
	}
	return base+2;
}

FVector2D UDemoMapWidget::ConvertWorldToMap(FVector WorldPos) const
{
	// 世界 Y -> 地图横轴，世界 X -> 地图纵轴（俯视），纵轴要做一次翻转，因为 UMG 的 Y 轴朝下。
	const float SafeSizeX = FMath::Max(MapWorldSize.X, 1.f);
	const float SafeSizeY = FMath::Max(MapWorldSize.Y, 1.f);

	const float RelativeX = (WorldPos.Y - MapWorldOrigin.Y) / SafeSizeY;
	const float RelativeY = 1.f - (WorldPos.X - MapWorldOrigin.X) / SafeSizeX;

	return FVector2D(
		FMath::Clamp(RelativeX, 0.f, 1.f),
		FMath::Clamp(RelativeY, 0.f, 1.f));
}

void UDemoMapSubsystem::ShowMap(APlayerController* PlayerController)
{
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}
	bindToggle(*PlayerController);
	if (!IsValid(hints) || hints->GetOwningPlayer() != PlayerController || !hints->IsInViewport())
	{
		if (IsValid(hints))
		{
			hints->RemoveFromParent();
		}
		hints = CreateWidget<UInputHintWidget>(PlayerController);
		if (hints)
		{
			hints->AddToViewport(150);
		}
	}
	if (panel && panel->GetOwningPlayer() != PlayerController)
	{
		closePanel();
	}
	if (MapWidget && (MapWidget->GetOwningPlayer() != PlayerController || !MapWidget->IsInViewport()))
	{
		MapWidget->RemoveFromParent();
		MapWidget = nullptr;
	}
	if (!MapWidget)
	{
		UClass* WidgetClass = LoadClass<UDemoMapWidget>(nullptr, DemoMap::MapWidgetPath);
		if (!WidgetClass)
		{
			UE_LOG(LogTemp, Error, TEXT("[DemoMap] 找不到 /Game/Widgets/Blueprint/Map/WBP_Map"));
			return;
		}

		MapWidget = CreateWidget<UDemoMapWidget>(PlayerController, WidgetClass);
		if (!MapWidget)
		{
			UE_LOG(LogTemp, Error, TEXT("[DemoMap] WBP_Map 创建失败"));
			return;
		}

		MapWidget->AddToPlayerScreen(0);
	}

	MapWidget->SetVisibility(IsMapPanelOpen() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	MapWidget->SetInputEnabled(bInteractive);
	MapWidget->CenterOnPlayer();
}

void UDemoMapSubsystem::bindToggle(APlayerController& controller)
{
	UEnhancedInputComponent* input = Cast<UEnhancedInputComponent>(controller.InputComponent);
	if (!input || input == boundInput.Get())
	{
		return;
	}
	if (boundInput.IsValid())
	{
		boundInput->RemoveBindingByHandle(toggleHandle);
	}
	toggleAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/GameplayAbilitySystem/Input/IA_Map.IA_Map"));
	if (toggleAction)
	{
		boundInput = input;
		toggleHandle = input->BindAction(toggleAction, ETriggerEvent::Started, this, &UDemoMapSubsystem::togglePanel).GetHandle();
	}
}

void UDemoMapSubsystem::togglePanel()
{
	if (IsValid(MapWidget))
	{
		ToggleMap(MapWidget->GetOwningPlayer());
	}
}

void UDemoMapSubsystem::ShowMapPanel(APlayerController* PlayerController)
{
	if (!PlayerController || !PlayerController->IsLocalController() || IsMapPanelOpen() || PlayerController->bShowMouseCursor)
	{
		return;
	}
	if (!IsValid(MapWidget) || MapWidget->GetOwningPlayer() != PlayerController || !MapWidget->IsInViewport())
	{
		ShowMap(PlayerController);
	}
	auto* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer());
	panelContext = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/GameplayAbilitySystem/Input/IMC_MapUI.IMC_MapUI"));
	if (!input || !panelContext || !toggleAction || !IsValid(MapWidget))
	{
		return;
	}
	panel = CreateWidget<UDemoMapWidget>(PlayerController, MapWidget->GetClass());
	if (!panel)
	{
		return;
	}
	panel->configurePanel(*panelContext, input->QueryKeysMappedToAction(toggleAction));
	panel->SetVisibility(ESlateVisibility::Visible);
	// The HUD uses the viewport layer, which sits above player-screen widgets.
	panel->AddToViewport(120);
	if (!panel->IsInViewport())
	{
		panel = nullptr;
		return;
	}
	MapWidget->SetVisibility(ESlateVisibility::Collapsed);
	input->AddMappingContext(panelContext, 110);
	PlayerController->FlushPressedKeys();
	PlayerController->bShowMouseCursor = true;
	FInputModeUIOnly mode;
	mode.SetWidgetToFocus(panel->TakeWidget());
	mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PlayerController->SetInputMode(mode);
}

void UDemoMapSubsystem::closePanel()
{
	if (!panel)
	{
		return;
	}
	UDemoMapWidget* closing = panel;
	panel = nullptr;
	if (APlayerController* controller = closing->GetOwningPlayer())
	{
		if (auto* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(controller->GetLocalPlayer()))
		{
			input->RemoveMappingContext(panelContext);
		}
		controller->bShowMouseCursor = false;
		controller->SetInputMode(FInputModeGameOnly());
	}
	if (closing->IsInViewport())
	{
		closing->RemoveFromParent();
	}
	if (IsValid(MapWidget))
	{
		MapWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
}

void UDemoMapSubsystem::HideMap()
{
	closePanel();
	if (MapWidget)
	{
		MapWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDemoMapSubsystem::ToggleMap(APlayerController* PlayerController)
{
	if (IsMapPanelOpen())
	{
		closePanel();
	}
	else
	{
		ShowMapPanel(PlayerController);
	}
}

void UDemoMapSubsystem::SetMapInteractive(bool bInInteractive)
{
	bInteractive = bInInteractive;
	if (MapWidget)
	{
		MapWidget->SetInputEnabled(bInteractive);
	}
}

bool UDemoMapSubsystem::IsMapVisible() const
{
	return IsMapPanelOpen() || (IsValid(MapWidget) && MapWidget->IsInViewport() && MapWidget->IsVisible());
}

void UDemoMapSubsystem::Deinitialize()
{
	if (IsValid(hints))
	{
		hints->RemoveFromParent();
		hints = nullptr;
	}
	closePanel();
	if (boundInput.IsValid())
	{
		boundInput->RemoveBindingByHandle(toggleHandle);
	}
	if (MapWidget)
	{
		MapWidget->RemoveFromParent();
		MapWidget = nullptr;
	}
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// UDemoMapLibrary
// ---------------------------------------------------------------------------

namespace DemoMap
{
	static UDemoMapSubsystem* GetSubsystem(APlayerController* PlayerController)
	{
		if (!PlayerController)
		{
			UE_LOG(LogTemp, Warning, TEXT("[DemoMap] PlayerController 为空，ShowMap 被忽略"));
			return nullptr;
		}

		UGameInstance* GameInstance = PlayerController->GetGameInstance();
		UDemoMapSubsystem* Subsystem = GameInstance ? GameInstance->GetSubsystem<UDemoMapSubsystem>() : nullptr;
		if (!Subsystem)
		{
			UE_LOG(LogTemp, Error, TEXT("[DemoMap] 取不到 UDemoMapSubsystem"));
		}
		return Subsystem;
	}
}

void UDemoMapLibrary::ShowMap(APlayerController* PlayerController)
{
	if (UDemoMapSubsystem* Subsystem = DemoMap::GetSubsystem(PlayerController))
	{
		Subsystem->ShowMap(PlayerController);
	}
}

void UDemoMapLibrary::showMapPanel(APlayerController* playerController)
{
	if (UDemoMapSubsystem* Subsystem = DemoMap::GetSubsystem(playerController))
	{
		Subsystem->ShowMapPanel(playerController);
	}
}

void UDemoMapLibrary::HideMap(APlayerController* PlayerController)
{
	if (UDemoMapSubsystem* Subsystem = DemoMap::GetSubsystem(PlayerController))
	{
		Subsystem->HideMap();
	}
}

void UDemoMapLibrary::ToggleMap(APlayerController* PlayerController)
{
	if (UDemoMapSubsystem* Subsystem = DemoMap::GetSubsystem(PlayerController))
	{
		Subsystem->ToggleMap(PlayerController);
	}
}

void UDemoMapLibrary::SetMapInteractive(APlayerController* PlayerController, bool bInteractive)
{
	if (UDemoMapSubsystem* Subsystem = DemoMap::GetSubsystem(PlayerController))
	{
		Subsystem->SetMapInteractive(bInteractive);
	}
}

bool UDemoMapLibrary::IsMapVisible(APlayerController* PlayerController)
{
	if (UDemoMapSubsystem* Subsystem = DemoMap::GetSubsystem(PlayerController))
	{
		return Subsystem->IsMapVisible();
	}
	return false;
}
