#include "DemoMapWidget.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace DemoMap
{
	static const TCHAR* MapWidgetPath = TEXT("/Game/UI/Map/WBP_Map.WBP_Map_C");
}

// ---------------------------------------------------------------------------
// UDemoMapWidget
// ---------------------------------------------------------------------------

void UDemoMapWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!MapCanvas || !MapImage || !PlayerIcon)
	{
		UE_LOG(LogTemp, Error, TEXT("[DemoMap] WBP_Map 缺少 MapCanvas / MapImage / PlayerIcon 中的某一个"));
		return;
	}

	// 小地图的显示范围由 MapCanvas（350x300 的 SizeBox 内）自己裁切，控件本身铺满屏幕。
	MapCanvas->SetClipping(EWidgetClipping::ClipToBounds);
	MapImage->SetClipping(EWidgetClipping::Inherit);

	UE_LOG(LogTemp, Log, TEXT("[DemoMap] NativeConstruct 完成"));

	// 地图从画布左上角开始铺，缩放到从左上角往外长；图标 pivot 在自身中心方便旋转。
	MapImage->SetRenderTransformPivot(FVector2D(0.f, 0.f));
	PlayerIcon->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	ApplyMapTransform();

	// NativeTick 在这个控件上不会被调用（SObjectWidget 的 CanTick 为 false），用定时器驱动刷新。
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			RefreshTimerHandle, this, &UDemoMapWidget::RefreshFromPlayer, 0.05f, true);
	}
}

void UDemoMapWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}

	Super::NativeDestruct();
}

FVector2D UDemoMapWidget::GetBaseMapSize() const
{
	if (MapImage)
	{
		const FVector2D LocalSize = MapImage->GetCachedGeometry().GetLocalSize();
		if (!LocalSize.IsNearlyZero())
		{
			return LocalSize;
		}

		const FVector2D BrushSize = MapImage->GetBrush().ImageSize;
		if (!BrushSize.IsNearlyZero())
		{
			return BrushSize;
		}
	}
	return FVector2D(350.f, 300.f);
}

void UDemoMapWidget::ApplyMapTransform()
{
	if (!MapImage)
	{
		return;
	}
	MapImage->SetRenderScale(FVector2D(CurrentZoom, CurrentZoom));
	MapImage->SetRenderTranslation(MapDockPos + PanOffset);
}

void UDemoMapWidget::CenterOnPlayer()
{
	CurrentZoom = 1.f;
	PanOffset = FVector2D::ZeroVector;
	ApplyMapTransform();
}

void UDemoMapWidget::SetZoom(float InZoom)
{
	CurrentZoom = FMath::Clamp(InZoom, MinZoom, MaxZoom);
	ApplyMapTransform();
}

void UDemoMapWidget::SetInputEnabled(bool bEnabled)
{
	if (!MapCanvas)
	{
		return;
	}

	// 关键：CanvasPanel 自己是铺满屏幕的，设成 Visible 会把整屏的鼠标点击都吃掉
	// （顺带还会让拖拽逻辑在全屏范围内触发，地图就会跟着鼠标跑）。
	// SelfHitTestInvisible = 自己不参与 HitTest，但子控件（地图/图标）参与。
	MapCanvas->SetVisibility(bEnabled
		? ESlateVisibility::SelfHitTestInvisible
		: ESlateVisibility::HitTestInvisible);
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

void UDemoMapWidget::RefreshFromPlayer()
{
	if (!MapCanvas || !MapImage || !PlayerIcon)
	{
		return;
	}

	APlayerController* PlayerController = GetOwningPlayer();
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;

	// 位置全部由代码按「控件自身尺寸」算出来，不依赖画布槽的锚点/偏移，
	// 这样面板开关、DPI 变化、视口尺寸变化都不会让地图跑到别处去。
	const FVector2D BaseSize = GetBaseMapSize();
	const FVector2D CanvasSize = MapCanvas->GetCachedGeometry().GetLocalSize();
	if (!CanvasSize.IsNearlyZero())
	{
		MapDockPos = FVector2D(CanvasSize.X - BaseSize.X - MapScreenMargin.X, MapScreenMargin.Y);
	}
	ApplyMapTransform();

	// 临时诊断：尺寸/位置变化时打一条，方便确认是哪个量在变。
	const FVector2D MapAbsPos = MapImage->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector);
	if (!CanvasSize.Equals(LastLoggedCanvasSize, 1.f) || !MapAbsPos.Equals(LastLoggedMapPos, 1.f))
	{
		LastLoggedCanvasSize = CanvasSize;
		LastLoggedMapPos = MapAbsPos;
		UE_LOG(LogTemp, Warning,
			TEXT("[DemoMap] Change CanvasSize=(%s) DockPos=(%s) Pan=(%s) MapAbsPos=(%s) ViewportSize=(%s) DpiScale=(%.3f)"),
			*CanvasSize.ToString(),
			*MapDockPos.ToString(),
			*PanOffset.ToString(),
			*MapAbsPos.ToString(),
			*UWidgetLayoutLibrary::GetViewportSize(this).ToString(),
			UWidgetLayoutLibrary::GetViewportScale(this));
	}

	if (!Pawn)
	{
		return;
	}

	LastPlayerRelative = ConvertWorldToMap(Pawn->GetActorLocation());

	const FVector2D ScaledSize = BaseSize * CurrentZoom;
	const FVector2D MapTopLeft = MapDockPos + PanOffset;
	const FVector2D IconCanvasPos = MapTopLeft + LastPlayerRelative * ScaledSize;

	// 图标 pivot 在自身中心，布局左上角在 (0,0)，因此位移要补回半个图标。
	FVector2D IconSize = PlayerIcon->GetCachedGeometry().GetLocalSize();
	if (IconSize.IsNearlyZero())
	{
		IconSize = FVector2D(32.f, 32.f);
	}
	PlayerIcon->SetRenderTranslation(IconCanvasPos - IconSize * 0.5f);
	PlayerIcon->SetRenderTransformAngle(bRotateIconWithPawn ? Pawn->GetActorRotation().Yaw : 0.f);

	if (bShowDebugInfo && GEngine)
	{
		const FVector Location = Pawn->GetActorLocation();
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Cyan, FString::Printf(
			TEXT("[DemoMap] World=(%.0f, %.0f)  Relative=(%.2f, %.2f)  Zoom=%.2f  Pan=(%.0f, %.0f)"),
			Location.X, Location.Y, LastPlayerRelative.X, LastPlayerRelative.Y,
			CurrentZoom, PanOffset.X, PanOffset.Y));
	}
}

FReply UDemoMapWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const float WheelDelta = InMouseEvent.GetWheelDelta();
	if (FMath::IsNearlyZero(WheelDelta))
	{
		return FReply::Unhandled();
	}

	SetZoom(CurrentZoom + WheelDelta * ZoomStep);
	return FReply::Handled();
}

FReply UDemoMapWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = true;
		LastMouseScreenPos = InMouseEvent.GetScreenSpacePosition();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply UDemoMapWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = false;
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply UDemoMapWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDragging)
	{
		return FReply::Unhandled();
	}

	// 保护：如果左键其实已经松开了（抬起事件被别的控件吃掉），就结束拖拽，
	// 否则地图会一直粘着鼠标跑。
	if (!InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
	{
		bDragging = false;
		return FReply::Unhandled();
	}

	const FVector2D CurrentScreenPos = InMouseEvent.GetScreenSpacePosition();
	const FVector2D LocalDelta =
		InGeometry.AbsoluteToLocal(CurrentScreenPos) - InGeometry.AbsoluteToLocal(LastMouseScreenPos);

	PanOffset += LocalDelta;
	LastMouseScreenPos = CurrentScreenPos;
	ApplyMapTransform();

	return FReply::Handled();
}

// ---------------------------------------------------------------------------
// UDemoMapSubsystem
// ---------------------------------------------------------------------------

void UDemoMapSubsystem::ShowMap(APlayerController* PlayerController)
{
	if (!MapWidget)
	{
		if (!PlayerController)
		{
			return;
		}

		UClass* WidgetClass = LoadClass<UDemoMapWidget>(nullptr, DemoMap::MapWidgetPath);
		if (!WidgetClass)
		{
			UE_LOG(LogTemp, Error, TEXT("[DemoMap] 找不到 /Game/UI/Map/WBP_Map"));
			return;
		}

		MapWidget = CreateWidget<UDemoMapWidget>(PlayerController, WidgetClass);
		if (!MapWidget)
		{
			UE_LOG(LogTemp, Error, TEXT("[DemoMap] WBP_Map 创建失败"));
			return;
		}

		// 控件铺满屏幕，小地图本体由 WBP_Map 里的 SizeBox + Canvas 固定在右上角，
		// 这样完全不依赖 UGameViewportSubsystem 的 Slot 语义（那条路在 PIE 里会拿到 0 尺寸）。
		// ZOrder 用 0：小地图属于底层 HUD，后加的弹窗（天赋树、背包、对话）都在它上面。
		MapWidget->AddToViewport(0);

		UE_LOG(LogTemp, Log, TEXT("[DemoMap] 小地图已创建 %s"), *MapWidget->GetName());
	}

	// 关键：全屏控件不能用 Visible，否则它会 HitTest 整个屏幕，
	// 把天赋树/背包这些后加的面板的鼠标点击全部吃掉（SelfHitTestInvisible 只让子控件参与 HitTest）。
	MapWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	MapWidget->SetInputEnabled(bInteractive);
	MapWidget->CenterOnPlayer();
}

void UDemoMapSubsystem::HideMap()
{
	if (MapWidget)
	{
		MapWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDemoMapSubsystem::ToggleMap(APlayerController* PlayerController)
{
	if (IsMapVisible())
	{
		HideMap();
	}
	else
	{
		ShowMap(PlayerController);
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
	return MapWidget && MapWidget->IsVisible();
}

void UDemoMapSubsystem::Deinitialize()
{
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
