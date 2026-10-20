#pragma once
#include "CoreMinimal.h"
namespace NBCity {
inline constexpr float MinX=-80000,MaxX=110000,MinY=-65000,MaxY=65000;
inline const TArray<float>& RoadX() {static const TArray<float> X={-70000,-54000,-36000,-18000,-6400,6400,18000,36000,54000,62000,68000};return X;}
inline const TArray<float>& RoadY() {static const TArray<float> Y={-40000,-20000,0,20000,40000};return Y;}
struct Place {const TCHAR* Name;FVector Position;};
inline const TArray<Place>& Places() {
    static const TArray<Place> P={{TEXT("台球厅"),{1400,2350,82}},
        {TEXT("篮球场"),{12000,11000,12}},{TEXT("足球场"),{-45000,30000,12}},
        {TEXT("市中心"),{-27000,30000,12}},{TEXT("机场航站楼"),{76000,10000,12}},
        {TEXT("高架西入口"),{-70000,-20000,12}},{TEXT("高架东出口"),{62000,-20000,12}},
        {TEXT("加油站"),{32000,6500,12}}};return P;
}
inline float BridgeHeight(float X) {
    if(X<-70000||X>62000) return 5;
    if(X<-53000) return 5+(X+70000)/17000*1300;
    if(X>45000) return 5+(62000-X)/17000*1300;
    return 1305;
}
}
