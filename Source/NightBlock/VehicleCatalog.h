#pragma once
#include "CoreMinimal.h"

struct FNBWheelSpec {
    const TCHAR* Part;
    FVector Center;
    float Radius;
    bool Steers;
};
struct FNBVehicleSpec {
    const TCHAR* Id;
    const TCHAR* Label;
    FVector BodyMin,BodyMax,DriverView;
    TArray<FNBWheelSpec> Wheels;
    float Lift() const {return FMath::Max(64.f,float(BodyMax.Z*.5+5));}
};
const TArray<FNBVehicleSpec>& NBVehicleCatalog();
