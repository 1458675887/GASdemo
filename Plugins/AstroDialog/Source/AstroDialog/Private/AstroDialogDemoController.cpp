#include "AstroDialogDemoController.h"

#include "AstroDialogManagerCpp.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

AAstroDialogDemoController::AAstroDialogDemoController()
{
    PrimaryActorTick.bCanEverTick = false;

    // 通过插件虚拟路径设置默认蓝图实现，复制插件后引用仍然有效。
    static ConstructorHelpers::FClassFinder<AActor> BlueprintManager(
        TEXT("/AstroDialog/Blueprint/BP_DialogManager"));
    if (BlueprintManager.Succeeded())
    {
        BlueprintManagerClass = BlueprintManager.Class;
    }

    NativeManagerClass = AAstroDialogManagerCpp::StaticClass();
}

void AAstroDialogDemoController::BeginPlay()
{
    Super::BeginPlay();

    // 实现选项只在进入游戏时读取，不做运行时热切换，保持使用方式简单明确。
    TSubclassOf<AActor> ManagerClass = Implementation == EAstroDialogImplementation::NativeCpp
        ? TSubclassOf<AActor>(NativeManagerClass)
        : BlueprintManagerClass;

    if (!ManagerClass)
    {
        UE_LOG(LogTemp, Error, TEXT("AstroDialog: No manager class configured for the selected implementation."));
        return;
    }

    // 两套 Manager 都继承 AActor，因此 Controller 可以用同一段生成逻辑。
    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Owner = this;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ActiveManager = GetWorld()->SpawnActor<AActor>(ManagerClass, GetActorTransform(), SpawnParameters);

    UE_LOG(LogTemp, Display, TEXT("AstroDialog: Started %s implementation."),
        Implementation == EAstroDialogImplementation::NativeCpp ? TEXT("Native C++") : TEXT("Blueprint"));
}
