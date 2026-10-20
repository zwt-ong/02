// Original NightBlock layout, reusing the attributed Valdrada/Poly Haven kit.
// Included inside StreetEnvironment.cpp's private namespace.
void ExpandCity(Street& S) {
    const FLinearColor White(.88f,.88f,.80f),Yellow(.9f,.65f,.12f),Steel(.12f,.15f,.18f);
    S.Instance({15000,0,-75},{190000,130000,100},TEXT("Ground_concrete_pavement"),FLinearColor(.48f,.51f,.45f),true);
    auto Road=[&](FVector A,FVector B,float Width) {
        S.Instance((A+B)/2,{(B-A).Size(),Width,60},TEXT("Ground_asphalt_02"),FLinearColor::White,true,(B-A).Rotation());
    };
    // Road centers are shared with traffic paths and the map overlay.
    for(float Y:NBCity::RoadY()) {
        if(Y==0) {Road({-75000,Y,-25},{-11500,Y,-25},2000);Road({11500,Y,-25},{72000,Y,-25},2000);}
        else Road({-75000,Y,-25},{72000,Y,-25},2000);
        for(float Sign:{-1.f,1.f}) {
            auto Walk=[&](float A,float B) {
                if(B<=A) return;
                S.Instance({(A+B)*.5,Y+Sign*1425,-3},{B-A,850,40},TEXT("Ground_concrete_pavement"),FLinearColor::White,true);
            };
            auto Segment=[&](float A,float B) {
                if(Y!=0) Walk(A,B);
                else {Walk(A,FMath::Min(B,-11500.f));Walk(FMath::Max(A,11500.f),B);}
            };
            float Previous=-75000;
            for(float RX:NBCity::RoadX()) {Segment(Previous,RX-1300);Previous=RX+1300;}
            Segment(Previous,72000);
            for(int X=-72000;X<70000;X+=8000) {
                if(Y==0&&FMath::Abs(X)<12000) continue;
                bool Junction=false;for(float RX:NBCity::RoadX()) if(FMath::Abs(RX-X)<1800) Junction=true;
                if(Junction) continue;
                S.BreakableLamp({double(X),Y+Sign*1180,18},Sign>0?-90:90,{double(X),Y+Sign*850,770},true,5500,2300);
            }
        }
        for(int X=-74000;X<71000;X+=900) {
            bool Junction=false;for(float RX:NBCity::RoadX()) if(FMath::Abs(RX-X)<1300) Junction=true;
            if(Junction||(Y==0&&FMath::Abs(X)<11500)) continue;
            for(float Offset:{-13.f,13.f}) S.Line({double(X),Y+Offset,5.8},{X+750.,Y+Offset,5.8},7,Yellow);
            for(float Side:{-1.f,1.f}) S.Line({double(X),Y+Side*780,5.8},{X+750.,Y+Side*780,5.8},6,White);
        }
    }
    for(float X:NBCity::RoadX()) {
        if(FMath::Abs(X)==6400) {Road({X,-53000,-25},{X,-7500,-25},2000);Road({X,7500,-25},{X,53000,-25},2000);}
        else Road({X,-53000,-25},{X,53000,-25},2000);
        // Vertical sidewalks are segmented at each horizontal road, not laid over junctions.
        const float Starts[]={-53000,-38700,-18700,1300,21300,41300};
        const float Ends[]={-41300,-21300,-1300,18700,38700,53000};
        for(int I=0;I<6;++I) for(float Sign:{-1.f,1.f}) {
            if(FMath::Abs(X)==6400&&FMath::Abs((Starts[I]+Ends[I])*.5f)<7500) continue;
            S.Instance({X+Sign*1425,(Starts[I]+Ends[I])*.5,-3},{850,Ends[I]-Starts[I],40},TEXT("Ground_concrete_pavement"),FLinearColor::White,true);
        }
        for(int Y=-52000;Y<52000;Y+=900) {
            bool Junction=false;for(float RY:NBCity::RoadY()) if(FMath::Abs(RY-Y)<1300) Junction=true;
            if(Junction||(FMath::Abs(X)==6400&&FMath::Abs(Y)<7500)) continue;
            for(float Offset:{-13.f,13.f}) S.Line({X+Offset,double(Y),5.9},{X+Offset,Y+750.,5.9},7,Yellow);
        }
    }
    // Pedestrian crossings remain flat and clear at the expanded intersections.
    for(float X:NBCity::RoadX()) for(float Y:NBCity::RoadY()) {
        if(Y==0&&FMath::Abs(X)==6400) continue;
        for(float Side:{-1.f,1.f}) for(int J=-5;J<=5;++J) {
            S.Instance({X+Side*1170,Y+J*140.,6.5},{220,65,1},TEXT("roadPaint"),White);
            S.Instance({X+J*140.,Y+Side*1170,6.5},{65,220,1},TEXT("roadPaint"),White);
        }
    }
    auto Reserved=[](float X,float Y) {
        return (FMath::Abs(X)<12500&&FMath::Abs(Y)<8000)||X>56000||
            (FMath::Abs(X+45000)<7500&&FMath::Abs(Y-30000)<6000)||
            (FMath::Abs(X-12000)<3500&&FMath::Abs(Y-11000)<2800)||
            (FMath::Abs(X-32000)<4500&&FMath::Abs(Y-6500)<4000);
    };
    const TCHAR* Facades[]={TEXT("Tenement_A"),TEXT("Tenement_B"),TEXT("Loft_A"),TEXT("Store_A"),TEXT("Store_B"),TEXT("Loft_B"),TEXT("Store_C"),TEXT("Tenement_C")};
    int Building=0;
    for(float Y:NBCity::RoadY()) for(float Side:{-1.f,1.f}) for(int X=-66500;X<55000;X+=2900) {
        if(Reserved(float(X),Y+Side*2700)) continue;
        bool Clear=true;for(float RX:NBCity::RoadX()) if(FMath::Abs(X-RX)<2900) Clear=false;
        if(Clear) S.Add(Facades[Building++%8],{double(X),Y+Side*2250,18},Side>0?180:0);
    }
    for(float X:NBCity::RoadX()) for(float Side:{-1.f,1.f}) for(int Y=-47000;Y<51000;Y+=3300) {
        if(Reserved(X+Side*2700,float(Y))) continue;
        bool Clear=true;for(float RY:NBCity::RoadY()) if(FMath::Abs(Y-RY)<4000) Clear=false;
        if(Clear) S.Add(Facades[Building++%8],{X+Side*2250,double(Y),18},Side>0?90:-90);
    }
    // Tall buildings have individually authored floor bands, glazing and setbacks.
    int TowerIndex=0;
    for(float X:{-30000.f,-23000.f,-12000.f,26000.f}) for(float Y:{29000.f,48000.f}) {
        const int Floors=19+(TowerIndex++*7)%18;const float H=Floors*380.f;
        const float Width=1800+(TowerIndex%3)*250.f,Depth=1700+(TowerIndex%2)*400.f;
        S.Instance({X,Y,H*.5+18},{Width,Depth,H},TEXT("Ground_white_stucco"),FLinearColor(.33f,.36f,.38f),true);
        for(int Floor=1;Floor<Floors;++Floor) {
            const float Z=18+Floor*380;
            S.Instance({X,Y,Z},{Width+30,Depth+30,35},TEXT("steelDark"),Steel);
            for(float Side:{-1.f,1.f}) {
                for(int J=-2;J<=2;++J) {
                    const bool Lit=(Floor+J+TowerIndex)%7==0;
                    S.Instance({X+J*Width/5.5, Y+Side*(Depth*.5+4),Z+170},{Width/6.3,8,275},Lit?TEXT("litWindow"):TEXT("glass"),Lit?FLinearColor(.7f,.65f,.5f):FLinearColor(.65f,.78f,.9f));
                    S.Instance({X+Side*(Width*.5+4), Y+J*Depth/5.5,Z+170},{8,Depth/6.3,275},Lit?TEXT("litWindow"):TEXT("glass"));
                }
            }
        }
        S.Instance({X,Y,H+100},{Width*.65,Depth*.65,180},TEXT("steelDark"),Steel,true);
        S.Instance({X,Y,H+500},{30,30,850},TEXT("steelDark"));
        if(TowerIndex==1) S.Label(TEXT("NIGHTBLOCK  /  DOWNTOWN"),{X,Y-Depth*.5-10,570},65,FColor(150,215,235));
    }
    // Raised expressway, physical sloping approaches and continuous guardrails.
    const float Nodes[]={-70000,-53000,45000,62000};
    for(int I=0;I<3;++I) {
        const FVector A(Nodes[I],-20000,NBCity::BridgeHeight(Nodes[I])),B(Nodes[I+1],-20000,NBCity::BridgeHeight(Nodes[I+1]));
        const FRotator Rotation=(B-A).Rotation();
        S.Instance((A+B)*.5-FVector(0,0,35),{(B-A).Size(),2300,70},TEXT("Ground_asphalt_02"),FLinearColor::White,true,Rotation);
        for(float Side:{-1.f,1.f}) {
            S.Instance((A+B)*.5+FVector(0,Side*1130,65),{(B-A).Size(),28,130},TEXT("Ground_concrete_pavement"),FLinearColor(.65f,.67f,.68f),true,Rotation);
            S.Line(A+FVector(0,Side*950,5),B+FVector(0,Side*950,5),10,White);
            S.Line(A+FVector(0,Side*12,5),B+FVector(0,Side*12,5),8,Yellow);
        }
        for(float X=Nodes[I]+500;X<Nodes[I+1]-300;X+=1500) for(float Side:{-1.f,1.f}) {
            const FVector P(X,-20000+Side*500,NBCity::BridgeHeight(X)+7);
            const float End=FMath::Min(X+600,Nodes[I+1]);S.Line(P,{End,P.Y,NBCity::BridgeHeight(End)+7},8,White);
        }
    }
    for(int X=-50000;X<44500;X+=6000) for(float Side:{-1.f,1.f}) {
        bool Junction=false;for(float RX:NBCity::RoadX()) if(FMath::Abs(RX-X)<1600) Junction=true;
        if(!Junction) S.Instance({double(X),-20000+Side*900,620},{250,250,1200},TEXT("Ground_concrete_pavement"),FLinearColor(.5f,.53f,.55f),true);
    }
    S.Label(TEXT("EXPRESSWAY  /  AIRPORT  >>>"),{-53000,-21000,1800},90,FColor(150,230,190),90);
    // Basketball: full-sized marked court, backboards, rings and visible nets.
    const FVector Court(12000,11000,18);
    S.Instance(Court-FVector(0,0,10),{3400,2100,20},TEXT("Ground_concrete_pavement"),FLinearColor(.55f,.55f,.5f),true);
    S.Instance(Court,{2800,1500,2},TEXT("Ground_white_stucco"),FLinearColor(.08f,.25f,.23f));
    S.Instance(Court+FVector(0,0,1.2),{1100,1500,1},TEXT("Ground_white_stucco"),FLinearColor(.26f,.16f,.11f));
    for(float Side:{-1.f,1.f}) {
        S.Line(Court+FVector(-1400,Side*750,3),Court+FVector(1400,Side*750,3),5,White);
        S.Line(Court+FVector(Side*1400,-750,3),Court+FVector(Side*1400,750,3),5,White);
        S.Instance(Court+FVector(Side*1520,0,170),{25,25,340},TEXT("steelDark"),Steel,true);
        S.Line(Court+FVector(Side*1520,0,325),Court+FVector(Side*1220,0,325),15,White,12);
        S.Instance(Court+FVector(Side*1240,0,355),{8,180,105},TEXT("Ground_white_stucco"),White);
        const FVector Rim=Court+FVector(Side*1200,0,305);
        S.Ring(Rim,23,FLinearColor(1,.27f,.02f),3,28);
        for(int I=0;I<12;++I) {
            const float A=I*2*PI/12;
            S.Line(Rim+FVector(FMath::Cos(A)*23,FMath::Sin(A)*23,0),Rim+FVector(FMath::Cos(A+.2f)*14,FMath::Sin(A+.2f)*14,-40),1,White,1);
        }
        S.Ring(Court+FVector(Side*820,0,3),180,White);
        S.Ring(Court+FVector(Side*1200,0,3),675,White,5,48,Side>0?PI*.5f:-PI*.5f,Side>0?PI*1.5f:PI*.5f);
        S.Line(Court+FVector(Side*1400,-245,3),Court+FVector(Side*820,-245,3),5,White);
        S.Line(Court+FVector(Side*1400,245,3),Court+FVector(Side*820,245,3),5,White);
        S.Line(Court+FVector(Side*820,-245,3),Court+FVector(Side*820,245,3),5,White);
        S.BreakableLamp(Court+FVector(Side*1550,-950,0),0,Court+FVector(Side*1550,-800,700),false,8000,2500);
    }
    S.Line(Court+FVector(0,-750,3),Court+FVector(0,750,3),5,White);S.Ring(Court+FVector(0,0,3),180,White);
    S.Label(TEXT("NIGHTBLOCK  /  BASKETBALL"),Court+FVector(0,-1050,230),48,FColor(120,245,210),90);
    // Football field and two goals.
    const FVector Field(-45000,30000,14);
    S.Instance(Field,{11200,7600,12},TEXT("Ground_white_stucco"),FLinearColor(.11f,.23f,.08f),true);
    for(int I=0;I<12;++I) S.Instance(Field+FVector(-5000+I*880,0,6.2),{880,6800,1},TEXT("Ground_white_stucco"),I%2?FLinearColor(.12f,.27f,.08f):FLinearColor(.08f,.18f,.06f));
    for(float Side:{-1.f,1.f}) {
        S.Line(Field+FVector(-5200,Side*3400,8),Field+FVector(5200,Side*3400,8),10,White);
        S.Line(Field+FVector(Side*5200,-3400,8),Field+FVector(Side*5200,3400,8),10,White);
        for(float Edge:{-366.f,366.f}) S.Instance(Field+FVector(Side*5200,Edge,128),{12,12,244},TEXT("roadPaint"),White,true);
        S.Instance(Field+FVector(Side*5200,0,250),{12,744,12},TEXT("roadPaint"),White,true);
        for(int J=-6;J<=6;++J) S.Line(Field+FVector(Side*5200,J*60.,246),Field+FVector(Side*5400,J*60.,8),2,White,2);
    }
    S.Line(Field+FVector(0,-3400,8),Field+FVector(0,3400,8),10,White);S.Ring(Field+FVector(0,0,8),915,White,10);
    S.Label(TEXT("COMMUNITY  /  FOOTBALL"),Field+FVector(0,-3850,220),90,FColor(160,230,170),90);
    // Regional airport: runway, taxiway, apron, terminal, hangars and control tower.
    S.Instance({90000,0,-20},{4500,100000,50},TEXT("Ground_asphalt_02"),FLinearColor::White,true);
    S.Instance({82000,0,-20},{2200,104000,50},TEXT("Ground_asphalt_02"),FLinearColor::White,true);
    S.Instance({73000,0,-20},{16000,32000,50},TEXT("Ground_concrete_pavement"),FLinearColor::White,true);
    for(int Y=-47500;Y<48000;Y+=1700) {
        S.Line({90000,double(Y),6},{90000,Y+900.,6},35,White);
        for(float Side:{-1.f,1.f}) {
            S.Instance({90000+Side*2180,double(Y),30},{35,35,35},TEXT("litWindow"),FLinearColor(.75f,.82f,1));
            S.Line({90000+Side*2050,double(Y),6},{90000+Side*2050,Y+1600.,6},15,White);
        }
        S.Line({82000,double(Y),6},{82000,Y+1600.,6},12,Yellow);
    }
    for(float End:{-1.f,1.f}) {
        for(int J=-5;J<=5;++J) S.Instance({90000+J*330.,End*48000,7},{180,1700,2},TEXT("roadPaint"),White);
        Road({82000,End*38000,-25},{90000,End*38000,-25},2200);
    }
    Road({72000,0,-25},{79000,0,-25},2000);
    S.Instance({76000,10000,570},{8000,6000,1120},TEXT("Ground_white_stucco"),FLinearColor(.7f,.71f,.67f),true);
    S.Instance({76000,6950,490},{7800,15,800},TEXT("glass"),FLinearColor(.6f,.8f,.9f));
    for(int X=72400;X<80000;X+=700) S.Instance({double(X),6900,490},{22,65,850},TEXT("steelDark"),Steel);
    S.Instance({76000,6250,1000},{8800,2400,65},TEXT("steelDark"),Steel,true);
    S.Label(TEXT("NIGHTBLOCK REGIONAL AIRPORT  /  TERMINAL A"),{76000,6820,1110},90,FColor(150,225,245),90);
    S.Instance({76000,3500,-12},{9000,5000,40},TEXT("Ground_asphalt_02"),FLinearColor::White,true);
    for(int X=72000;X<80000;X+=600) for(float Side:{-1.f,1.f}) S.Line({double(X),3500+Side*300,10},{double(X),3500+Side*2000,10},8,White);
    for(float Y:{-22000.f,24000.f}) {
        S.Instance({76000,Y,700},{8000,9000,1400},TEXT("Ground_white_stucco"),FLinearColor(.43f,.47f,.5f),true);
        S.Instance({80020,Y,600},{12,7000,1100},TEXT("steelDark"),Steel);
        S.Instance({76000,Y,1440},{8300,9300,90},TEXT("steelDark"),Steel,true);
    }
    S.Instance({75500,14500,1220},{1000,1000,2440},TEXT("Ground_white_stucco"),FLinearColor(.65f,.65f,.62f),true);
    S.Instance({75500,14500,2800},{2300,2000,700},TEXT("glass"),FLinearColor(.7f,.8f,.9f),true);
    S.Instance({75500,14500,3200},{2600,2300,100},TEXT("steelDark"),Steel,true);
    S.Label(TEXT("AIRPORT  >>>"),{54000,-1300,600},100,FColor(160,230,210),90);
    // Roadside service stop.
    S.Instance({32000,6500,-5},{6500,6000,40},TEXT("Ground_concrete_pavement"),FLinearColor::White,true);
    S.Instance({32000,6500,450},{5500,3000,65},TEXT("Ground_white_stucco"),FLinearColor(.8f,.18f,.1f),true);
    for(float Side:{-1.f,1.f}) {
        S.Instance({32000+Side*2200,6500,210},{40,40,420},TEXT("steelDark"),Steel,true);
        S.Instance({32000+Side*1000,6500,95},{90,70,180},TEXT("Ground_white_stucco"),FLinearColor(.8f,.8f,.72f),true);
    }
    S.Label(TEXT("02  /  FUEL & SERVICE"),{32000,4950,470},90,FColor(255,215,160),90);
    // Edges enclose the expanded terrain; the previous small-block barriers are removed.
    for(float X:{NBCity::MinX,NBCity::MaxX}) S.Instance({X,0,100},{100,130000,250},TEXT("Ground_concrete_pavement"),Steel,true);
    for(float Y:{NBCity::MinY,NBCity::MaxY}) S.Instance({15000,Y,100},{190000,100,250},TEXT("Ground_concrete_pavement"),Steel,true);
    UE_LOG(LogTemp,Display,TEXT("NB_CITY_READY terrain_m=1900x1300 added_facades=%d towers=%d basketball=1 football=1 airport=1 expressway=1"),Building,TowerIndex);
}
