#include "NBGame.h"
#include "VehicleCatalogData.h"
#include "CityTraffic.h"
#include "CityLayout.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"

const TArray<FNBVehicleSpec>& NBVehicleCatalog() {return NBVehicleCatalogData();}

ANBCar::ANBCar() {
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.bStartWithTickEnabled=false;
    Collider=CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));RootComponent=Collider;
    Collider->SetMobility(EComponentMobility::Movable);Collider->SetBoxExtent(FVector(244,100,55));
    Collider->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}
void ANBCar::Build(int Index) {
    const auto& Catalog=NBVehicleCatalog();
    if(Index<0) {
        FString Selected;GConfig->GetString(TEXT("NightBlock.Vehicle"),TEXT("Selected"),Selected,GGameUserSettingsIni);
        for(int I=0;I<Catalog.Num();++I) if(Selected==Catalog[I].Id) Index=I;
        if(Index<0) for(int I=0;I<Catalog.Num();++I) if(FString(Catalog[I].Id)==TEXT("AUD_RS6_03")) Index=I;
    }
    if(!ChangeModel(FMath::Max(0,Index))) UE_LOG(LogTemp,Error,TEXT("NB_VEHICLE missing fleet model %d"),Index);
}
bool ANBCar::ChangeModel(int Index) {
    const auto& Catalog=NBVehicleCatalog();if(!Catalog.IsValidIndex(Index)||(FMath::Abs(Speed)>120&&(!bTraffic||Driver))||bExploded) return false;
    const auto& Spec=Catalog[Index];
    TArray<UStaticMesh*> Meshes;TArray<FString> Names;Names.Add(TEXT("Body"));
    for(const auto& W:Spec.Wheels) Names.Add(W.Part);
    for(const auto& Name:Names) {
        const FString Path=FString::Printf(TEXT("/Game/Vehicles/Fleet/%s/SM_%s.SM_%s"),Spec.Id,*Name,*Name);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);if(!Mesh) return false;Meshes.Add(Mesh);
    }
    const FVector GroundAnchor=GetActorLocation()-FVector(0,0,GroundLift);
    for(int I=VehicleParts.Num()-1;I>=0;--I) if(IsValid(VehicleParts[I])) VehicleParts[I]->DestroyComponent();
    VehicleParts.Reset();Wheels.Reset();SteeringPivots.Reset();WheelRadii.Reset();WheelAngles.Reset();
    ModelIndex=Index;GroundLift=Spec.Lift();
    FrontExtent=FMath::Max(float(FMath::Abs(Spec.BodyMin.X)),float(FMath::Abs(Spec.BodyMax.X)));
    Collider->SetBoxExtent(FVector(FrontExtent,FMath::Max(FMath::Abs(Spec.BodyMin.Y),FMath::Abs(Spec.BodyMax.Y)),GroundLift-10));
    SetActorLocation(GroundAnchor+FVector(0,0,GroundLift));
    DriverViewOffset=Spec.DriverView-FVector(0,0,GroundLift);
    Driving.wheelbase=Spec.Wheels.Num()>1?FMath::Abs(Spec.Wheels[0].Center.X-Spec.Wheels.Last().Center.X):275;
    Driving.wheelbase=FMath::Clamp(Driving.wheelbase,180.,430.);
    Driving.maxSpeed=Spec.BodyMax.Z>190?4500:6100;Driving.acceleration=Spec.BodyMax.Z>190?300:440;
    Driving.speed=Speed=0;Driving.cruise=false;Driving.slip=Driving.drift=Driving.yawRate=Driving.steer=0;
    TravelVelocity=FVector::ZeroVector;LastTireMarks.Reset();
    for(int I=0;I<Meshes.Num();++I) {
        USceneComponent* Parent=RootComponent;
        if(I>0) {
            const auto& W=Spec.Wheels[I-1];
            auto* Pivot=NewObject<USceneComponent>(this,MakeUniqueObjectName(this,USceneComponent::StaticClass(),*FString::Printf(TEXT("Pivot_%s"),W.Part)));
            Pivot->SetMobility(EComponentMobility::Movable);Pivot->SetupAttachment(RootComponent);
            Pivot->SetRelativeLocation(W.Center-FVector(0,0,GroundLift));
            AddInstanceComponent(Pivot);Pivot->RegisterComponent();VehicleParts.Add(Pivot);Parent=Pivot;
            if(W.Steers) SteeringPivots.Add(Pivot);
        }
        auto* Visual=NewObject<UStaticMeshComponent>(this,MakeUniqueObjectName(this,UStaticMeshComponent::StaticClass(),*FString::Printf(TEXT("Visual_%s"),*Names[I])));
        Visual->SetMobility(EComponentMobility::Movable);Visual->SetupAttachment(Parent);Visual->SetStaticMesh(Meshes[I]);
        Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);Visual->SetCullDistance(24000);
        if(I==0) Visual->SetRelativeLocation(FVector(0,0,-GroundLift));
        for(int Slot=0;Slot<Visual->GetNumMaterials();++Slot) Visual->CreateAndSetMaterialInstanceDynamic(Slot);
        AddInstanceComponent(Visual);Visual->RegisterComponent();VehicleParts.Add(Visual);
        if(I>0) {Wheels.Add(Visual);WheelRadii.Add(Spec.Wheels[I-1].Radius);WheelAngles.Add(0);}
    }
    for(float Side:{-1.f,1.f}) {
        auto* Lamp=NewObject<USpotLightComponent>(this);Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetupAttachment(RootComponent);Lamp->SetRelativeLocation(FVector(Spec.BodyMax.X+5,Side*58,10));
        Lamp->SetRelativeRotation(FRotator(-6,0,0));Lamp->SetIntensityUnits(ELightUnits::Lumens);Lamp->SetIntensity(1100);
        Lamp->SetLightColor(FLinearColor(.85f,.9f,1.f));Lamp->SetAttenuationRadius(4000);
        Lamp->SetInnerConeAngle(18);Lamp->SetOuterConeAngle(40);Lamp->SetCastShadows(false);
        AddInstanceComponent(Lamp);Lamp->RegisterComponent();VehicleParts.Add(Lamp);
    }
    Collider->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);bImportedModel=true;return true;
}
void ANBCar::FollowGround(float Dt) {
    FCollisionQueryParams Query;Query.AddIgnoredActor(this);
    const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
    const auto& Spec=NBVehicleCatalog()[ModelIndex];
    TArray<FVector> Contacts;
    for(const auto& W:Spec.Wheels) {
        const FVector At=GetActorTransform().TransformPosition(FVector(W.Center.X,W.Center.Y,0));
        FHitResult Hit;
        if(GetWorld()->LineTraceSingleByObjectType(Hit,At+FVector(0,0,180),At-FVector(0,0,430),Objects,Query)&&Hit.Normal.Z>.65) Contacts.Add(Hit.ImpactPoint);
    }
    if(Contacts.Num()>=2) {
        float Z=0;for(auto P:Contacts) Z+=P.Z;Z/=Contacts.Num();
        const float TargetZ=Z+GroundLift;
        if(GetActorLocation().Z-TargetZ<130) {
            FVector Position=GetActorLocation();Position.Z=FMath::FInterpTo(float(Position.Z),TargetZ,Dt,18);SetActorLocation(Position);
            const FVector Forward=GetActorForwardVector(),Right=GetActorRightVector();
            float Front=0,Rear=0,Left=0,RightZ=0;int NF=0,NR=0,NL=0,NNR=0;
            for(auto P:Contacts) {
                const FVector Delta=P-Position;
                if(FVector::DotProduct(Delta,Forward)>0){Front+=P.Z;++NF;}else{Rear+=P.Z;++NR;}
                if(FVector::DotProduct(Delta,Right)>0){RightZ+=P.Z;++NNR;}else{Left+=P.Z;++NL;}
            }
            FRotator Rotation=GetActorRotation();
            if(NF&&NR) Rotation.Pitch=FMath::FInterpTo(float(Rotation.Pitch),FMath::RadiansToDegrees(FMath::Atan2(Front/NF-Rear/NR,float(Driving.wheelbase))),Dt,12);
            if(NL&&NNR) Rotation.Roll=FMath::FInterpTo(float(Rotation.Roll),-FMath::RadiansToDegrees(FMath::Atan2(RightZ/NNR-Left/NL,150.f)),Dt,12);
            SetActorRotation(Rotation);VerticalSpeed=0;return;
        }
    }
    VerticalSpeed-=980*Dt;FHitResult GroundHit;AddActorWorldOffset(FVector(0,0,VerticalSpeed*Dt),true,&GroundHit);
    if(GroundHit.bBlockingHit) VerticalSpeed=0;
}
void ANBCar::Drive(float Throttle,float Steering,bool Brake,float Dt) {
    if(bExploded||!bImportedModel||!FMath::IsFinite(Dt)||Dt<=0) return;
    const FQuat StartFacing=GetActorQuat();
    Driving.speed=Speed;Driving.step({Throttle,Steering,Brake},Dt);Speed=float(Driving.speed);
    FRotator Rotation=GetActorRotation();Rotation.Yaw+=FMath::RadiansToDegrees(Driving.yawDelta);SetActorRotation(Rotation);
    TravelVelocity=(GetActorForwardVector()*FMath::Cos(Driving.slip)+GetActorRightVector()*FMath::Sin(Driving.slip))*Speed;
    if(Driver) for(const auto& Wheel:Wheels) Wheel->SetVisibility(true);
    const FVector Before=GetActorLocation();FHitResult Hit;
    FVector Destination=Before+StartFacing.RotateVector(FVector(Driving.moveX,Driving.moveY,0));
    // Retry the untravelled portion after disabling a struck lamp's collider.
    // The next sweep still catches walls, other cars, and a second lamp.
    for(int Attempt=0;Attempt<8;++Attempt) {
        AddActorWorldOffset(Destination-GetActorLocation(),true,&Hit);
        if(!Hit.bBlockingHit) break;
        auto* Pole=Cast<ANBStreetlight>(Hit.GetActor());if(!Pole) break;
        Pole->KnockDown(TravelVelocity);
        Speed*=.94f;Driving.speed=Speed;TravelVelocity*=.94f;
        Destination=GetActorLocation()+(Destination-GetActorLocation())*.94f;
    }
    if(Hit.bBlockingHit) {
        if(FMath::Abs(Speed)>700) {FDamageEvent Event;TakeDamage(FMath::Abs(Speed)*.008f,Event,nullptr,this);
            if(auto* Ped=Cast<ANBPedestrian>(Hit.GetActor())) Ped->TakeDamage(100,Event,nullptr,this);}
        Speed*=-.12f;Driving.speed=Speed;Driving.slip=Driving.drift=Driving.yawRate=0;
        TravelVelocity=GetActorForwardVector()*Speed;
    }
    FollowGround(Dt);
    UpdateTireMarks();
    const float Distance=FVector::DotProduct(GetActorLocation()-Before,GetActorForwardVector());
    for(int I=0;I<Wheels.Num();++I) {
        WheelAngles[I]=FMath::Fmod(WheelAngles[I]+FMath::RadiansToDegrees(Distance/WheelRadii[I]),360.f);
        Wheels[I]->SetRelativeRotation(FRotator(-WheelAngles[I],0,0));
    }
    SteerDegrees=float(Driving.steer)*32/(1+FMath::Abs(Speed)*.0008f);
    for(const auto& Pivot:SteeringPivots) Pivot->SetRelativeRotation(FRotator(0,SteerDegrees,0));
}
void ANBCar::UpdateTireMarks() {
    if(!Driver||FMath::Abs(Speed)<650||FMath::Abs(Driving.slip)<.16) {LastTireMarks.Reset();return;}
    if(!TireMarks) {
        TireMarks=NewObject<UInstancedStaticMeshComponent>(this,TEXT("DriftTireMarks"));
        TireMarks->SetupAttachment(RootComponent);TireMarks->SetAbsolute(true,true,true);
        TireMarks->SetMobility(EComponentMobility::Movable);
        TireMarks->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        TireMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);TireMarks->SetCastShadow(false);
        TireMarks->SetCullDistance(12000);
        if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Street/Materials/MI_roadPaint.MI_roadPaint"))) {
            auto* Mat=UMaterialInstanceDynamic::Create(Base,TireMarks);Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.025f,.023f,.021f));
            TireMarks->SetMaterial(0,Mat);
        }
        AddInstanceComponent(TireMarks);TireMarks->RegisterComponent();TireMarks->SetWorldTransform(FTransform::Identity);
    }
    const auto& Spec=NBVehicleCatalog()[ModelIndex];TArray<FVector> Points;
    for(const auto& W:Spec.Wheels) if(!W.Steers) {
        const FVector At=GetActorTransform().TransformPosition(W.Center-FVector(0,0,GroundLift));
        FHitResult Ground;FCollisionQueryParams Query;Query.AddIgnoredActor(this);
        if(GetWorld()->LineTraceSingleByObjectType(Ground,At+FVector(0,0,20),At-FVector(0,0,W.Radius+35),FCollisionObjectQueryParams(ECC_WorldStatic),Query)&&Ground.Normal.Z>.8)
            Points.Add(Ground.ImpactPoint+FVector(0,0,.7));
    }
    if(LastTireMarks.Num()!=Points.Num()) {LastTireMarks=Points;return;}
    for(int I=0;I<Points.Num();++I) {
        const FVector Delta=Points[I]-LastTireMarks[I];const float Length=Delta.Size();
        if(Length<18) continue;
        if(Length<250) {
            const FTransform Mark(Delta.Rotation(),(Points[I]+LastTireMarks[I])*.5,FVector(Length/100,.16,.008));
            if(TireMarks->GetInstanceCount()<256) TireMarks->AddInstance(Mark,true);
            else {TireMarks->UpdateInstanceTransform(NextTireMark,Mark,true,true);NextTireMark=(NextTireMark+1)%256;}
        }
        LastTireMarks[I]=Points[I];
    }
}
void ANBCar::StartTraffic(int Circuit,float Progress) {
    TrafficCircuit=Circuit;TrafficProgress=Progress;bTraffic=true;Driving.cruise=false;
    SetActorTickEnabled(true);SetActorTickInterval(0);
}
void ANBCar::BuildTraffic(int Index,int Circuit,float Progress) {
    ModelIndex=Index;const auto& Spec=NBVehicleCatalog()[Index];GroundLift=Spec.Lift();
    FrontExtent=FMath::Max(float(FMath::Abs(Spec.BodyMin.X)),float(FMath::Abs(Spec.BodyMax.X)));
    Collider->SetBoxExtent(FVector(FrontExtent,FMath::Max(FMath::Abs(Spec.BodyMin.Y),FMath::Abs(Spec.BodyMax.Y)),GroundLift-10));
    Collider->SetCollisionEnabled(ECollisionEnabled::NoCollision);StartTraffic(Circuit,Progress);
}
void ANBCar::RequestTrafficModel() {
    static int ActiveLoads=0;
    if(ModelLoad||ActiveLoads>=2) return;
    const auto& Spec=NBVehicleCatalog()[ModelIndex];TArray<FSoftObjectPath> Paths;
    Paths.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Vehicles/Fleet/%s/SM_Body.SM_Body"),Spec.Id)));
    for(const auto& W:Spec.Wheels) Paths.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Vehicles/Fleet/%s/SM_%s.SM_%s"),Spec.Id,W.Part,W.Part)));
    ++ActiveLoads;TWeakObjectPtr<ANBCar> Weak(this);const int Index=ModelIndex;
    ModelLoad=UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths,[Weak,Index] {
        --ActiveLoads;if(!Weak.IsValid()) return;auto* Car=Weak.Get();
        if(Car->bTraffic&&!Car->Driver&&!Car->bExploded&&Car->ModelIndex==Index) {
            const float OldSpeed=Car->Speed;Car->ChangeModel(Index);Car->Speed=OldSpeed;Car->Driving.speed=OldSpeed;
        }
        Car->ModelLoad.Reset();
    });
}
void ANBCar::Tick(float Dt) {
    Super::Tick(Dt);if(!bTraffic||Driver||bExploded) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const FVector Viewer=PC?PC->GetFocalLocation():FVector::ZeroVector;
    const float Distance=FVector::DistSquared(Viewer,GetActorLocation());
    for(const auto& Wheel:Wheels) Wheel->SetVisibility(Distance<FMath::Square(15000.f));
    TArray<USpotLightComponent*> Headlights;GetComponents<USpotLightComponent>(Headlights);
    for(auto* Headlight:Headlights) Headlight->SetVisibility(Distance<FMath::Square(12000.f));
    const float Desired=950+(ModelIndex%5)*70.f;
    if(!bImportedModel&&Distance<FMath::Square(30000.f)) RequestTrafficModel();
    if(Distance>FMath::Square(30000.f)||!bImportedModel) {
        SetActorTickInterval(.2f);TrafficProgress+=Desired*Dt;
        FVector Tangent;const FVector Ground=NBTraffic::Sample(TrafficCircuit,TrafficProgress,&Tangent);
        SetActorLocation(Ground+FVector(0,0,GroundLift));SetActorRotation(Tangent.Rotation());
        Speed=Desired;Driving.speed=Speed;TravelVelocity=Tangent*Speed;
        for(int I=0;I<Wheels.Num();++I) {
            WheelAngles[I]=FMath::Fmod(WheelAngles[I]+FMath::RadiansToDegrees(Speed*Dt/WheelRadii[I]),360.f);
            Wheels[I]->SetRelativeRotation(FRotator(-WheelAngles[I],0,0));
        }
        return;
    }
    SetActorTickInterval(0);TrafficProgress=NBTraffic::Closest(TrafficCircuit,GetActorLocation());
    const FVector Ahead=NBTraffic::Sample(TrafficCircuit,TrafficProgress+FMath::Max(650.f,FMath::Abs(Speed)*1.1f));
    const float Error=FRotator::NormalizeAxis((Ahead-GetActorLocation()).Rotation().Yaw-GetActorRotation().Yaw);
    float TargetSpeed=FMath::Abs(Error)>12?380.f:Desired;
    FCollisionQueryParams Query;Query.AddIgnoredActor(this);FHitResult Obstacle;
    const float ProbeRadius=FMath::Clamp(float(Collider->GetScaledBoxExtent().Y)+10,80.f,180.f);
    const FVector Start=GetActorLocation()+GetActorForwardVector()*(FrontExtent+25)+FVector(0,0,ProbeRadius+25-GroundLift);
    const FVector End=Start+GetActorForwardVector()*(200+FMath::Abs(Speed)*1.2f);
    if(GetWorld()->SweepSingleByChannel(Obstacle,Start,End,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(ProbeRadius),Query)) TargetSpeed=0;
    const float Throttle=TargetSpeed==0?(Speed>10?-1.f:0.f):Speed<TargetSpeed-25?1.f:Speed>TargetSpeed+25?-.65f:0.f;
    Drive(Throttle,FMath::Clamp(Error/23.f,-1.f,1.f),TargetSpeed==0&&FMath::Abs(Speed)<30,Dt);
}
float ANBCar::TakeDamage(float Amount,FDamageEvent const& Event,AController* EventInstigator,AActor* Causer) {
    if(bExploded) return 0;Health-=Amount;
    if(Health<=0) {
        bExploded=true;bTraffic=false;SetActorTickEnabled(false);Speed=0;Driving.speed=0;
        if(Driver) Driver->ExitCar(true);
        auto* Fire=GetWorld()->SpawnActor<ANBEffect>(GetActorLocation()+FVector(0,0,100),FRotator::ZeroRotator);
        Fire->Init(FLinearColor(1,.12f,.01f),170,1.1f,true);
        auto* Smoke=GetWorld()->SpawnActor<ANBEffect>(GetActorLocation()+FVector(0,0,260),FRotator::ZeroRotator);
        Smoke->Init(FLinearColor(.05f,.05f,.06f),110,4,false);
        TArray<AActor*> Ignore;Ignore.Add(this);
        UGameplayStatics::ApplyRadialDamage(this,70,GetActorLocation(),650,UDamageType::StaticClass(),Ignore,this,EventInstigator,false);
        for(const auto& Wheel:Wheels) Wheel->SetCastShadow(true);
        TArray<UStaticMeshComponent*> Components;GetComponents<UStaticMeshComponent>(Components);
        for(auto* Mesh:Components) for(int Slot=0;Slot<Mesh->GetNumMaterials();++Slot)
            if(auto* Material=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot))) {Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.025f,.02f,.02f));Material->SetScalarParameterValue(TEXT("Glow"),0);}
        TArray<ULightComponent*> Lights;GetComponents<ULightComponent>(Lights);for(auto* Light:Lights) Light->SetVisibility(false);
    }
    return Amount;
}
