#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "BilliardsCore.h"
#include "PoolControls.h"
#include "DrivingCore.h"
#include "NBGame.generated.h"

class UCameraComponent;
class UBoxComponent;
class UStaticMeshComponent;
class ACameraActor;
class ANBPlayer;
class UPointLightComponent;
class UInstancedStaticMeshComponent;
struct FStreamableHandle;
class USkeletalMeshComponent;

UCLASS()
class NIGHTBLOCK_API ANBStreetlight : public AActor {
    GENERATED_BODY()
public:
    ANBStreetlight();
    void Build(FVector LightPosition,bool Warm,float Power,float Radius);
    void KnockDown(FVector Direction);
    virtual void Tick(float DeltaSeconds) override;
    bool bFallen=false;
    UPROPERTY() TObjectPtr<UBoxComponent> PoleCollision;
    UPROPERTY() TObjectPtr<UPointLightComponent> Light;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Pole;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Glow;
    FQuat Upright=FQuat::Identity;
    FVector FallAxis=FVector::RightVector;
    float FallAge=0;
};

UCLASS()
class NIGHTBLOCK_API ANBEffect : public AActor {
    GENERATED_BODY()
public:
    ANBEffect();
    virtual void Tick(float DeltaSeconds) override;
    void Init(FLinearColor Color, float Size, float Duration, bool bLight);
private:
    float Age=0, Duration=1, Size=20;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Visual;
};

UCLASS()
class NIGHTBLOCK_API ANBCar : public AActor {
    GENERATED_BODY()
public:
    ANBCar();
    void Build(int Index=-1);
    bool ChangeModel(int Index);
    void StartTraffic(int Circuit,float Progress);
    void BuildTraffic(int Index,int Circuit,float Progress);
    virtual void Tick(float DeltaSeconds) override;
    void Drive(float Throttle,float Steering,bool Brake,float Dt);
    virtual float TakeDamage(float DamageAmount,FDamageEvent const& DamageEvent,AController* EventInstigator,AActor* DamageCauser) override;
    float Speed=0, Health=120;
    bool bExploded=false;
    bool bImportedModel=false;
    bool bTraffic=false;
    int ModelIndex=-1;
    float GroundLift=64,FrontExtent=244;
    float TrafficProgress=0;
    int TrafficCircuit=0;
    NBDrive::State Driving;
    FVector DriverViewOffset=FVector(15,0,100);
    UPROPERTY() TObjectPtr<ANBPlayer> Driver;
    UPROPERTY() TObjectPtr<UBoxComponent> Collider;
private:
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> SteeringPivots;
    float WheelSpinDegrees=0,SteerDegrees=0;
    float VerticalSpeed=0;
    FVector TravelVelocity=FVector::ZeroVector;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> VehicleParts;
    TArray<float> WheelRadii;
    TArray<float> WheelAngles;
    UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TireMarks;
    TArray<FVector> LastTireMarks;
    int NextTireMark=0;
    TSharedPtr<FStreamableHandle> ModelLoad;
    void RequestTrafficModel();
    void FollowGround(float Dt);
    void UpdateTireMarks();
};

UCLASS()
class NIGHTBLOCK_API ANBPedestrian : public AActor {
    GENERATED_BODY()
public:
    ANBPedestrian();
    void Build();
    void Alert(FVector Source);
    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float DamageAmount,FDamageEvent const& DamageEvent,AController* EventInstigator,AActor* DamageCauser) override;
    bool bDown=false;
    bool IsFleeing() const {return FleeTime>0&&!bDown;}
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> CharacterVisual;
private:
    float FleeTime=0, Health=60, WanderTime=0;
    FVector Direction=FVector::ForwardVector;
    bool bRunningAnimation=false;
};

UCLASS()
class NIGHTBLOCK_API ANBTable : public AActor {
    GENERATED_BODY()
public:
    ANBTable();
    void Build();
    virtual void Tick(float DeltaSeconds) override;
    bool Shoot(float Yaw,float Power,float Side,float Follow,int Pocket);
    void Reset();
    FVector BallPosition(int Index) const;
    NBPool::Simulation Sim;
    UPROPERTY() TObjectPtr<ANBPlayer> Player;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Cue;
private:
    float AIWait=0;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BallMeshes;
};

UCLASS()
class NIGHTBLOCK_API ANBWorld : public AActor {
    GENERATED_BODY()
public:
    ANBWorld();
    void Build();
};

UCLASS()
class NIGHTBLOCK_API ANBPlayer : public ACharacter {
    GENERATED_BODY()
public:
    ANBPlayer();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float DamageAmount,FDamageEvent const& DamageEvent,AController* EventInstigator,AActor* DamageCauser) override;
    void ExitCar(bool bEmergency=false);
    bool ChooseVehicle(int Index);
    FString Interaction() const;
    float Health=100, Power=.05f, SideSpin=0, FollowSpin=0, AimYaw=0;
    float LookSensitivity=.9f;
    float PoolSensitivity=.9f;
    int CalledPocket=0, Ammo=30;
    int SpinPracticeMode=0;
    bool bThirdPerson=true, bOverhead=false, bGuide=true, bHelp=true;
    bool bGarage=false,bCityMap=false;
    int GarageSelection=0;
    float GarageNotice=0;
    int WeaponIndex=0,CharacterIndex=6;
    bool bOnFootThirdPerson=false,bSuppressor=false,bRedDot=false;
    bool EquipWeapon(int Index);
    bool SelectCharacter(int Index);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> GunVisual;
    FString GarageMessage;
    bool bPractice=false, bCharging=false;
    bool bPoolStanding=false;
    NBPool::Vec CuePlacement;
    bool bCuePlacementActive=false,bCuePlacementInvalid=false;
    float CuePlacementNotice=0;
    UPROPERTY() TObjectPtr<ANBCar> Car;
    UPROPERTY() TObjectPtr<ANBTable> Table;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
private:
    void Interact();
    void ExitTable();
    void Fire();
    void UpdatePool(float Dt,float MouseX,float MouseY);
    bool ShootPool();
    void BeginPoolCharge();
    void AdvancePoolCharge(float Dt);
    bool ReleasePoolCharge();
    void SetupSpinPractice(int Mode);
    bool ConfirmCuePlacement();
    void TogglePoolStanding();
    void ApplyPoolLook(float MouseX,float MouseY,bool FreeLook);
    float ShotCooldown=0, ReloadTime=0;
    float CarHeadYaw=0,CarHeadPitch=0,CarLookIdle=0;
    FVector ReturnPosition;
    FVector PoolViewOrigin;
    float PoolPitchOffset=0,PoolHeadYaw=0,PoolHeadPitch=0,PoolFOV=68;
    float PoolStandingYaw=0,PoolStandingPitch=-15;
    bool bWasPoolFreeLook=false;
    NBPool::CueCharge PoolCharge;
    FRotator ReturnRotation;
    UPROPERTY() TObjectPtr<ACameraActor> ViewCamera;
    UPROPERTY() TObjectPtr<USceneComponent> Weapon;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> PlayerVisual;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SuppressorVisual;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SightVisual;
    int BodyAnimation=-1;
    bool bReadyReported=false;
    float Recoil=0;
    void UpdateActorVisuals(float Dt,bool Aim);
    TArray<TWeakObjectPtr<AActor>> BulletMarks;
};

UCLASS()
class NIGHTBLOCK_API ANBHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class NIGHTBLOCK_API ANBGameMode : public AGameModeBase {
    GENERATED_BODY()
public:
    ANBGameMode();
    virtual void StartPlay() override;
};
