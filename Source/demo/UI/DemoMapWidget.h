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

/**
 * 小地图控件（源自 extracontent/地图 的 EveMap 示例，已改为可在本项目复用）。
 *
 * 设计约定（WBP_Map 里的控件名必须与下面三个 BindWidget 属性完全一致）：
 *   MapCanvas   - 根 CanvasPanel，用来取控件尺寸（决定缩放中心）
 *   MapImage    - 地图贴图，锚点居中、pivot (0.5,0.5)，会被缩放和平移
 *   PlayerIcon  - 玩家图标，锚点居中、pivot (0.5,0.5)，位置由玩家世界坐标换算
 *
 * 世界坐标 -> 地图坐标靠 MapWorldOrigin / MapWorldSize 两个参数标定，
 * 换成别的关卡时只要把这两个值改成那个关卡的地面范围即可。
 */
UCLASS()
class DEMO_API UDemoMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 世界坐标 -> 0~1 的地图相对坐标（X 取世界 Y，Y 取世界 X 并上下翻转，符合俯视地图习惯）。 */
	UFUNCTION(BlueprintPure, Category = "Demo Map")
	FVector2D ConvertWorldToMap(FVector WorldPos) const;

	/** 把平移和缩放复位，并让可视化区域重新对准玩家。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void CenterOnPlayer();

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void SetZoom(float InZoom);

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	float GetZoom() const { return CurrentZoom; }

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	FVector2D GetPlayerMapPosition() const { return LastPlayerRelative; }

	/** 只有小地图那块 350x300 区域是否吃鼠标；关掉后整块不挡输入。 */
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

	/** 调试用的屏幕文字，正式用关掉。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Demo Map|Debug")
	bool bShowDebugInfo = false;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/**
	 * 刷新地图与图标。
	 * 注意：UUserWidget 的 NativeTick 在「纯 C++ 父类 + 无 BP Tick/动画」的控件上默认不会被调用
	 * （SObjectWidget 的 CanTick 被置为 false），所以这里改用定时器驱动，20Hz 足够小地图用。
	 */
	UFUNCTION()
	void RefreshFromPlayer();

	UPROPERTY(BlueprintReadOnly, Category = "Demo Map", meta = (BindWidget))
	TObjectPtr<UCanvasPanel> MapCanvas;

	UPROPERTY(BlueprintReadOnly, Category = "Demo Map", meta = (BindWidget))
	TObjectPtr<UImage> MapImage;

	UPROPERTY(BlueprintReadOnly, Category = "Demo Map", meta = (BindWidget))
	TObjectPtr<UImage> PlayerIcon;

private:
	void ApplyMapTransform();
	FVector2D GetBaseMapSize() const;

	bool bDragging = false;
	float CurrentZoom = 1.f;
	FVector2D PanOffset = FVector2D::ZeroVector;
	FVector2D LastMouseScreenPos = FVector2D::ZeroVector;
	FVector2D LastPlayerRelative = FVector2D(0.5f, 0.5f);
	FVector2D MapDockPos = FVector2D::ZeroVector;
	FVector2D LastLoggedCanvasSize = FVector2D(-1.f, -1.f);
	FVector2D LastLoggedMapPos = FVector2D(-1.f, -1.f);
	FTimerHandle RefreshTimerHandle;
	float DebugTimer = 0.f;
	int32 DebugLogsLeft = 5;
};

/**
 * 小地图的显示管理：按需创建 WBP_Map 并停靠在屏幕右上角。
 * 关卡里任何地方调一次 ShowMap 就够了（BP_Player 的 BeginPlay 里已经接好）。
 */
UCLASS()
class DEMO_API UDemoMapSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void ShowMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void HideMap();

	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void ToggleMap(APlayerController* PlayerController);

	/** true=可以拖拽/滚轮缩放（会吃掉这块区域的鼠标点击）；false=纯展示，不挡输入。 */
	UFUNCTION(BlueprintCallable, Category = "Demo Map")
	void SetMapInteractive(bool bInteractive);

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	bool IsMapVisible() const;

	UFUNCTION(BlueprintPure, Category = "Demo Map")
	UDemoMapWidget* GetMapWidget() const { return MapWidget; }

	/**
	 * 小地图的像素尺寸和距屏幕右上角的边距都在 WBP_Map 里配置：
	 * RootCanvas → MapFrame(SizeBox 350x300，锚点贴右上角) → MapCanvas → MapImage / PlayerIcon。
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Demo Map")
	bool bInteractive = true;

	virtual void Deinitialize() override;

private:
	UPROPERTY()
	TObjectPtr<UDemoMapWidget> MapWidget;
};

/** 蓝图入口，内部转发到 UDemoMapSubsystem。 */
UCLASS()
class DEMO_API UDemoMapLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void ShowMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void HideMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void ToggleMap(APlayerController* PlayerController);

	UFUNCTION(BlueprintCallable, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static void SetMapInteractive(APlayerController* PlayerController, bool bInteractive);

	UFUNCTION(BlueprintPure, Category = "Demo Map", meta = (DefaultToSelf = "PlayerController"))
	static bool IsMapVisible(APlayerController* PlayerController);
};
