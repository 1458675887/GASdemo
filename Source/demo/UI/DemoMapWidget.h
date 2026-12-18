#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DemoMapWidget.generated.h"

class UCanvasPanel;
class UImage;
class APlayerController;
class UInputMappingContext;
class UEnhancedInputComponent;
class UInputAction;

UCLASS()
class DEMO_API UDemoMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 世界坐标 -> 0~1 的地图相对坐标（X 取世界 Y，Y 取世界 X 并上下翻转，符合俯视地图习惯）。 */
	UFUNCTION(BlueprintPure, Category = "Demo Map")
	FVector2D ConvertWorldToMap(FVector WorldPos) const;

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void CenterOnPlayer();

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void SetZoom(float InZoom);

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	float GetZoom() const { return CurrentZoom; }

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	FVector2D GetPlayerMapPosition() const { return LastPlayerRelative; }

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void SetInputEnabled(bool bEnabled);

	/** 地图覆盖的世界范围（单位 cm）。默认值覆盖出生点周围 ±2500，按自己关卡改。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|World")
	FVector2D MapWorldOrigin = FVector2D(-2500.f, -2500.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|World")
	FVector2D MapWorldSize = FVector2D(5000.f, 5000.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View", meta = (ClampMin = "0.2"))
	float MinZoom = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View", meta = (ClampMin = "0.5"))
	float MaxZoom = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View")
	float ZoomStep = 0.15f;

	/** 图标是否跟着角色朝向旋转。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View")
	bool bRotateIconWithPawn = true;

	/** 小地图距屏幕右上角的边距（slate 单位）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View")
	FVector2D MapScreenMargin = FVector2D(24.f, 24.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View", meta = (ClampMin = "120", ClampMax = "500"))
	float diameter = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View", meta = (ClampMin = "100", Units = "cm"))
	float viewRadius = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|View", meta = (ClampMin = "500", Units = "cm"))
	float largeMapRadius = 3200.f;

	bool isLargeMap() const { return largeMap; }

	void configurePanel(const UInputMappingContext& context, TArray<FKey> toggleKeys);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	UPROPERTY(BlueprintReadOnly, Category = "Demo Map", meta = (BindWidget))
	TObjectPtr<UCanvasPanel> MapCanvas;

	UPROPERTY(BlueprintReadOnly, Category = "Demo Map", meta = (BindWidget))
	TObjectPtr<UImage> MapImage;

	UPROPERTY(BlueprintReadOnly, Category = "Demo Map", meta = (BindWidget))
	TObjectPtr<UImage> PlayerIcon;

private:
	struct FFootprint
	{
		TArray<FVector2D> corners;
		double top;
	};

	void refreshMap();
	void collectSurroundings(const APawn& pawn);
	FVector2D mapCenter(const FGeometry& geometry) const;
	double mapRadius(const FGeometry& geometry) const;
	FVector2D worldCenter(const APawn& pawn) const;
	double visibleRange() const;

	bool largeMap = false;
	bool dragging = false;
	FVector2D dragStart = FVector2D::ZeroVector;
	FVector2D panelOrigin = FVector2D::ZeroVector;
	TArray<FKey> closeKeys;
	FKey dragKey;
	bool wheelEnabled = false;

	TArray<FFootprint> terrain;
	TArray<TWeakObjectPtr<AActor>> markers;
	FVector lastSurvey = FVector::ZeroVector;
	double nextSurvey = 0;
	float CurrentZoom = 1.f;
	FVector2D LastPlayerRelative = FVector2D(0.5f, 0.5f);
	FTimerHandle RefreshTimerHandle;
};

UCLASS()
class DEMO_API UDemoMapSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void ShowMap(APlayerController* PlayerController);

	void ShowMapPanel(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void HideMap();

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void ToggleMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void SetMapInteractive(bool bInteractive);

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	bool IsMapVisible() const;

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	UDemoMapWidget* GetMapWidget() const { return MapWidget; }

	bool IsMapPanelOpen() const { return IsValid(panel) && panel->IsInViewport(); }
	void closePanel();

	UPROPERTY(BlueprintReadWrite, Category = "Demo Map")
	bool bInteractive = true;

	virtual void Deinitialize() override;

private:
	UPROPERTY()
	TObjectPtr<UDemoMapWidget> MapWidget;

	UPROPERTY(Transient)
	TObjectPtr<class UInputHintWidget> hints;

	UPROPERTY()
	TObjectPtr<UDemoMapWidget> panel;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> panelContext;

	UPROPERTY()
	TObjectPtr<UInputAction> toggleAction;

	TWeakObjectPtr<UEnhancedInputComponent> boundInput;
	uint32 toggleHandle = 0;
	void bindToggle(APlayerController& controller);
	void togglePanel();
};

/** 蓝图入口，内部转发到 UDemoMapSubsystem。 */
UCLASS()
class DEMO_API UDemoMapLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void ShowMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "playerController"))
	static void showMapPanel(APlayerController* playerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void HideMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void ToggleMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void SetMapInteractive(APlayerController* PlayerController, bool bInteractive);

	UFUNCTION(BlueprintPure, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static bool IsMapVisible(APlayerController* PlayerController);
};
