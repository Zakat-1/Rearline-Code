#include "RearlinePawn.h"
#include "WalkerAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Misc/ConfigCacheIni.h"
#include "Camera/CameraTypes.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Canvas.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "UnrealClient.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace {
FVector ToEngine(rl::Vec V) { return FVector(V.x,V.y,V.z); }
FVector2D SurfaceProperties(uint32 Material)
{
    switch(Material)
    {
        case rl::Paint: return {.21,.28};
        case rl::Steel: return {.29,.86};
        case rl::Mirror: return {.13,.91};
        case rl::Cloth: case rl::Road: return {.82,0};
        case rl::Glass: case rl::Visor: return {.14,.32};
        case rl::Plastic: return {.36,0};
        default: return {.64,0};
    }
}
}
#include "Presentation.inl"
#include "Workshop.inl"
ARearlineMode::ARearlineMode()
{
    DefaultPawnClass = ARearlinePawn::StaticClass();
    HUDClass = ARearlineHUD::StaticClass();
}
void ARearlineMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName,Options,ErrorMessage);
    if (UClass* GeneratedPawn = StaticLoadClass(ARearlinePawn::StaticClass(),nullptr,
        TEXT("/Game/Rearline/BP_Rider.BP_Rider_C"),nullptr,LOAD_NoWarn))
    {
        DefaultPawnClass = GeneratedPawn;
    }
}
ARearlinePawn::ARearlinePawn()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SimulationRoot"));
    WalkerMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WalkerMesh"));
    WalkerMesh->SetupAttachment(RootComponent);
    WalkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    WalkerMesh->SetCanEverAffectNavigation(false);
    WalkerMesh->SetVisibility(false);
    WalkerMesh->AddTickPrerequisiteActor(this);
    for (int32 Index=0; Index<rl::PartCount; ++Index)
    {
        UProceduralMeshComponent* Piece = CreateDefaultSubobject<UProceduralMeshComponent>(
            FName(*FString::Printf(TEXT("Mesh_%d"),Index)));
        Piece->SetupAttachment(RootComponent);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetCanEverAffectNavigation(false);
        Parts.Add(Piece);
    }
}
void ARearlinePawn::BeginPlay()
{
    Super::BeginPlay();
    // Both track instances and contact effects use absolute simulation coordinates.
    SetActorTransform(FTransform::Identity);
    Simulation.assist = rl::Assist::Sport;
    if (!Surface)
    {
        Surface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/M_Ride.M_Ride"));
    }
    Geometry.buildLot();
    SetupTrack();
    Upload(rl::Lot);
    LoadScooter();
    LoadYamaha();
    Shop.Config(false);
    StoreOptions(false);
    SetupGear();
    SetupSound();
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("WorkshopReview"))){ Audit=0;bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("CircleReview"))) DriveFrame=1000;
    if(FParse::Param(FCommandLine::Get(),TEXT("DriveReview"))) DriveFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("MenuReview"))) ReviewFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlineCheck"))) TestFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlineStudio"))){ StudioFrame=0; bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlinePerf"))) PerfFrame=0;
    if(PerfFrame>=0)Simulation.assist=rl::Assist::Training;
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlineAudioCheck")))AudioCheckTime=0.;
#endif
    if (const auto* Settings=UGameUserSettings::GetGameUserSettings())
    {
        GraphicsLevel=Settings->GetOverallScalabilityLevel();
    }
    RestartRide(bStartOnScooter);
    UE_LOG(LogTemp,Display,TEXT("REARLINE_START mode=%d jog=%d"),int(Simulation.assist),Jog.Num());
    UE_LOG(LogTemp,Display,TEXT("REARLINE_NATIVE pawn=%s scooter=%d rider=%d sound=%d"),*GetClass()->GetName(),bDetailedScooter,Geometry.authoredRider,Loops.Num());
    // The daylight map owns its sky and sun. Entry remains a fallback.
    if(GetWorld()->GetMapName().EndsWith(TEXT("RL_Daylight")))return;
    if (ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>())
    {
        Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        Sun->SetActorRotation(FRotator(-34.f,-116.f,0.f));
        Sun->GetLightComponent()->SetLightColor(FLinearColor(.985f,.975f,1.f));
        Sun->GetLightComponent()->SetIntensity(6.7f);
        if (auto* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
        {
            Light->SetLightSourceAngle(3.2f);
            Light->ContactShadowLength=.055f;
            Light->SetAtmosphereSunLight(true);
        }
    }
    AActor* Sky = GetWorld()->SpawnActor<AActor>();
    if (Sky)
    {
        auto* Atmosphere = NewObject<USkyAtmosphereComponent>(Sky);
        Sky->SetRootComponent(Atmosphere);
        Atmosphere->RegisterComponent();
    }
    GetWorld()->SpawnActor<AExponentialHeightFog>();
    if (ASkyLight* Fill = GetWorld()->SpawnActor<ASkyLight>())
    {
        Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        Fill->GetLightComponent()->SetIntensity(2.55f);
        Fill->GetLightComponent()->RecaptureSky();
    }
}
void ARearlinePawn::LoadScooter()
{
    const TCHAR* Names[]={TEXT(""),TEXT("Chassis"),TEXT("Steering"),TEXT("Fork"),TEXT("Rear"),TEXT("Front"),TEXT("Drive")};
    ModelParts.SetNum(rl::PartCount);
    for (int32 Index=rl::Chassis; Index<=rl::Moving; ++Index)
    {
        const FString Path=FString::Printf(TEXT("/Game/Rearline/Finish/SM_S01_%s.SM_S01_%s"),Names[Index],Names[Index]);
        UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,*Path,nullptr,LOAD_NoWarn);
        if (!Asset) continue;
        UStaticMeshComponent* Piece=NewObject<UStaticMeshComponent>(this);
        Piece->SetupAttachment(Parts[Index]);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetStaticMesh(Asset);
        CheckSportMaterials(Piece);
        Piece->SetVisibility(false);
        Piece->RegisterComponent();
        ModelParts[Index]=Piece;
    }
}
void ARearlinePawn::ApplyQuality(int32 Level)
{
    if (UGameUserSettings* Settings=UGameUserSettings::GetGameUserSettings())
    {
        GraphicsLevel=FMath::Clamp(Level,0,3);
        Settings->SetOverallScalabilityLevel(GraphicsLevel);
        Settings->SetResolutionScaleValueEx(100.f);
        Settings->ApplyNonResolutionSettings();
        Settings->SaveSettings();
    }
}
void ARearlinePawn::RestartRide(bool bScooter)
{
    if(bScooter)BikeId=0;
    else if(!BikeId)BikeId=1;
    ImportedActive=BikeId==1 || BikeId==2;
    const int Offset=(BikeId-1)*5;
    for(int I=0;I<5 && ImportedActive;++I) ImportedActive=Imported.IsValidIndex(Offset+I) && Imported[Offset+I].IsValid();
    for(int I=0;I<Imported.Num();++I) if(Imported[I].IsValid())Imported[I]->SetVisibility(ImportedActive && I>=Offset && I<Offset+5);
    Geometry.model=ImportedActive?BikeId:0;
    Walker={};
    Simulation.rail=Geometry.rail=Shop.Current[BikeId].Rail;
    Simulation.reset(BikeId);
    Puffs.Reset();NextCloud=0;
    SelectExhaust(bScooter);
    Geometry.buildBike(Simulation.vehicle);
    bDetailedScooter=bScooter && ModelParts.Num()==rl::PartCount;
    for(int32 Index=rl::Chassis;Index<=rl::Moving && bDetailedScooter;++Index)
        bDetailedScooter=ModelParts[Index]!=nullptr;
    if(bDetailedScooter)Geometry.detailScooter();
    for (int32 Index=1; Index<rl::PartCount; ++Index)
    {
        if (ModelParts.IsValidIndex(Index) && ModelParts[Index]) ModelParts[Index]->SetVisibility(bDetailedScooter);
        if(ImportedActive && Index<=rl::Moving){ Parts[Index]->ClearAllMeshSections(); if(Index==rl::Chassis && Simulation.rail)Upload(Index); continue; }
        if (bDetailedScooter && Index<=rl::Moving)
        {
            Parts[Index]->ClearAllMeshSections();
            if(!Geometry.parts[Index].vertices.empty())Upload(Index);
            continue;
        }
        if (Index==rl::Moving || Index==rl::Rider) Parts[Index]->ClearAllMeshSections();
        if (Index!=rl::Rider && Index!=rl::Moving && !(Geometry.authoredRider && Index==rl::Helmet)) Upload(Index);
    }
    BuildFinish();
    View.snap = true;
    View.intro = 0;
    Pose(0);
}
void ARearlinePawn::Upload(int32 Part)
{
    const rl::Mesh& Mesh = Geometry.parts[Part];
    FProcMeshSection Section;
    Section.ProcVertexBuffer.Reserve(int32(Mesh.vertices.size()));
    for (const rl::Vertex& P : Mesh.vertices)
    {
        FProcMeshVertex& Out = Section.ProcVertexBuffer.AddDefaulted_GetRef();
        Out.Position = FVector(P.x,P.y,P.z)*100.0;
        Out.Normal = FVector(P.nx,P.ny,P.nz);
        FVector Tangent = FVector::CrossProduct(Out.Normal, FMath::Abs(P.nz)>.95f ? FVector::RightVector : FVector::UpVector);
        Out.Tangent = FProcMeshTangent(Tangent.GetSafeNormal(),false);
        Out.UV0 = SurfaceProperties(P.material);
        FColor Source(uint8(P.color>>16),uint8(P.color>>8),uint8(P.color),255);
        Out.Color = FLinearColor::FromSRGBColor(Source).ToFColor(false);
        Section.SectionLocalBox += Out.Position;
    }
    Section.ProcIndexBuffer.Reserve(int32(Mesh.indices.size()));
    for (size_t I=0; I+2<Mesh.indices.size(); I+=3)
    {
        uint32 A=Mesh.indices[I], B=Mesh.indices[I+1], C=Mesh.indices[I+2];
        const FProcMeshVertex& V=Section.ProcVertexBuffer[A];
        const FVector AB=Section.ProcVertexBuffer[B].Position-V.Position;
        const FVector AC=Section.ProcVertexBuffer[C].Position-V.Position;
        if (FVector::DotProduct(FVector::CrossProduct(AB,AC),V.Normal)>0.) Swap(B,C);
        Section.ProcIndexBuffer.Add(A);
        Section.ProcIndexBuffer.Add(B);
        Section.ProcIndexBuffer.Add(C);
    }
    if (Part==rl::Lot)
    {
        // The 1600 m apron and painted lines receive shadows. Their single
        // enormous bounding box used to mark the entire VSM clipmap.
        // Keep all elevated obstacles as local shadow casters with the same vertices.
        Parts[Part]->SetCastShadow(false);
        TMap<FIntPoint,FProcMeshSection> Tiles;
        FProcMeshSection Decals;
        for(int32 I=0;I<Section.ProcIndexBuffer.Num();I+=3)
        {
            const uint32 First=Section.ProcIndexBuffer[I];
            const auto Mat=Mesh.vertices[First].material;
            const FVector& P=Section.ProcVertexBuffer[First].Position;
            const auto Key=FIntPoint(FMath::FloorToInt(P.X/6400.),FMath::FloorToInt(P.Y/6400.));
            auto& Target=(Mat==rl::Road || Mat==rl::Line) ? Decals : Tiles.FindOrAdd(Key);
            for (int32 J=0;J<3;++J)
            {
                const auto& Vertex=Section.ProcVertexBuffer[Section.ProcIndexBuffer[I+J]];
                Target.ProcIndexBuffer.Add(Target.ProcVertexBuffer.Add(Vertex));
                Target.SectionLocalBox+=Vertex.Position;
            }
        }
        for (auto& Tile:Tiles)
        {
            auto* Component=NewObject<UProceduralMeshComponent>(this);
            Component->SetupAttachment(Parts[Part]);
            Component->ShadowCacheInvalidationBehavior=EShadowCacheInvalidationBehavior::Static;
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetCanEverAffectNavigation(false);
            Component->SetProcMeshSection(0,Tile.Value);
            if(Surface) Component->SetMaterial(0,Surface);
            Component->RegisterComponent();
        }
        UE_LOG(LogTemp,Display,TEXT("REARLINE_TRACK shadowTiles=%d"),Tiles.Num());
        Section=MoveTemp(Decals);
    }
    Parts[Part]->SetProcMeshSection(0,Section);
    if (Surface) Parts[Part]->SetMaterial(0,Surface);
}
void ARearlinePawn::UpdateGeometry(int32 Part)
{
    const auto& Data=Geometry.parts[Part];
    const auto* Existing=Parts[Part]->GetProcMeshSection(0);
    if (!Existing || Existing->ProcVertexBuffer.Num()!=int32(Data.vertices.size())
        || Existing->ProcIndexBuffer.Num()!=int32(Data.indices.size()))
    {
        Upload(Part);
        return;
    }
    UpdatePositions.Reset(int32(Data.vertices.size()));
    UpdateNormals.Reset(int32(Data.vertices.size()));
    for (const auto& P:Data.vertices)
    {
        UpdatePositions.Emplace(P.x*100.,P.y*100.,P.z*100.);
        UpdateNormals.Emplace(P.nx,P.ny,P.nz);
    }
    // UVs, colors and connectivity stay fixed between vehicle changes.
    Parts[Part]->UpdateMeshSection(0,UpdatePositions,UpdateNormals,{},{},{});
}
void ARearlinePawn::NextCamera() { View.cycle(); StoreOptions(true); }
void ARearlinePawn::Pose(float DeltaSeconds)
{
    Geometry.pose(Simulation,bDetailedScooter || ImportedActive,View.inspect);
    if (!bDetailedScooter && !ImportedActive) UpdateGeometry(rl::Moving);
    if (!View.inspect && !Geometry.authoredRider) UpdateGeometry(rl::Rider);

    for (int32 Index=0;Index<rl::PartCount;++Index)
    {
        const rl::Basis& F=Geometry.frame[Index];
        Parts[Index]->SetWorldLocationAndRotation(ToEngine(F.p)*100.0,
            FRotationMatrix::MakeFromXZ(ToEngine(F.x),ToEngine(F.z)).ToQuat());
    }
    const bool bUseSkeletalWalker = Walker.active() && Walker.blend >= 0.99 &&
        WalkerMesh && WalkerMesh->GetSkeletalMeshAsset() != nullptr;
    if (WalkerMesh) WalkerMesh->SetVisibility(bUseSkeletalWalker);
    Parts[rl::Rider]->SetVisibility(!bUseSkeletalWalker && !View.inspect);
    Parts[rl::Helmet]->SetVisibility(!bUseSkeletalWalker && !View.inspect && (View.mode!=1 || Simulation.s.crashed));
    View.fov=FieldOfView;
    View.horizon=HorizonStability;
    CameraState=View.update(Simulation,Geometry,DeltaSeconds);
    if(Walker.active()){
        Walker.pose(Simulation,Geometry,CameraState);
        if(Walker.blend>.9){
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RearlineOrbit),false,this);
            if(GetWorld()->SweepSingleByChannel(Hit,ToEngine(CameraState.target)*100.,ToEngine(CameraState.eye)*100.,
                FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(12.f),Params))
                CameraState.eye=rl::lerp(CameraState.target,CameraState.eye,FMath::Max(.05f,Hit.Time-.015f));
        }
    }
    if (bUseSkeletalWalker)
    {
        for (auto& Piece : Gear) Piece->SetVisibility(false);
        WalkerMesh->SetWorldLocationAndRotation(
            FVector(Walker.pos.x * 100., Walker.pos.y * 100., (Walker.pos.z + Walker.height) * 100. + WalkerMeshZOffset),
            FRotator(0., FMath::RadiansToDegrees(Walker.facingYaw) + WalkerMeshYawOffset, 0.));
        if (auto* Anim = Cast<URearlineWalkerAnimInstance>(WalkerMesh->GetAnimInstance()))
            Anim->SyncFromWalk(Walker, DeltaSeconds);
    }
    else if(Geometry.authoredRider) UpdateGear();
    FlexTail();
    UpdateScrape();
    UpdateSmoke();
    SpeedKmh=float(Simulation.s.speed*3.6);
    LiftDegrees=float(Simulation.s.pitch/rl::deg);
    BalanceDegrees=float(Simulation.s.balance/rl::deg);
}
void ARearlinePawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC=Cast<APlayerController>(GetController());
    if (!PC) return;
#if !UE_BUILD_SHIPPING
    if(Audit>=0){
        int Test=Audit/16,F=Audit++%16;
        if(Test>=60){UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);return;}
        int K=Test<48?Test%16:16+(Test-48)%4;
        if(!F){
            BikeId=Test<48?Test/16:(Test-48)/4;Shop.Current[BikeId]=FFinishSpec{};
            if(K==14){Page=Panel::Paint;Shop.Current[BikeId].Paint[0]=FColor::Red;Shop.Current[BikeId].Paint[2]=FColor::Green;Shop.Current[BikeId].Rail=false;}
            if(K!=14)Page=Panel::Ride;
            View.mode=5;View.inspect=K==14;RestartRide(!BikeId);
            rl::Input U;
            if(K<11)U.stance=rl::Stance(K);
            if(K==16)U.stance=rl::Stance::HighKneel;
            if(K==11)U.stance=rl::Stance::SeatStand;
            if(K==12 || K==7){U.stance=rl::Stance::Outrigger;U.side=K==12?1.:-1.;}
            Simulation.advance(1.46,U);
            if(K==7||K==12){View.mode=4;View.azimuth=rl::pi;View.elevation=.146;View.distance=3.33;}
            if(K==11||K==16){
                U.throttle=1;U.forward=-1;
                for(int Step=0;Step<760 && Simulation.s.pitch<(K==16?.795:.53);++Step)Simulation.advance(rl::Ride::dt,U);
                View.mode=4;View.azimuth=K==16?2.47:rl::pi/2;View.elevation=K==16?.035:.12;View.distance=K==16?3.4:3.96;
            }
            if(K>=17){
                Simulation.s.pos.x+=32;
                const auto& S=Simulation.s;
                for(int Step=0;Step<180;Step++){
                    const double Pitch=S.pitch-.24*rl::dot(S.omega,S.frame().y);
                    U.forward=Pitch<.85?-1:Pitch>.93?1:0;
                    U.throttle=Pitch<.91;U.rear=Pitch>.95?.6:0;
                    U.reach=Step>=130 && K!=19;
                    U.releaseLeft=U.reach && K==17;
                    U.releaseRight=U.reach && K==18;
                    U.steer=K==19&&Step>=130?1.:0.;
                    Simulation.advance(1./60,U);
                    if(S.palm.load>1. && S.palm.reach==1)break;
                }
                View.mode=4;View.azimuth=S.heading+rl::pi+(K==17?.26:K==18?-.32:0.);
                View.elevation=.13;View.distance=3.12;
                UE_LOG(LogTemp,Display,TEXT("TOUCH model=%d case=%d load=%.3f weave=%.2f"),BikeId,K,S.palm.load,S.weave);
            }
            if(K==13){
                Walker.toggle(Simulation);
                for(int I=0;I<110;++I)Walker.step(Simulation,1./60.,1,0,0,BikeId>0,BikeId==2 && I==82);
                Walker.camYaw=Walker.yaw-=1.29;
            }
            if(K==15){
                if(BikeId==1){Shop.Current[1].Rail=false;RestartRide(false);}
                U.forward=-1;U.throttle=1;
                for(int Step=0;Step<1000&&Simulation.s.flex<.73&&Simulation.s.pitch<1.17;++Step)Simulation.advance(rl::Ride::dt,U);
                if(BikeId==1)while(Simulation.s.elapsed<3 && Simulation.s.flex<.73)Simulation.advance(rl::Ride::dt,U);
            }
            if(K==14){
                Shop.Select(BikeId==0?2:BikeId==1?0:7,BikeId);Shop.Library=BikeId==2;Shop.Focus(BikeId,0);
                TGuardValue<FString> Guard(GGameUserSettingsIni,FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("WorkshopTest.ini")));
                FConfigFile Empty;
                GConfig->SetFile(GGameUserSettingsIni,&Empty);
                Shop.Names[BikeId].Reset();
                Shop.Draft=TEXT("GREEN");Shop.Save(BikeId,6);Shop.Draft=TEXT("TEST");Shop.Save(BikeId,8);
                GConfig->UnloadFile(GGameUserSettingsIni);GConfig->LoadFile(GGameUserSettingsIni,&Empty);
                FWorkshop Other;Other.Config(false);Other.Current[BikeId]=FFinishSpec{};Other.Save(BikeId,7);
                bool Ok=Other.Names[BikeId].Num()==1 && Other.Names[BikeId][0].EndsWith(TEXT("_TEST")) && Other.Current[BikeId].Encode()==Shop.Current[BikeId].Encode();
                Other.Save(BikeId,9);Ok&=Other.Names[BikeId].Num()==0;
                StoreOptions(true);GConfig->UnloadFile(GGameUserSettingsIni);GConfig->LoadFile(GGameUserSettingsIni,&Empty);View.mode=1;StoreOptions(false);
                UE_LOG(LogTemp,Display,TEXT("PRESET_TEST bike=%d valid=%d camera=%d"),BikeId,Ok,View.mode);
            }
        }
        Pose(DeltaSeconds);
        if(F==13){
            UE_LOG(LogTemp,Display,TEXT("WORKSHOT %d model=%d stance=%d crashed=%d"),Test,BikeId,K,Simulation.s.crashed);
            FScreenshotRequest::RequestScreenshot(false);
        }
        return;
    }
#endif
    if(MenuInput(PC,DeltaSeconds))return;
#if !UE_BUILD_SHIPPING
    // Verification only. Photographs use the actual unmodified riding pose.
    if(StudioFrame>=0 && ++StudioFrame%72==62)FScreenshotRequest::RequestScreenshot(false);
#endif
    if(PerfFrame>=0){
        const double Now=FPlatformTime::Seconds();
        if(PerfFrame>=180)FrameTimes.Add(1000.*(Now-LastSample));
        LastSample=Now;
        if(FrameTimes.Num()==1200){
            double Total=0.;
            for(double Ms:FrameTimes)Total+=Ms;
            FrameTimes.Sort();
            UE_LOG(LogTemp,Display,TEXT("REARLINE_PERF frames=1200 quality=%d avgfps=%.2f medianMs=%.2f p95Ms=%.2f p99Ms=%.2f"),
                GraphicsLevel,1200000./Total,FrameTimes[599],FrameTimes[1139],FrameTimes[1187]);
            UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
            return;
        }
        if(PerfFrame==180 || PerfFrame==780)RestartRide(true);
        if(PerfFrame==440 || PerfFrame==1080){View.mode=5;View.intro=0;View.snap=true;}
        ++PerfFrame;
    }
    if(TestFrame>=0)
    {
        ++TestFrame;
        if(TestFrame==100)Simulation.assist=rl::Assist::Training;
        if(TestFrame==60 || TestFrame==100) { View.inspect=!View.inspect; View.snap=true; }
        if(TestFrame==148 || TestFrame==418) { View.mode=5; View.intro=0; View.snap=true; }
        if(TestFrame==255) { View.mode=1; View.snap=true; }
        if(TestFrame==290) { View.mode=0; View.snap=true; }
        if(TestFrame==345) RestartRide(false);
        if(TestFrame==541 || TestFrame==1101 || TestFrame==1621 || TestFrame==1921 || TestFrame==2191 || TestFrame==2358 || TestFrame==2521){
            Simulation.assist=TestFrame>=2191 && TestFrame<2521?rl::Assist::Training:rl::Assist::Sport;
            RestartRide(true);
            View.mode=5; View.intro=0; View.snap=true;
        }
    }
    auto Down=[PC,this](FKey Key){ return PC->IsInputKeyDown(Binding(Key)); };
    auto Edge=[PC,this](FKey Key){ return PC->WasInputKeyJustPressed(Binding(Key)); };
    auto Axis=[PC,this](FKey Key){
        double Value=PC->GetInputAnalogKeyState(Key);
        return std::copysign(std::pow(rl::sat((FMath::Abs(Value)-DeadZone)/(1.-DeadZone)),Curve),Value);
    };
    if (Edge(EKeys::Tab)||Edge(EKeys::Gamepad_Special_Left)) { BikeId=(BikeId+1)%3; RestartRide(BikeId==0); }
    if (Edge(EKeys::R)||Edge(EKeys::Gamepad_FaceButton_Left)) RestartRide(Simulation.vehicle==0);
    if(!View.inspect && (Edge(EKeys::L)||Edge(EKeys::Gamepad_RightThumbstick))){
        Walker.context=this;
        Walker.ground=[](void* Context,double X,double Y,double Z){
            auto* Self=static_cast<ARearlinePawn*>(Context);
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RearlineFoot),false,Self);
            FHitResult Hit;
            FVector Start(X*100,Y*100,Z*100+185);
            if(Self->GetWorld()->LineTraceSingleByChannel(Hit,Start,Start-FVector(0,0,320),ECC_Visibility,Params))
                return FMath::Max(rl::road(X,Y),Hit.ImpactPoint.Z*.01);
            return rl::road(X,Y);
        };
        Walker.sweep=[](void* Context,rl::Vec From,rl::Vec To,rl::Vec& OutPos){
            auto* Self=static_cast<ARearlinePawn*>(Context);
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RearlineWalk),false,Self);
            // Leave the bottom 24.5 cm to the step and slope probes.
            const double Half=(175.-31.5*Self->Walker.crouchBlend-24.5)*.5;
            const auto Shape=FCollisionShape::MakeCapsule(30.f,float(Half));
            FVector Start(From.x*100,From.y*100,From.z*100+24.5+Half);
            FVector Delta((To.x-From.x)*100,(To.y-From.y)*100,0);
            for(int Pass=0;Pass<2;++Pass){
                FHitResult Hit;
                if(!Self->GetWorld()->SweepSingleByChannel(Hit,Start,Start+Delta,FQuat::Identity,ECC_Pawn,Shape,Params)){
                    if(!Pass)return false;
                    Start+=Delta;
                    break;
                }
                if(Hit.bStartPenetrating)break;
                Start=Hit.Location;
                const FVector Normal=Hit.Normal.GetSafeNormal2D();
                Delta=FVector::VectorPlaneProject(Delta*(1.-Hit.Time),Normal);
                if(Delta.IsNearlyZero())break;
            }
            OutPos={Start.X*.01,Start.Y*.01,From.z};
            return true;
        };
        Walker.toggle(Simulation);
    }
    if(Walker.active()){
        float DX=0,DY=0;PC->GetInputMouseDelta(DX,DY);
        Walker.pitch=rl::clamp(Walker.pitch-DY*.004*Look-Axis(EKeys::Gamepad_RightY)*DeltaSeconds*2,-.33,1.05);
        Walker.step(Simulation,FMath::Min(DeltaSeconds,.12f),Down(EKeys::W)-Down(EKeys::S)+Axis(EKeys::Gamepad_LeftY),
            Down(EKeys::D)-Down(EKeys::A)+Axis(EKeys::Gamepad_LeftX),DX*.005*Look+Axis(EKeys::Gamepad_RightX)*DeltaSeconds*3,
            !Down(EKeys::LeftAlt),Edge(EKeys::SpaceBar)||Edge(EKeys::Gamepad_FaceButton_Bottom),
            Down(EKeys::LeftShift)||Down(EKeys::Gamepad_LeftThumbstick)||Down(EKeys::Gamepad_RightShoulder),
            Edge(EKeys::C)||Edge(EKeys::LeftControl)||Edge(EKeys::Gamepad_FaceButton_Right));
        Pose(DeltaSeconds);UpdateSound(false,false);return;
    }
    if (Edge(EKeys::T)) bSlowTime=!bSlowTime;
    if (Edge(EKeys::H)) bHideInstruments=!bHideInstruments;
    if (Edge(EKeys::F5)) ApplyQuality(0);
    if (Edge(EKeys::F6)) ApplyQuality(1);
    if (Edge(EKeys::F7)) ApplyQuality(2);
    if (Edge(EKeys::F8)) ApplyQuality(3);
    if (Edge(EKeys::F2)||Edge(EKeys::Gamepad_DPad_Up)) { View.inspect=!View.inspect; View.snap=true; }
    if (Edge(EKeys::M))
    {
        Simulation.assist=rl::Assist((int(Simulation.assist)+1)%3);
        RestartRide(Simulation.vehicle==0);
    }
    if (Edge(EKeys::C)||Edge(EKeys::Gamepad_FaceButton_Top)) NextCamera();
    if (Edge(EKeys::B)){View.mode=View.mode==5?0:5;View.intro=0;View.snap=true;View.lookX=View.lookY=0;StoreOptions(true);}
    if (Down(EKeys::V)||Down(EKeys::LeftMouseButton)||View.inspect || View.mode==4)
    {
        float DX=0,DY=0;
        PC->GetInputMouseDelta(DX,DY);
        View.orbit(DX*.006*Look,DY*.005*Look);
    }
    else
    {
        View.lookX=rl::chase(View.lookX,0,7,DeltaSeconds);
        View.lookY=rl::chase(View.lookY,0,7,DeltaSeconds);
    }
    if (Edge(EKeys::MouseScrollUp)) View.distance=rl::clamp(View.distance-.15,1.35,6);
    if (Edge(EKeys::MouseScrollDown)) View.distance=rl::clamp(View.distance+.15,1.35,6);
    if (!View.inspect)
    {
        if (Edge(EKeys::Q)||Edge(EKeys::Gamepad_FaceButton_Right)) Simulation.shift(-1);
        if (Edge(EKeys::E)||Edge(EKeys::Gamepad_FaceButton_Bottom)) {
            const int PreviousGear=Simulation.s.gear;
            Simulation.shift(1);
            if(BikeId==2 && Simulation.s.gear>PreviousGear && Simulation.s.input.throttle>.42 &&
               Simulation.s.rpm()>4800 && Motorcycle.Num()==11)
                UGameplayStatics::PlaySound2D(this,Motorcycle[10],Motor*.35f,bSlowTime?.58f:1.f);
        }
        rl::Input Controls;
        static const FKey Numbers[]{EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
            EKeys::Six,EKeys::K,EKeys::P,EKeys::Seven};
        Controls.stance=Simulation.s.input.stance;
        for(int32 I=0;I<9;++I) if(Edge(Numbers[I])) Controls.stance=rl::Stance(I);
        if(Edge(EKeys::Eight))Controls.stance=rl::Stance::HighKneel;
        if(Edge(EKeys::F))Controls.stance=rl::Stance::SplitRack;
        if(Edge(EKeys::G))Controls.stance=rl::Stance::SeatRack;
        constexpr int32 Stances=int32(rl::Stance::Count);
        if(Edge(EKeys::Gamepad_DPad_Left)) Controls.stance=rl::Stance((int(Controls.stance)+Stances-1)%Stances);
        if(Edge(EKeys::Gamepad_DPad_Right)) Controls.stance=rl::Stance((int(Controls.stance)+1)%Stances);
        Controls.releaseLeft=Down(EKeys::Z)||Down(EKeys::Gamepad_LeftThumbstick);
        Controls.releaseRight=Down(EKeys::X)||Down(EKeys::Gamepad_RightThumbstick);
        Controls.reach=Down(EKeys::LeftControl)||Down(EKeys::Gamepad_DPad_Down);
        Controls.throttle=Down(EKeys::W)+Axis(EKeys::Gamepad_RightTriggerAxis);
        Controls.rear=Down(EKeys::S)+Axis(EKeys::Gamepad_LeftTriggerAxis);
        Controls.front=Down(EKeys::SpaceBar)||Down(EKeys::Gamepad_LeftShoulder);
        Controls.clutch=Down(EKeys::LeftShift)||Down(EKeys::Gamepad_RightShoulder);
        Controls.steer=Down(EKeys::D)-Down(EKeys::A)+Axis(EKeys::Gamepad_LeftX);
        Controls.forward=Down(EKeys::Up)-Down(EKeys::Down)+Axis(EKeys::Gamepad_RightY);
        Controls.side=Down(EKeys::Right)-Down(EKeys::Left)+Axis(EKeys::Gamepad_RightX);
        if(TestFrame>=0)
        {
            Controls={};
            const bool Throttle=(TestFrame>=100 && TestFrame<275) || TestFrame>=380;
            Controls.throttle=Throttle?1.:0.;
            Controls.forward=Throttle?-1.:0.;
            if(TestFrame>=275 && TestFrame<345) {Controls.rear=.25; Controls.stance=rl::Stance::Knee;}
            if(TestFrame>960 && TestFrame<1101){Controls={};Controls.forward=1.;}
            if(TestFrame>1520 && TestFrame<1621)Controls={};
            if(TestFrame>=1621 && TestFrame<2191){
                Controls={};
                if(TestFrame<1746 || (TestFrame>=1921 && TestFrame<2076))Controls.throttle=1;
                else if(TestFrame<1830 || TestFrame>=2076)Controls.front=1;
            }
            if(TestFrame>=2236)Controls.stance=rl::Stance::SplitRack;
            if(TestFrame>=2320)Controls.stance=rl::Stance::SeatRack;
            if(TestFrame>=2358)Controls.stance=TestFrame<2403?rl::Stance::Seat:rl::Stance::SeatStand;
            if(TestFrame>=2521){
                Controls={};
                Controls.throttle=1.;
                if(TestFrame<=3120)Controls.forward=(TestFrame-2521)%120<115?-1.:0.;
                else Controls.forward=1.;
            }
        }
        if(PerfFrame>=0){
            Controls={};
            Controls.throttle=1;
            Controls.forward=-1;
        }
#if !UE_BUILD_SHIPPING
        if(DriveFrame>=1000){
            const int F=++DriveFrame-1000;
            if(F==1 || F==261 || F==521){
                BikeId=F/260; RestartRide(BikeId==0);View.mode=5;View.intro=0;View.snap=true;
                Simulation.s.pos.x+=32;
            }
            const auto& RunState=Simulation.s;
            auto Axle=RunState.frame().y;
            auto Side=rl::cross(rl::Z,rl::cross(Axle,rl::Z).unit());
            const double Target=BikeId==0?.77:BikeId==1?.99:1.098;
            Controls={};Controls.throttle=1;Controls.side=Controls.steer=1;
            Controls.forward=RunState.pitch-.24*rl::dot(RunState.omega,Side)<Target?-1:0;
            if(F==221||F==481||F==1091){
                UE_LOG(LogTemp,Display,TEXT("CIRCLE_QA bike=%d arc=%.1f foot=%.1f crash=%d"),BikeId,RunState.arc/rl::deg,RunState.footLoad,RunState.crashed);
                FScreenshotRequest::RequestScreenshot(false);
            }
            if(F>=1100)UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
        }else if(DriveFrame>=0){
            int F=++DriveFrame;
            if(F==1 || F==181 || F==361){
                BikeId=F/180; RestartRide(BikeId==0);View.mode=5;View.intro=0;View.snap=true;
            }
            Controls={};
            if(F%180>=25 && F%180<155){
                Controls.throttle=1;
                Controls.forward=Controls.front=1;
            }
            if(F%180==142){
                UE_LOG(LogTemp,Display,TEXT("DRIVE_QA id=%d gearCount=%d smoke=%.2f particles=%d speed=%.2f wave=%s"),BikeId,Simulation.bike().gears,Simulation.s.smoke,Puffs.Num(),Simulation.s.speed,*GetNameSafe(Loops[2]->GetSound()));
                FScreenshotRequest::RequestScreenshot(false);
            }
            if(F==10)UAudioMixerBlueprintLibrary::StartRecordingOutput(this,20.f);
            if(F==530)UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("DriveMix"),TEXT(""));
            if(F==635)UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
        }
        if(AudioCheckTime>=0.){
            // Dedicated sound test. Only record UE's own master submix.
            const double Before=AudioCheckTime;
            AudioCheckTime+=DeltaSeconds;
            const double T=AudioCheckTime;
            if(Before<1. && T>=1.)UAudioMixerBlueprintLibrary::StartRecordingOutput(this,8.f);
            Controls={};
            if((T>=2. && T<3.45) || (T>=4.5 && T<5.8))Controls.throttle=1.;
            if(T>=6.15)Controls.rear=1.;
            if(Before<8.5 && T>=8.5){
                UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("S01-InGame"),TEXT(""));
                UE_LOG(LogTemp,Display,TEXT("REARLINE_AUDIO exported"));
            }
            if(T>=10.5)UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
        }
#endif
        const unsigned OldTouches=Simulation.s.bar.touches;
        const bool bLifted=Simulation.s.airborneFront;
        const bool WasOnFront=Simulation.s.stoppie;
        const bool bFallen=Simulation.s.crashed;
        Simulation.sensitivity=InputResponse;
        Simulation.advance(FMath::Min(DeltaSeconds,.25f)*(bSlowTime?.25:1.),Controls);
        if (bLifted&&!Simulation.s.airborneFront)
        {
            const auto& Last=Simulation.s.previous;
            OnWheelieEnded(float(Last.time),float(Last.distance),float(Last.maxPitch/rl::deg));
        }
        if (!bFallen && Simulation.s.crashed) OnCrash(Simulation.s.outside);
        if(Simulation.rail && Simulation.s.bar.touches>OldTouches && Impacts.Num()==2 && Simulation.s.bar.distance>.001){
            const float Volume=.12f+.24f*float(rl::sat(Simulation.s.bar.impact/2.5));
            UGameplayStatics::PlaySound2D(this,Impacts[1],Hits*Volume,bSlowTime?1.12f:2.1f);
        }
        UpdateSound(((bLifted && Simulation.s.wheel[1].contact()) || (WasOnFront && Simulation.s.wheel[0].contact())) && !Simulation.s.crashed,!bFallen && Simulation.s.crashed);
    }
    else UpdateSound(false,false);
    Pose(DeltaSeconds);
    if(TestFrame==52 || TestFrame==91 || TestFrame==232 || TestFrame==272 || TestFrame==336 || TestFrame==374 || TestFrame==492 ||
       TestFrame==940 || TestFrame==1090 || TestFrame==1610 || TestFrame==1825 || TestFrame==1919 ||
       TestFrame==2176 || TestFrame==2307 || TestFrame==2356 || TestFrame==2474 ||
       TestFrame==3120 || TestFrame==3220)
    {
        UE_LOG(LogTemp,Display,TEXT("REARLINE_FRAME %d id=%d lift=%.2f speed=%.2f run=%.2f crash=%d scrape=%.3f back=%d front=%d"),TestFrame,Simulation.vehicle,LiftDegrees,SpeedKmh,Simulation.s.run.time,Simulation.s.crashed,Simulation.s.bar.distance,Simulation.s.backwards,Simulation.s.wheel[1].contact());
        FScreenshotRequest::RequestScreenshot(false);
        const auto& S=Simulation.s;
        UE_LOG(LogTemp,Display,TEXT("REARLINE_STUNT %d rear=%.3f stoppie=%d over=%d sparks=%u stance=%d wave=%s"),TestFrame,S.wheel[0].gap,S.stoppie,S.overBars,S.bar.emitted,int(S.input.stance),Loops.Num()?*GetNameSafe(Loops[0]->GetSound()):TEXT("missing"));
    }
}
void ARearlinePawn::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    OutResult.Location=ToEngine(CameraState.eye)*100.;
    OutResult.Rotation=FRotationMatrix::MakeFromXZ(ToEngine(CameraState.target-CameraState.eye),ToEngine(CameraState.up)).Rotator();
    OutResult.FOV=float(2*FMath::Atan(FMath::Tan(CameraState.fov*rl::deg*.5)*16./9.)/rl::deg);
    OutResult.bConstrainAspectRatio=false;
    if(Page==Panel::Garage||Page==Panel::Paint){
        const auto& B=Geometry.frame[rl::Chassis];
        if(Page==Panel::Paint){
            Shop.Focus(BikeId,DeltaTime);
            double Yaw=GarageYaw;
            auto Point=ToEngine(B.at({Shop.Aim.X*.01,0,Shop.Aim.Z*.01}))*100.;
            OutResult.Location=Point+ToEngine(B.dir({.957*std::cos(Yaw),.957*std::sin(Yaw),.29}))*Shop.Depth;
            OutResult.Rotation=(Point-OutResult.Location).Rotation();
            OutResult.Rotation.Yaw-=9.5;
            OutResult.FOV=54;
        }else{
        FVector Target=ToEngine(B.at({.68,0,.68}))*100.;
        OutResult.Location=Target+ToEngine(B.dir({GarageDistance*FMath::Cos(GarageYaw),GarageDistance*FMath::Sin(GarageYaw),.87}))*100.;
        FRotator Rotation=(Target-OutResult.Location).Rotation();
        Rotation.Yaw-=10.8;
        OutResult.Rotation=Rotation;
        OutResult.FOV=54;
        }
    }
#if !UE_BUILD_SHIPPING
    if(StudioFrame>=0)
    {
        struct FInspection { rl::Vec Eye, Aim; float Fov; };
        const FInspection Shots[]={
            {{3.70,3.54,1.52},{.55,0,.865},39.f},
            {{1.61,1.29,1.705},{.514,0,1.44},39.f},
            {{-1.10,1.25,1.48},{.243,0,1.22},38.f},
            {{1.04,1.20,.61},{.614,.155,.516},39.f},
            {{1.29,.82,1.40},{.952,.302,1.137},37.f},
            {{.78,3.98,1.08},{.565,0,.863},47.f}
        };
        const auto& Shot=Shots[FMath::Clamp(StudioFrame/72,0,5)];
        const auto& Basis=Geometry.frame[rl::Rider];
        OutResult.Location=ToEngine(Basis.at(Shot.Eye))*100.;
        OutResult.Rotation=(ToEngine(Basis.at(Shot.Aim))*100.-OutResult.Location).Rotation();
        OutResult.FOV=Shot.Fov;
    }
#endif
    OutResult.PostProcessBlendWeight=1.f;
    auto& Post=OutResult.PostProcessSettings;
    Post.bOverride_MotionBlurAmount=true;
    Post.MotionBlurAmount=View.inspect?0.f:Blur*FMath::SmoothStep(10.f,65.f,SpeedKmh);
}
#include "Cockpit.inl"

