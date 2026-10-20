if(FParse::Param(FCommandLine::Get(),TEXT("NBActorQA"))) {
    FTimerHandle Check;
    GetWorldTimerManager().SetTimer(Check,[this] {
        int Characters=0,Guns=0;bool Clips=true,Attachments=true;
        for(int I=0;I<NBActors::Characters().Num();++I) if(SelectCharacter(I)&&PlayerVisual->GetSkeletalMeshAsset()->GetRefSkeleton().GetNum()>=18) ++Characters;
        const TCHAR* Names[]={TEXT("Idle"),TEXT("Walk"),TEXT("Run"),TEXT("Hold"),TEXT("WalkHold"),TEXT("RunHold")};
        for(auto* Name:Names) {auto* Clip=LoadObject<UAnimSequence>(nullptr,*FString::Printf(TEXT("/Game/Actors/Animations/A_%s.A_%s"),Name,Name));Clips=Clips&&Clip&&Clip->GetSkeleton()&&Clip->GetPlayLength()>.3f;}
        for(int I=0;I<5;++I) {
            const bool Loaded=EquipWeapon(I);if(Loaded&&Ammo==NBActors::Weapons()[I].Magazine) ++Guns;
            Attachments=Attachments&&SuppressorVisual->GetStaticMesh()&&SightVisual->GetStaticMesh()&&SuppressorVisual->GetStaticMesh()->GetBounds().Origin.X>0;
        }
        auto* Target=GetWorld()->SpawnActor<ANBPedestrian>(GetActorLocation()+FVector(450,0,0),FRotator(0,180,0));Target->Build();
        auto* Witness=GetWorld()->SpawnActor<ANBPedestrian>(GetActorLocation()+FVector(950,0,0),FRotator::ZeroRotator);Witness->Build();
        EquipWeapon(4);const FRotator Aim=(Target->GetActorLocation()-Camera->GetComponentLocation()).Rotation();
        Cast<APlayerController>(GetController())->SetControlRotation(Aim);Camera->SetWorldRotation(Aim);
        Fire();const bool Shot=Ammo==4&&Target->bDown&&Witness->IsFleeing();Target->Destroy();Witness->Destroy();
        SelectCharacter(6);EquipWeapon(0);GetCharacterMovement()->DisableMovement();bHelp=true;
        const bool Pass=Characters==17&&Guns==5&&Clips&&Attachments&&Shot;
        UE_LOG(LogTemp,Display,TEXT("NB_ACTOR_QA: %s characters=%d/17 guns=%d/5 clips=%d attachments=%d shot_fall_flee=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Characters,Guns,Clips,Attachments,Shot);
        auto* PC=Cast<APlayerController>(GetController());PC->SetControlRotation(FRotator(-4,0,0));Camera->SetWorldRotation(FRotator(-4,0,0));
    },1.0f,false);
    auto Capture=[this](const TCHAR* Name) {
        Cast<APlayerController>(GetController())->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),*FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA")/Name)),false);
    };
    FTimerHandle First;
    GetWorldTimerManager().SetTimer(First,[Capture] {Capture(TEXT("actors-fps.png"));},6.f,false);
    FTimerHandle Stream;
    GetWorldTimerManager().SetTimer(Stream,[this] {
        int Total=0,Ready=0,Deferred=0;
        for(TActorIterator<ANBCar> It(GetWorld());It;++It) if(It->bTraffic) {++Total;if(It->bImportedModel) ++Ready;else ++Deferred;}
        UE_LOG(LogTemp,Display,TEXT("NB_STREAM_QA: %s traffic=%d loaded_near=%d deferred=%d"),Total==80&&Ready>0&&Deferred>=40?TEXT("PASS"):TEXT("FAIL"),Total,Ready,Deferred);
    },7.f,false);
    FTimerHandle Third;
    GetWorldTimerManager().SetTimer(Third,[this] {
        bOnFootThirdPerson=true;BodyAnimation=-1;
        SetActorLocation(FVector(-1400,500,93));
        Cast<APlayerController>(GetController())->SetControlRotation(FRotator(-8,0,0));
    },8.f,false);
    FTimerHandle Photo;
    GetWorldTimerManager().SetTimer(Photo,[this,Capture] {
        const FVector R=PlayerVisual->GetBoneLocation(TEXT("Hand_R"))-GetActorLocation(),L=PlayerVisual->GetBoneLocation(TEXT("Hand_L"))-GetActorLocation();
        const float Right=FVector::DotProduct(R,GetActorForwardVector()),Left=FVector::DotProduct(L,GetActorForwardVector());
        UE_LOG(LogTemp,Display,TEXT("NB_HOLD_QA: %s right_ahead_cm=%.1f left_ahead_cm=%.1f"),Right>20&&Left>20?TEXT("PASS"):TEXT("FAIL"),Right,Left);
        Capture(TEXT("actors-third.png"));
    },12.f,false);
    FTimerHandle Motion;
    GetWorldTimerManager().SetTimer(Motion,[this] {
        auto* Sample=GetWorld()->SpawnActor<ANBPedestrian>(FVector(-2000,1260,100),FRotator(-0,0,0));Sample->Build();
        Sample->CharacterVisual->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        const FVector Foot=Sample->CharacterVisual->GetBoneLocation(TEXT("Foot_L"),EBoneSpaces::ComponentSpace);
        FTimerHandle Later;
        GetWorldTimerManager().SetTimer(Later,[Sample,Foot] {
            const bool Moves=FVector::Dist(Foot,Sample->CharacterVisual->GetBoneLocation(TEXT("Foot_L"),EBoneSpaces::ComponentSpace))>2;
            UE_LOG(LogTemp,Display,TEXT("NB_GAIT_QA: %s animated_foot=%d foot_delta=%.2f"),Moves?TEXT("PASS"):TEXT("FAIL"),Moves,FVector::Dist(Foot,Sample->CharacterVisual->GetBoneLocation(TEXT("Foot_L"),EBoneSpaces::ComponentSpace)));Sample->Destroy();
        },.25f,false);
    },3.f,false);
}
