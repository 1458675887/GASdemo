#include "AstroQuestScene.h"
#include "AstroQuestWidget.h"
#include "AstroQuestManagerBase.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"
#include "UnrealClient.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace QuestStyle {
static FLinearColor Hex(const TCHAR* S){ return FLinearColor::FromSRGBColor(FColor::FromHex(S)); }
static FLinearColor White(){return Hex(TEXT("F2F0EB"));}
static FLinearColor Cyan(){return Hex(TEXT("78DCD1"));}
static FLinearColor Purple(){return Hex(TEXT("C1B5ED"));}
static FLinearColor Dark(){return Hex(TEXT("1B2228"));}
}
AAstroQuestScene::AAstroQuestScene(){
    PrimaryActorTick.bCanEverTick=true;
    static ConstructorHelpers::FClassFinder<AActor> Art(TEXT("/AstroQuest/Art/BP_QuestVisuals"));VisualClass=Art.Class;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> C(TEXT("/Engine/BasicShapes/Cube.Cube")),S(TEXT("/Engine/BasicShapes/Sphere.Sphere")),Y(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    Cube=C.Object;Sphere=S.Object;Cylinder=Y.Object;
}
#if WITH_EDITOR // 仅离线制作正式场景资产；运行时直接实例化已保存的蓝图。
UStaticMeshComponent* AAstroQuestScene::Shape(UStaticMesh* Mesh,FVector P,FVector Scale,FLinearColor Color,USceneComponent* Parent){
    auto* Part=NewObject<UStaticMeshComponent>(this);
    Part->SetupAttachment(Parent?Parent:RootComponent.Get());Part->SetStaticMesh(Mesh);
    Part->SetRelativeLocation(P);Part->SetRelativeScale3D(Scale);Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(Surface){auto* M=UMaterialInstanceDynamic::Create(Surface,this);M->SetVectorParameterValue(TEXT("Tint"),Color);Part->SetMaterial(0,M);}
    Part->RegisterComponent();return Part;
}
USceneComponent* AAstroQuestScene::Robot(FVector P,FLinearColor Accent){
    using namespace QuestStyle;
    auto* Root=NewObject<USceneComponent>(this);Root->SetupAttachment(RootComponent);Root->SetRelativeLocation(P);Root->RegisterComponent();
    // 与小地图共用头身比例：圆头、面罩、四肢和背包能清楚区分朝向。
    Shape(Sphere,{0,0,100},{.58f,.63f,.73f},White(),Root);
    Shape(Sphere,{0,0,164},{.86f,.86f,.80f},White(),Root);
    Shape(Sphere,{35,0,165},{.20f,.68f,.41f},Dark(),Root);
    for(int Side:{-1,1}){
        Shape(Sphere,{44,Side*15.0f,168},{.035f,.09f,.13f},Accent,Root);
        Shape(Sphere,{0,Side*40.0f,100},{.23f,.23f,.60f},White(),Root);
        auto* Leg=Shape(Sphere,{0,Side*18.0f,39},{.28f,.28f,.62f},White(),Root);
        if(!Player)PlayerLegs.Add(Leg);
        Shape(Sphere,{12,Side*18.0f,16},{.40f,.32f,.22f},Dark(),Root);
    }
    Shape(Cube,{-29,0,105},{.20f,.42f,.42f},Accent,Root);
    return Root;
}
void AAstroQuestScene::BuildCamp(){
    using namespace QuestStyle;
    Shape(Cube,{0,0,-110},{150,150,1},Hex(TEXT("14191F")));
    Shape(Cube,{250,0,-40},{25,31,.7f},Hex(TEXT("353E48")));
    Shape(Cube,{250,0,0},{25,31,.12f},Hex(TEXT("242D35")));
    // 中央广场与通路用不同的材质层次组织空间，避免场景成为功能测试棋盘。
    Shape(Cylinder,{40,0,8},{6.3f,6.3f,.08f},Hex(TEXT("46525C")));
    Shape(Cylinder,{40,0,13},{5.8f,5.8f,.04f},Hex(TEXT("323D47")));
    Shape(Cube,{220,0,10},{13,1.6f,.05f},Hex(TEXT("414D58")));
    Shape(Cube,{120,0,10},{1.6f,23,.05f},Hex(TEXT("414D58")));
    // 广场边缘的低矮灯柱和踏步是路线提示，不在通路上制造障碍。
    for(FVector P:TArray<FVector>{{-680,-220,0},{-680,220,0},{220,-400,0},{220,400,0},{550,-360,0},{550,360,0}}){
        Shape(Cube,P+FVector(0,0,38),{.32f,.32f,.75f},Dark());
        Shape(Cube,P+FVector(0,0,78),{.34f,.34f,.09f},Cyan());
    }
    NpcPositions={{620,0,12},{160,-880,12},{160,880,12}};
    NpcIds={TEXT("village_chief"),TEXT("herbalist"),TEXT("builder")};
    NpcNames={FText::FromString(TEXT("站长")),FText::FromString(TEXT("研究员")),FText::FromString(TEXT("工程师"))};
    FLinearColor Colors[]={White(),Purple(),Cyan()};
    for(int I=0;I<3;++I){
        FVector B=NpcPositions[I]+FVector(280,0,0);
        Shape(Cube,B+FVector(0,0,8),{3.5f,4.5f,.18f},Hex(TEXT("59636C")));
        Shape(Cube,B+FVector(0,0,100),{2.5f,3.7f,1.8f},White());
        Shape(Cube,B+FVector(0,0,198),{2.8f,4.0f,.16f},Dark());
        Shape(Cube,B+FVector(0,0,212),{2.55f,3.75f,.12f},Colors[I]);
        // 屋顶设备、侧窗与门檐提供可读的建筑细节，仍保持简单几何造型。
        Shape(Cube,B+FVector(35,45,235),{1.1f,1.6f,.32f},Hex(TEXT("37434D")));
        for(int K=0;K<3;++K)Shape(Cube,B+FVector(35,5+K*40,253),{.9f,.06f,.02f},Colors[I]);
        Shape(Cube,B+FVector(0,-188,110),{1.5f,.04f,.65f},Dark());
        Shape(Cube,B+FVector(0,-192,110),{1.32f,.04f,.46f},Colors[I]);
        Shape(Cube,B+FVector(-170,0,165),{.9f,2.2f,.12f},Colors[I]);
        Shape(Cube,B+FVector(-129,0,75),{.06f,1.6f,1.3f},Dark());
        Shape(Cube,B+FVector(-134,0,144),{.04f,1.6f,.06f},Colors[I]);
        Shape(Cube,B+FVector(-160,0,8),{.6f,2.2f,.15f},Hex(TEXT("929CA4")));
        Buildings.Add(FBox(B-FVector(145,205,50),B+FVector(145,205,230)));
        auto* Npc=Robot(NpcPositions[I],Colors[I]);Npc->SetRelativeRotation(FRotator(0,180,0));Npc->ComponentTags.Add(*FString::Printf(TEXT("Npc%d"),I));
    }
    // 研究区：低矮岩簇与植物围出采样点，留出角色能穿行的空隙。
    auto Rock=[&](FVector P,float Size){
        auto* R=Shape(Sphere,P+FVector(0,0,Size*22),{Size,Size*.82f,Size*.52f},Hex(TEXT("59646D")));
        R->SetRelativeRotation(FRotator(12,27,8));
        Shape(Sphere,P+FVector(35,-28,12),{Size*.45f,Size*.5f,Size*.3f},Hex(TEXT("879198")));
    };
    auto Plant=[&](FVector P,FLinearColor Color){
        Shape(Cylinder,P+FVector(0,0,35),{.10f,.10f,.7f},Dark());
        Shape(Sphere,P+FVector(0,0,80),{.65f,.65f,.9f},Color);
        Shape(Sphere,P+FVector(25,18,65),{.48f,.48f,.60f},Color);
    };
    for(FVector P:TArray<FVector>{{-720,-1100,8},{-260,-1340,8},{350,-1320,8},{780,-1200,8},{1090,-600,8}}){
        Rock(P,1.3f);Plant(P+FVector(45,90,0),Purple());
    }
    Rock({-480,-750,8},.9f);Rock({-40,-1160,8},.7f);
    // 维修区：工作台、储物箱和充电设备赋予散落零件合理的场景语境。
    auto Crate=[&](FVector P,float S){
        Shape(Cube,P+FVector(0,0,45*S),{.9f*S,.8f*S,.9f*S},Hex(TEXT("65747F")));
        Shape(Cube,P+FVector(0,0,93*S),{.94f*S,.84f*S,.06f},White());
        Shape(Cube,P+FVector(-47*S,0,45*S),{.03f,.16f*S,.86f*S},Cyan());
    };
    Crate({-520,1150,8},1.0f);Crate({-410,1190,8},.7f);Crate({620,1260,8},1.0f);
    Shape(Cube,{-260,940,92},{1.2f,2.4f,.12f},White());
    for(int Side:{-1,1})Shape(Cube,{-260,940.0+Side*90,46},{.8f,.18f,.9f},Dark());
    Shape(Cube,{-260,940,115},{.6f,.7f,.32f},Cyan());
    Shape(Cylinder,{870,1180,55},{1,1,1},Dark());
    Shape(Cylinder,{870,1180,110},{1.05f,1.05f,.12f},Cyan());
    for(FVector P:TArray<FVector>{{-760,1350,8},{1140,1380,8},{1160,-1370,8}})Plant(P,Hex(TEXT("6D9B98")));
    // 中央站的天线与公告终端形成视觉焦点。
    Shape(Cylinder,{960,0,305},{.10f,.10f,1.8f},Dark());
    Shape(Sphere,{960,0,405},{.38f,.38f,.38f},Cyan());
    Shape(Cube,{400,-230,70},{.15f,1.2f,1.2f},Dark());
    Shape(Cube,{390,-230,80},{.04f,1.0f,.75f},Cyan());
    // 采集物用独立父节点管理；隐藏一个物品不会影响角色或其他目标。
    for(int I=0;I<7;++I){
        const bool Sample=I<3;
        const FVector Locations[]={{-620,-970,14},{-100,-1270,14},{430,-1170,14},{-600,810,14},{-170,1110,14},{400,1230,14},{770,610,14}};
        FVector P=Locations[I];
        auto* R=NewObject<USceneComponent>(this);R->SetupAttachment(RootComponent);R->SetRelativeLocation(P);R->RegisterComponent();
        if(Sample){Shape(Cylinder,{0,0,30},{.42f,.42f,.55f},White(),R);Shape(Cylinder,{0,0,62},{.46f,.46f,.12f},Purple(),R);Shape(Cylinder,{0,0,29},{.43f,.43f,.20f},Purple(),R);}
        else{Shape(Cube,{0,0,26},{.58f,.58f,.48f},White(),R);Shape(Cube,{0,0,52},{.62f,.15f,.04f},Cyan(),R);Shape(Cube,{-30,0,28},{.04f,.15f,.5f},Cyan(),R);}
        Shape(Cylinder,{0,0,-3},{.72f,.72f,.04f},Hex(TEXT("414C55")),R);
        Pickups.Add(R);ItemIds.Add(Sample?TEXT("herb"):TEXT("wood"));Collected.Add(false);
    }
}
#endif

void AAstroQuestScene::BuildDesignTimeArt(){
#if WITH_EDITOR
    Surface=LoadObject<UMaterialInterface>(nullptr,TEXT("/AstroQuest/Art/M_QuestSurface.M_QuestSurface"));
    Player=Robot({-400,0,12},QuestStyle::Purple());Player->ComponentTags.Add(TEXT("Player"));BuildCamp();
    for(int I=0;I<PlayerLegs.Num();++I)PlayerLegs[I]->ComponentTags.Add(*FString::Printf(TEXT("Leg%d"),I));
    for(int I=0;I<Pickups.Num();++I)Pickups[I]->ComponentTags.Add(*FString::Printf(TEXT("Pickup%d"),I));
#endif
}
void AAstroQuestScene::Initialize(UAstroQuestWidget* UI,AAstroQuestManagerBase* Logic){
    Widget=UI;Manager=Logic;PC=GetWorld()->GetFirstPlayerController();if(!PC)return;
    bShowcase=FParse::Param(FCommandLine::Get(),TEXT("QuestShowcase")); // 仅显式录制启动时演练固定路线，正常交付不开启。
    if(!VisualClass){UE_LOG(LogTemp,Error,TEXT("Missing BP_QuestVisuals"));return;}
    VisualActor=GetWorld()->SpawnActor<AActor>(VisualClass,GetActorTransform());
    TArray<USceneComponent*> Parts;VisualActor->GetComponents(Parts);
    auto Find=[&](FName Tag)->USceneComponent*{for(auto Part:Parts)if(Part->ComponentHasTag(Tag))return Part;return nullptr;};
    Player=Find(TEXT("Player"));
    for(int I=0;I<2;++I)PlayerLegs.Add(Cast<UStaticMeshComponent>(Find(*FString::Printf(TEXT("Leg%d"),I))));
    for(int I=0;I<7;++I){Pickups.Add(Find(*FString::Printf(TEXT("Pickup%d"),I)));ItemIds.Add(I<3?TEXT("herb"):TEXT("wood"));Collected.Add(false);}
    if(!Player||PlayerLegs.Contains(nullptr)||Pickups.Contains(nullptr)){UE_LOG(LogTemp,Error,TEXT("Incomplete Quest visual asset bindings"));return;}
    NpcIds={TEXT("village_chief"),TEXT("herbalist"),TEXT("builder")};
    NpcNames={FText::FromString(TEXT("站长")),FText::FromString(TEXT("研究员")),FText::FromString(TEXT("工程师"))};
    for(int I=0;I<3;++I){auto Npc=Find(*FString::Printf(TEXT("Npc%d"),I));if(!Npc)return;const FVector P=Npc->GetRelativeLocation();NpcPositions.Add(P);const FVector B=P+FVector(280,0,0);Buildings.Add(FBox(B-FVector(145,205,50),B+FVector(145,205,230)));}
    PreviousView=PC->GetViewTarget();Camera=GetWorld()->SpawnActor<ACameraActor>();
    auto* Cam=Camera->GetCameraComponent();Cam->ProjectionMode=ECameraProjectionMode::Orthographic;Cam->OrthoWidth=3900;Cam->bConstrainAspectRatio=false;
    Cam->PostProcessSettings.bOverride_AutoExposureMethod=true;Cam->PostProcessSettings.AutoExposureMethod=EAutoExposureMethod::AEM_Manual;
    Cam->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Cam->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure=false;
    Cam->PostProcessSettings.bOverride_AutoExposureBias=true;Cam->PostProcessSettings.AutoExposureBias=1.3f;
    const FVector Target(140,330,0);
    const FRotator ViewAngle(-48,28,0);
    Camera->SetActorRotation(ViewAngle);Camera->SetActorLocation(Target-ViewAngle.Vector()*4200);PC->SetViewTarget(Camera);
}
void AAstroQuestScene::Tick(float Delta){
    Super::Tick(Delta);if(!PC||!Player||!Widget)return;
    if(!HiddenPawn&&PC->GetPawn()){HiddenPawn=PC->GetPawn();bWasHidden=HiddenPawn->IsHidden();HiddenPawn->SetActorHiddenInGame(true);}
    auto* View=GetWorld()->GetGameViewport();if(!View||!View->Viewport||(!bShowcase&&!View->Viewport->HasFocus()))return;
    auto Down=[&](FKey K){return PC->IsInputKeyDown(K)||PC->WasInputKeyJustPressed(K);};
    FVector Dir(Down(EKeys::W)-Down(EKeys::S),Down(EKeys::D)-Down(EKeys::A),0);Dir=FRotator(0,28,0).RotateVector(Dir.GetSafeNormal()); // 移动方向与斜俯视镜头一致。
    if(bShowcase){
        // 实际走动、真实采集碰撞及同一套 UI 操作入口，不修改或伪造任务进度。
        const FVector Route[]={{-400,0,12},{620,0,12},{620,0,12},{620,0,12},{620,0,12},{0,0,12},{-500,-400,12},{-620,-970,12},{-100,-1270,12},{430,-1170,12},{120,-1170,12},{160,-880,12},{160,-880,12}};
        Dir=FVector::ZeroVector;
        if(ShowcaseStep<UE_ARRAY_COUNT(Route)){
            ShowcaseWait-=Delta;
            if(ShowcaseWait<=0){
                const FVector Offset=Route[ShowcaseStep]-Player->GetRelativeLocation();
                if(Offset.Size2D()>12){Dir=Offset.GetSafeNormal2D();}
                else{
                    if(ShowcaseStep==0)Widget->HandleAcceptId(TEXT("quest_001"));
                    if(ShowcaseStep==2)Widget->InteractFromWorld(NpcIds[0],NpcNames[0]);
                    if(ShowcaseStep==3)Widget->HandleClaimId(TEXT("quest_001"));
                    if(ShowcaseStep==4)Widget->HandleAcceptId(TEXT("quest_002"));
                    if(ShowcaseStep==11)Widget->InteractFromWorld(NpcIds[1],NpcNames[1]);
                    if(ShowcaseStep==12){Widget->HandleClaimId(TEXT("quest_002"));UE_LOG(LogTemp,Display,TEXT("QuestShowcase complete gold=%d"),Manager->QueryGold());}
                    ++ShowcaseStep;ShowcaseWait=1.2f;
                }
            }
        }
    }
    FVector Pos=Player->GetRelativeLocation()+Dir*500*FMath::Min(Delta,.05f);
    Pos.X=FMath::Clamp(Pos.X,-780.0,1250.0);Pos.Y=FMath::Clamp(Pos.Y,-1370.0,1370.0);
    bool Blocked=false;for(const FBox& B:Buildings)if(B.ExpandBy(45).IsInside(Pos))Blocked=true;
    if(!Blocked)Player->SetRelativeLocation(Pos);else Pos=Player->GetRelativeLocation();
    if(!Dir.IsNearlyZero())Player->SetRelativeRotation(Dir.Rotation());
    WalkTime+=Delta*10;for(int I=0;I<PlayerLegs.Num();++I)PlayerLegs[I]->SetRelativeRotation({Dir.IsNearlyZero()?0.0:FMath::Sin(WalkTime)*(I%2?20:-20),0,0});
    int Near=INDEX_NONE;double Best=210;for(int I=0;I<NpcPositions.Num();++I){double Dist=FVector::Dist2D(Pos,NpcPositions[I]);if(Dist<Best){Near=I;Best=Dist;}}
    Widget->SetInteractionHint(Near==INDEX_NONE?FText::GetEmpty():FText::Format(FText::FromString(TEXT("E  与{0}交互")),NpcNames[Near]));
    if(Near!=INDEX_NONE&&PC->WasInputKeyJustPressed(EKeys::E))Widget->InteractFromWorld(NpcIds[Near],NpcNames[Near]);
    for(int I=0;I<Pickups.Num();++I)if(!Collected[I]&&FVector::Dist2D(Pos,Pickups[I]->GetRelativeLocation())<95&&Widget->CollectFromWorld(ItemIds[I])){Collected[I]=true;Pickups[I]->SetVisibility(false,true);}
    if(PC->WasInputKeyJustPressed(EKeys::R)){Widget->ResetFromWorld();Player->SetRelativeLocation({-400,0,12});for(int I=0;I<Pickups.Num();++I){Collected[I]=false;Pickups[I]->SetVisibility(true,true);}}
}
void AAstroQuestScene::EndPlay(const EEndPlayReason::Type Reason){
    if(PC&&IsValid(PreviousView))PC->SetViewTarget(PreviousView);
    if(IsValid(HiddenPawn))HiddenPawn->SetActorHiddenInGame(bWasHidden);
    if(IsValid(VisualActor))VisualActor->Destroy();
    if(IsValid(Camera))Camera->Destroy();Super::EndPlay(Reason);
}
