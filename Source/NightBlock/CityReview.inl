// Development-only review using the real map, catalog, interaction and driving.
if(FParse::Param(FCommandLine::Get(),TEXT("NBCityQA"))) {
    bHelp=false;GetCharacterMovement()->DisableMovement();Weapon->SetHiddenInGame(true,true);
    FTimerHandle Review;
    GetWorldTimerManager().SetTimer(Review,[this] {
        auto* PC=Cast<APlayerController>(GetController());
        int Count=0;TArray<TWeakObjectPtr<ANBCar>> Traffic;TArray<FVector> Starts;TArray<bool> Nearby;
        for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->bTraffic) {++Count;Traffic.Add(*It);Starts.Add(It->GetActorLocation());Nearby.Add(FVector::Dist2D(It->GetActorLocation(),GetActorLocation())<28000);}
        auto* Factory=GetWorld()->SpawnActor<ANBCar>(FVector(-77000,-57000,64),FRotator::ZeroRotator);
        int Ready=0;
        for(int I=0;I<NBVehicleCatalog().Num();++I) {
            if(!Factory->ChangeModel(I)) continue;
            TArray<UStaticMeshComponent*> Parts;Factory->GetComponents<UStaticMeshComponent>(Parts);
            bool Lods=true;for(auto* Part:Parts) Lods=Lods&&Part->GetStaticMesh()&&Part->GetStaticMesh()->GetNumLODs()>=1;
            if(Lods&&Parts.Num()==NBVehicleCatalog()[I].Wheels.Num()+1) ++Ready;
        }
        Factory->Destroy();
        auto* ControlCar=GetWorld()->SpawnActor<ANBCar>(FVector(-78500,-58000,64),FRotator::ZeroRotator);ControlCar->Build();
        ControlCar->Driving.limitKmh=60;
        for(int I=0;I<900;++I) ControlCar->Drive(1,0,false,1.f/60.f);
        const float Limited=ControlCar->Speed*.036f;
        const bool Limit=Limited>55&&Limited<60.2f;
        ControlCar->Driving.limitKmh=0;ControlCar->Driving.cruise=true;ControlCar->Driving.cruiseKmh=Limited;
        for(int I=0;I<360;++I) ControlCar->Drive(0,0,false,1.f/60.f);
        const bool Cruise=FMath::Abs(ControlCar->Speed*.036f-Limited)<2;
        for(int I=0;I<120;++I) ControlCar->Drive(0,0,true,1.f/60.f);
        const FVector Stop=ControlCar->GetActorLocation();
        for(int I=0;I<60;++I) ControlCar->Drive(0,0,true,1.f/60.f);
        const bool Braked=FMath::Abs(ControlCar->Speed)<1&&!ControlCar->Driving.cruise;
        const bool Locked=FVector::Dist2D(Stop,ControlCar->GetActorLocation())<.5;
        UE_LOG(LogTemp,Display,TEXT("NB_DRIVING_QA: %s limiter=%d cruise=%d brake=%d stopped=%d limited_kmh=%.2f"),Limit&&Cruise&&Braked&&Locked?TEXT("PASS"):TEXT("FAIL"),Limit,Cruise,Braked,Locked,Limited);
        ControlCar->Destroy();
        FCollisionQueryParams Query;Query.AddIgnoredActor(this);int Crossings=0;
        for(float X:NBCity::RoadX()) for(float Y:NBCity::RoadY()) {
            FHitResult Hit;
            if(GetWorld()->LineTraceSingleByObjectType(Hit,FVector(X,Y,100),FVector(X,Y,-100),FCollisionObjectQueryParams(ECC_WorldStatic),Query)&&Hit.ImpactPoint.Z<9) ++Crossings;
        }
        const float RampX=-64000;const float Surface=NBCity::BridgeHeight(RampX);
        auto* RampCar=GetWorld()->SpawnActor<ANBCar>(FVector(RampX,-20470,Surface+64),FRotator::ZeroRotator);RampCar->Build();
        const float BeforeZ=RampCar->GetActorLocation().Z;
        for(int I=0;I<240;++I) RampCar->Drive(1,0,false,1.f/60.f);
        const bool Ramp=RampCar->GetActorLocation().X>RampX+1200&&RampCar->GetActorLocation().Z>BeforeZ+80&&RampCar->GetActorRotation().Pitch>2&&RampCar->Health>=119;
        auto* Under=GetWorld()->SpawnActor<ANBCar>(FVector(-40000,-19530,69),FRotator::ZeroRotator);Under->Build();
        for(int I=0;I<30;++I) Under->Drive(0,0,false,1.f/60.f);
        const bool Underpass=Under->GetActorLocation().Z<400;
        UE_LOG(LogTemp,Display,TEXT("NB_CITY_QA: %s catalog=%d/80 traffic=%d crossings=%d/55 ramp=%d underpass=%d ramp_rise_cm=%.1f"),
            Ready==80&&Count==80&&Crossings==55&&Ramp&&Underpass?TEXT("PASS"):TEXT("FAIL"),Ready,Count,Crossings,Ramp,Underpass,RampCar->GetActorLocation().Z-BeforeZ);
        RampCar->Destroy();Under->Destroy();
        FTimerHandle Motion;
        GetWorldTimerManager().SetTimer(Motion,[Traffic,Starts,Nearby] {
            int Moving=0,NearMoving=0;
            for(int I=0;I<Traffic.Num();++I) if(Traffic[I].IsValid()&&FVector::Dist2D(Traffic[I]->GetActorLocation(),Starts[I])>400) {++Moving;if(Nearby[I])++NearMoving;}
            UE_LOG(LogTemp,Display,TEXT("NB_TRAFFIC_QA: %s moving=%d/80 near_moving=%d"),Moving>=50&&NearMoving>0?TEXT("PASS"):TEXT("FAIL"),Moving,NearMoving);
        },8.f,false);
        ANBCar* Primary=nullptr;for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->ActorHasTag(TEXT("PlayerStartCar"))) Primary=*It;
        if(Primary) {
            const int Original=Primary->ModelIndex;FString Selected;GConfig->GetString(TEXT("NightBlock.Vehicle"),TEXT("Selected"),Selected,GGameUserSettingsIni);
            const bool SwitchA=ChooseVehicle(6),SwitchB=ChooseVehicle(58);
            const bool Restore=Primary->ChangeModel(Original);
            GConfig->SetString(TEXT("NightBlock.Vehicle"),TEXT("Selected"),*Selected,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);
            UE_LOG(LogTemp,Display,TEXT("NB_GARAGE_QA: %s choose_a=%d choose_b=%d restore=%d"),SwitchA&&SwitchB&&Restore?TEXT("PASS"):TEXT("FAIL"),SwitchA,SwitchB,Restore);
            GarageSelection=Original;
        }
        bGarage=true;PC->GetHUD()->bShowHUD=true;
    },2.f,false);
    auto Pose=[this](const TCHAR* Name,FVector Location,FVector Target,float At) {
        const FString File=Name;FTimerHandle Handle;
        GetWorldTimerManager().SetTimer(Handle,[this,File,Location,Target] {
            auto* PC=Cast<APlayerController>(GetController());bGarage=bCityMap=false;PC->GetHUD()->bShowHUD=false;
            PC->SetViewTarget(ViewCamera);ViewCamera->SetActorLocation(Location);ViewCamera->SetActorRotation((Target-Location).Rotation());
            FTimerHandle Shot;GetWorldTimerManager().SetTimer(Shot,[this,File] {
                const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA")/(File+TEXT(".png")));
                Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
            },2.f,false);
        },At,false);
    };
    FTimerHandle GaragePhoto;
    GetWorldTimerManager().SetTimer(GaragePhoto,[this] {
        const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/city-garage.png"));
        Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
    },7.f,false);
    Pose(TEXT("city-street"),FVector(-1050,1200,260),FVector(-400,650,75),11);
    Pose(TEXT("city-basketball"),FVector(9300,8300,2100),FVector(12000,11000,80),17);
    Pose(TEXT("city-airport"),FVector(58000,-6000,5500),FVector(81000,6000,1300),23);
    Pose(TEXT("city-highway"),FVector(-45000,-25500,4500),FVector(-38000,-20000,1100),29);
    Pose(TEXT("city-overview"),FVector(-65000,-48000,17000),FVector(-8000,11000,1800),35);
    FTimerHandle MapPhoto;
    GetWorldTimerManager().SetTimer(MapPhoto,[this] {
        bCityMap=true;Cast<APlayerController>(GetController())->GetHUD()->bShowHUD=true;
        FTimerHandle Shot;GetWorldTimerManager().SetTimer(Shot,[this] {
            const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/city-map.png"));
            Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*Path),false);
        },2.f,false);
    },41.f,false);
}
