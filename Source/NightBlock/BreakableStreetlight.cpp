#include "NBGame.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

ANBStreetlight::ANBStreetlight() {
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.bStartWithTickEnabled=false;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    Pole=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pole"));Pole->SetupAttachment(RootComponent);
    Pole->SetMobility(EComponentMobility::Movable);Pole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pole->SetCullDistance(130000);
    PoleCollision=CreateDefaultSubobject<UBoxComponent>(TEXT("PoleCollision"));PoleCollision->SetupAttachment(RootComponent);
    PoleCollision->SetBoxExtent(FVector(16,16,380));PoleCollision->SetRelativeLocation(FVector(0,0,380));
    PoleCollision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Light=CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));Light->SetupAttachment(RootComponent);
    Light->SetMobility(EComponentMobility::Movable);Light->SetCastShadows(false);
    Glow=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampHead"));Glow->SetupAttachment(RootComponent);
    Glow->SetMobility(EComponentMobility::Movable);Glow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Glow->SetCastShadow(false);Glow->SetCullDistance(24000);
}
void ANBStreetlight::Build(FVector LightPosition,bool Warm,float Power,float Radius) {
    Pole->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Street/Meshes/SM_Streetlight.SM_Streetlight")));
    const FVector Local=GetActorTransform().InverseTransformPosition(LightPosition);
    Light->SetRelativeLocation(Local);Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetIntensity(Power);Light->SetAttenuationRadius(Radius);
    Light->SetLightColor(Warm?FLinearColor(1,.73f,.46f):FLinearColor(.6f,.8f,1));
    Glow->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Glow->SetRelativeLocation(Local+FVector(0,0,3));Glow->SetRelativeScale3D(FVector(.5,.28,.05));
    Glow->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Street/Materials/MI_litWindow.MI_litWindow")));
}
void ANBStreetlight::KnockDown(FVector Direction) {
    if(bFallen) return;
    bFallen=true;PoleCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Light->SetVisibility(false);Glow->SetVisibility(false);
    Direction.Z=0;Direction=Direction.GetSafeNormal(SMALL_NUMBER,FVector::ForwardVector);
    FallAxis=FVector::CrossProduct(FVector::UpVector,Direction);Upright=GetActorQuat();
    SetActorTickEnabled(true);
}
void ANBStreetlight::Tick(float Dt) {
    Super::Tick(Dt);if(!bFallen) return;
    FallAge+=Dt;const float T=FMath::Clamp(FallAge/1.1f,0.f,1.f);
    SetActorRotation(FQuat(FallAxis,FMath::DegreesToRadians(85.f)*T*T*(3-2*T))*Upright);
    if(T>=1) SetActorTickEnabled(false);
}
