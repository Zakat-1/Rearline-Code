// Presentation only. All positions, contact state and wheel speeds come from rl::Ride.
static void CheckSportMaterials(UStaticMeshComponent* Piece)
{
    const auto& Slots=Piece->GetStaticMesh()->GetStaticMaterials();
    int32 Bound=0;
    for(int32 I=0;I<Slots.Num();++I){
        const FString Key=Slots[I].MaterialSlotName.ToString();
        const bool Finished=Key.StartsWith(TEXT("RL_"));
        const FString Name=(Finished?TEXT("M_"):TEXT("MI_"))+Key;
        if(!Piece->GetMaterial(I) || Piece->GetMaterial(I)->GetName()!=Name){
            const FString Path=FString::Printf(TEXT("/Game/Rearline/%s/%s.%s"),Finished?TEXT("Finish"):TEXT("S01"),*Name,*Name);
            if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,*Path))Piece->SetMaterial(I,Mat);
        }
        if(Piece->GetMaterial(I) && Piece->GetMaterial(I)->GetName()==Name)++Bound;
    }
    UE_LOG(LogTemp,Display,TEXT("REARLINE_FINISH %s bound=%d missing=%d"),*Piece->GetStaticMesh()->GetName(),Bound,Slots.Num()-Bound);
}
void ARearlinePawn::SetupTrack()
{
    const bool bFineBackdrop=GetWorld()->GetFeatureLevel()>=ERHIFeatureLevel::SM6 &&
        !FParse::Param(FCommandLine::Get(),TEXT("ClassicBackdrop"));
    auto Batch=[this](const TCHAR* Path) -> UInstancedStaticMeshComponent*
    {
        auto* Asset=LoadObject<UStaticMesh>(nullptr,Path);
        if(!Asset) return nullptr;
        auto* Mesh=NewObject<UInstancedStaticMeshComponent>(this);
        Mesh->SetupAttachment(RootComponent);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Asset);
        Mesh->ShadowCacheInvalidationBehavior=EShadowCacheInvalidationBehavior::Static;
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->RegisterComponent();
        return Mesh;
    };
    if(auto* Pit=Batch(GetWorld()->GetFeatureLevel()>=ERHIFeatureLevel::SM6 ? TEXT("/Game/Rearline/Finish/SM_Pit.SM_Pit") : TEXT("/Game/Rearline/Sport/SM_S01_Pit.SM_S01_Pit"))){
        CheckSportMaterials(Pit);
        Pit->AddInstance(FTransform(FVector(100.*(rl::startX-4.),-610.,0.)),true);
    }
    UE_LOG(LogTemp,Display,TEXT("REARLINE_BACKDROP nanite=%d"),int(bFineBackdrop));
    Flecks=NewObject<UProceduralMeshComponent>(this);
    Flecks->SetupAttachment(RootComponent);
    Flecks->SetCastShadow(false);
    Flecks->SetCanEverAffectNavigation(false);
    Flecks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flecks->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Sport/M_Scrape.M_Scrape")));
    Flecks->RegisterComponent();
    if(auto* SmokeMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Burn.M_Burn"))){
        Plume=NewObject<UProceduralMeshComponent>(this);
        Plume->SetupAttachment(RootComponent);
        Plume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Plume->SetCastShadow(false);
        Plume->SetCanEverAffectNavigation(false);
        Plume->SetMaterial(0,SmokeMat);
        Plume->RegisterComponent();
    }
    auto* Concrete=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/S01/M_Ground.M_Ground"));
    if(Concrete){
        // Keep the visible surface in the same world frame as the simulated wheel contacts.
        // The procedural lot uses UV0 for surface properties. Concrete needs metric UVs.
        FProcMeshSection Ground;
        constexpr int32 HalfX=420, HalfY=95;
        constexpr int32 Columns=HalfX*2+1;
        Ground.ProcVertexBuffer.Reserve(Columns*(HalfY*2+1));
        Ground.ProcIndexBuffer.Reserve(HalfX*HalfY*24);
        for(int32 Y=-HalfY;Y<=HalfY;++Y)for(int32 X=-HalfX;X<=HalfX;++X){
            int32 I=Ground.ProcVertexBuffer.Num();
            FProcMeshVertex& P=Ground.ProcVertexBuffer.AddDefaulted_GetRef();
            P.Position=FVector(100.*X,100.*Y,rl::road(X,Y)*100.);
            P.Normal=FVector::UpVector;
            P.Tangent=FProcMeshTangent(FVector::ForwardVector,false);
            P.UV0=FVector2D(X/92.,Y/92.);
            P.Color=FColor::White;
            Ground.SectionLocalBox+=P.Position;
            if(X<HalfX && Y<HalfY){
                Ground.ProcIndexBuffer.Append({uint32(I),uint32(I+Columns),uint32(I+1),
                    uint32(I+1),uint32(I+Columns),uint32(I+Columns+1)});
            }
        }
        Parts[rl::Lot]->SetProcMeshSection(1,Ground);
        Parts[rl::Lot]->SetMaterial(1,Concrete);
        for(auto& P:Geometry.parts[rl::Lot].vertices) if(P.material==rl::Road) P.z-=.12f;
    }
    if(auto* Bay=Batch(bFineBackdrop ? TEXT("/Game/Rearline/Finish/SM_Bay.SM_Bay") : TEXT("/Game/Rearline/S01/SM_S01_R_Bay.SM_S01_R_Bay"))){
        for(int32 Side:{-1,1})for(int32 I=-10;I<=10;++I){
            Bay->AddInstance(FTransform(FRotator(0,Side*90.,0),FVector(-Side*3970*10,700*I,0),FVector(1,1,1.12)));
        }
        for(int32 Side:{-1,1})for(int32 I=-6;I<=6;++I){
            for(int32 J=-4;J<=4;++J){
                FVector P(6300*I+600+700*J,Side*8040,0);
                Bay->AddInstance(FTransform(FRotator(0,Side==1?0:180,0),P,FVector(1,1,1+.083*(I%3))));
            }
        }
    }
    auto* Trees=Batch(bFineBackdrop ? TEXT("/Game/Rearline/Finish/SM_Birch.SM_Birch") : TEXT("/Game/Rearline/S01/SM_S01_R_Birch.SM_S01_R_Birch"));
    if(Trees){
        FRandomStream Random(813);
        for(int32 Side:{-1,1})for(int32 I=-12;I<=12;++I){
            FVector Base(Side*Random.FRandRange(39120,39340),I*639+Random.FRandRange(-135.f,135.f),0);
            Trees->AddInstance(FTransform(FRotator(0,Random.FRandRange(0,360),0),Base,FVector(Random.FRandRange(.88f,1.46f))));
        }
        for(int32 Side:{-1,1})for(int32 I=-30;I<=30;++I){
            float Scale=Random.FRandRange(.91f,1.49f);
            FVector Base(I*1290+Random.FRandRange(-234.f,234.f),Side*Random.FRandRange(7580,7900),0);
            Trees->AddInstance(FTransform(FRotator(0,Random.FRandRange(0,360),0),Base,FVector(Scale)));
        }
    }
}
void ARearlinePawn::UpdateSmoke(){
    if(!Plume.IsValid())return;
    const auto& S=Simulation.s;
    const double Now=S.elapsed;
    if(View.inspect||Walker.active())Puffs.Reset();
    Puffs.RemoveAll([Now](const FPuff& P){return Now-P.Born>3.65;});
    if(!View.inspect && S.smoke>.03 && S.burnout && S.wheel[0].contact()){
        auto Origin=S.frame().at(rl::hub(Simulation.bike(),0,S.wheel[0].compression));
        Origin.z=rl::road(Origin.x,Origin.y)+.07;
        NextCloud=FMath::Max(Now-.1,NextCloud);
        double Spin=rl::sat(std::abs(S.wheel[0].spin)*Simulation.bike().rearR/25.);
        while(NextCloud<=Now && Puffs.Num()<228){
            SmokeAge+=.016;
            auto Drift=rl::Rot::axis(rl::Z,S.heading)*rl::Vec{-.55-.68*Spin,.12,0}+S.velocity*.13;
            Puffs.Add(FPuff{Origin,Drift,NextCloud,S.smoke*(.63+.37*Spin)*(.62+.38*rl::sat(SmokeAge/2.)),NextCloud*83.51});
            NextCloud+=.016;
        }
    }else {NextCloud=Now;SmokeAge=0;}
    if(!Puffs.Num()){
        if(Plume->GetNumSections())Plume->ClearAllMeshSections();
        return;
    }
    FProcMeshSection Mesh;
    for(const auto& P:Puffs){
        double T=Now-P.Born,Q=P.Seed;
        const double Size=(.18+.64*T)*(.87+.16*std::cos(Q));
        auto Pos=P.Origin+P.Drift*T+rl::Vec{-T*(.29*std::sin(Q)),T*(.27+.54*std::cos(3*Q)),T*(.57+.24*std::sin(4*Q))};
        auto D=(CameraState.eye-Pos).unit();
        auto Right=rl::cross(rl::Z,D).unit(),Up=rl::cross(D,Right);
        auto A=(Right*std::cos(Q+T)+Up*std::sin(Q+T))*Size, B=rl::cross(D,A);
        uint32 Start=Mesh.ProcVertexBuffer.Num();
        int J=0;
        for(auto Pt:{Pos-A-B,Pos+A-B,Pos+A+B,Pos-A+B}){
            auto& V=Mesh.ProcVertexBuffer.AddDefaulted_GetRef();
            V.Position=ToEngine(Pt)*100.; V.Normal=ToEngine(D);
            V.UV0=FVector2D(J==1||J==2,J>=2);++J;
            V.Color=FColor(162,168,174,uint8(129.*P.Strength*rl::smooth(1.-T/3.65)));
            Mesh.SectionLocalBox+=V.Position;
        }
        Mesh.ProcIndexBuffer.Append({Start,Start+1,Start+2,Start,Start+2,Start+3});
    }
    Plume->SetProcMeshSection(0,Mesh);
}
void ARearlinePawn::UpdateScrape()
{
    const auto& S=Simulation.s;
    if(!Flecks)return;
    if(View.inspect || !S.bar.emitted || S.elapsed-S.bar.last>.31){
        if(Flecks->GetNumSections())Flecks->ClearAllMeshSections();
        return;
    }
    FProcMeshSection Section;
    for(const auto& P:S.bar.sparks){
        const double Age=S.elapsed-P.born;
        if(Age<0 || Age>.29)continue;
        auto At=[&](double T){return P.start+P.velocity*T+rl::Z*(.005-4.905*T*T);};
        auto A=At(FMath::Max(0.,Age-.023)), B=At(Age);
        if(B.z<rl::road(B.x,B.y))continue;
        const auto Offset=rl::cross(B-A,CameraState.eye-B).unit()*.0029;
        const uint32 Base=Section.ProcVertexBuffer.Num();
        for(rl::Vec Pt:{A-Offset,A+Offset,B+Offset,B-Offset}){
            auto& V=Section.ProcVertexBuffer.AddDefaulted_GetRef();
            V.Position=ToEngine(Pt)*100.;
            V.Normal=FVector::UpVector;
            V.Color=FColor(uint8(255*(1.-Age/.3)),uint8(99*(1.-Age/.3)),6,255);
            Section.SectionLocalBox+=V.Position;
        }
        Section.ProcIndexBuffer.Append({Base,Base+1,Base+2,Base,Base+2,Base+3});
    }
    if(Section.ProcIndexBuffer.Num())Flecks->SetProcMeshSection(0,Section);
    else if(Flecks->GetNumSections())Flecks->ClearAllMeshSections();
}
void ARearlinePawn::SetupGear()
{
    const TCHAR* Keys[]={TEXT("Torso"),TEXT("Helmet"),TEXT("Sleeve"),TEXT("Forearm"),TEXT("Glove"),TEXT("Thigh"),TEXT("Shin"),TEXT("Boot"),
        TEXT("SleeveRight"),TEXT("ForearmRight"),TEXT("GloveRight"),TEXT("ThighRight"),TEXT("ShinRight"),TEXT("BootRight")};
    TArray<UStaticMesh*> Models;
    for(const TCHAR* Key:Keys){
        FString Path=FString::Printf(TEXT("/Game/Rearline/Finish/SM_S01_R_%s.SM_S01_R_%s"),Key,Key);
        UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Asset) return;
        Models.Add(Asset);
    }
    // FBX conversion mirrors the lateral axis. The first six limb sockets are on the left.
    for(int32 I=0;I<Models.Num();++I){
        auto* Mesh=NewObject<UStaticMeshComponent>(this);
        Mesh->SetupAttachment(Parts[rl::Rider]);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Models[I]);
        CheckSportMaterials(Mesh);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->RegisterComponent();
        Gear.Add(Mesh);
    }
    Geometry.authoredRider=true;
}
void ARearlinePawn::UpdateGear()
{
    for(int32 I=0;I<Gear.Num();++I)
        Gear[I]->SetVisibility(!View.inspect && (I!=1 || View.mode!=1 || Walker.active() || Simulation.s.crashed));
    if(View.inspect)return;
    const auto& B=Geometry.bones;
    auto Segment=[&](int32 Index,rl::Vec Start,rl::Vec End,double Length){
        FVector Dir=ToEngine(End-Start);
        FQuat Rotation=FRotationMatrix::MakeFromZY(Dir.GetSafeNormal(),ToEngine(Walker.active()?Walker.rightAxis(Simulation):Index==0?rl::lerp(rl::Y,Simulation.s.palm.across,rl::smooth(Simulation.s.palm.reach)):rl::Y)).ToQuat();
        Gear[Index]->SetRelativeTransform(FTransform(Rotation,ToEngine(Start)*100.,FVector(1,1,Dir.Size()/Length)));
    };
    auto Attach=[&](int32 Index,rl::Vec Position,rl::Rot Rotation){
        Gear[Index]->SetRelativeLocationAndRotation(ToEngine(Position)*100.,FQuat(Rotation.v.x,Rotation.v.y,Rotation.v.z,Rotation.w));
    };
    Segment(0,B.hip,B.chest,.415);
    Attach(1,B.helmet,B.headRotation);
    for(int32 J=0;J<2;++J){
        int32 K=2+J*6;
        Segment(K,B.shoulder[J],B.elbow[J],.323);
        // The new cuffs extend 95 mm past the grip centre. Stop at the wrist
        // crease, keeping the fingers centred on the unchanged grip socket.
        const auto Axis=(B.wrist[J]-B.elbow[J]).unit();
        const auto Align=rl::Rot::axis(rl::Z,std::atan2(Axis.y,Axis.x))*rl::Rot::axis(rl::Y,-std::asin(rl::clamp(Axis.z,-1.,1.)));
        const double Free=FMath::Max(Walker.blend,Simulation.s.posture.released[J]);
        const double T=.32+.68*Free;
        auto Hand=rl::Rot{rl::mix(B.wristRotation.w,Align.w,T),rl::lerp(B.wristRotation.v,Align.v,T)}.unit();
        const auto WristBase=B.wrist[J]+Hand*rl::Vec{-.086,0,.012};
        Segment(K+1,B.elbow[J],WristBase,.274);
        Attach(K+2,B.wrist[J],Hand);
        Segment(K+3,B.thigh[J],B.knee[J],.41);
        Segment(K+4,B.knee[J],B.ankle[J],.408);
        Attach(K+5,B.ankle[J],B.shoe[J]);
    }
}
void ARearlinePawn::SetupSound()
{
    auto LoadBank=[](const TCHAR* Name){
        FString Path=FString::Printf(TEXT("/Game/Rearline/Drive/%s.%s"),Name,Name);
        return LoadObject<USoundWave>(nullptr,*Path);
    };
    Jog.Add(LoadObject<USoundWave>(nullptr,TEXT("/Game/Rearline/Jog/JogIdle.JogIdle")));
    for(const TCHAR* Name:{TEXT("StreetLow"),TEXT("StreetPipe"),TEXT("StreetPeak"),TEXT("StreetCoast")})
        Jog.Add(LoadBank(Name));
    for(const TCHAR* Name:{TEXT("YZ0"),TEXT("YZ1"),TEXT("YZ2"),TEXT("YZ3"),TEXT("YZCoast"),
                           TEXT("MT0"),TEXT("MT1"),TEXT("MT2"),TEXT("MT3"),TEXT("MTCoast"),TEXT("MTShift")})
        Motorcycle.Add(LoadBank(Name));
    int Index=0;
    for(const TCHAR* Name:{TEXT("YZCut"),TEXT("Pulse"),TEXT("RailGrind"),TEXT("TailRub")}){
        auto* A=NewObject<UAudioComponent>(this);
        A->SetupAttachment(Parts[rl::Chassis]);A->SetAutoActivate(false);
        A->SetSound(LoadBank(Name));A->SetVolumeMultiplier(.00001f);A->RegisterComponent();A->Play();
        FX[Index++]=A;
    }
    TyreAudio=NewObject<UAudioComponent>(this);
    TyreAudio->SetupAttachment(Parts[rl::Chassis]);
    TyreAudio->SetAutoActivate(false);
    TyreAudio->SetSound(LoadBank(TEXT("TyreSpin")));
    TyreAudio->SetVolumeMultiplier(.0001f);
    TyreAudio->RegisterComponent();
    TyreAudio->Play();
    if(Jog.Num()==5){
        Overrun=NewObject<UAudioComponent>(this);
        Overrun->SetupAttachment(Parts[rl::Moving]);
        Overrun->SetAutoActivate(false);
        Overrun->SetSound(Jog[4]);
        Overrun->SetVolumeMultiplier(.001f);
        Overrun->RegisterComponent();
    }
    for(const TCHAR* Name:{TEXT("Engine1760"),TEXT("Engine4200"),TEXT("Engine6920"),TEXT("Engine8940"),TEXT("Air"),TEXT("Road"),TEXT("Touchdown"),TEXT("Slide")}){
        FString Path=FString::Printf(TEXT("/Game/Rearline/Audio/%s.%s"),Name,Name);
        USoundWave* Wave=LoadObject<USoundWave>(nullptr,*Path);
        if(!Wave)return;
        if(Loops.Num()==6){Impacts.Add(Wave);continue;}

        auto* Audio=NewObject<UAudioComponent>(this);
        Audio->SetupAttachment(Parts[rl::Chassis]);
        Audio->SetAutoActivate(false);
        Audio->SetSound(Wave);
        Audio->SetVolumeMultiplier(.001f);
        Audio->RegisterComponent();
        Audio->Play();
        Loops.Add(Audio);
    }
}
void ARearlinePawn::SelectExhaust(bool bScooter){
    PipeLoad=0;SoundRev=0;SmokeAge=0;GrindGain=0;
    for(auto& F:FX)if(F.IsValid())F->SetVolumeMultiplier(.00001f);
    if(!Overrun || Loops.Num()<4 || Motorcycle.Num()!=11)return;
    for(int32 I=0;I<4;++I){
        auto* Layer=Loops[I].Get();
        USoundWave* Wave=bScooter?Jog[I].Get():Motorcycle[(BikeId-1)*5+I].Get();
        if(Layer->GetSound()==Wave)continue;
        Layer->Stop();
        Layer->SetSound(Wave);
        Layer->SetVolumeMultiplier(.001f);
        Layer->Play();
    }
    Overrun->Stop();
    Overrun->SetSound(bScooter?Jog[4].Get():Motorcycle[BikeId*5-1].Get());
    Overrun->SetVolumeMultiplier(.0001f);
    Overrun->Play();
    if(TyreAudio.IsValid())TyreAudio->SetVolumeMultiplier(.0001f);
}
void ARearlinePawn::UpdateSound(bool bLanded,bool bCrash)
{
    if(Walker.active() && Walker.events){
        const bool Landing=(Walker.events&8)!=0, Push=(Walker.events&4)!=0;
        const double Pace=rl::sat(Walker.vel.len()/5.85);
        const double Vol=Landing?.25*Walker.impact:Push?.095:.061+.085*Pace;
        USoundWave* Sample=Landing?LandSound.Get():Push?JumpSound.Get():nullptr;
        if(!Landing && !Push){
            int32 Count=0;
            for(const auto& Step:FootstepSounds)
                if(Step && FMath::RandHelper(++Count)==0)Sample=Step.Get();
        }
        if(Sample){
            const float Pitch=Landing||Push?1.f:FMath::FRandRange(.94f,1.06f);
            UGameplayStatics::PlaySound2D(this,Sample,float(Hits*Vol),Pitch);
        }else if(Impacts.Num()==2){
            const double Pitch=Landing?1.08:Push?1.79:1.55+.18*Pace+((Walker.events&1)?.055:-.055)+.035*std::sin(Walker.clock*11.);
            UGameplayStatics::PlaySound2D(this,Impacts[0],float(Hits*Vol),float(Pitch));
            if(Landing||Push)UGameplayStatics::PlaySound2D(this,Impacts[1],float(Hits*Vol*.10),1.96f);
        }
    }
    if(Loops.Num()!=6 || Impacts.Num()!=2)return;
    const auto& S=Simulation.s;
    const double Dt=GetWorld()->GetDeltaSeconds();
    SoundRev=rl::chase(SoundRev>0?SoundRev:S.rpm(),Walker.active()?1480.:S.rpm(),32.,Dt);
    const double Rev=SoundRev;
    const double Rate=bSlowTime?.58:1.;
    const double Level=(Walker.active()?1./(1.+.26*(Walker.pos-Walker.anchor(Simulation)).len()):1.)*(View.inspect?.12:(View.mode==1?.86:.62))*(S.crashed?.15:1.);
    const double Anchors[][4]={{1860,5200,7900,10400},{1750,4300,7350,10500},{1350,4200,6720,9840}};
    const double* Keys=Anchors[BikeId];
    double Demand=S.input.clutch||S.shiftTime>0||Walker.active()?0.:S.input.throttle;
    PipeLoad=rl::chase(PipeLoad,Demand*(.72+.28*rl::sat(.13*S.accel+.4*S.smoke+.014*S.speed)),Demand>PipeLoad?18.:10.,Dt);
    const double Cut=rl::smooth((Rev/Simulation.bike().redline-.924)/.065)*PipeLoad;
    const double Grind=rl::sat(S.bar.load/400)*rl::sat(S.bar.slip/6.);
    GrindGain=rl::chase(GrindGain,Grind,Grind>GrindGain?62.:13.,Dt);
    const double Glove=rl::sat(S.palm.load/32.)*rl::sat(S.palm.slip/6.);
    double Amps[]={BikeId==1?Cut*.79:0.,BikeId==0?.32*PipeLoad*rl::smooth((Rev-3500)/3000.):0.,Simulation.rail?GrindGain:0.,(Simulation.rail?0.:GrindGain)+.28*Glove};
    for(int I=0;I<4;++I)if(FX[I].IsValid()){
        FX[I]->SetVolumeMultiplier(float(.00001+Level*(I<2?Motor:Hits)*Amps[I]));
        FX[I]->SetPitchMultiplier(float(Rate*(I<2?rl::clamp(Rev/(I?8300.:10500.),.66,1.35):I==3 && Glove>0?1.44+.18*Glove:.76+rl::sat(S.bar.slip/22.)*.64)));
    }
    const double Coast=rl::smooth((Rev-2200)/2400)*(1.-PipeLoad);
    if(Overrun){
        Overrun->SetPitchMultiplier(float(rl::clamp(Rev/(BikeId==2?6400.:6100.),.56,1.8)*Rate));
        Overrun->SetVolumeMultiplier(float(Motor*Level*.56*Coast+.00001));
    }
    if(TyreAudio.IsValid()){
        TyreAudio->SetPitchMultiplier(float((.7+.55*rl::sat(S.wheel[0].slip/26.))*Rate));
        TyreAudio->SetVolumeMultiplier(float(.00001+Wind*Level*.33*S.smoke));
    }
    for(int32 I=0;I<4;++I){
        const double A=I==0?1.:rl::sat((Rev-Keys[I-1])/(Keys[I]-Keys[I-1]));
        const double B=I==3?1.:rl::sat((Keys[I+1]-Rev)/(Keys[I+1]-Keys[I]));
        Loops[I]->SetPitchMultiplier(float(rl::clamp(Rev/Keys[I],.45,1.75)*Rate));
        const double Gain=std::sqrt(rl::smooth(A)*rl::smooth(B))*(.34+.51*PipeLoad)*(1.-Cut*(BikeId==1?.76:.36*(1.+std::sin(S.elapsed*(BikeId==0?94.:134.)))))*(1.-.91*Coast);
        Loops[I]->SetVolumeMultiplier(float(.0005+Motor*Level*Gain));
    }
    Loops[4]->SetVolumeMultiplier(float(.001+Wind*Level*.28*rl::sat(S.speed/32)));
    Loops[5]->SetVolumeMultiplier(float(.001+Wind*Level*.152*rl::sat(S.speed/17)*(S.wheel[0].contact()?1.:0.)));
    if(bCrash || bLanded)UGameplayStatics::PlaySound2D(this,Impacts[bCrash?1:0],Hits*(bCrash?.57f:.37f),float(Rate));
}
