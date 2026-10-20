#include "PoolTableVisuals.h"
#include "BilliardsCore.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include <algorithm>

namespace {
using NBPool::Vec;
using Table=NBPool::Simulation;
struct Mesh {
    TArray<FVector> V,N;
    TArray<int32> I;
    TArray<FVector2D> UV;
    void Tri(FVector A,FVector B,FVector C) {
        const int32 Start=V.Num();
        const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
        for(FVector P:{A,B,C}) {V.Add(P);N.Add(Normal);UV.Add(FVector2D(P.X/40,P.Y/40));}
        I.Append({Start,Start+2,Start+1});
    }
    void Quad(FVector A,FVector B,FVector C,FVector D) {Tri(A,B,C);Tri(A,C,D);}
    void Prism(const std::vector<Vec>& Edge,float Bottom,float Top) {
        Vec Center{};for(auto P:Edge) Center+=P;Center=Center*(1.0/Edge.size());
        // Only convex contours use Prism. The cloth has its own radial fan.
        for(size_t J=0;J<Edge.size();J++) {
            auto A=Edge[J],B=Edge[(J+1)%Edge.size()];
            Tri({Center.x,Center.y,Top},{A.x,A.y,Top},{B.x,B.y,Top});
            Quad({A.x,A.y,Bottom},{B.x,B.y,Bottom},{B.x,B.y,Top},{A.x,A.y,Top});
            Tri({Center.x,Center.y,Bottom},{B.x,B.y,Bottom},{A.x,A.y,Bottom});
        }
    }
    void Tube(FVector A,FVector B,float Radius) {
        FVector D=(B-A).GetSafeNormal(),U=FVector::CrossProduct(D,FVector::UpVector).GetSafeNormal();
        if(U.IsNearlyZero()) U=FVector::RightVector;
        FVector W=FVector::CrossProduct(D,U);
        for(int J=0;J<6;J++) {
            double T=J*2*PI/6,T2=(J+1)*2*PI/6;
            FVector R=(U*FMath::Cos(T)+W*FMath::Sin(T))*Radius;
            FVector S=(U*FMath::Cos(T2)+W*FMath::Sin(T2))*Radius;
            Quad(A+R,A+S,B+S,B+R);
        }
    }
    void Finish(AActor* Owner,FLinearColor Color,bool Collision) {
        auto* Part=NewObject<UProceduralMeshComponent>(Owner);
        Part->SetupAttachment(Owner->GetRootComponent());
        Part->SetMobility(EComponentMobility::Movable);
        Part->bUseAsyncCooking=true;
        Part->SetCollisionEnabled(Collision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
        Part->SetCollisionResponseToAllChannels(ECR_Block);
        Part->CreateMeshSection(0,V,I,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),Collision);
        if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/M_NB.M_NB"))) {
            auto* Mat=UMaterialInstanceDynamic::Create(Base,Part);
            Mat->SetVectorParameterValue(TEXT("Tint"),Color);Mat->SetScalarParameterValue(TEXT("Glow"),0);
            Part->SetMaterial(0,Mat);
        }
        Owner->AddInstanceComponent(Part);Part->RegisterComponent();
    }
};
std::vector<Vec> Capsule(Vec A,Vec B,double R) {
    std::vector<Vec> Edge;double Heading=std::atan2(B.y-A.y,B.x-A.x);
    for(int End=0;End<2;End++) for(int J=0;J<=20;J++) {
        double Angle=Heading+PI*.5+End*PI+J*PI/20;Vec C=End?B:A;
        Edge.push_back(C+Vec{std::cos(Angle),std::sin(Angle)}*R);
    }
    return Edge;
}
}
void BuildPoolTableGeometry(AActor* Owner) {
    Table Layout;Mesh Cloth,Slate,Rubber,Wood,Leather,Net;
    // Six slate openings sit inside an unbroken outer wooden perimeter.
    // The outer ring stays behind the pocket throats and leaves the drops open.
    std::vector<Vec> Edge;
    constexpr int Segments=4096;
    for(int J=0;J<Segments;J++) {
        double A=J*2*PI/Segments;Vec D{std::cos(A),std::sin(A)};
        double R=std::min((Table::HalfX+5)/std::max(std::abs(D.x),1e-12),(Table::HalfY+5)/std::max(std::abs(D.y),1e-12));
        for(auto P:Layout.pockets) {
            double Along=P.dot(D),Disc=Table::DropRadius*Table::DropRadius-(P.dot(P)-Along*Along);
            if(Disc>0) {double Hit=Along-std::sqrt(Disc);if(Hit>0&&Hit<R) R=Hit;}
        }
        Edge.push_back(D*R);
    }
    for(int J=0;J<Segments;J++) {
        auto A=Edge[J],B=Edge[(J+1)%Segments];
        Cloth.Tri({0,0,1.5},{A.x,A.y,1.5},{B.x,B.y,1.5});
        Slate.Quad({A.x,A.y,-3},{B.x,B.y,-3},{B.x,B.y,1.5},{A.x,A.y,1.5});
    }
    int RailIndex=0;
    for(const auto& Rail:Table::straightCushions()) {
        if(RailIndex<4) {
            // One closed convex profile, with the same rounded jaw points used by CCD.
            const auto& Curve=Table::middleJawCurves()[RailIndex];
            std::vector<Vec> Outline(Curve.rbegin(),Curve.rend());
            const double SX=Rail.a.x>0?1.0:-1.0,SY=Rail.a.y>0?1.0:-1.0;
            for(int J=0;J<=24;J++) {
                double T=J*PI/24;
                Outline.push_back(Rail.b+Vec{SX*Rail.radius*std::sin(T),-SY*Rail.radius*std::cos(T)});
            }
            if(SX*SY<0) std::reverse(Outline.begin(),Outline.end());
            Rubber.Prism(Outline,1.5f,5.f);
        } else Rubber.Prism(Capsule(Rail.a,Rail.b,Rail.radius),1.5f,5.f);
        Vec Axis=(Rail.b-Rail.a).unit();
        Vec Out=std::abs(Rail.a.y-Rail.b.y)<.01?Vec{0,Rail.a.y>0?1.0:-1.0}:Vec{Rail.a.x>0?1.0:-1.0,0};
        // Retract wooden ends so wood cannot bridge or cover the mouth behind a jaw.
        Wood.Prism(Capsule(Rail.a+Axis*7+Out*5,Rail.b-Axis*7+Out*5,4),-20,6.5f);
        ++RailIndex;
    }
    // Four mitered boards meet exactly at the corners. Unlike the inner rubber
    // cushions, the outer brown ring has no breaks at the middle/corner pockets.
    constexpr double InnerX=137,InnerY=73,OuterX=142.5,OuterY=78.5;
    Wood.Prism({{-OuterX,-OuterY},{OuterX,-OuterY},{InnerX,-InnerY},{-InnerX,-InnerY}},-20,6.5f);
    Wood.Prism({{OuterX,-OuterY},{OuterX,OuterY},{InnerX,InnerY},{InnerX,-InnerY}},-20,6.5f);
    Wood.Prism({{OuterX,OuterY},{-OuterX,OuterY},{-InnerX,InnerY},{InnerX,InnerY}},-20,6.5f);
    Wood.Prism({{-OuterX,OuterY},{-OuterX,-OuterY},{-InnerX,-InnerY},{-InnerX,InnerY}},-20,6.5f);
    for(auto P:Layout.pockets) {
        // Thin leather lip and open net are visible from above and from the side.
        for(int J=0;J<64;J++) {
            double A=J*2*PI/64,B=(J+1)*2*PI/64;
            Vec U{std::cos(A),std::sin(A)},V{std::cos(B),std::sin(B)};
            auto IA=P+U*Table::DropRadius,IB=P+V*Table::DropRadius;
            auto OA=P+U*(Table::DropRadius+.35),OB=P+V*(Table::DropRadius+.35);
            Leather.Quad({IA.x,IA.y,1.45},{OA.x,OA.y,1.45},{OB.x,OB.y,1.45},{IB.x,IB.y,1.45});
        }
        for(int J=0;J<16;J++) for(int Layer=0;Layer<5;Layer++) {
            double A=J*2*PI/16+Layer*PI/16,B=A+PI/16;
            double R=Table::DropRadius*(1-Layer*.10),R2=Table::DropRadius*(1-(Layer+1)*.10);
            FVector Start(P.x+std::cos(A)*R,P.y+std::sin(A)*R,1-Layer*4.2);
            for(double Angle:{B,A-PI/16}) Net.Tube(Start,FVector(P.x+std::cos(Angle)*R2,P.y+std::sin(Angle)*R2,1-(Layer+1)*4.2),.09f);
        }
    }
    Cloth.Finish(Owner,FLinearColor(.018f,.24f,.16f),true);
    Slate.Finish(Owner,FLinearColor(.12f,.13f,.14f),true);
    Rubber.Finish(Owner,FLinearColor(.014f,.17f,.105f),true);
    Wood.Finish(Owner,FLinearColor(.065f,.028f,.012f),true);
    Leather.Finish(Owner,FLinearColor(.17f,.08f,.035f),false);
    Net.Finish(Owner,FLinearColor(.55f,.47f,.30f),false);
}
