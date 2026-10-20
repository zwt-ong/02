// Development review of real swept movement, imported wheels and city poles.
{
    auto* SlideCar=GetWorld()->SpawnActor<ANBCar>(FVector(-78000,-55000,64),FRotator::ZeroRotator);SlideCar->Build();
    SlideCar->Driver=this;SlideCar->Speed=2300;
    const FVector SlideStart=SlideCar->GetActorLocation();
    for(int I=0;I<60;++I) SlideCar->Drive(1,.8f,true,1.f/60.f);
    const float EntrySlip=FMath::Abs(FMath::RadiansToDegrees(SlideCar->Driving.slip));
    const bool Sliding=EntrySlip>20&&EntrySlip<54&&SlideCar->Speed>1800&&FVector::Dist2D(SlideStart,SlideCar->GetActorLocation())>1500;
    const float DriftYaw=SlideCar->GetActorRotation().Yaw;
    const FVector BeforeSlide=SlideCar->GetActorLocation();SlideCar->Drive(1,.8f,true,1.f/60.f);
    const float MotionYaw=(SlideCar->GetActorLocation()-BeforeSlide).Rotation().Yaw;
    const bool Outward=FRotator::NormalizeAxis(DriftYaw-MotionYaw)>15;
    TArray<UInstancedStaticMeshComponent*> Marks;SlideCar->GetComponents<UInstancedStaticMeshComponent>(Marks);
    const bool Marked=Marks.Num()==1&&Marks[0]->GetInstanceCount()>4&&Marks[0]->GetInstanceCount()<=256;
    const FVector MarksOrigin=Marked?Marks[0]->GetComponentLocation():FVector::ZeroVector;
    for(int I=0;I<24;++I) SlideCar->Drive(1,-.65f,false,1.f/60.f);
    const bool Caught=FMath::Abs(FMath::RadiansToDegrees(SlideCar->Driving.slip))<EntrySlip*.65f;
    for(int I=0;I<180;++I) SlideCar->Drive(1,0,false,1.f/60.f);
    const bool Recovery=FMath::Abs(SlideCar->Driving.slip)<.015;
    const bool FixedMarks=Marked&&Marks[0]->GetComponentLocation().Equals(MarksOrigin,.01);
    SlideCar->Driver=nullptr;SlideCar->Destroy();
    int CityPoles=0;for(TActorIterator<ANBStreetlight> It(GetWorld());It;++It) ++CityPoles;
    bool Lamps=CityPoles>50,WallBehind=true,Falling=true;int Passed=0;
    for(float ImpactSpeed:{600.f,2200.f,4500.f}) {
        auto* TestCar=GetWorld()->SpawnActor<ANBCar>(FVector(-78000,-58000,64),FRotator::ZeroRotator);TestCar->Build();TestCar->Speed=ImpactSpeed;
        auto* Pole=GetWorld()->SpawnActor<ANBStreetlight>(FVector(-77300,-58000,-25),FRotator::ZeroRotator);
        Pole->Build(Pole->GetActorLocation()+FVector(300,0,755),true,6200,2200);
        bool Continues=false;
        for(int I=0;I<150;++I) {
            const float PreviousSpeed=TestCar->Speed;const bool WasFallen=Pole->bFallen;
            TestCar->Drive(0,0,false,1.f/60.f);
            if(!WasFallen&&Pole->bFallen) Continues=TestCar->Speed>PreviousSpeed*.9f;
            if(TestCar->GetActorLocation().X>Pole->GetActorLocation().X+TestCar->FrontExtent+20) {++Passed;break;}
        }
        Pole->Tick(1.2f);
        Lamps=Lamps&&Continues&&Pole->bFallen&&Pole->PoleCollision->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&!Pole->Light->IsVisible();
        Falling=Falling&&FVector::DotProduct(Pole->GetActorUpVector(),FVector::ForwardVector)>.98;
        Pole->Destroy();TestCar->Destroy();
    }
    // A lamp in front of a wall must not make the retry tunnel through the wall.
    auto* WallCar=GetWorld()->SpawnActor<ANBCar>(FVector(-78000,-58000,64),FRotator::ZeroRotator);WallCar->Build();WallCar->Speed=3000;
    auto* FrontPole=GetWorld()->SpawnActor<ANBStreetlight>(FVector(-77400,-58000,-25),FRotator::ZeroRotator);
    FrontPole->Build(FrontPole->GetActorLocation()+FVector(300,0,755),false,6200,2200);
    auto* BackWall=GetWorld()->SpawnActor<ANBWorld>(FVector(-77200,-58000,100),FRotator::ZeroRotator);
    Shape(BackWall,TEXT("Cube"),FVector::ZeroVector,FVector(.2,10,3),FLinearColor::Gray);
    WallCar->Drive(0,0,false,.4f);
    WallBehind=FrontPole->bFallen&&WallCar->Speed<0&&WallCar->Health<120&&WallCar->GetActorLocation().X<-77200;
    FrontPole->Destroy();BackWall->Destroy();WallCar->Destroy();
    const bool DriftPass=Sliding&&Outward&&Marked&&FixedMarks&&Caught&&Recovery&&Lamps&&Passed==3&&Falling&&WallBehind;
    UE_LOG(LogTemp,Display,TEXT("NB_DRIFT_QA: %s slip_deg=%.1f slide=%d outward=%d marks=%d fixed_marks=%d countersteer=%d recovery=%d city_poles=%d lamp_pass=%d/3 lamp=%d fall=%d wall=%d"),
        DriftPass?TEXT("PASS"):TEXT("FAIL"),EntrySlip,Sliding,Outward,Marked,FixedMarks,Caught,Recovery,CityPoles,Passed,Lamps,Falling,WallBehind);
}
