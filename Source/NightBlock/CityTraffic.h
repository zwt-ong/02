#pragma once
#include "CoreMinimal.h"
class UWorld;
namespace NBTraffic {
const TArray<FVector>& Circuit(int Index);
float Length(int Index);
FVector Sample(int Index,float Progress,FVector* Tangent=nullptr);
float Closest(int Index,FVector Location);
void Populate(UWorld* World);
}
