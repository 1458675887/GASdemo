#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AstroDialogTypes.h"
#include "AstroDialogDemoController.generated.h"

class AAstroDialogManagerCpp;

/**
 * 演示关卡的实现选择器。
 * 在 Details 面板修改 Implementation，BeginPlay 时只生成选中的一种 Manager。
 */
UCLASS(BlueprintType, Blueprintable)
class ASTRODIALOG_API AAstroDialogDemoController : public AActor
{
    GENERATED_BODY()

public:
    AAstroDialogDemoController();

    /** 当前演示使用 Blueprint 还是 Native C++；只在 BeginPlay 读取一次。 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Astro Dialog|Implementation")
    EAstroDialogImplementation Implementation = EAstroDialogImplementation::Blueprint;

    /** Blueprint 实现的 Manager 类，默认指向 BP_DialogManager。 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Astro Dialog|Implementation")
    TSubclassOf<AActor> BlueprintManagerClass;

    /** Native 实现的 Manager 类，默认指向 AAstroDialogManagerCpp。 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Astro Dialog|Implementation")
    TSubclassOf<AAstroDialogManagerCpp> NativeManagerClass;

    /** BeginPlay 实际生成的 Manager，方便调试和从蓝图读取。 */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Astro Dialog|Implementation")
    TObjectPtr<AActor> ActiveManager;

protected:
    virtual void BeginPlay() override;
};
