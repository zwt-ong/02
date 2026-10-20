#include "NBGame.h"
#include "PoolTableVisuals.h"
#include "StreetEnvironment.h"
#include "CityLayout.h"
#include "CityTraffic.h"
#include "VehicleCatalog.h"
#include "ActorAssets.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/TextureCube.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

namespace {
UStaticMeshComponent* Shape(AActor* Owner,const TCHAR* Kind,FVector Pos,FVector Scale,FLinearColor Color,
                          bool Collision=true,float Glow=0,USceneComponent* Parent=nullptr) {
    auto* Mesh=NewObject<UStaticMeshComponent>(Owner);
    FString Path=FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Kind,Kind);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetupAttachment(Parent?Parent:Owner->GetRootComponent());
    Mesh->SetRelativeLocation(Pos);Mesh->SetRelativeScale3D(Scale);
    Mesh->SetCollisionEnabled(Collision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
    if(Owner->IsA<ANBWorld>()) Mesh->SetCollisionObjectType(ECC_WorldStatic);
    Mesh->SetCollisionResponseToAllChannels(ECR_Block);
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/M_NB.M_NB"));
    if(!Base) Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if(Base) {
        auto* Material=UMaterialInstanceDynamic::Create(Base,Mesh);
        Material->SetVectorParameterValue(TEXT("Tint"),Color);
        Material->SetScalarParameterValue(TEXT("Glow"),Glow);
        Mesh->SetMaterial(0,Material);
    }
    Owner->AddInstanceComponent(Mesh);Mesh->RegisterComponent();
    return Mesh;
}
void Text(AActor* Owner,const FString& Caption,FVector Pos,float Size,FColor Color,FRotator Rot=FRotator(0,-90,0),USceneComponent* Parent=nullptr) {
    auto* Label=NewObject<UTextRenderComponent>(Owner);
    Label->SetupAttachment(Parent?Parent:Owner->GetRootComponent());
    Label->SetRelativeLocation(Pos);Label->SetRelativeRotation(Rot);
    Label->SetText(FText::FromString(Caption));Label->SetWorldSize(Size);
    Label->SetTextRenderColor(Color);Label->SetHorizontalAlignment(EHTA_Center);
    Owner->AddInstanceComponent(Label);Label->RegisterComponent();
}
void Light(AActor* Owner,FVector Pos,FLinearColor Color,float Power,float Radius) {
    auto* Lamp=NewObject<UPointLightComponent>(Owner);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetupAttachment(Owner->GetRootComponent());Lamp->SetRelativeLocation(Pos);
    Lamp->SetIntensityUnits(ELightUnits::Lumens);
    Lamp->SetLightColor(Color);Lamp->SetIntensity(Power);Lamp->SetAttenuationRadius(Radius);
    Lamp->SetCastShadows(false);Owner->AddInstanceComponent(Lamp);Lamp->RegisterComponent();
}
void Effect(UWorld* World,FVector Pos,FLinearColor Color,float Size,float Duration,bool Lit=false) {
    if(auto* FX=World->SpawnActor<ANBEffect>(Pos,FRotator::ZeroRotator)) FX->Init(Color,Size,Duration,Lit);
}
FString GroupName(NBPool::Group G) {
    return G==NBPool::Group::Low?TEXT("1-7"):G==NBPool::Group::High?TEXT("9-15"):TEXT("OPEN");
}
}

ANBEffect::ANBEffect() {
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
void ANBEffect::Init(FLinearColor Color,float InSize,float InDuration,bool bLight) {
    Size=InSize;Duration=InDuration;
    Visual=Shape(this,TEXT("Sphere"),FVector::ZeroVector,FVector(Size/50),Color,false,bLight?8:0);
    if(bLight) Light(this,FVector::ZeroVector,Color,3000,Size*12);
    SetLifeSpan(Duration);
}
void ANBEffect::Tick(float Dt) {
    Super::Tick(Dt);Age+=Dt;
    if(Visual) Visual->SetRelativeScale3D(FVector(Size/50*(1+Age/Duration*2)));
}

ANBPedestrian::ANBPedestrian() {
    PrimaryActorTick.bCanEverTick=true;
    auto* Capsule=CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyCollision"));
    Capsule->SetCapsuleSize(28,88);Capsule->SetCollisionProfileName(TEXT("BlockAllDynamic"));RootComponent=Capsule;
    CharacterVisual=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterModel"));CharacterVisual->SetupAttachment(RootComponent);
}
void ANBPedestrian::Build() {
    static int Character=0;
    if(NBActors::SetCharacter(CharacterVisual,Character++%NBActors::Characters().Num(),-88)) {
        NBActors::Animate(CharacterVisual,TEXT("Walk"),.75f);WanderTime=FMath::FRandRange(0.f,6.f);return;
    }
    FLinearColor Shirt(FMath::FRandRange(.06,.4),FMath::FRandRange(.06,.3),FMath::FRandRange(.08,.35));
    Shape(this,TEXT("Cube"),FVector(0,0,13),FVector(.38,.55,.65),Shirt,false);
    Shape(this,TEXT("Sphere"),FVector(0,0,68),FVector(.34),FLinearColor(.45f,.29f,.2f),false);
    for(float Y:{-17.f,17.f}) {
        Shape(this,TEXT("Cube"),FVector(0,Y,-51),FVector(.22,.22,.66),FLinearColor(.025f,.035f,.07f),false);
        Shape(this,TEXT("Cube"),FVector(0,Y*2,8),FVector(.18,.18,.65),Shirt,false);
    }
    WanderTime=FMath::FRandRange(0.f,6.f);
}
void ANBPedestrian::Alert(FVector Source) {
    if(bDown) return;Direction=(GetActorLocation()-Source).GetSafeNormal2D();FleeTime=8;
}
void ANBPedestrian::Tick(float Dt) {
    Super::Tick(Dt);if(bDown) return;
    WanderTime+=Dt;
    if(FleeTime>0) FleeTime-=Dt;
    else Direction=FVector(FMath::Sin(WanderTime*.15f)>0?1:-1,0,0);
    FHitResult Hit;AddActorWorldOffset(Direction*(FleeTime>0?420:65)*Dt,true,&Hit);
    if(Hit.bBlockingHit||FMath::Abs(GetActorLocation().X)>10000||FMath::Abs(GetActorLocation().Y)>7000) Direction*=-1;
    SetActorRotation(Direction.Rotation());
    const bool Running=FleeTime>0;if(Running!=bRunningAnimation) {NBActors::Animate(CharacterVisual,Running?TEXT("Run"):TEXT("Walk"),Running?1.25f:.75f);bRunningAnimation=Running;}
}
float ANBPedestrian::TakeDamage(float Amount,FDamageEvent const& Event,AController* EventInstigator,AActor* Causer) {
    if(bDown) return 0;Health-=Amount;
    if(Causer) Alert(Causer->GetActorLocation());
    if(Health<=0) {
        bDown=true;SetActorEnableCollision(false);
        if(CharacterVisual) CharacterVisual->bPauseAnims=true;
        SetActorRotation(FRotator(0,GetActorRotation().Yaw,90));AddActorWorldOffset(FVector(0,0,-58));
        SetLifeSpan(45);
    }
    return Amount;
}

ANBTable::ANBTable() {
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
void ANBTable::Build() {
    BuildPoolTableGeometry(this);
    for(float X:{-105.f,105.f}) for(float Y:{-48.f,48.f}) Shape(this,TEXT("Cube"),FVector(X,Y,-46),FVector(.18,.18,.6),FLinearColor(.025f,.02f,.02f));
    for(int P=0;P<6;P++) {
        auto Point=Sim.pockets[P];
        Text(this,FString::FromInt(P+1),FVector(Point.x,Point.y*1.18,10),8,FColor::White,FRotator(90,0,0));
    }
    const FLinearColor Colors[8]={FLinearColor::White,FLinearColor(1,.7f,.02f),FLinearColor(.02f,.15f,.9f),FLinearColor(.9f,.03f,.03f),FLinearColor(.4f,.03f,.6f),FLinearColor(1,.25f,.02f),FLinearColor(.02f,.6f,.18f),FLinearColor(.5f,.02f,.1f)};
    for(int I=0;I<16;I++) {
        if(auto* Numbered=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/PoolBalls/Ball_%02d.Ball_%02d"),I,I))) {
            auto* Ball=NewObject<UStaticMeshComponent>(this);
            Ball->SetupAttachment(GetRootComponent());Ball->SetMobility(EComponentMobility::Movable);
            Ball->SetStaticMesh(Numbered);Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            AddInstanceComponent(Ball);Ball->RegisterComponent();BallMeshes.Add(Ball);continue;
        }
        FLinearColor Color=I==8?FLinearColor(.009f,.009f,.012f):Colors[I%8];
        auto* Ball=Shape(this,TEXT("Sphere"),FVector::ZeroVector,FVector(NBPool::Simulation::Radius/50),Color,false);
        BallMeshes.Add(Ball);
        // Attachment inherits sphere scale, so all label positions are mesh-local.
        if(I>8) Shape(this,TEXT("Cylinder"),FVector::ZeroVector,FVector(1.012,1.012,.23),FLinearColor(.95f,.95f,.9f),false,0,Ball);
        if(I>0) Text(this,FString::FromInt(I),FVector(0,0,51),32,FColor::White,FRotator(90,0,0),Ball);
    }
    Cue=Shape(this,TEXT("Cylinder"),FVector::ZeroVector,FVector(.009,.009,1.4),FLinearColor(.5f,.28f,.10f),false);
    Reset();Light(this,FVector(0,0,175),FLinearColor(.8f,1,.9f),140,650);
}
void ANBTable::Reset() {Sim.reset();AIWait=0;}
FVector ANBTable::BallPosition(int Index) const {
    return GetActorTransform().TransformPosition(FVector(Sim.balls[Index].p.x,Sim.balls[Index].p.y,4.36));
}
bool ANBTable::Shoot(float Yaw,float Strength,float Side,float Follow,int Pocket) {
    return Sim.strike({FMath::Cos(FMath::DegreesToRadians(Yaw)),FMath::Sin(FMath::DegreesToRadians(Yaw))},Strength,Side,Follow,Pocket);
}
void ANBTable::Tick(float Dt) {
    Super::Tick(Dt);
    if(Player) {
        bool Finished=Sim.advance(Dt);
        if(Finished) Player->Power=.05f;
        if(Finished&&Player->bPractice) {
            Sim.rules.winner=-1;Sim.rules.turn=0;
            Sim.rules.groups={NBPool::Group::Open,NBPool::Group::Open};
            Sim.rules.ballInHand=Sim.shot.scratch;Sim.rules.breaking=false;
            Sim.rules.message="Practice: shoot any ball / N for new rack";
        }
        if(!Player->bPractice&&Sim.rules.turn==1&&!Sim.active&&Sim.rules.winner==-1) {
            AIWait+=Dt;
            if(AIWait>1.2f) {
                if(Sim.rules.ballInHand) {
                    for(int X=-100;X<=100&&Sim.rules.ballInHand;X+=20)
                        for(int Y=-40;Y<=40&&Sim.rules.ballInHand;Y+=20) Sim.placeCue({double(X),double(Y)});
                }
                auto Aim=Sim.computerAim();Sim.strike(Aim.direction,Aim.power,0,0,Aim.pocket);AIWait=0;
            }
        } else AIWait=0;
    }
    for(int I=0;I<BallMeshes.Num();I++) {
        const auto Position=I==0&&Player&&Player->bCuePlacementActive?Player->CuePlacement:Sim.balls[I].p;
        BallMeshes[I]->SetRelativeLocation(FVector(Position.x,Position.y,4.36));
        const auto& Q=Sim.balls[I].orientation;
        BallMeshes[I]->SetRelativeRotation(FQuat(Q.x,Q.y,Q.z,Q.w));
        BallMeshes[I]->SetVisibility((I==0&&Player&&Player->bCuePlacementActive)||!Sim.balls[I].pocketed,true);
    }
    if(Cue) Cue->SetVisibility(Player&&!Player->bPoolStanding&&!Sim.active&&!Sim.rules.ballInHand&&(Player->bPractice||Sim.rules.turn==0)&&Sim.rules.winner==-1);
}

ANBWorld::ANBWorld() {RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));}
void ANBWorld::Build() {
    const bool DetailedStreet=BuildStreetEnvironment(this);
    if(!DetailedStreet) {
    Shape(this,TEXT("Cube"),FVector(0,0,-30),FVector(240,180,.5),FLinearColor(.018f,.022f,.032f));
    Shape(this,TEXT("Cube"),FVector(0,0,0),FVector(230,20,.1),FLinearColor(.08f,.09f,.12f));
    for(float Y:{-1300.f,1300.f}) Shape(this,TEXT("Cube"),FVector(0,Y,3),FVector(230,6,.16),FLinearColor(.10f,.11f,.14f));
    for(int X=-10500;X<11000;X+=650) Shape(this,TEXT("Cube"),FVector(X,0,6),FVector(2,.12,.006),FLinearColor(.7f,.56f,.22f),false);
    for(int X=-9000;X<=9000;X+=2500) for(float Y:{-3500.f,4000.f}) {
        if(Y>0&&X>-2000&&X<4000) continue;
        float Height=FMath::FRandRange(900.f,2500.f);
        Shape(this,TEXT("Cube"),FVector(X,Y,Height*.5),FVector(17,26,Height/100),FLinearColor(.045f,.055f,.075f));
        for(int Col=-3;Col<=3;Col++) for(int Row=1;Row<Height/220;Row++) {
            if((Col+Row)%3==0) continue;
            Shape(this,TEXT("Cube"),FVector(X+Col*200,Y>0?Y-1301:Y+1301,Row*210),FVector(.7,.025,.9),FLinearColor(.8f,.58f,.27f),false,.8f);
        }
    }
    }
    // An open doorway into the same world avoids loading discontinuities.
    Shape(this,TEXT("Cube"),FVector(1400,2350,3),FVector(15,17,.16),FLinearColor(.22f,.17f,.13f));
    Shape(this,TEXT("Cube"),FVector(1400,3200,225),FVector(15,.2,4.5),FLinearColor(.08f,.04f,.045f));
    for(float X:{650.f,2150.f}) Shape(this,TEXT("Cube"),FVector(X,2350,225),FVector(.2,17,4.5),FLinearColor(.08f,.04f,.045f));
    for(float X:{920.f,1880.f}) Shape(this,TEXT("Cube"),FVector(X,1500,180),FVector(5.4,.2,3.6),FLinearColor(.08f,.04f,.045f));
    Shape(this,TEXT("Cube"),FVector(1400,1500,410),FVector(15,.2,.8),FLinearColor(.03f,.025f,.04f));
    if(!DetailedStreet) Text(this,TEXT("AFTER HOURS  /  BILLIARDS"),FVector(1400,1480,385),46,FColor(80,255,220));
    // A lit doorway remains readable from the road even before the player finds the table.
    for(float X:{1200.f,1600.f}) Shape(this,TEXT("Cube"),FVector(X,1480,180),FVector(.06,.06,3.6),FLinearColor(.2f,1.f,.7f),false,3);
    Shape(this,TEXT("Cube"),FVector(1400,1480,360),FVector(4,.06,.06),FLinearColor(.2f,1.f,.7f),false,3);
    Light(this,FVector(1400,1400,300),FLinearColor(.65f,1.f,.85f),800,900);
    if(!DetailedStreet) Text(this,TEXT("NIGHTBLOCK"),FVector(-1400,-2180,650),110,FColor(255,80,150),FRotator(0,90,0));
    Light(this,FVector(1400,2000,370),FLinearColor(.65f,1.f,.85f),450,1300);
    Light(this,FVector(1400,2850,370),FLinearColor(1.f,.75f,.5f),400,1000);
    if(!DetailedStreet) for(int X=-9000;X<=9000;X+=2300) for(float Y:{-1100.f,1100.f}) {
        Shape(this,TEXT("Cylinder"),FVector(X,Y,300),FVector(.1,.1,6),FLinearColor(.035f,.04f,.05f));
        Shape(this,TEXT("Cube"),FVector(X,Y,600),FVector(.55,.55,.08),FLinearColor(1,.65f,.3f),false,4);
        Light(this,FVector(X,Y,570),FLinearColor(1,.52f,.22f),3500,2200);
    }
    auto* Sun=GetWorld()->SpawnActor<ADirectionalLight>(FVector(0,0,3000),FRotator(-32,-40,0));
    Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Cast<UDirectionalLightComponent>(Sun->GetLightComponent())->SetForwardShadingPriority(1);
    Sun->GetLightComponent()->SetIntensity(3.f);Sun->GetLightComponent()->SetLightColor(FLinearColor(.55f,.68f,1.f));
    auto* Fill=GetWorld()->SpawnActor<ADirectionalLight>(FVector(0,0,3000),FRotator(-55,140,0));
    Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Fill->GetLightComponent()->SetCastShadows(false);
    Fill->GetLightComponent()->SetIntensity(1.f);Fill->GetLightComponent()->SetLightColor(FLinearColor(.45f,.6f,1.f));
    if(DetailedStreet) {
        auto* Sky=GetWorld()->SpawnActor<ASkyLight>();
        auto* Ambient=Sky->GetLightComponent();Ambient->SetMobility(EComponentMobility::Movable);
        Ambient->SourceType=SLS_SpecifiedCubemap;
        Ambient->SetCubemap(LoadObject<UTextureCube>(nullptr,TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")));
        Ambient->SetIntensity(.18f);Ambient->SetLightColor(FLinearColor(.45f,.60f,1.f));
    }
    auto* Fog=GetWorld()->SpawnActor<AExponentialHeightFog>();
    Fog->GetComponent()->SetFogDensity(.009f);Fog->GetComponent()->SetFogInscatteringColor(FLinearColor(.01f,.015f,.035f));
    auto* Post=GetWorld()->SpawnActor<APostProcessVolume>();Post->bUnbound=true;
    Post->Settings.bOverride_AutoExposureMethod=true;Post->Settings.AutoExposureMethod=AEM_Manual;
    Post->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Post->Settings.AutoExposureApplyPhysicalCameraExposure=false;
    Post->Settings.bOverride_AutoExposureBias=true;Post->Settings.AutoExposureBias=0;
    Post->Settings.bOverride_AutoExposureMinBrightness=true;Post->Settings.AutoExposureMinBrightness=1;
    Post->Settings.bOverride_AutoExposureMaxBrightness=true;Post->Settings.AutoExposureMaxBrightness=1;
    auto* Table=GetWorld()->SpawnActor<ANBTable>(FVector(1400,2350,82),FRotator::ZeroRotator);Table->Build();
    auto* Car=GetWorld()->SpawnActor<ANBCar>(FVector(-400,650,72),FRotator::ZeroRotator);Car->Build();Car->Tags.Add(TEXT("PlayerStartCar"));
    // A parked second car is an explosion target, not another vehicle type.
    auto* Target=GetWorld()->SpawnActor<ANBCar>(FVector(-2000,-700,72),FRotator(0,180,0));Target->Build();
    for(int I=0;I<17;I++) {
        auto* Ped=GetWorld()->SpawnActor<ANBPedestrian>(FVector(-6500+I*800,I%2?1260:-1260,100),FRotator::ZeroRotator);Ped->Build();
    }
    // Barriers make the playable extent legible and block leaving the road.
    if(!DetailedStreet) for(float X:{-11300.f,11300.f}) Shape(this,TEXT("Cube"),FVector(X,0,90),FVector(.3,24,1.8),FLinearColor(.28f,.13f,.035f));
    if(DetailedStreet) NBTraffic::Populate(GetWorld());
}

ANBPlayer::ANBPlayer() {
    PrimaryActorTick.bCanEverTick=true;
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    Camera->SetupAttachment(GetCapsuleComponent());Camera->SetRelativeLocation(FVector(0,0,66));Camera->bUsePawnControlRotation=true;
    Weapon=CreateDefaultSubobject<USceneComponent>(TEXT("Weapon"));Weapon->SetupAttachment(Camera);
    GetCharacterMovement()->MaxWalkSpeed=420;
    bUseControllerRotationYaw=true;
}
void ANBPlayer::BeginPlay() {
    Super::BeginPlay();SetActorLocation(FVector(-750,1270,110));
    GConfig->GetFloat(TEXT("NightBlock.Input"),TEXT("LookSensitivity"),LookSensitivity,GGameUserSettingsIni);
    LookSensitivity=FMath::IsFinite(LookSensitivity)?FMath::Clamp(LookSensitivity,.1f,5.f):.9f;
    GConfig->GetFloat(TEXT("NightBlock.Input"),TEXT("PoolSensitivity"),PoolSensitivity,GGameUserSettingsIni);
    PoolSensitivity=FMath::IsFinite(PoolSensitivity)?FMath::Clamp(PoolSensitivity,.1f,5.f):.9f;
    if(auto* PC=Cast<APlayerController>(GetController())) {PC->SetInputMode(FInputModeGameOnly());PC->bShowMouseCursor=false;}
    ViewCamera=GetWorld()->SpawnActor<ACameraActor>();
    SelectCharacter(CharacterIndex);EquipWeapon(0);Weapon->SetRelativeLocation(FVector(48,16,-17));
#if !UE_BUILD_SHIPPING
#include "CityReview.inl"
#include "ActorReview.inl"
    if(FParse::Param(FCommandLine::Get(),TEXT("NBCarQA"))) {
        bHelp=false;
        FTimerHandle CarTimer;
        GetWorldTimerManager().SetTimer(CarTimer,[this] {
            ANBCar* Vehicle=nullptr;
            for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->ActorHasTag(TEXT("PlayerStartCar"))) {Vehicle=*It;break;}
            if(!Vehicle) {UE_LOG(LogTemp,Error,TEXT("NB_CAR_QA: FAIL missing_vehicle"));return;}
            const FTransform Original=Vehicle->GetActorTransform();
            SetActorLocation(Vehicle->GetActorLocation()+FVector(0,190,38));Interact();
            const bool Entered=Car==Vehicle&&Vehicle->Driver==this&&!GetActorEnableCollision();
            const FVector Start=Vehicle->GetActorLocation();
            for(int I=0;I<60;++I) Vehicle->Drive(1,0,false,1.f/60.f);
            const bool Forward=Vehicle->GetActorLocation().X>Start.X+100&&Vehicle->Speed>300;
            Vehicle->Drive(0,.7f,false,.05f);
            UStaticMeshComponent* Wheel=nullptr;USceneComponent* Pivot=nullptr;
            TArray<USceneComponent*> CarParts;Vehicle->GetComponents<USceneComponent>(CarParts);
            for(auto* Part:CarParts) {
                if(Part->GetName().StartsWith(TEXT("Visual_WheelLF"))) Wheel=Cast<UStaticMeshComponent>(Part);
                if(Part->GetName().StartsWith(TEXT("Pivot_WheelLF"))) Pivot=Part;
            }
            const bool Rolling=Wheel&&!Wheel->GetRelativeRotation().IsNearlyZero(.1);
            const bool Steering=Pivot&&Pivot->GetRelativeRotation().Yaw>1;
            const float BeforeBrake=Vehicle->Speed;
            for(int I=0;I<60;++I) Vehicle->Drive(0,0,true,1.f/60.f);
            const bool Braking=BeforeBrake>300&&FMath::Abs(Vehicle->Speed)<10;
            Vehicle->SetActorRotation(FRotator::ZeroRotator);
            auto* Wall=GetWorld()->SpawnActor<ANBWorld>(Vehicle->GetActorLocation()+FVector(700,0,0),FRotator::ZeroRotator);
            Shape(Wall,TEXT("Cube"),FVector::ZeroVector,FVector(.2,10,3),FLinearColor::Gray);
            Vehicle->Speed=1800;Vehicle->Drive(0,0,false,.4f);
            const bool Collision=Vehicle->Speed<0&&Vehicle->Health<120;
            Wall->Destroy();Vehicle->Speed=0;Vehicle->Health=120;Vehicle->SetActorTransform(Original);
            ExitCar();
            const bool Exited=!Car&&!Vehicle->Driver&&GetActorEnableCollision()&&!IsHidden();
            const FVector Cockpit=Vehicle->GetActorTransform().TransformPosition(Vehicle->DriverViewOffset);
            const bool ViewInside=Cockpit.Z>110&&Cockpit.Z<150&&Vehicle->DriverViewOffset.Y<0;
            const bool Pass=Vehicle->bImportedModel&&Entered&&Forward&&Rolling&&Steering&&Braking&&Collision&&Exited&&ViewInside;
            UE_LOG(LogTemp,Display,TEXT("NB_CAR_QA: %s model=%d enter=%d forward=%d rolling=%d steering=%d brake=%d collision=%d exit=%d cockpit=%d"),
                Pass?TEXT("PASS"):TEXT("FAIL"),Vehicle->bImportedModel,Entered,Forward,Rolling,Steering,Braking,Collision,Exited,ViewInside);
#include "DriftReview.inl"
            Vehicle->Drive(0,0,false,.5f);
            GetCharacterMovement()->DisableMovement();
            SetActorLocation(Vehicle->GetActorLocation()+FVector(570,-480,110));
            Cast<APlayerController>(GetController())->SetControlRotation((Vehicle->GetActorLocation()+FVector(0,0,5)-(GetActorLocation()+FVector(0,0,66))).Rotation());
            Weapon->SetHiddenInGame(true,true);
            if(auto* HUD=Cast<APlayerController>(GetController())->GetHUD()) HUD->bShowHUD=false;
        },1.f,false);
        FTimerHandle CaptureTimer;
        GetWorldTimerManager().SetTimer(CaptureTimer,[this] {
            const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/car-frame.png"));
            Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
        },18.f,false);
        FTimerHandle CockpitTimer;
        GetWorldTimerManager().SetTimer(CockpitTimer,[this] {
            for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->ActorHasTag(TEXT("PlayerStartCar"))) {
                SetActorLocation(It->GetActorLocation()+FVector(0,190,38));Interact();bThirdPerson=false;break;
            }
        },20.f,false);
        FTimerHandle CockpitCaptureTimer;
        GetWorldTimerManager().SetTimer(CockpitCaptureTimer,[this] {
            const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/car-cockpit.png"));
            Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
        },26.f,false);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("NBStreetQA"))) {
        SetActorLocation(FVector(-4800,300,110));
        if(auto* PC=Cast<APlayerController>(GetController())) PC->SetControlRotation(FRotator(3,20,0));
        bHelp=false;
        Weapon->SetHiddenInGame(true,true);
        if(auto* PC=Cast<APlayerController>(GetController())) if(PC->GetHUD()) PC->GetHUD()->bShowHUD=false;
        FTimerHandle StreetTimer;
        GetWorldTimerManager().SetTimer(StreetTimer,[this] {
            FCollisionQueryParams Params;Params.AddIgnoredActor(this);
            FHitResult Floor,Facade,Entrance;
            const bool Ground=GetWorld()->LineTraceSingleByChannel(Floor,FVector(-750,1270,200),FVector(-750,1270,-100),ECC_Visibility,Params);
            const bool Wall=GetWorld()->LineTraceSingleByChannel(Facade,FVector(-4300,-1500,200),FVector(-4300,-2500,200),ECC_Visibility,Params);
            const bool Blocked=GetWorld()->LineTraceSingleByChannel(Entrance,FVector(1400,1300,160),FVector(1400,1800,160),ECC_Visibility,Params);
            bool TableFound=false;for(TActorIterator<ANBTable> It(GetWorld());It;++It) TableFound=true;
            UE_LOG(LogTemp,Display,TEXT("NB_STREET_QA: %s floor=%d facade_collision=%d entrance_clear=%d table=%d"),Ground&&Wall&&!Blocked&&TableFound?TEXT("PASS"):TEXT("FAIL"),Ground,Wall,!Blocked,TableFound);
            const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/street-frame.png"));
            Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
        },18.f,false);
    }
    // Reproducible development review: uses the real table interaction and solver.
    if(FParse::Param(FCommandLine::Get(),TEXT("NBPoolQA"))) {
        SetActorLocation(FVector(1400,2110,110));Interact();
        if(Table) {
            bPractice=true;Table->Sim.rules.breaking=false;
            for(int I=1;I<16;I++) Table->Sim.balls[I].pocketed=true;
            Table->Sim.balls[0].p={0,-38};Table->Sim.balls[1]=NBPool::Ball{};
            Table->Sim.balls[1].p={0,0};AimYaw=90;Power=.3f;
            PoolViewOrigin=Table->BallPosition(0);SideSpin=.5f;FollowSpin=.5f;
            if(FParse::Param(FCommandLine::Get(),TEXT("NBPocketEaseQA"))) {
                Table->Sim.balls[0].p={-3,-38};Table->Sim.balls[1].p={-3,0};
                PoolViewOrigin=Table->BallPosition(0);SideSpin=FollowSpin=0;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("NBBreakQA"))) {
                Table->Reset();Table->Sim.rules.breaking=false;
                AimYaw=0;Power=.9f;SideSpin=FollowSpin=0;
                PoolViewOrigin=Table->BallPosition(0);
            }
            const bool DrawQA=FParse::Param(FCommandLine::Get(),TEXT("NBSpinDrawQA"));
            const bool FollowQA=FParse::Param(FCommandLine::Get(),TEXT("NBSpinFollowQA"));
            const bool LeftQA=FParse::Param(FCommandLine::Get(),TEXT("NBSpinLeftQA"));
            const bool RightQA=FParse::Param(FCommandLine::Get(),TEXT("NBSpinRightQA"));
            if(DrawQA||FollowQA||LeftQA||RightQA) {
                SetupSpinPractice(LeftQA||RightQA?2:1);
                const auto Tip=NBPool::selectedTip(DrawQA?NBPool::TipPreset::Draw:FollowQA?NBPool::TipPreset::Follow:LeftQA?NBPool::TipPreset::Left:NBPool::TipPreset::Right);
                SideSpin=static_cast<float>(Tip.x);FollowSpin=static_cast<float>(Tip.y);
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("NBPlacementQA"))) {
                Table->Sim.rules.ballInHand=true;Table->Sim.balls[0].pocketed=true;
                bCuePlacementActive=false;
                FTimerHandle PlacementTimer;
                GetWorldTimerManager().SetTimer(PlacementTimer,[this] {
                    auto* PC=Cast<APlayerController>(GetController());
                    const FVector Right=ViewCamera->GetActorRightVector(),Up=ViewCamera->GetActorUpVector();
                    const auto RightStep=NBPool::placementDelta({Right.X,Right.Y},{Up.X,Up.Y},1,0,1./60);
                    const auto UpStep=NBPool::placementDelta({Right.X,Right.Y},{Up.X,Up.Y},0,1,1./60);
                    auto Project=[&](NBPool::Vec V,FVector2D& Screen) {return PC->ProjectWorldLocationToScreen(Table->GetActorLocation()+FVector(V.x,V.y,4.36),Screen,true);};
                    FVector2D Base,ScreenRight,ScreenUp;const NBPool::Vec Spot{-30,-20};
                    const bool ScreenControls=Project(Spot,Base)&&Project(Spot+RightStep,ScreenRight)&&Project(Spot+UpStep,ScreenUp)&&ScreenRight.X>Base.X&&ScreenUp.Y<Base.Y;
                    const auto Original=Table->Sim.balls[0];
                    CuePlacement={0,0};bCuePlacementActive=true;
                    const bool Reject=!ConfirmCuePlacement()&&Table->Sim.rules.ballInHand&&Table->Sim.balls[0].pocketed==Original.pocketed;
                    CuePlacement={-30,-20};
                    const bool Confirm=ConfirmCuePlacement()&&!Table->Sim.rules.ballInHand&&!bCuePlacementActive&&!Table->Sim.balls[0].pocketed;
                    const auto Locked=Table->Sim.balls[0].p;
                    const bool Fixed=!Table->Sim.placeCue({-45,-15})&&(Table->Sim.balls[0].p-Locked).length()<.0001;
                    UE_LOG(LogTemp,Display,TEXT("NB_PLACEMENT_QA: %s screen_directions=%d overlap_rejected=%d confirm=%d position_locked=%d"),ScreenControls&&Reject&&Confirm&&Fixed?TEXT("PASS"):TEXT("FAIL"),ScreenControls,Reject,Confirm,Fixed);
                },2.f,false);
            }
            bOverhead=FParse::Param(FCommandLine::Get(),TEXT("NBPoolTop"));
            if(FParse::Param(FCommandLine::Get(),TEXT("NBPoolCapture"))) {
                FTimerHandle CaptureTimer;
                GetWorldTimerManager().SetTimer(CaptureTimer,[this] {
                    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/pool-frame.png"));
                    Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
                },12.f,false);
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("NBPoolAuto"))) {
                FTimerHandle ShotTimer;
                GetWorldTimerManager().SetTimer(ShotTimer,[this] {
                    const FTransform Pose=ViewCamera->GetActorTransform();
                    const bool Break=FParse::Param(FCommandLine::Get(),TEXT("NBBreakQA"));
                    const bool SpinQA=SpinPracticeMode!=0;
                    const bool RailQA=SpinPracticeMode==2;
                    const float AppliedSide=SideSpin,AppliedFollow=FollowSpin;
                    if(SpinQA) {
                        const FVector Direction(FMath::Cos(FMath::DegreesToRadians(AimYaw)),FMath::Sin(FMath::DegreesToRadians(AimYaw)),0);
                        const FVector Across(-Direction.Y,Direction.X,0);
                        const FVector Offset=Table->Cue->GetComponentLocation()-Table->BallPosition(0);
                        const double Scale=Table->Sim.Radius*Table->Sim.physics.maxTipOffset;
                        const bool TipMatches=FMath::IsNearlyEqual(Offset.Dot(Across),AppliedSide*Scale,.01)&&FMath::IsNearlyEqual(Offset.Z,AppliedFollow*Scale,.01);
                        UE_LOG(LogTemp,Display,TEXT("NB_SPIN_TIP_QA: %s side=%.2f follow=%.2f"),TipMatches?TEXT("PASS"):TEXT("FAIL"),AppliedSide,AppliedFollow);
                    }
                    const auto Initial=Table->Sim.balls;
                    BeginPoolCharge();AdvancePoolCharge(.5f);
                    const bool Quarter=FMath::IsNearlyEqual(Power,.25f);
                    AdvancePoolCharge(Break?4.f:.5f);
                    const bool Capped=Break?FMath::IsNearlyEqual(Power,1.f):FMath::IsNearlyEqual(Power,.5f);
                    const bool Waiting=bCharging&&!Table->Sim.active;
                    const bool Started=ReleasePoolCharge();
                    const bool Once=!ReleasePoolCharge();
                    UE_LOG(LogTemp,Display,TEXT("NB_POOL_CHARGE_QA: %s quarter=%d power=%.2f held_no_shot=%d release=%d once=%d"),Quarter&&Capped&&Waiting&&Started&&Once?TEXT("PASS"):TEXT("FAIL"),Quarter,Power,Waiting,Started,Once);
                    const bool Centered=SideSpin==0&&FollowSpin==0;
                    if(SpinQA) {
                        const auto SpinTimer=MakeShared<FTimerHandle>();
                        GetWorldTimerManager().SetTimer(*SpinTimer,[this,SpinTimer,RailQA,AppliedSide,AppliedFollow] {
                            const auto& S=Table->Sim;const auto& Shot=S.shot;
                            if(RailQA&&Shot.firstCushionTime<0&&Shot.elapsed<2) return;
                            if(!RailQA&&Shot.firstContactTime<0&&Shot.elapsed<2) return;
                            if(!RailQA&&Shot.firstContactTime>=0&&Shot.elapsed<Shot.firstContactTime+.5) return;
                            GetWorldTimerManager().ClearTimer(*SpinTimer);
                            const double DX=S.balls[0].p.x+2*S.Radius;
                            const auto V=Shot.firstCushionVelocity;
                            const double Angle=std::atan2(V.x,-V.y)*180/PI;
                            const bool Pass=RailQA?Shot.firstCushionTime>=0&&AppliedSide*V.x<0&&std::abs(Angle)>18:
                                Shot.firstContactTime>=0&&(AppliedFollow<0?DX<-15:DX>20);
                            UE_LOG(LogTemp,Display,TEXT("NB_SPIN_QA: %s side=%.2f follow=%.2f cue_delta_cm=%.2f rail_angle_deg=%.2f"),Pass?TEXT("PASS"):TEXT("FAIL"),AppliedSide,AppliedFollow,DX,Angle);
                            if(FParse::Param(FCommandLine::Get(),TEXT("NBPoolCapture"))) {
                                const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/spin-frame.png"));
                                Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
                            }
                        },.025f,true);
                    }
                    if(FParse::Param(FCommandLine::Get(),TEXT("NBPocketEaseQA"))) {
                        FTimerHandle PocketTimer;
                        GetWorldTimerManager().SetTimer(PocketTimer,[this] {
                            const bool Potted=Table->Sim.balls[1].pocketed&&(Table->Sim.balls[1].p-Table->Sim.pockets[4]).length()<NBPool::Simulation::DropRadius+.01;
                            UE_LOG(LogTemp,Display,TEXT("NB_POCKET_EASE_QA: %s offset_cm=3 target_potted=%d"),Potted?TEXT("PASS"):TEXT("FAIL"),Potted);
                        },1.f,false);
                    }
                    if(Break) {
                        const double Speed=Table->Sim.balls[0].v.length();
                        const bool Boosted=Table->Sim.shot.breakBoost;
                        FTimerHandle WaveTimer;
                        GetWorldTimerManager().SetTimer(WaveTimer,[this,Initial] {
                            int Moved=0;
                            for(int I=1;I<16;I++) if(Table->Sim.balls[I].pocketed||(Table->Sim.balls[I].p-Initial[I].p).length()>1) ++Moved;
                            const bool Pass=Moved==15&&Table->Sim.shot.collisionLimitHits==0;
                            UE_LOG(LogTemp,Display,TEXT("NB_BREAK_WAVE_QA: %s moved=%d/15 solver_limits=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Moved,Table->Sim.shot.collisionLimitHits);
                        },.35f,false);
                        if(FParse::Param(FCommandLine::Get(),TEXT("NBPoolCapture"))) {
                            FTimerHandle ImpactTimer;
                            GetWorldTimerManager().SetTimer(ImpactTimer,[this] {
                                const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/break-impact-frame.png"));
                                Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
                            },.65f,false);
                        }
                        // Sample physics time: rendering a screenshot can stall a real-time timer.
                        const auto SpreadTimer=MakeShared<FTimerHandle>();
                        GetWorldTimerManager().SetTimer(*SpreadTimer,[this,Initial,Speed,Boosted,SpreadTimer] {
                            const auto& Shot=Table->Sim.shot;
                            if(Shot.elapsed<2-NBPool::Simulation::Step*.5&&Table->Sim.active) return;
                            GetWorldTimerManager().ClearTimer(*SpreadTimer);
                            int Dispersed=0,Current=0;double Minimum=1e9;
                            for(int I=1;I<16;I++) {
                                if(Table->Sim.balls[I].pocketed||Shot.maxDisplacement[I]>10) ++Dispersed;
                                if(Table->Sim.balls[I].pocketed||(Table->Sim.balls[I].p-Initial[I].p).length()>10) ++Current;
                                Minimum=FMath::Min(Minimum,Shot.maxDisplacement[I]);
                            }
                            const bool Pass=Boosted&&Speed>1300&&Dispersed==15&&Shot.ballContacts>=20&&Shot.cushionContacts>=8&&Shot.collisionLimitHits==0;
                            UE_LOG(LogTemp,Display,TEXT("NB_BREAK_QA: %s speed_cm_s=%.1f dispersed=%d/15 current=%d/15 min_travel_cm=%.2f sim_s=%.3f ball_contacts=%d cushions=%d solver_limits=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Speed,Dispersed,Current,Minimum,Shot.elapsed,Shot.ballContacts,Shot.cushionContacts,Shot.collisionLimitHits);
                        },.05f,true);
                    }
                    FTimerHandle CheckTimer;
                    GetWorldTimerManager().SetTimer(CheckTimer,[this,Pose,Started,Centered] {
                        bool Moving=false;
                        if(Table&&Table->Sim.active) for(int I=1;I<16;I++) if(!Table->Sim.balls[I].pocketed&&Table->Sim.balls[I].v.length()>1) Moving=true;
                        if(SpinPracticeMode==2&&Table&&Table->Sim.active) Moving=Table->Sim.balls[0].v.length()>1;
                        const bool Fixed=Pose.GetLocation().Equals(ViewCamera->GetActorLocation(),.01)&&Pose.GetRotation().Equals(ViewCamera->GetActorQuat(),.0001);
                        UE_LOG(LogTemp,Display,TEXT("NB_POOL_QA: %s | shot=%d spin_centered=%d balls_moving=%d camera_fixed=%d"),Started&&Centered&&Moving&&Fixed?TEXT("PASS"):TEXT("FAIL"),Started,Centered,Moving,Fixed);
                        bool VisibleSpin=false,Matching=false;
                        TArray<UStaticMeshComponent*> Parts;Table->GetComponents<UStaticMeshComponent>(Parts);
                        const auto& Q=Table->Sim.balls[0].orientation;
                        const FQuat Physical(Q.x,Q.y,Q.z,Q.w);
                        for(auto* Part:Parts) if(Part->GetStaticMesh()&&Part->GetStaticMesh()->GetName()==TEXT("Ball_00")) {
                            VisibleSpin=!Part->GetRelativeRotation().IsNearlyZero(.01);
                            Matching=Part->GetRelativeRotation().Quaternion().Equals(Physical,.0001);
                        }
                        UE_LOG(LogTemp,Display,TEXT("NB_POOL_ROLL_QA: %s visible_spin=%d matches_physics=%d"),VisibleSpin&&Matching?TEXT("PASS"):TEXT("FAIL"),VisibleSpin,Matching);
                        const float OriginalAim=AimYaw,OriginalPitch=PoolPitchOffset;
                        ApplyPoolLook(40,20,true);
                        const bool PeekLocked=AimYaw==OriginalAim&&PoolHeadYaw>0&&PoolHeadPitch>0;
                        PoolHeadYaw=PoolHeadPitch=0;
                        ApplyPoolLook(0,20,false);
                        const bool VerticalLook=AimYaw==OriginalAim&&PoolPitchOffset>OriginalPitch;
                        PoolPitchOffset=OriginalPitch;
                        TogglePoolStanding();
                        const bool Standing=bPoolStanding&&GetCharacterMovement()->MovementMode==MOVE_Walking;
                        TogglePoolStanding();
                        const bool Returned=!bPoolStanding&&GetCharacterMovement()->MovementMode==MOVE_None;
                        UE_LOG(LogTemp,Display,TEXT("NB_POOL_CONTROLS_QA: %s | peek_keeps_aim=%d vertical_look=%d stand=%d return_to_cue=%d"),PeekLocked&&VerticalLook&&Standing&&Returned?TEXT("PASS"):TEXT("FAIL"),PeekLocked,VerticalLook,Standing,Returned);
                    },.2f,false);
                },3.f,false);
            }
        }
    }
#endif
}
void ANBPlayer::Tick(float Dt) {
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());if(!PC) return;
    if(!bReadyReported) {
        int Loaded=0;for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->bImportedModel) ++Loaded;
        UE_LOG(LogTemp,Display,TEXT("NB_FIRST_FRAME loaded_vehicles=%d deferred_traffic=1"),Loaded);bReadyReported=true;
    }
    float MX=0,MY=0;PC->GetInputMouseDelta(MX,MY);
    if(Table&&PC->PlayerInput) {
        MX=PC->PlayerInput->GetRawKeyValue(EKeys::MouseX);
        MY=PC->PlayerInput->GetRawKeyValue(EKeys::MouseY);
    }
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("NBPoolAuto"))||FParse::Param(FCommandLine::Get(),TEXT("NBStreetQA"))||FParse::Param(FCommandLine::Get(),TEXT("NBCarQA"))||FParse::Param(FCommandLine::Get(),TEXT("NBCityQA"))||FParse::Param(FCommandLine::Get(),TEXT("NBActorQA"))) MX=MY=0;
#endif
    if(PC->WasInputKeyJustPressed(EKeys::H)||PC->WasInputKeyJustPressed(EKeys::F1)) bHelp=!bHelp;
    if(!Car) {
        const int SensitivityStep=(PC->WasInputKeyJustPressed(EKeys::RightBracket)?1:0)-(PC->WasInputKeyJustPressed(EKeys::LeftBracket)?1:0);
        if(SensitivityStep) {
            float& Sensitivity=Table?PoolSensitivity:LookSensitivity;
            Sensitivity=FMath::Clamp(FMath::RoundToFloat((Sensitivity+SensitivityStep*.1f)*10.f)/10.f,.1f,5.f);
            GConfig->SetFloat(TEXT("NightBlock.Input"),Table?TEXT("PoolSensitivity"):TEXT("LookSensitivity"),Sensitivity,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
    }
    ShotCooldown=FMath::Max(0.f,ShotCooldown-Dt);
    GarageNotice=FMath::Max(0.f,GarageNotice-Dt);
    if(!Table&&PC->WasInputKeyJustPressed(EKeys::F2)) {
        if(Car&&FMath::Abs(Car->Speed)>120) {GarageMessage=TEXT("请先停车，再打开车库");GarageNotice=3;}
        else {bGarage=!bGarage;bCityMap=false;if(Car) GarageSelection=Car->ModelIndex;}
    }
    if(!Table&&!bGarage&&PC->WasInputKeyJustPressed(EKeys::M)) bCityMap=!bCityMap;
    if((bGarage||bCityMap)&&PC->WasInputKeyJustPressed(EKeys::Escape)) {bGarage=bCityMap=false;return;}
    if(bGarage) {
        const int Count=NBVehicleCatalog().Num();
        int Step=PC->WasInputKeyJustPressed(EKeys::Down)?1:PC->WasInputKeyJustPressed(EKeys::Up)?-1:0;
        if(PC->WasInputKeyJustPressed(EKeys::PageDown)) Step=12;
        if(PC->WasInputKeyJustPressed(EKeys::PageUp)) Step=-12;
        GarageSelection=(GarageSelection+Step+Count)%Count;
        if(PC->WasInputKeyJustPressed(EKeys::Enter)) {if(ChooseVehicle(GarageSelection)) bGarage=false;}
        if(Car) Car->Drive(0,0,true,Dt);else GetCharacterMovement()->StopMovementImmediately();
        return;
    }
    if(bCityMap) {if(Car) Car->Drive(0,0,true,Dt);else GetCharacterMovement()->StopMovementImmediately();return;}
    if(ReloadTime>0) {ReloadTime-=Dt;if(ReloadTime<=0) Ammo=NBActors::Weapons()[WeaponIndex].Magazine;}
    if(PC->WasInputKeyJustPressed(EKeys::E)) Interact();
    if(Table&&PC->WasInputKeyJustPressed(EKeys::F)) {ExitTable();return;}
    if(Table) {PlayerVisual->SetVisibility(false);UpdatePool(Dt,MX,MY);return;}
    if(Car) {
        PlayerVisual->SetVisibility(false);
        float Throttle=(PC->IsInputKeyDown(EKeys::W)?1:0)-(PC->IsInputKeyDown(EKeys::S)?1:0);
        float Steering=(PC->IsInputKeyDown(EKeys::D)?1:0)-(PC->IsInputKeyDown(EKeys::A)?1:0);
        if(PC->WasInputKeyJustPressed(EKeys::C)) {
            if(FMath::Abs(Car->Speed)*.036<10&&!Car->Driving.cruise) {GarageMessage=TEXT("达到 10 km/h 后可开启定速");GarageNotice=3;}
            else {Car->Driving.cruise=!Car->Driving.cruise;Car->Driving.cruiseKmh=FMath::Clamp(double(FMath::Abs(Car->Speed)*.036),10.,220.);}
        }
        const int LimitStep=(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)?1:0)-(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)?1:0);
        if(LimitStep) Car->Driving.limitKmh=FMath::Clamp((Car->Driving.limitKmh>0?Car->Driving.limitKmh:60.)+LimitStep*10.,20.,220.);
        if(PC->WasInputKeyJustPressed(EKeys::BackSpace)) Car->Driving.limitKmh=0;
        Car->Drive(Throttle,Steering,PC->IsInputKeyDown(EKeys::SpaceBar),Dt);
        if(Car) {
            if(PC->WasInputKeyJustPressed(EKeys::V)) {bThirdPerson=!bThirdPerson;CarHeadYaw=CarHeadPitch=0;}
            if(FMath::Abs(MX)+FMath::Abs(MY)>.001) {CarLookIdle=0;CarHeadYaw=FRotator::NormalizeAxis(CarHeadYaw+MX*LookSensitivity*.5f);CarHeadPitch=FMath::Clamp(CarHeadPitch+MY*LookSensitivity*.5f,-45.f,45.f);}
            else {CarLookIdle+=Dt;if(CarLookIdle>1.5f&&FMath::Abs(Car->Speed)>200) {CarHeadYaw=FMath::FInterpTo(CarHeadYaw,0.f,Dt,2);CarHeadPitch=FMath::FInterpTo(CarHeadPitch,0.f,Dt,2);}}
            FVector Target=Car->GetActorLocation()+FVector(0,0,50);
            const FRotator Orbit(FMath::Clamp(-24.f+CarHeadPitch,-70.f,5.f),Car->GetActorRotation().Yaw+CarHeadYaw,0);
            FVector Desired=bThirdPerson?Target-Orbit.Vector()*FMath::Max(750.f,Car->FrontExtent*3):Car->GetActorTransform().TransformPosition(Car->DriverViewOffset);
            if(bThirdPerson) {
                FHitResult Hit;FCollisionQueryParams Params;Params.AddIgnoredActor(Car);Params.AddIgnoredActor(this);
                if(GetWorld()->LineTraceSingleByChannel(Hit,Target+FVector(0,0,100),Desired,ECC_Visibility,Params)) Desired=Hit.Location+Hit.Normal*25;
            }
            ViewCamera->SetActorLocation(Desired);
            ViewCamera->SetActorRotation(bThirdPerson?(Target-Desired).Rotation():Car->GetActorRotation()+FRotator(CarHeadPitch,CarHeadYaw,0));
        }
        return;
    }
    FRotator Rotation=PC->GetControlRotation();Rotation.Yaw+=MX*LookSensitivity;
    // Unreal MouseY is positive when moving the mouse up; positive pitch looks up.
    Rotation.Pitch=FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch)+MY*LookSensitivity,-85.f,85.f);Rotation.Roll=0;PC->SetControlRotation(Rotation);
    GetCharacterMovement()->MaxWalkSpeed=PC->IsInputKeyDown(EKeys::LeftShift)?680:420;
    AddMovementInput(FRotationMatrix(FRotator(0,Rotation.Yaw,0)).GetUnitAxis(EAxis::X),(PC->IsInputKeyDown(EKeys::W)?1:0)-(PC->IsInputKeyDown(EKeys::S)?1:0));
    AddMovementInput(FRotationMatrix(FRotator(0,Rotation.Yaw,0)).GetUnitAxis(EAxis::Y),(PC->IsInputKeyDown(EKeys::D)?1:0)-(PC->IsInputKeyDown(EKeys::A)?1:0));
    if(PC->WasInputKeyJustPressed(EKeys::SpaceBar)) Jump();
    bool Aim=PC->IsInputKeyDown(EKeys::RightMouseButton);
    const float TargetFOV=Aim?(WeaponIndex==4?25.f:58.f):90.f;
    Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView,TargetFOV,Dt,12));
    ViewCamera->GetCameraComponent()->SetFieldOfView(Camera->FieldOfView);
    UpdateActorVisuals(Dt,Aim);
    const auto& Gun=NBActors::Weapons()[WeaponIndex];
    if(PC->WasInputKeyJustPressed(EKeys::R)&&Ammo<Gun.Magazine&&ReloadTime<=0) ReloadTime=Gun.Reload;
    if((Gun.Automatic?PC->IsInputKeyDown(EKeys::LeftMouseButton):PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))&&ShotCooldown<=0&&ReloadTime<=0&&Ammo>0) Fire();
    if(GetActorLocation().Z<-800) {SetActorLocation(FVector(-750,1270,110));Health=100;}
}
void ANBPlayer::Interact() {
    if(Car) {ExitCar();return;}
    if(Table) {TogglePoolStanding();return;}
    ANBCar* NearestCar=nullptr;float Distance=350;
    for(TActorIterator<ANBCar> It(GetWorld());It;++It) {
        float D=FVector::Dist2D(GetActorLocation(),It->GetActorLocation());
        if(It->bImportedModel&&!It->bExploded&&D<Distance) {Distance=D;NearestCar=*It;}
    }
    if(NearestCar) {
        Car=NearestCar;Car->Driver=this;Car->bTraffic=false;Car->SetActorTickEnabled(false);CarHeadYaw=CarHeadPitch=CarLookIdle=0;GetCharacterMovement()->DisableMovement();
        TArray<USpotLightComponent*> Lamps;Car->GetComponents<USpotLightComponent>(Lamps);for(auto* Lamp:Lamps) Lamp->SetVisibility(true);
        SetActorEnableCollision(false);SetActorHiddenInGame(true);
        Cast<APlayerController>(GetController())->SetViewTarget(ViewCamera);return;
    }
    for(TActorIterator<ANBTable> It(GetWorld());It;++It) if(FVector::Dist2D(GetActorLocation(),It->GetActorLocation())<340) {
        Table=*It;Table->Player=this;
        PoolViewOrigin=Table->BallPosition(0);SideSpin=FollowSpin=0;
        Power=.05f;bCharging=false;
        PoolPitchOffset=PoolHeadYaw=PoolHeadPitch=0;PoolFOV=68;
        bPoolStanding=bWasPoolFreeLook=false;PoolCharge.reset();SpinPracticeMode=0;
        bCuePlacementActive=bCuePlacementInvalid=false;CuePlacementNotice=0;
        ReturnPosition=GetActorLocation();ReturnRotation=GetControlRotation();
        GetCharacterMovement()->DisableMovement();Weapon->SetVisibility(false,true);
        AimYaw=0;Cast<APlayerController>(GetController())->SetViewTarget(ViewCamera);return;
    }
}
bool ANBPlayer::ChooseVehicle(int Index) {
    const auto& Catalog=NBVehicleCatalog();if(!Catalog.IsValidIndex(Index)||Table) return false;
    ANBCar* Target=Car;
    if(Target&&FMath::Abs(Target->Speed)>120) {GarageMessage=TEXT("请先刹车停稳");GarageNotice=3;return false;}
    if(!Target) {
        float Best=900;
        for(TActorIterator<ANBCar> It(GetWorld());It;++It) {
            const float D=FVector::Dist2D(It->GetActorLocation(),GetActorLocation());
            if(!It->bTraffic&&!It->bExploded&&FMath::Abs(It->Speed)<10&&D<Best) {Best=D;Target=*It;}
        }
    }
    if(Target) {if(!Target->ChangeModel(Index)) {GarageMessage=TEXT("此车型尚未就绪");GarageNotice=3;return false;}}
    else {
        const FVector Forward=FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::X);
        const FVector Right=FVector::CrossProduct(FVector::UpVector,Forward);
        const auto& Spec=Catalog[Index];
        const float Lift=Spec.Lift();
        const FVector Extent(FMath::Max(FMath::Abs(Spec.BodyMin.X),FMath::Abs(Spec.BodyMax.X)),FMath::Max(FMath::Abs(Spec.BodyMin.Y),FMath::Abs(Spec.BodyMax.Y)),Lift-10);
        FCollisionQueryParams Query;Query.AddIgnoredActor(this);
        for(FVector Offset:TArray<FVector>{Forward*650,Forward*650+Right*450,Forward*650-Right*450,-Forward*650}) {
            const FVector At=GetActorLocation()+Offset;FHitResult Floor;
            if(!GetWorld()->LineTraceSingleByObjectType(Floor,At+FVector(0,0,400),At-FVector(0,0,500),FCollisionObjectQueryParams(ECC_WorldStatic),Query)) continue;
            const FVector Position=Floor.ImpactPoint+FVector(0,0,Lift+2);
            if(Floor.Normal.Z<.85||FMath::Abs(Floor.ImpactPoint.Z-(GetActorLocation().Z-88))>180) continue;
            const FRotator Facing(0,GetControlRotation().Yaw,0);
            if(GetWorld()->OverlapBlockingTestByChannel(Position,Facing.Quaternion(),ECC_Pawn,FCollisionShape::MakeBox(Extent),Query)) continue;
            Target=GetWorld()->SpawnActor<ANBCar>(Position+FVector(0,0,64-Lift),Facing);Target->Build(Index);break;
        }
        if(!Target) {GarageMessage=TEXT("周围空间不足，请到开阔道路再换车");GarageNotice=3;return false;}
    }
    GConfig->SetString(TEXT("NightBlock.Vehicle"),TEXT("Selected"),Catalog[Index].Id,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);
    GarageMessage=FString::Printf(TEXT("已换为 %s  |  靠近按 E 上车"),Catalog[Index].Label);GarageNotice=4;
    return true;
}
void ANBPlayer::ExitCar(bool Emergency) {
    if(!Car) return;
    if(!Emergency&&FMath::Abs(Car->Speed)>120) return;
    FVector Exit;bool Found=false;
    FCollisionQueryParams Params;Params.AddIgnoredActor(this);Params.AddIgnoredActor(Car);
    for(float Side:{1.f,-1.f}) {
        const float DoorDistance=FMath::Max(180.f,float(Car->Collider->GetScaledBoxExtent().Y)+80);
        FVector Candidate=Car->GetActorLocation()+Car->GetActorRightVector()*DoorDistance*Side+FVector(0,0,55);
        if(!GetWorld()->OverlapBlockingTestByChannel(Candidate,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88),Params)) {Exit=Candidate;Found=true;break;}
    }
    if(!Found) {if(!Emergency) return;Exit=Car->GetActorLocation()+FVector(0,0,240);}
    Car->Driver=nullptr;Car->Speed=0;Car->Driving.speed=0;Car->Driving.cruise=false;Car=nullptr;
    SetActorLocation(Exit);SetActorEnableCollision(true);SetActorHiddenInGame(false);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);Cast<APlayerController>(GetController())->SetViewTarget(this);
}
void ANBPlayer::ExitTable() {
    if(!Table) return;
    ReturnPosition=GetActorLocation();ReturnRotation=GetControlRotation();
    Table->Player=nullptr;Table=nullptr;bCharging=false;
    bPoolStanding=false;PoolCharge.reset();
    SetActorLocation(ReturnPosition);GetController()->SetControlRotation(ReturnRotation);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);Weapon->SetVisibility(true,true);
    Cast<APlayerController>(GetController())->SetViewTarget(this);
}
FString ANBPlayer::Interaction() const {
    if(Car) return FMath::Abs(Car->Speed)>120?TEXT("Brake before exiting"):TEXT("E  Exit vehicle   |   V  Change camera");
    if(Table) return bPoolStanding?TEXT("E 回到击球位置  |  WASD 绕桌观察  |  F 离开球桌"):TEXT("E 起身观察  |  按住右键看球型  |  F 离开球桌");
    for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->bImportedModel&&!It->bExploded&&FVector::Dist2D(GetActorLocation(),It->GetActorLocation())<350) return TEXT("E  Enter vehicle");
    for(TActorIterator<ANBTable> It(GetWorld());It;++It) if(FVector::Dist2D(GetActorLocation(),It->GetActorLocation())<340) return TEXT("E  Play Chinese-style 8-ball");
    return TEXT("Find AFTER HOURS BILLIARDS across the sidewalk");
}
void ANBPlayer::Fire() {
    const auto& Gun=NBActors::Weapons()[WeaponIndex];ShotCooldown=Gun.Interval;--Ammo;Recoil=WeaponIndex==3?7:WeaponIndex==4?5:2;
    const FVector Start=bOnFootThirdPerson?ViewCamera->GetActorLocation():Camera->GetComponentLocation();
    const FVector Forward=bOnFootThirdPerson?ViewCamera->GetActorForwardVector():Camera->GetForwardVector();
    const FVector Muzzle=GunVisual->GetComponentTransform().TransformPosition(FVector(GunVisual->GetStaticMesh()->GetBounds().BoxExtent.X+GunVisual->GetStaticMesh()->GetBounds().Origin.X,0,2.5));
    Effect(GetWorld(),Muzzle,FLinearColor(1,.55f,.12f),bSuppressor?1.f:4.f,.045f,true);
    for(int Pellet=0;Pellet<Gun.Pellets;++Pellet) {
    const FVector Direction=Gun.Pellets>1?FMath::VRandCone(Forward,FMath::DegreesToRadians(3.f)):Forward;
    FVector End=Start+Direction*Gun.Range;
    FHitResult Hit;FCollisionQueryParams Params;Params.AddIgnoredActor(this);
    if(GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Params)) {
        End=Hit.ImpactPoint;
        UGameplayStatics::ApplyPointDamage(Hit.GetActor(),Gun.Damage,Direction,Hit,GetController(),this,UDamageType::StaticClass());
        Effect(GetWorld(),End+Hit.ImpactNormal*2,FLinearColor(1,.38f,.02f),2,.12f,true);
        auto* Mark=GetWorld()->SpawnActor<AActor>(End+Hit.ImpactNormal*.4f,Hit.ImpactNormal.Rotation());
        auto* MarkRoot=NewObject<USceneComponent>(Mark);Mark->SetRootComponent(MarkRoot);Mark->AddInstanceComponent(MarkRoot);MarkRoot->RegisterComponent();
        Mark->SetActorLocationAndRotation(End+Hit.ImpactNormal*.4f,Hit.ImpactNormal.Rotation());
        Shape(Mark,TEXT("Sphere"),FVector::ZeroVector,FVector(.002,.038,.038),FLinearColor(.003f,.003f,.004f),false);
        Mark->AttachToActor(Hit.GetActor(),FAttachmentTransformRules::KeepWorldTransform);Mark->SetLifeSpan(90);
        BulletMarks.Add(Mark);if(BulletMarks.Num()>60) {if(BulletMarks[0].IsValid()) BulletMarks[0]->Destroy();BulletMarks.RemoveAt(0);}
    }
    DrawDebugLine(GetWorld(),Start+Camera->GetRightVector()*12+FVector(0,0,-8),End,FColor(255,200,90),false,.04f,0,.7f);
    }
    for(TActorIterator<ANBPedestrian> It(GetWorld());It;++It) if(FVector::Dist(It->GetActorLocation(),Start)<3500) It->Alert(Start);
}
float ANBPlayer::TakeDamage(float Amount,FDamageEvent const& Event,AController* EventInstigator,AActor* Causer) {
    Health-=Amount;
    if(Health<=0) {
        if(Car) ExitCar(true);if(Table) ExitTable();
        Health=100;SetActorLocation(FVector(-750,1270,110));
    }
    return Amount;
}
void ANBPlayer::TogglePoolStanding() {
    if(!Table) return;
    bPoolStanding=!bPoolStanding;bCharging=false;PoolCharge.reset();
    PoolHeadYaw=PoolHeadPitch=0;bWasPoolFreeLook=false;
    if(bPoolStanding) {
        PoolStandingYaw=ViewCamera->GetActorRotation().Yaw;
        PoolStandingPitch=-15;
        GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    } else {
        GetCharacterMovement()->DisableMovement();
        if(!Table->Sim.active) PoolViewOrigin=Table->BallPosition(0);
    }
}
void ANBPlayer::ApplyPoolLook(float MX,float MY,bool FreeLook) {
    const float Gain=.25f*PoolSensitivity;
    if(FreeLook) {
        PoolHeadYaw=FMath::Clamp(PoolHeadYaw+MX*Gain,-150.f,150.f);
        PoolHeadPitch=FMath::Clamp(PoolHeadPitch+MY*Gain,-65.f,65.f);
    } else {
        AimYaw=FMath::UnwindDegrees(AimYaw+MX*Gain);
        PoolPitchOffset=FMath::Clamp(PoolPitchOffset+MY*Gain,-45.f,40.f);
    }
}
void ANBPlayer::UpdatePool(float Dt,float MX,float MY) {
    auto* PC=Cast<APlayerController>(GetController());auto& S=Table->Sim;
    CuePlacementNotice=FMath::Max(0.f,CuePlacementNotice-Dt);
    if(!S.rules.ballInHand) bCuePlacementActive=bCuePlacementInvalid=false;
    if(PC->WasInputKeyJustPressed(EKeys::Q)) bOverhead=!bOverhead;
    const bool TopView=bOverhead||PC->IsInputKeyDown(EKeys::Tab);
    const bool Peek=PC->IsInputKeyDown(EKeys::RightMouseButton);
    const bool Spin=PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);
    const bool Hold=PC->IsInputKeyDown(EKeys::LeftMouseButton)||bCharging;
    const bool Zoom=PC->IsInputKeyDown(EKeys::LeftAlt)||PC->IsInputKeyDown(EKeys::RightAlt);
    const int Wheel=(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)?1:0)-(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)?1:0);
    if(Zoom&&Wheel) PoolFOV=FMath::Clamp(PoolFOV-Wheel*3.f,40.f,90.f);
    if(PC->WasInputKeyJustPressed(EKeys::G)) bGuide=!bGuide;
    if(!S.active&&PC->WasInputKeyJustPressed(EKeys::N)) {Table->Reset();SpinPracticeMode=0;if(bPractice) S.rules.breaking=false;bCharging=false;PoolCharge.reset();SideSpin=FollowSpin=0;Power=.05f;AimYaw=0;}
    if(!S.active&&PC->WasInputKeyJustPressed(EKeys::P)) {bPractice=!bPractice;Table->Reset();SpinPracticeMode=0;if(bPractice) S.rules.breaking=false;bCharging=false;PoolCharge.reset();SideSpin=FollowSpin=0;Power=.05f;AimYaw=0;}
    if(!S.active&&PC->WasInputKeyJustPressed(EKeys::T)) SetupSpinPractice(SpinPracticeMode==1?2:1);
    bool CanShoot=!bPoolStanding&&!S.active&&S.rules.winner==-1&&(S.rules.turn==0||bPractice);
    if(bPoolStanding) {
        PoolStandingYaw=FMath::UnwindDegrees(PoolStandingYaw+MX*.25f*PoolSensitivity);
        PoolStandingPitch=FMath::Clamp(PoolStandingPitch+MY*.25f*PoolSensitivity,-80.f,80.f);
        PC->SetControlRotation(FRotator(PoolStandingPitch,PoolStandingYaw,0));
        GetCharacterMovement()->MaxWalkSpeed=Spin?400:240;
        const FRotationMatrix Facing(FRotator(0,PoolStandingYaw,0));
        AddMovementInput(Facing.GetUnitAxis(EAxis::X),(PC->IsInputKeyDown(EKeys::W)?1:0)-(PC->IsInputKeyDown(EKeys::S)?1:0));
        AddMovementInput(Facing.GetUnitAxis(EAxis::Y),(PC->IsInputKeyDown(EKeys::D)?1:0)-(PC->IsInputKeyDown(EKeys::A)?1:0));
    } else if(!CanShoot||Peek) {
        ApplyPoolLook(MX,MY,true);bWasPoolFreeLook=true;
    } else {
        if(bWasPoolFreeLook) {PoolHeadYaw=PoolHeadPitch=0;bWasPoolFreeLook=false;}
        if(!Spin&&!Hold&&!Zoom) ApplyPoolLook(MX,MY,false);
    }
    if(CanShoot) {
        if(!S.rules.ballInHand) PoolViewOrigin=Table->BallPosition(0);
        if(!Zoom&&!Hold&&!Peek&&Wheel) AimYaw=FMath::UnwindDegrees(AimYaw-Wheel*.025f);
        if(!Hold&&!S.rules.ballInHand) {
            NBPool::Vec Tip{SideSpin,FollowSpin};
            if(Spin&&!Peek) Tip=NBPool::adjustTip(Tip,MX,MY);
            if(PC->WasInputKeyJustPressed(EKeys::I)) Tip=NBPool::selectedTip(NBPool::TipPreset::Follow);
            if(PC->WasInputKeyJustPressed(EKeys::K)) Tip=NBPool::selectedTip(NBPool::TipPreset::Draw);
            if(PC->WasInputKeyJustPressed(EKeys::J)) Tip=NBPool::selectedTip(NBPool::TipPreset::Left);
            if(PC->WasInputKeyJustPressed(EKeys::L)) Tip=NBPool::selectedTip(NBPool::TipPreset::Right);
            if(PC->WasInputKeyJustPressed(EKeys::Home)) Tip={};
            SideSpin=static_cast<float>(Tip.x);FollowSpin=static_cast<float>(Tip.y);
        }
        for(int I=0;I<6;I++) {
            const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
            if(PC->WasInputKeyJustPressed(Keys[I])) CalledPocket=I;
        }
        if(S.rules.ballInHand) {
            if(!bCuePlacementActive) {
                CuePlacement=S.suggestCuePlacement(S.balls[0].p).value_or(NBPool::Vec{-63.5,0});
                bCuePlacementActive=true;bCuePlacementInvalid=false;
            }
            // Screen right/up projected onto the cloth: correct in both cue and top views.
            const bool Top=bOverhead||PC->IsInputKeyDown(EKeys::Tab);
            FVector Right=Top?FVector(1,0,0):ViewCamera->GetActorRightVector();
            FVector Up=Top?FVector(0,-1,0):ViewCamera->GetActorUpVector();
            Right.Z=Up.Z=0;
            if(Up.IsNearlyZero()) {Up=ViewCamera->GetActorForwardVector();Up.Z=0;}
            const auto Delta=NBPool::placementDelta({Right.X,Right.Y},{Up.X,Up.Y},
                (PC->IsInputKeyDown(EKeys::D)?1:0)-(PC->IsInputKeyDown(EKeys::A)?1:0),
                (PC->IsInputKeyDown(EKeys::W)?1:0)-(PC->IsInputKeyDown(EKeys::S)?1:0),Dt,Spin);
            CuePlacement+=Delta;
            CuePlacement.x=FMath::Clamp(CuePlacement.x,-S.HalfX+S.Radius+.05,S.HalfX-S.Radius-.05);
            CuePlacement.y=FMath::Clamp(CuePlacement.y,-S.HalfY+S.Radius+.05,S.HalfY-S.Radius-.05);
            if(Delta.length()>0) bCuePlacementInvalid=false;
            if(PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) ConfirmCuePlacement();
        } else if(!Peek&&!Spin&&!Zoom&&!PC->IsInputKeyDown(EKeys::Escape)) {
            if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) BeginPoolCharge();
            if(bCharging) AdvancePoolCharge(Dt);
            if(bCharging&&PC->WasInputKeyJustReleased(EKeys::LeftMouseButton)) ReleasePoolCharge();
            // Losing input focus must not leave an armed shot behind.
            else if(bCharging&&!PC->IsInputKeyDown(EKeys::LeftMouseButton)) {bCharging=false;PoolCharge.reset();}
        } else {bCharging=false;PoolCharge.reset();}
        if(S.rules.ballInHand) {bCharging=false;PoolCharge.reset();}
    } else {bCharging=false;PoolCharge.reset();}
    FVector CuePos=Table->BallPosition(0);
    FVector Dir(FMath::Cos(FMath::DegreesToRadians(AimYaw)),FMath::Sin(FMath::DegreesToRadians(AimYaw)),0);
    // Keep the shooter's stance throughout the shot, including opponent shots.
    // Only a new aiming turn moves the stance to the now-stationary cue ball.
    FVector Desired=TopView?Table->GetActorLocation()+FVector(-65,0,440):bPoolStanding?GetActorLocation()+FVector(0,0,66):PoolViewOrigin-Dir*130+FVector(0,0,55);
    ViewCamera->SetActorLocation(Desired);
    FRotator ViewRotation=(PoolViewOrigin+Dir*75-Desired).Rotation();
    ViewRotation.Yaw+=PoolHeadYaw;
    ViewRotation.Pitch=FMath::Clamp(ViewRotation.Pitch+PoolPitchOffset+PoolHeadPitch,-80.f,80.f);
    ViewCamera->SetActorRotation(TopView?FRotator(-90,-90,0):bPoolStanding?FRotator(PoolStandingPitch,PoolStandingYaw,0):ViewRotation);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("NBPocketQA"))) {
        const FVector TableOrigin=Table->GetActorLocation();
        const FVector Position=TableOrigin+FVector(0,-10,60);
        ViewCamera->SetActorLocation(Position);
        ViewCamera->SetActorRotation((TableOrigin+FVector(0,63,3)-Position).Rotation());
        if(PC->GetHUD()) PC->GetHUD()->bShowHUD=false;
    }
#endif
    ViewCamera->GetCameraComponent()->SetFieldOfView(TopView?PoolFOV*.81f:PoolFOV);
    // The visible cue tip uses the same half-radius safe contact offset as strike().
    const float TipScale=static_cast<float>(S.Radius*S.physics.maxTipOffset);
    const FVector Offset=FVector(-Dir.Y,Dir.X,0)*(SideSpin*TipScale)+FVector(0,0,FollowSpin*TipScale);
    const float SurfaceDepth=FMath::Sqrt(FMath::Max(0.f,static_cast<float>(S.Radius*S.Radius)-static_cast<float>(Offset.SizeSquared())));
    const FVector TipPosition=CuePos-Dir*SurfaceDepth+Offset;
    Table->Cue->SetWorldLocation(TipPosition-Dir*(70+(bCharging?Power*28:7)));
    Table->Cue->SetWorldRotation(FRotationMatrix::MakeFromZ(Dir).Rotator());
}
bool ANBPlayer::ShootPool() {
    if(!Table||bPoolStanding||!Table->Shoot(AimYaw,Power,SideSpin,FollowSpin,CalledPocket)) return false;
    SideSpin=FollowSpin=0;
    return true;
}
void ANBPlayer::BeginPoolCharge() {
    PoolCharge.begin();bCharging=true;Power=static_cast<float>(PoolCharge.power());
}
void ANBPlayer::AdvancePoolCharge(float Dt) {
    PoolCharge.advance(Dt);Power=static_cast<float>(PoolCharge.power());
}
bool ANBPlayer::ReleasePoolCharge() {
    const auto Strength=PoolCharge.release();bCharging=false;
    if(!Strength) return false;
    Power=static_cast<float>(*Strength);return ShootPool();
}
bool ANBPlayer::ConfirmCuePlacement() {
    if(!Table||!bCuePlacementActive||!Table->Sim.placeCue(CuePlacement)) {bCuePlacementInvalid=true;return false;}
    bCuePlacementActive=bCuePlacementInvalid=false;CuePlacementNotice=2;
    PoolViewOrigin=Table->BallPosition(0);bCharging=false;PoolCharge.reset();
    return true;
}
void ANBPlayer::SetupSpinPractice(int Mode) {
    if(!Table||Table->Sim.active) return;
    if(bPoolStanding) TogglePoolStanding();
    Table->Reset();auto& S=Table->Sim;
    SpinPracticeMode=Mode==2?2:1;bPractice=true;S.rules.breaking=false;
    for(int I=1;I<16;I++) S.balls[I].pocketed=true;
    if(SpinPracticeMode==1) {
        S.balls[0].p={-40,0};S.balls[1]=NBPool::Ball{};AimYaw=0;
        S.rules.message="Spin practice: straight follow / draw";
    } else {
        S.balls[0].p={30,0};AimYaw=90;
        S.rules.message="Spin practice: side spin off the rail";
    }
    SideSpin=FollowSpin=0;Power=.05f;bCharging=false;PoolCharge.reset();
    bCuePlacementActive=bCuePlacementInvalid=false;CuePlacementNotice=0;
    PoolHeadYaw=PoolHeadPitch=PoolPitchOffset=0;PoolViewOrigin=Table->BallPosition(0);
}

void ANBHUD::DrawHUD() {
    Super::DrawHUD();auto* P=Cast<ANBPlayer>(GetOwningPawn());if(!P||!Canvas) return;
    float W=Canvas->SizeX,H=Canvas->SizeY,Scale=FMath::Clamp(W/1440.f,.7f,1.5f);
    auto Line=[this,Scale](const FString& S,float X,float Y,FLinearColor C=FLinearColor::White,float Z=1.f) {DrawText(S,C,X,Y,nullptr,Scale*Z);};
    if(P->bGarage) {
        const auto& Catalog=NBVehicleCatalog();
        DrawRect(FLinearColor(.006f,.012f,.022f,.96f),0,0,W,H);
        const float Left=(W-850*Scale)/2,Top=52*Scale;
        Line(TEXT("夜行车库  /  全部车型"),Left,Top,FLinearColor(.35f,1,.8f),1.9f);
        Line(FString::Printf(TEXT("%d / %d    %s"),P->GarageSelection+1,Catalog.Num(),Catalog[P->GarageSelection].Label),Left,Top+48*Scale,FLinearColor::White,1.25f);
        const int Page=P->GarageSelection/12;
        for(int Row=0;Row<12;++Row) {
            const int Index=Page*12+Row;if(!Catalog.IsValidIndex(Index)) break;
            const float Y=Top+(100+Row*32)*Scale;
            if(Index==P->GarageSelection) DrawRect(FLinearColor(.08f,.25f,.25f,.95f),Left-12*Scale,Y-3*Scale,850*Scale,31*Scale);
            Line(FString::Printf(TEXT("%02d   %s"),Index+1,Catalog[Index].Label),Left,Y,Index==P->GarageSelection?FLinearColor(.5f,1,.8f):FLinearColor(.75f,.8f,.84f),1.1f);
        }
        Line(TEXT("↑↓ 选择车型    PageUp / PageDown 翻页    Enter 确认    Esc 关闭"),Left,Top+510*Scale,FLinearColor(.65f,.85f,.9f));
        Line(TEXT("换车需要停车；步行时会替换身边停放的车，或在前方空地生成。"),Left,Top+545*Scale,FLinearColor(.7f,.73f,.77f));
        if(P->GarageNotice>0) Line(P->GarageMessage,Left,Top+580*Scale,FLinearColor(1,.75f,.4f));
        return;
    }
    if(P->bCityMap) {
        DrawRect(FLinearColor(.008f,.015f,.025f,.98f),0,0,W,H);
        Line(TEXT("夜行城市  /  M 或 Esc 返回"),30,25,FLinearColor(.35f,1,.8f),1.7f);
        const float MapW=FMath::Min(W-360*Scale,(H-160*Scale)*190.f/130.f),MapH=MapW*130.f/190.f,Left=28,Top=88*Scale;
        DrawRect(FLinearColor(.04f,.075f,.08f),Left,Top,MapW,MapH);
        auto Project=[&](FVector V) {return FVector2D(Left+(V.X-NBCity::MinX)/(NBCity::MaxX-NBCity::MinX)*MapW,Top+(NBCity::MaxY-V.Y)/(NBCity::MaxY-NBCity::MinY)*MapH);};
        auto Road=[&](FVector A,FVector B,FLinearColor C,float Width) {const auto U=Project(A),V=Project(B);DrawLine(U.X,U.Y,V.X,V.Y,C,Width);};
        for(float X:NBCity::RoadX()) Road({X,-53000,0},{X,53000,0},FLinearColor(.3f,.37f,.4f),3);
        for(float Y:NBCity::RoadY()) Road({-75000,Y,0},{72000,Y,0},FLinearColor(.3f,.37f,.4f),3);
        Road({-70000,-20000,0},{62000,-20000,0},FLinearColor(.95f,.68f,.2f),4);
        Road({90000,-50000,0},{90000,50000,0},FLinearColor(.6f,.72f,.8f),11);
        for(TActorIterator<ANBCar> It(GetWorld());It;++It) {
            const auto V=Project(It->GetActorLocation());DrawRect(It->bTraffic?FLinearColor(.35f,.85f,.65f):FLinearColor(.5f,.65f,.95f),V.X-1.5,V.Y-1.5,3,3);
        }
        const FVector Viewer=P->Car?P->Car->GetActorLocation():P->GetActorLocation();const auto You=Project(Viewer);
        DrawRect(FLinearColor::White,You.X-4,You.Y-4,8,8);
        Line(TEXT("地形 1.9 × 1.3 km"),Left,Top+MapH+12*Scale,FLinearColor(.7f,.75f,.8f));
        Line(TEXT("白点：你   绿点：车流   黄线：高架"),Left,Top+MapH+36*Scale,FLinearColor(.7f,.8f,.75f));
        float ListY=Top;const float Sidebar=Left+MapW+22*Scale;
        int Number=0;
        for(const auto& Place:NBCity::Places()) {
            const auto Marker=Project(Place.Position);DrawRect(FLinearColor(1,.65f,.25f),Marker.X-3,Marker.Y-3,6,6);
            Line(FString::FromInt(++Number),Marker.X+5,Marker.Y-8,FLinearColor(1,.8f,.5f));
            Line(FString::Printf(TEXT("%d  %s"),Number,Place.Name),Sidebar,ListY,FLinearColor(.8f,.95f,.9f),1.15f);
            Line(FString::Printf(TEXT("距离 %.0f m"),FVector::Dist2D(Viewer,Place.Position)/100),Sidebar,ListY+25*Scale,FLinearColor(.6f,.7f,.75f));ListY+=66*Scale;
        }
        return;
    }
    // Draw the actual game aid on the HUD, rather than using development debug lines.
    // One fixed color for the cue line, contact ring and short target direction.
    if(P->Table&&P->bGuide&&!P->bPoolStanding) {
        const auto& S=P->Table->Sim;
        if(!S.active&&!S.rules.ballInHand&&S.rules.winner==-1&&(P->bPractice||S.rules.turn==0)) {
            const double Yaw=FMath::DegreesToRadians(P->AimYaw);
            const auto Guide=S.aimGuide({std::cos(Yaw),std::sin(Yaw)},P->Power,P->SideSpin,P->FollowSpin);
            const FLinearColor Color(.88f,.92f,.96f,1.f);
            auto Project=[&](NBPool::Vec Point,FVector2D& Screen) {
                return GetOwningPlayerController()->ProjectWorldLocationToScreen(P->Table->GetActorLocation()+FVector(Point.x,Point.y,4.36),Screen,true);
            };
            auto Segment=[&](NBPool::Vec A,NBPool::Vec B,float Width) {
                FVector2D SA,SB;
                if(Project(A,SA)&&Project(B,SB)) DrawLine(SA.X,SA.Y,SB.X,SB.Y,Color,Width*Scale);
            };
            if(Guide.valid) {
                Segment(Guide.start,Guide.end,1.5f);
                if(Guide.target>=1) for(int I=0;I<24;I++) {
                    const double A=I*2*PI/24,B=(I+1)*2*PI/24;
                    Segment(Guide.end+NBPool::Vec{std::cos(A),std::sin(A)}*NBPool::Simulation::Radius,
                            Guide.end+NBPool::Vec{std::cos(B),std::sin(B)}*NBPool::Simulation::Radius,1.15f);
                }
                if(Guide.objectLine) Segment(Guide.objectStart,Guide.objectEnd,1.5f);
            }
        }
    }
    DrawRect(FLinearColor(.008f,.012f,.025f,.86f),20,20,420*Scale,88*Scale);
    Line(TEXT("NIGHTBLOCK / 夜行街区"),36,32,FLinearColor(.3f,1,.8f),1.35f);
    if(!P->Table) {
        Line(TEXT("F2 换车  |  M 城市地图"),W-275*Scale,34*Scale,FLinearColor(.65f,.9f,.85f),1.05f);
        if(P->GarageNotice>0) Line(P->GarageMessage,30,H-220*Scale,FLinearColor(1,.8f,.45f));
    }
    Line(!P->Car?FString::Printf(TEXT("H 操作 | %s灵敏度 %.1f | [ 降低  ] 提高"),P->Table?TEXT("球杆"):TEXT("视角"),P->Table?P->PoolSensitivity:P->LookSensitivity):TEXT("0.1  单机原型  |  H 显示操作"),36,64,FLinearColor(.65f,.72f,.8f));
    Line(P->Interaction(),W*.5f-180*Scale,H-58*Scale,FLinearColor(.5f,1,.8f));
    if(!P->Table) {
        const FVector Origin=P->Car?P->Car->GetActorLocation():P->GetActorLocation();
        const FVector Entrance(1400,1400,100);
        const bool AtDoor=FVector::Dist2D(Origin,Entrance)<450;
        const bool InsideHall=Origin.X>650 && Origin.X<2150 && Origin.Y>1500 && Origin.Y<3200;
        const bool GuideToTable=!P->Car&&(AtDoor||InsideHall);
        FVector Goal=Entrance;
        if(GuideToTable) {
            for(TActorIterator<ANBTable> It(GetWorld());It;++It) {Goal=It->GetActorLocation();break;}
        }
        const float Distance=static_cast<float>(FVector::Dist2D(Origin,Goal)/100.0);
        const float Heading=GetOwningPlayerController()->PlayerCameraManager->GetCameraRotation().Yaw;
        const float Bearing=FMath::FindDeltaAngleDegrees(Heading,static_cast<float>((Goal-Origin).Rotation().Yaw));
        const TCHAR* Direction=FMath::Abs(Bearing)>135?TEXT("在身后 / BEHIND"):Bearing>25?TEXT("向右 / RIGHT"):Bearing<-25?TEXT("向左 / LEFT"):TEXT("前方 / AHEAD");
        DrawRect(FLinearColor(.008f,.025f,.03f,.9f),20,125*Scale,420*Scale,95*Scale);
        Line(FString::Printf(TEXT("%s   %.0f m"),GuideToTable?TEXT("球桌 / POOL TABLE"):TEXT("台球厅 / BILLIARDS"),Distance),36,138*Scale,FLinearColor(.3f,1.f,.8f),1.1f);
        Line(Direction,36,166*Scale);
        Line(P->Car?TEXT("空格刹停 → E 下车 → 进入绿色灯框门口"):GuideToTable?TEXT("进入店内，走到球桌旁按 E"):TEXT("沿人行道寻找绿色灯框入口"),36,194*Scale);
    }
    if(P->Table) {
        auto& S=P->Table->Sim;
        DrawRect(FLinearColor(.008f,.012f,.025f,.9f),20,125*Scale,420*Scale,250*Scale);
        Line(P->bPoolStanding?TEXT("起身观察 / WASD 绕桌"):P->SpinPracticeMode==1?TEXT("杆法练习 / 高杆、低杆"):P->SpinPracticeMode==2?TEXT("杆法练习 / 碰库加塞"):P->bPractice?TEXT("自由练习 / PRACTICE"):TEXT("中式八球 / 你 vs 电脑"),36,140*Scale,FLinearColor(.3f,1,.8f),1.15f);
        Line(FString::Printf(TEXT("YOU: %s   AI: %s   TURN: %s"),*GroupName(S.rules.groups[0]),*GroupName(S.rules.groups[1]),P->bPractice?TEXT("YOU"):S.rules.turn==0?TEXT("YOU"):TEXT("AI")),36,176*Scale);
        Line(UTF8_TO_TCHAR(S.rules.message.c_str()),36,205*Scale,FLinearColor(1,.75f,.35f));
        Line(FString::Printf(TEXT("%s %d%%    指定袋口 %d"),P->bCharging?TEXT("蓄力"):TEXT("力度"),FMath::RoundToInt(P->Power*100),P->CalledPocket+1),36,237*Scale);
        DrawRect(FLinearColor(.12f,.16f,.2f),36,264*Scale,350*Scale,8*Scale);
        DrawRect(FLinearColor(.3f,1,.8f),36,264*Scale,350*Scale*P->Power,8*Scale);
        Line(FString::Printf(TEXT("%s %d%%   %s %d%%"),P->SideSpin<0?TEXT("左塞"):TEXT("右塞"),FMath::RoundToInt(FMath::Abs(P->SideSpin)*100),P->FollowSpin<0?TEXT("低杆"):TEXT("高杆"),FMath::RoundToInt(FMath::Abs(P->FollowSpin)*100)),36,285*Scale);
        Line(TEXT("按住左键蓄力 / 松开击球 | 2 秒满力 | 右键取消"),36,312*Scale,FLinearColor(.65f,.8f,.9f),.9f);
        float SX=W-95*Scale,SY=92*Scale,SR=48*Scale;
        for(int I=0;I<64;I++) {
            float A=I*2*PI/64,B=(I+1)*2*PI/64;
            DrawLine(SX+FMath::Cos(A)*SR,SY+FMath::Sin(A)*SR,SX+FMath::Cos(B)*SR,SY+FMath::Sin(B)*SR,FLinearColor(.9f,.9f,.85f),2);
            if(I%2==0) DrawLine(SX+FMath::Cos(A)*SR*.5f,SY+FMath::Sin(A)*SR*.5f,SX+FMath::Cos(B)*SR*.5f,SY+FMath::Sin(B)*SR*.5f,FLinearColor(.4f,.8f,.65f),1);
        }
        Line(TEXT("I 高杆  K 低杆"),W-180*Scale,SY+SR+12*Scale,FLinearColor(.8f,.9f,.85f),.85f);
        Line(TEXT("J 左塞  L 右塞"),W-180*Scale,SY+SR+34*Scale,FLinearColor(.8f,.9f,.85f),.85f);
        DrawLine(SX-SR,SY,SX+SR,SY,FLinearColor(.3f,.35f,.4f));DrawLine(SX,SY-SR,SX,SY+SR,FLinearColor(.3f,.35f,.4f));
        DrawRect(FLinearColor(1,.2f,.1f),SX+P->SideSpin*SR*.5f-3,SY-P->FollowSpin*SR*.5f-3,6,6);
        if(S.rules.ballInHand) {
            Line(P->bPoolStanding?TEXT("自由球：先按 E 回到球杆，再摆放白球"):TEXT("自由球：WASD 移动 | Shift 微调 | 回车/左键放下"),36,325*Scale,FLinearColor(1,.75f,.35f),.9f);
            if(P->bCuePlacementInvalid||!S.canPlaceCue(P->CuePlacement)) Line(TEXT("此处放不下：请避开其他球和袋口"),36,350*Scale,FLinearColor(1,.5f,.35f),.9f);
        } else if(P->CuePlacementNotice>0) Line(TEXT("白球位置已确认，可以瞄准击球"),36,350*Scale,FLinearColor(.6f,1,.8f),.9f);
        else if(!S.active&&S.isRacked()) Line(TEXT("开球建议：左键蓄力至 80%～100%"),36,350*Scale,FLinearColor(.6f,1,.8f),.9f);
        if(P->bHelp) {
            float Y=H-256*Scale;
            DrawRect(FLinearColor(.008f,.012f,.025f,.86f),20,Y-10*Scale,(P->bOverhead?420:580)*Scale,171*Scale);
            for(const FString& T:TArray<FString>{TEXT("鼠标瞄准/上下观察 | 按住右键独立看球型"),TEXT("按住左键蓄力 → 松开击球 | 2 秒达到 100%"),TEXT("I 高杆 K 低杆 J 左塞 L 右塞 | Home 归中"),TEXT("Shift+鼠标 微调杆法 | T 直球/碰库练习"),TEXT("E 起身/回杆 | WASD 走动 | Tab 俯视 | F 离开"),TEXT("右键取消蓄力 | G 辅助线 | P 练习 | N 重摆")}) {Line(T,30,Y);Y+=26*Scale;}
        }
    } else if(P->Car) {
        const auto& D=P->Car->Driving;
        const FString Gear=D.gear<0?TEXT("R"):D.gear==0?TEXT("N"):FString::Printf(TEXT("D%d"),D.gear);
        Line(FString::Printf(TEXT("%03d km/h   %s"),FMath::RoundToInt(FMath::Abs(P->Car->Speed)*.036f),*Gear),W-365*Scale,H-155*Scale,FLinearColor(.3f,1,.8f),2);
        Line(FString::Printf(TEXT("%s   |   %.0f RPM"),NBVehicleCatalog()[P->Car->ModelIndex].Label,D.rpm),W-420*Scale,H-193*Scale,FLinearColor(.75f,.85f,.9f),.95f);
        Line(D.limitKmh>0?FString::Printf(TEXT("限速 %.0f km/h"),D.limitKmh):TEXT("限速关闭"),W-365*Scale,H-100*Scale,FLinearColor(.8f,.9f,.85f));
        Line(D.cruise?FString::Printf(TEXT("定速巡航 %.0f km/h"),D.cruiseKmh):TEXT("C 开启定速巡航"),W-365*Scale,H-73*Scale,FLinearColor(.7f,.9f,.8f));
        if(FMath::Abs(D.slip)>.17&&FMath::Abs(P->Car->Speed)>650)
            Line(FString::Printf(TEXT("漂移 %.0f°  |  松开空格，反打回正"),FMath::Abs(FMath::RadiansToDegrees(D.slip))),W-420*Scale,H-228*Scale,FLinearColor(1,.75f,.3f),1.1f);
        if(P->bHelp) {Line(TEXT("W 油门 / S 刹车倒车 / A D 转向 / 空格 手刹漂移 / V 视角"),30,H-154*Scale);Line(TEXT("入弯时空格 + 转向，松开空格后反打；低速空格停车"),30,H-126*Scale);Line(TEXT("鼠标观察 / 滚轮调整限速 / Backspace 取消限速 / C 定速"),30,H-98*Scale);}
    } else {
        float CX=W/2,CY=H/2;DrawLine(CX-10,CY,CX-4,CY,FLinearColor::White);DrawLine(CX+4,CY,CX+10,CY,FLinearColor::White);
        DrawLine(CX,CY-10,CX,CY-4,FLinearColor::White);DrawLine(CX,CY+4,CX,CY+10,FLinearColor::White);
        Line(FString::Printf(TEXT("%s  %02d/%d  |  HEALTH %d"),NBActors::Weapons()[P->WeaponIndex].Label,P->Ammo,NBActors::Weapons()[P->WeaponIndex].Magazine,FMath::RoundToInt(P->Health)),W-440*Scale,H-110*Scale,FLinearColor(.9f,.95f,1),1.3f);
        if(P->bHelp) {Line(TEXT("WASD 移动 | Shift 跑步 | 空格 跳跃 | E 交互 | V 视角 | F3 换人物"),30,H-175*Scale);Line(TEXT("1–5 换枪 | 左键射击 | 右键瞄准 | R 换弹 | N 消音器 | B 瞄具"),30,H-145*Scale);}
    }
}
ANBGameMode::ANBGameMode() {DefaultPawnClass=ANBPlayer::StaticClass();HUDClass=ANBHUD::StaticClass();}
void ANBGameMode::StartPlay() {
    auto* Scene=GetWorld()->SpawnActor<ANBWorld>();Scene->Build();Super::StartPlay();
}
