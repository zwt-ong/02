#include "ActorAssets.h"
#include "NBGame.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace NBActors {
const TArray<const TCHAR*>& Characters() {
    static const TArray<const TCHAR*> Names={TEXT("Default_NPC"),TEXT("Grillmaster_NPC"),TEXT("Kiosk_NPC"),TEXT("Lighthouse_NPC"),TEXT("Military_NPC"),TEXT("Military_NPC_2"),TEXT("PlayerHolder"),TEXT("Pufferfish_NPC"),TEXT("Roulette_NPC"),TEXT("Seagull_NPC"),TEXT("Slots_NPC"),TEXT("StoreClerc_NPC"),TEXT("Swamp_Daughter_NPC"),TEXT("Swamp_NPC"),TEXT("Wandering_NPC"),TEXT("WeaponSeller_NPC"),TEXT("Whale_NPC")};return Names;
}
const TArray<WeaponSpec>& Weapons() {
    static const TArray<WeaponSpec> Specs={
        {TEXT("AR"),TEXT("突击步枪"),TEXT("AssaultRifleSuppressor"),TEXT("AssaultRifleRedRot"),30,1,.105f,25,20000,1.8f,true},
        {TEXT("Pistol"),TEXT("手枪"),TEXT("PistolSupressor"),TEXT("PistolRedDot"),12,1,.24f,35,15000,1.3f,false},
        {TEXT("SMG"),TEXT("冲锋枪"),TEXT("SMGSuppressor"),TEXT("SMGRedDot"),32,1,.075f,18,18000,1.6f,true},
        {TEXT("Shotgun"),TEXT("霰弹枪"),TEXT("ShotgunSuppressor"),TEXT("ShotgunRedDot"),6,8,.8f,12,12000,2.2f,false},
        {TEXT("Sniper"),TEXT("狙击步枪"),TEXT("SniperSuppressor"),TEXT("SniperRedDot"),5,1,1.1f,95,60000,2.4f,false}};
    return Specs;
}
bool SetCharacter(USkeletalMeshComponent* Visual,int Index,float FootZ) {
    const auto& Names=Characters();if(!Visual||!Names.IsValidIndex(Index)) return false;
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*FString::Printf(TEXT("/Game/Actors/Characters/SK_%s.SK_%s"),Names[Index],Names[Index]));
    if(!Mesh) return false;
    Visual->SetSkeletalMesh(Mesh);Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Visual->SetRelativeLocation(FVector(0,0,FootZ));Visual->SetCastShadow(true);
    // Infer facing from the original eye bones, independent of FBX axis conversion.
    const auto& Ref=Mesh->GetRefSkeleton();TArray<FTransform> Pose;
    for(int I=0;I<Ref.GetNum();++I) {FTransform T=Ref.GetRefBonePose()[I];const int Parent=Ref.GetParentIndex(I);if(Parent>=0)T=T*Pose[Parent];Pose.Add(T);}
    const int Eye=Ref.FindBoneIndex(TEXT("Eye_L")),OtherEye=Ref.FindBoneIndex(TEXT("Eye_R")),Head=Ref.FindBoneIndex(TEXT("Head"));
    if(Eye>=0&&OtherEye>=0&&Head>=0) {FVector Face=(Pose[Eye].GetLocation()+Pose[OtherEye].GetLocation())*.5-Pose[Head].GetLocation();Face.Z=0;Visual->SetRelativeRotation(FRotator(0,-Face.Rotation().Yaw,0));}
    return true;
}
void Animate(USkeletalMeshComponent* Visual,const TCHAR* Name,float Rate) {
    if(!Visual) return;
    auto* Clip=LoadObject<UAnimSequence>(nullptr,*FString::Printf(TEXT("/Game/Actors/Animations/A_%s.A_%s"),Name,Name));
    if(Clip) {Visual->PlayAnimation(Clip,true);Visual->SetPlayRate(Rate);}
}
}

bool ANBPlayer::SelectCharacter(int Index) {
    if(!PlayerVisual) PlayerVisual=GetMesh();
    if(!NBActors::SetCharacter(PlayerVisual,Index,-88)) return false;
    CharacterIndex=Index;BodyAnimation=-1;PlayerVisual->SetVisibility(bOnFootThirdPerson&&!Car&&!Table);
    PlayerVisual->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    return true;
}
bool ANBPlayer::EquipWeapon(int Index) {
    const auto& Specs=NBActors::Weapons();if(!Specs.IsValidIndex(Index)) return false;const auto& Spec=Specs[Index];
    auto* GunMesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Actors/Weapons/SM_%s.SM_%s"),Spec.Id,Spec.Id));
    if(!GunMesh) return false;
    auto Make=[this](const TCHAR* Name) {
        auto* C=NewObject<UStaticMeshComponent>(this,Name);C->SetupAttachment(Weapon);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCastShadow(false);AddInstanceComponent(C);C->RegisterComponent();return C;
    };
    if(!GunVisual) {GunVisual=Make(TEXT("GunModel"));SuppressorVisual=Make(TEXT("Suppressor"));SightVisual=Make(TEXT("Sight"));}
    GunVisual->SetStaticMesh(GunMesh);GunVisual->SetRelativeTransform(FTransform::Identity);
    SuppressorVisual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Actors/Attachments/SM_ATT_%s.SM_ATT_%s"),Spec.Suppressor,Spec.Suppressor)));
    SightVisual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Actors/Attachments/SM_ATT_%s.SM_ATT_%s"),Spec.Sight,Spec.Sight)));
    SuppressorVisual->SetVisibility(bSuppressor);SightVisual->SetVisibility(bRedDot);
    WeaponIndex=Index;Ammo=Spec.Magazine;ReloadTime=ShotCooldown=0;return true;
}
void ANBPlayer::UpdateActorVisuals(float Dt,bool Aim) {
    auto* PC=Cast<APlayerController>(GetController());if(!PC) return;
    if(PC->WasInputKeyJustPressed(EKeys::V)) {bOnFootThirdPerson=!bOnFootThirdPerson;PC->SetViewTarget(bOnFootThirdPerson?static_cast<AActor*>(ViewCamera):this);}
    if(PC->WasInputKeyJustPressed(EKeys::F3)) SelectCharacter((CharacterIndex+1)%NBActors::Characters().Num());
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
    for(int I=0;I<5;++I) if(PC->WasInputKeyJustPressed(Keys[I])) EquipWeapon(I);
    if(PC->WasInputKeyJustPressed(EKeys::N)) {bSuppressor=!bSuppressor;SuppressorVisual->SetVisibility(bSuppressor);}
    if(PC->WasInputKeyJustPressed(EKeys::B)) {bRedDot=!bRedDot;SightVisual->SetVisibility(bRedDot);}
    // Enter/exit interactions toggle all weapon children; restore attachment choices.
    GunVisual->SetVisibility(true);SuppressorVisual->SetVisibility(bSuppressor);SightVisual->SetVisibility(bRedDot);
    PlayerVisual->SetVisibility(bOnFootThirdPerson);
    if(PC->GetViewTarget()!=(bOnFootThirdPerson?static_cast<AActor*>(ViewCamera):this)) PC->SetViewTarget(bOnFootThirdPerson?static_cast<AActor*>(ViewCamera):this);
    const int Animation=GetVelocity().Size2D()<15?0:GetCharacterMovement()->MaxWalkSpeed>500?2:1;
    if(BodyAnimation!=Animation) {const TCHAR* Names[]={TEXT("Hold"),TEXT("WalkHold"),TEXT("RunHold")};NBActors::Animate(PlayerVisual,Names[Animation],Animation==1?1.5f:1);BodyAnimation=Animation;}
    Recoil=FMath::FInterpTo(Recoil,0,Dt,12);
    if(bOnFootThirdPerson) {
        const FVector Target=GetActorLocation()+FVector(0,0,55);const FRotator Facing=PC->GetControlRotation();
        FVector Desired=Target-Facing.Vector()*(Aim?220:330)+FRotationMatrix(Facing).GetUnitAxis(EAxis::Y)*55;
        FHitResult Hit;FCollisionQueryParams Params;Params.AddIgnoredActor(this);
        if(GetWorld()->LineTraceSingleByChannel(Hit,Target,Desired,ECC_Visibility,Params)) Desired=Hit.ImpactPoint+Hit.Normal*15;
        ViewCamera->SetActorLocationAndRotation(Desired,Facing);
        Weapon->SetWorldLocationAndRotation(PlayerVisual->GetSocketLocation(TEXT("Hand_R")),Facing+FRotator(Recoil,0,0));
    } else {
        Weapon->SetRelativeLocation(FMath::VInterpTo(Weapon->GetRelativeLocation(),Aim?FVector(37,0,-7):FVector(48,16,-17),Dt,14));
        Weapon->SetRelativeRotation(FRotator(Recoil,0,0));
    }
}
