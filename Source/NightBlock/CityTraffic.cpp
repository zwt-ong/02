#include "CityTraffic.h"
#include "CityLayout.h"
#include "VehicleCatalog.h"
#include "NBGame.h"
#include "Engine/World.h"

namespace NBTraffic {
const TArray<FVector>& Circuit(int Index) {
    static const TArray<TArray<FVector>> Circuits=[] {
        TArray<TArray<FVector>> All;
        const FVector4 Bounds[]={FVector4(-54000,-18000,-40000,0),FVector4(-36000,-6400,0,40000),
            FVector4(6400,36000,0,40000),FVector4(18000,54000,-40000,0),
            FVector4(-70000,-36000,0,40000),FVector4(36000,68000,0,40000),
            FVector4(-18000,18000,-40000,0),FVector4(-70000,62000,-40000,-20000)};
        for(int Route=0;Route<8;++Route) {
            const auto B=Bounds[Route];const float L=B.X+400,R=B.Y-400,D=B.Z+400,U=B.W-400,Radius=1000;
            TArray<FVector> Points;
            const FVector2D Centers[]={{R-Radius,D+Radius},{R-Radius,U-Radius},{L+Radius,U-Radius},{L+Radius,D+Radius}};
            for(int C=0;C<4;++C) for(int I=0;I<=12;++I) {
                const float Angle=(-90+C*90+I*7.5f)*PI/180;
                const FVector2D P=Centers[C]+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius;
                const float Z=Route==7&&P.Y>-21300?NBCity::BridgeHeight(P.X):5;
                Points.Add(FVector(P.X,P.Y,Z));
            }
            TArray<FVector> Dense;
            for(int I=0;I<Points.Num();++I) {
                const FVector A=Points[I],BPoint=Points[(I+1)%Points.Num()];
                const int Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,BPoint)/2000));
                for(int J=0;J<Steps;++J) {
                    FVector P=FMath::Lerp(A,BPoint,float(J)/Steps);
                    P.Z=Route==7&&P.Y>-21300?NBCity::BridgeHeight(P.X):5;
                    Dense.Add(P);
                }
            }
            All.Add(MoveTemp(Dense));
        }
        return All;
    }();
    return Circuits[FMath::Clamp(Index,0,7)];
}
float Length(int Index) {
    const auto& P=Circuit(Index);float Total=0;
    for(int I=0;I<P.Num();++I) Total+=FVector::Distance(P[I],P[(I+1)%P.Num()]);
    return Total;
}
FVector Sample(int Index,float Progress,FVector* Tangent) {
    const auto& P=Circuit(Index);const float Total=Length(Index);
    float At=FMath::Fmod(Progress,Total);if(At<0) At+=Total;
    for(int I=0;I<P.Num();++I) {
        const FVector Delta=P[(I+1)%P.Num()]-P[I];const float Distance=Delta.Size();
        if(At<=Distance) {if(Tangent)*Tangent=Delta.GetSafeNormal();return P[I]+Delta*(At/Distance);}
        At-=Distance;
    }
    if(Tangent)*Tangent=FVector::ForwardVector;return P[0];
}
float Closest(int Index,FVector Location) {
    const auto& P=Circuit(Index);float Best=MAX_flt,Result=0,Before=0;
    for(int I=0;I<P.Num();++I) {
        const FVector Delta=P[(I+1)%P.Num()]-P[I];const float Len=Delta.Size();
        const float T=FMath::Clamp(float(FVector::DotProduct(Location-P[I],Delta)/Delta.SizeSquared()),0.f,1.f);
        const float Distance=FVector::DistSquared2D(Location,P[I]+Delta*T);
        if(Distance<Best) {Best=Distance;Result=Before+T*Len;}Before+=Len;
    }
    return Result;
}
void Populate(UWorld* World) {
    const auto& Catalog=NBVehicleCatalog();int Count=0;
    for(int I=0;I<Catalog.Num();++I) {
        const int Route=I%8,Slot=I/8;const float At=(Slot+.35f)*Length(Route)/10;
        FVector Tangent;const FVector Ground=Sample(Route,At,&Tangent);
        FActorSpawnParameters Parameters;Parameters.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Car=World->SpawnActor<ANBCar>(Ground+FVector(0,0,Catalog[I].Lift()),Tangent.Rotation(),Parameters);
        Car->BuildTraffic(I,Route,At);++Count;
    }
    UE_LOG(LogTemp,Display,TEXT("NB_TRAFFIC_READY models=%d circuits=8 full_fleet=%d deferred_visuals=1"),Count,Count==Catalog.Num());
}
}
