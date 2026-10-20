#include "StreetEnvironment.h"
#include "NBGame.h"
#include "CityLayout.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace {
struct Street {
    AActor* Owner;
    TMap<FString,UHierarchicalInstancedStaticMeshComponent*> Batches;
    void BreakableLamp(FVector Position,float Yaw,FVector LightPosition,bool Warm,float Power,float Radius) {
        auto* Pole=Owner->GetWorld()->SpawnActor<ANBStreetlight>(Position,FRotator(0,Yaw,0));
        if(Pole) Pole->Build(LightPosition,Warm,Power,Radius);
    }
    UMaterialInterface* Material(const TCHAR* Name) {
        return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Street/Materials/MI_%s.MI_%s"),Name,Name));
    }
    void Add(const TCHAR* Name,FVector Position,float Yaw=0,bool Collision=true,FVector Scale=FVector::OneVector) {
        auto*& Batch=Batches.FindOrAdd(Name);
        if(!Batch) {
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Street/Meshes/SM_%s.SM_%s"),Name,Name));
            if(!Mesh) {UE_LOG(LogTemp,Error,TEXT("NB_STREET missing mesh %s"),Name);return;}
            Batch=NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
            Batch->SetupAttachment(Owner->GetRootComponent());
            Batch->SetMobility(EComponentMobility::Movable);
            Batch->SetStaticMesh(Mesh);
            Batch->SetCollisionEnabled(Collision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
            Batch->SetCollisionObjectType(ECC_WorldStatic);
            Batch->SetCollisionResponseToAllChannels(ECR_Block);
            Batch->SetCullDistances(0,130000);
            Batch->bAutoRebuildTreeOnInstanceChanges=false;
            Owner->AddInstanceComponent(Batch);Batch->RegisterComponent();
        }
        Batch->AddInstance(FTransform(FRotator(0,Yaw,0),Position,Scale));
    }
    void Instance(FVector Pos,FVector Size,const TCHAR* Mat,FLinearColor Color=FLinearColor::White,bool Collision=false,FRotator Rotation=FRotator::ZeroRotator) {
        const FString Key=FString::Printf(TEXT("City_%s_%s_%d"),Mat,*Color.ToString(),Collision);
        auto*& Batch=Batches.FindOrAdd(Key);
        if(!Batch) {
            Batch=NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
            Batch->SetupAttachment(Owner->GetRootComponent());Batch->SetMobility(EComponentMobility::Movable);
            Batch->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            if(auto* Base=Material(Mat)) {
                auto* Dynamic=UMaterialInstanceDynamic::Create(Base,Batch);
                Dynamic->SetVectorParameterValue(TEXT("Color"),Color);Batch->SetMaterial(0,Dynamic);
            }
            Batch->SetCollisionEnabled(Collision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
            Batch->SetCollisionObjectType(ECC_WorldStatic);
            Batch->SetCollisionResponseToAllChannels(ECR_Block);Batch->SetCullDistances(0,150000);
            Batch->bAutoRebuildTreeOnInstanceChanges=false;
            Owner->AddInstanceComponent(Batch);Batch->RegisterComponent();
        }
        Batch->AddInstance(FTransform(Rotation,Pos,Size/100));
    }
    void Line(FVector A,FVector B,float Width,FLinearColor Color,float Thickness=1) {
        Instance((A+B)/2,{(B-A).Size(),Width,Thickness},TEXT("roadPaint"),Color,false,(B-A).Rotation());
    }
    void Ring(FVector Center,float Radius,FLinearColor Color,float Width=5,int Segments=48,float From=0,float To=2*PI) {
        for(int I=0;I<Segments;++I) {
            const float A=FMath::Lerp(From,To,float(I)/Segments),B=FMath::Lerp(From,To,float(I+1)/Segments);
            Line(Center+FVector(FMath::Cos(A),FMath::Sin(A),0)*Radius,Center+FVector(FMath::Cos(B),FMath::Sin(B),0)*Radius,Width,Color);
        }
    }
    UStaticMeshComponent* Box(FVector Pos,FVector Size,const TCHAR* Mat,bool Collision=true,FVector2D UV=FVector2D(1,1)) {
        auto* Part=NewObject<UStaticMeshComponent>(Owner);
        Part->SetupAttachment(Owner->GetRootComponent());Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Part->SetRelativeLocation(Pos);Part->SetRelativeScale3D(Size/100);
        Part->SetCollisionEnabled(Collision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
        Part->SetCollisionObjectType(ECC_WorldStatic);
        Part->SetCollisionResponseToAllChannels(ECR_Block);
        if(auto* Base=Material(Mat)) {
            auto* Dynamic=UMaterialInstanceDynamic::Create(Base,Part);
            Dynamic->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(UV.X,UV.Y,0,0));
            Part->SetMaterial(0,Dynamic);
        }
        Owner->AddInstanceComponent(Part);Part->RegisterComponent();return Part;
    }
    void Label(FString Caption,FVector Pos,float Size,FColor Color,float Yaw=-90) {
        auto* Text=NewObject<UTextRenderComponent>(Owner);Text->SetupAttachment(Owner->GetRootComponent());
        Text->SetRelativeLocation(Pos);Text->SetRelativeRotation(FRotator(0,Yaw,0));
        Text->SetText(FText::FromString(Caption));Text->SetWorldSize(Size);Text->SetTextRenderColor(Color);
        Text->SetHorizontalAlignment(EHTA_Center);
        Owner->AddInstanceComponent(Text);Text->RegisterComponent();
    }
    void Lamp(FVector Pos,bool Warm,float Power=4200,float Radius=1800) {
        auto* Light=NewObject<UPointLightComponent>(Owner);Light->SetupAttachment(Owner->GetRootComponent());
        Light->SetMobility(EComponentMobility::Movable);Light->SetRelativeLocation(Pos);
        Light->SetIntensityUnits(ELightUnits::Lumens);Light->SetIntensity(Power);Light->SetAttenuationRadius(Radius);
        Light->SetLightColor(Warm?FLinearColor(1,.73f,.46f):FLinearColor(.6f,.8f,1));
        Light->SetCastShadows(false);Owner->AddInstanceComponent(Light);Light->RegisterComponent();
    }
};
#include "CityExpansion.inl"
}

bool BuildStreetEnvironment(AActor* Owner) {
    if(!LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Street/Meshes/SM_Tenement_A.SM_Tenement_A"))) return false;
    Street S{Owner,{}};
    auto* Sky=NewObject<UStaticMeshComponent>(Owner);
    Sky->SetupAttachment(Owner->GetRootComponent());Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    Sky->SetRelativeScale3D(FVector(6000));Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sky->SetCastShadow(false);Sky->SetReceivesDecals(false);
    Sky->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Street/Materials/M_NightSky.M_NightSky")));
    Owner->AddInstanceComponent(Sky);Sky->RegisterComponent();
    ExpandCity(S);
    S.Box({0,0,-32},{24000,18000,50},TEXT("Ground_white_stucco"));
    S.Box({0,0,0},{23000,2000,10},TEXT("Ground_asphalt_02"));
    // Cross streets break up the long corridor and give the blocks depth.
    for(float X:{-6400.f,6400.f}) S.Box({X,0,0},{2000,15000,10},TEXT("Ground_asphalt_02"));
    for(float Sign:{-1.f,1.f}) {
        // Pavement ends at cross streets instead of spanning their road surface.
        for(auto R:TArray<FVector2D>{{-11500,-7400},{-5400,5400},{7400,11500}}) {
            S.Box({(R.X+R.Y)/2,Sign*1475,4},{R.Y-R.X,950,16},TEXT("Ground_concrete_pavement"));
            S.Box({(R.X+R.Y)/2,Sign*1008,8},{R.Y-R.X,16,22},TEXT("Ground_concrete_pavement"));
        }
        // Unbroken double yellow center lines and narrow parking-lane borders.
        for(auto R:TArray<FVector2D>{{-11250,-7500},{-5300,5300},{7500,11250}}) {
            if(Sign>0) for(float Offset:{-12.f,12.f}) S.Box({(R.X+R.Y)/2,Offset,5.8},{R.Y-R.X,7,1},TEXT("roadPaint"),false)->CreateAndSetMaterialInstanceDynamic(0)->SetVectorParameterValue(TEXT("Color"),FLinearColor(.8f,.55f,.09f));
            S.Box({(R.X+R.Y)/2,Sign*780,5.8},{R.Y-R.X,6,1},TEXT("roadPaint"),false);
        }
        for(int X=-10800;X<11000;X+=620) {
            if(FMath::Abs(FMath::Abs(X)-6400)<1300) continue;
            S.Box({static_cast<double>(X),Sign*910,5.8},{6,240,1},TEXT("roadPaint"),false);
        }
        // Eight detailed building meshes are reused in a fixed original layout.
        const TCHAR* Names[]={TEXT("Tenement_A"),TEXT("Store_B"),TEXT("Loft_A"),TEXT("Store_A"),TEXT("Tenement_B"),TEXT("Store_C"),TEXT("Loft_B"),TEXT("Tenement_C")};
        const float Width[]={1000,1400,1700,1200,1200,1000,1500,1100};
        int Index=Sign<0?2:0;
        for(auto Range:TArray<FVector2D>{{-11000,-7350},{-5450,5450},{7350,11000}}) {
            float Left=static_cast<float>(Range.X);
            while(Left<Range.Y-800) {
                const int Variant=Index++%8;const float W=Width[Variant];
                if(Left+W>Range.Y) break;
                const float X=Left+W/2;
                // Keep the existing billiards room and its doorway fully clear.
                if(!(Sign>0&&X+W/2>450&&X-W/2<2400)) S.Add(Names[Variant],{X,Sign*1950,12},Sign>0?180:0);
                Left+=W+35;
            }
        }
        // Real cobra-head poles, fire hydrants, mailboxes and sidewalk furniture.
        for(int X=-10200;X<11000;X+=2100) {
            if(FMath::Abs(FMath::Abs(X)-6400)<1050) continue;
            const float Y=Sign*1160;
            S.BreakableLamp({static_cast<double>(X),Y,12},Sign>0?-90:90,
                {static_cast<double>(X),Y-Sign*300,767},(X/2100)%2==0,6200,2200);
            S.Add(TEXT("Hydrant"),{X+380.,Sign*1130,12});
            S.Add(TEXT("TrashCan"),{X-220.,Sign*1680,12});
        }
        for(float X:{-4600.f,3500.f,9300.f}) {
            S.Add(TEXT("Mailbox"),{X,Sign*1600,12},Sign>0?180:0);
            S.Add(TEXT("BikeRack"),{X+220,Sign*1600,12});
        }
    }
    // Zebra crossings, stop bars and side-street curb returns.
    for(float X:{-6400.f,6400.f}) {
        for(float Side:{-1.f,1.f}) {
            S.Box({X+Side*1100,0,5.9},{22,1450,1},TEXT("roadPaint"),false);
            for(int J=-6;J<=6;J++) S.Box({X+Side*870,J*140.,5.9},{260,65,1},TEXT("roadPaint"),false);
            S.Box({X,Side*1200,5.9},{1500,20,1},TEXT("roadPaint"),false);
            for(int J=-5;J<=5;J++) S.Box({X+J*140,Side*1030,5.9},{65,220,1},TEXT("roadPaint"),false);
            for(float Y:{-2700.f,2700.f}) S.Box({X+Side*1015,Y,5},{30,2200,20},TEXT("Ground_concrete_pavement"));
        }
        S.Label(TEXT("02  /  WEST AVE"),{X-900,1120,330},24,FColor(220,230,210));
    }
    // Brick shopfront cladding surrounds, but never covers, the four-metre entrance.
    for(float X:{920.f,1880.f}) {
        S.Box({X,1482,180},{540,16,360},TEXT("brickBrown"),false,{5.4,3.6});
        S.Box({X,1468,195},{350,12,190},TEXT("glass"),false);
        for(float Edge:{-175.f,175.f}) S.Box({X+Edge,1456,195},{9,12,194},TEXT("steelDark"),false);
        S.Box({X,1456,108},{350,12,9},TEXT("steelDark"),false);
        S.Box({X,1456,286},{350,12,9},TEXT("steelDark"),false);
    }
    S.Box({1400,1480,411},{1540,28,90},TEXT("brickBrown"),false,{15.4,.9});
    S.Box({1400,1445,348},{1510,95,20},TEXT("steelDark"),false);
    S.Box({1400,1500,468},{1580,42,22},TEXT("limestone"),false);
    S.Box({1400,1460,385},{1460,22,65},TEXT("steelDark"),false);
    S.Label(TEXT("AFTER HOURS  /  BILLIARDS"),{1400,1440,385},42,FColor(110,255,210));
    S.Lamp({900,1430,325},true,260,500);S.Lamp({1900,1430,325},true,260,500);
    S.Label(TEXT("OPEN  /  8 BALL"),{920,1440,205},24,FColor(220,170,90));
    S.Label(TEXT("02  NIGHTBLOCK"),{1880,1440,205},23,FColor(130,210,210));
    int Count=0;for(const auto& Entry:S.Batches) if(Entry.Value) {Count+=Entry.Value->GetInstanceCount();Entry.Value->BuildTreeIfOutdated(false,true);}
    UE_LOG(LogTemp,Display,TEXT("NB_STREET_READY variants=%d instances=%d source=Valdrada MIT / PolyHaven CC0"),S.Batches.Num(),Count);
    return true;
}
