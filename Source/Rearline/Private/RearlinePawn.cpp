#include "RearlinePawn.h"
#include "WalkerAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "RearlineAudioComponent.h"
#include "RearlineVfxComponent.h"
#include "RearlineWorkshopComponent.h"
#include "RearlineQaComponent.h"
#include "RearlinePresentation.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Camera/CameraTypes.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameUserSettings.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "Sound/SoundWave.h"

namespace {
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
#include "Misc/FileHelper.h"
#include "Riders.inl"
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
    Audio = CreateDefaultSubobject<URearlineAudioComponent>(TEXT("RearlineAudio"));
    Vfx = CreateDefaultSubobject<URearlineVfxComponent>(TEXT("RearlineVfx"));
    Workshop = CreateDefaultSubobject<URearlineWorkshopComponent>(TEXT("RearlineWorkshop"));
#if !UE_BUILD_SHIPPING
    Qa = CreateDefaultSubobject<URearlineQaComponent>(TEXT("RearlineQa"));
#endif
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
    // The animation blueprint drives the rider's joints. Its preview mesh is never a skin.
    WalkerMesh->SetHiddenInGame(true);
    WalkerMesh->SetVisibility(false);
    WalkerMesh->RegisterOnBoneTransformsFinalizedDelegate(
        FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this,&ARearlinePawn::ApplyWalkerAnimation));
    // Both track instances and contact effects use absolute simulation coordinates.
    SetActorTransform(FTransform::Identity);
    Simulation.assist = rl::Assist::Sport;
    // The original lot is procedural. Opt in on maps with visibility collision.
    if (FParse::Param(FCommandLine::Get(),TEXT("RideSurface")))
    {
        Simulation.surfaceContext=this;
        Simulation.surface=[](void* Context,double X,double Y,double HintZ) -> rl::Surface {
            auto* Self=static_cast<ARearlinePawn*>(Context);
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RearlineSurface),false,Self);
            const FVector Start(X*100,Y*100,HintZ*100+50);
            FHitResult Hit;
            if (Self->GetWorld()->LineTraceSingleByChannel(Hit,Start,Start-FVector(0,0,550),ECC_Visibility,Params)
                && !Hit.bStartPenetrating && Hit.ImpactNormal.Z>0)
            {
                const auto& N=Hit.ImpactNormal;
                return {Hit.ImpactPoint.Z*.01,{N.X,N.Y,N.Z}};
            }
            return {rl::road(X,Y),rl::Z};
        };
    }
    if (!Surface)
    {
        Surface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/M_Ride.M_Ride"));
    }
    Geometry.buildLot();
    Vfx->SetupTrack();
    Upload(rl::Lot);
    LoadScooter();
    LoadYamaha();
    Workshop->State().Config(false);
    StoreOptions(false);
    SetupGear();
    if(!LoadRider(RiderChoice))RiderChoice=0;
    SelectWalkerBody();
    Audio->SetupSound();
#if !UE_BUILD_SHIPPING
    Qa->Configure();
#endif
    if (const auto* Settings=UGameUserSettings::GetGameUserSettings())
    {
        GraphicsLevel=Settings->GetOverallScalabilityLevel();
    }
    RestartRide(bStartOnScooter);
    UE_LOG(LogTemp,Display,TEXT("REARLINE_START mode=%d jog=%d"),int(Simulation.assist),Audio->JogCount());
    UE_LOG(LogTemp,Display,TEXT("REARLINE_NATIVE pawn=%s scooter=%d rider=%d sound=%d"),*GetClass()->GetName(),bDetailedScooter,Geometry.authoredRider,Audio->LoopCount());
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
    Simulation.rail=Geometry.rail=Workshop->State().Current[BikeId].Rail;
    Simulation.reset(BikeId);
    Vfx->ResetSmoke();
    Audio->SelectExhaust(bScooter);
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
    Workshop->Studio(Page==Panel::Paint||Page==Panel::Closet);
    Workshop->BuildFinish();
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
        Parts[Index]->SetWorldLocationAndRotation(ToEngine(F.p)*100.0+(Page==Panel::Paint&&Index>=rl::Chassis&&Index<=rl::Moving?FVector(0,0,5000):FVector::ZeroVector),
            FRotationMatrix::MakeFromXZ(ToEngine(F.x),ToEngine(F.z)).ToQuat());
    }
    if(Page==Panel::Closet){Dress();return;}
    if(View.inspect)FitGear();
    const bool Walking=!Dressed() && Walker.blend==1. && !View.inspect && BoundRider==LoadedRider && WalkerBody.IsValid();
    Parts[rl::Rider]->SetVisibility(!View.inspect && !Walking);
    if(WalkerBody.IsValid() && !Walking)WalkerBody->SetVisibility(false);
    Parts[rl::Helmet]->SetVisibility(!View.inspect && (View.mode!=1 || Simulation.s.crashed));
    View.fov=FieldOfView;
    View.horizon=HorizonStability;
    CameraState=View.update(Simulation,Geometry,DeltaSeconds);
    if(Walker.active()){
        Walker.pose(Simulation,Geometry,CameraState);
        if(Walker.blend>=1.)RestoreStature();
        if(Walker.blend>.9){
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RearlineOrbit),false,this);
            if(GetWorld()->SweepSingleByChannel(Hit,ToEngine(CameraState.target)*100.,ToEngine(CameraState.eye)*100.,
                FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(12.f),Params))
                CameraState.eye=rl::lerp(CameraState.target,CameraState.eye,FMath::Max(.05f,Hit.Time-.015f));
        }
    }
    bWalkerPosePending=false;
    WalkerPose.Weight=0;
    WalkerMesh->VisibilityBasedAnimTickOption = Walker.active()
        ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
        : EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    if (Walker.active() && WalkerMesh->GetSkeletalMeshAsset())
    {
        WalkerMesh->SetWorldLocationAndRotation(
            FVector(Walker.pos.x * 100., Walker.pos.y * 100., (Walker.pos.z + Walker.height) * 100. + WalkerMeshZOffset),
            FRotator(0., FMath::RadiansToDegrees(Walker.facingYaw) + WalkerMeshYawOffset, 0.));
        if (auto* Anim = Cast<URearlineWalkerAnimInstance>(WalkerMesh->GetAnimInstance()))
        {
            Anim->SyncFromWalk(Walker, DeltaSeconds);
            // The component ticks after this actor. Skin once, after parallel evaluation.
            bWalkerPosePending=Walker.blend>.88 && WalkerMesh->IsComponentTickEnabled() && !View.inspect;
        }
    }
    if(Walking && bWalkerPosePending){
        for(auto& Piece:Gear)Piece->SetVisibility(false);
    }else if(LoadedRider){
        for(auto& Piece:Gear)Piece->SetVisibility(false);
        if(!View.inspect && !bWalkerPosePending){PoseRider();UpdateGear();}
    }else if(Geometry.authoredRider && !bWalkerPosePending)UpdateGear();
    Workshop->FlexTail();
    Vfx->UpdateScrape();
    Vfx->UpdateSmoke();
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
    const TOptional<bool> MenuOverride = Qa->BeforeMenu(PC, DeltaSeconds);
    if (MenuOverride.IsSet() ? MenuOverride.GetValue() : MenuInput(PC, DeltaSeconds)) return;
    if (Qa->BeforeInput(PC)) return;
#else
    if (MenuInput(PC, DeltaSeconds)) return;
#endif
    TickPlayer(PC, DeltaSeconds);
}

void ARearlinePawn::ToggleWalk()
{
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

void ARearlinePawn::TickPlayer(APlayerController* PC, float DeltaSeconds)
{
    auto Down=[PC,this](FKey Key){ return PC->IsInputKeyDown(Binding(Key)); };
    auto Edge=[PC,this](FKey Key){ return PC->WasInputKeyJustPressed(Binding(Key)); };
    auto Axis=[PC,this](FKey Key){
        double Value=PC->GetInputAnalogKeyState(Key);
        return std::copysign(std::pow(rl::sat((FMath::Abs(Value)-DeadZone)/(1.-DeadZone)),Curve),Value);
    };
    if (Edge(EKeys::Tab)||Edge(EKeys::Gamepad_Special_Left)) { BikeId=(BikeId+1)%3; RestartRide(BikeId==0); }
    if (Edge(EKeys::R)||Edge(EKeys::Gamepad_FaceButton_Left)) RestartRide(Simulation.vehicle==0);
    // Latch the action until release, even if mounting finishes while R3 is held.
    if (!Down(EKeys::Gamepad_RightThumbstick)) bR3Walk=false;
    const bool bPressedR3=Edge(EKeys::Gamepad_RightThumbstick);
    if (bPressedR3) bR3Walk=!View.inspect && (Walker.active() || Walker.canDismount(Simulation));
    if (!View.inspect && (Edge(EKeys::L) || (bPressedR3 && bR3Walk))) ToggleWalk();
    if(Walker.active()){
        float DX=0,DY=0;PC->GetInputMouseDelta(DX,DY);
        Walker.pitch=rl::clamp(Walker.pitch-DY*.004*Look-Axis(EKeys::Gamepad_RightY)*DeltaSeconds*2,-.33,1.05);
        Walker.step(Simulation,FMath::Min(DeltaSeconds,.12f),Down(EKeys::W)-Down(EKeys::S)+Axis(EKeys::Gamepad_LeftY),
            Down(EKeys::D)-Down(EKeys::A)+Axis(EKeys::Gamepad_LeftX),DX*.005*Look+Axis(EKeys::Gamepad_RightX)*DeltaSeconds*3,
            !Down(EKeys::LeftAlt),Edge(EKeys::SpaceBar)||Edge(EKeys::Gamepad_FaceButton_Bottom),
            Down(EKeys::LeftShift)||Down(EKeys::Gamepad_LeftThumbstick)||Down(EKeys::Gamepad_RightShoulder),
            Edge(EKeys::C)||Edge(EKeys::LeftControl)||Edge(EKeys::Gamepad_FaceButton_Right));
        Pose(DeltaSeconds);Audio->UpdateSound(false,false);return;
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
            Audio->OnUpshift(PreviousGear);
        }
        rl::Input Controls;
        static const FKey Numbers[]{EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
            EKeys::Six,EKeys::K,EKeys::P,EKeys::Seven};
        Controls.stance=Simulation.s.input.stance;
        for(int32 I=0;I<9;++I) if(Edge(Numbers[I])) Controls.stance=rl::Stance(I);
        if(Edge(EKeys::Eight))Controls.stance=rl::Stance::CrossKnee;
        if(Edge(EKeys::F))Controls.stance=rl::Stance::SplitRack;
        if(Edge(EKeys::G))Controls.stance=rl::Stance::SeatRack;
        constexpr int32 Stances=int32(rl::Stance::Count);
        if(Edge(EKeys::Gamepad_DPad_Left)) Controls.stance=rl::Stance((int(Controls.stance)+Stances-1)%Stances);
        if(Edge(EKeys::Gamepad_DPad_Right)) Controls.stance=rl::Stance((int(Controls.stance)+1)%Stances);
        Controls.releaseLeft=Down(EKeys::Z)||Down(EKeys::Gamepad_LeftThumbstick);
        Controls.releaseRight=Down(EKeys::X)||(!bR3Walk && Down(EKeys::Gamepad_RightThumbstick));
        Controls.reach=Down(EKeys::LeftControl)||Down(EKeys::Gamepad_DPad_Down);
        Controls.throttle=Down(EKeys::W)+Axis(EKeys::Gamepad_RightTriggerAxis);
        Controls.rear=Down(EKeys::S)+Axis(EKeys::Gamepad_LeftTriggerAxis);
        Controls.front=Down(EKeys::SpaceBar)||Down(EKeys::Gamepad_LeftShoulder);
        Controls.clutch=Down(EKeys::LeftShift)||Down(EKeys::Gamepad_RightShoulder);
        Controls.steer=Down(EKeys::D)-Down(EKeys::A)+Axis(EKeys::Gamepad_LeftX);
        Controls.forward=Down(EKeys::Up)-Down(EKeys::Down)+Axis(EKeys::Gamepad_RightY);
        Controls.side=Down(EKeys::Right)-Down(EKeys::Left)+Axis(EKeys::Gamepad_RightX);
#if !UE_BUILD_SHIPPING
        Qa->OverrideControls(PC, DeltaSeconds, Controls);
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
        Audio->OnRailContact(OldTouches);
        Audio->UpdateSound(((bLifted && Simulation.s.wheel[1].contact()) || (WasOnFront && Simulation.s.wheel[0].contact())) && !Simulation.s.crashed,!bFallen && Simulation.s.crashed);
    }
    else Audio->UpdateSound(false,false);
    Pose(DeltaSeconds);
#if !UE_BUILD_SHIPPING
    Qa->AfterPose();
#endif
}
void ARearlinePawn::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    auto& Shop=Workshop->State();
    OutResult.Location=ToEngine(CameraState.eye)*100.;
    OutResult.Rotation=FRotationMatrix::MakeFromXZ(ToEngine(CameraState.target-CameraState.eye),ToEngine(CameraState.up)).Rotator();
    OutResult.FOV=float(2*FMath::Atan(FMath::Tan(CameraState.fov*rl::deg*.5)*16./9.)/rl::deg);
    OutResult.bConstrainAspectRatio=false;
    if(Page==Panel::Garage||Page==Panel::Paint){
        const auto& B=Geometry.frame[rl::Chassis];
        if(Page==Panel::Paint){
            Shop.Focus(BikeId,DeltaTime);
            double Yaw=GarageYaw;
            auto Point=ToEngine(B.at({Shop.Aim.X*.01,0,Shop.Aim.Z*.01}))*100.+FVector(0,0,5000);
            OutResult.Location=Point+ToEngine(B.dir({std::cos(Shop.Elevation)*std::cos(Yaw),std::cos(Shop.Elevation)*std::sin(Yaw),std::sin(Shop.Elevation)}))*Shop.Depth;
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
    Qa->ApplyCamera(OutResult);
#endif
    if(Page==Panel::Closet){
        const auto& Base=Geometry.frame[rl::Chassis];
        FVector Target=ToEngine(Base.at({.63,0,.91}))*100.+FVector(0,0,5000);
        const double Focus[]={148,131,131,56,17,161,128};
        Target.Z+=(Focus[Row]-91)*FMath::Clamp((1.-FitZoom)*1.6,0.,1.);
        OutResult.Location=Target+FVector(FMath::Cos(GarageYaw),FMath::Sin(GarageYaw),.035)*408.*FitZoom;
        OutResult.Rotation=(Target-OutResult.Location).Rotation();
        OutResult.Rotation.Yaw-=8;
        OutResult.FOV=49;
    }
    OutResult.PostProcessBlendWeight=1.f;
    auto& Post=OutResult.PostProcessSettings;
    if(Page==Panel::Closet||Page==Panel::Paint){
        Post.bOverride_DepthOfFieldFocalDistance=true;
        Post.DepthOfFieldFocalDistance=Page==Panel::Closet?408.f*FitZoom:float(Shop.Depth);
        Post.bOverride_DepthOfFieldFstop=true;
        Post.DepthOfFieldFstop=Page==Panel::Closet?1.8f:3.2f;
        Post.bOverride_VignetteIntensity=true;Post.VignetteIntensity=.48f;
        Post.bOverride_BloomIntensity=true;Post.BloomIntensity=.24f;
    }
    Post.bOverride_MotionBlurAmount=true;
    Post.MotionBlurAmount=View.inspect?0.f:Blur*FMath::SmoothStep(10.f,65.f,SpeedKmh);
}
