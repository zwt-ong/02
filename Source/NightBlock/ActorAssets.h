#pragma once
#include "CoreMinimal.h"
class USkeletalMeshComponent;
namespace NBActors {
struct WeaponSpec {const TCHAR* Id;const TCHAR* Label;const TCHAR* Suppressor;const TCHAR* Sight;int Magazine,Pellets;float Interval,Damage,Range,Reload;bool Automatic;};
const TArray<const TCHAR*>& Characters();
const TArray<WeaponSpec>& Weapons();
bool SetCharacter(USkeletalMeshComponent* Visual,int Index,float FootZ);
void Animate(USkeletalMeshComponent* Visual,const TCHAR* Name,float Rate=1);
}
