#include "RearlineVfxComponent.h"
#include "RearlinePawn.h"
#include "RearlinePresentation.h"
#include "Engine/World.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"

void URearlineVfxComponent::SetupTrack()
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    const bool bFineBackdrop=GetWorld()->GetFeatureLevel()>=ERHIFeatureLevel::SM6 &&
        !FParse::Param(FCommandLine::Get(),TEXT("ClassicBackdrop"));
    auto Batch=[this](const TCHAR* Path) -> UInstancedStaticMeshComponent*
    {
        auto* Asset=LoadObject<UStaticMesh>(nullptr,Path);
        if(!Asset) return nullptr;
        auto* Mesh=NewObject<UInstancedStaticMeshComponent>(GetOwner());
        Mesh->SetupAttachment(GetOwner()->GetRootComponent());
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
    Flecks=NewObject<UProceduralMeshComponent>(GetOwner());
    Flecks->SetupAttachment(GetOwner()->GetRootComponent());
    Flecks->SetCastShadow(false);
    Flecks->SetCanEverAffectNavigation(false);
    Flecks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flecks->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Sport/M_Scrape.M_Scrape")));
    Flecks->RegisterComponent();
    if(auto* SmokeMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Burn.M_Burn"))){
        Plume=NewObject<UProceduralMeshComponent>(GetOwner());
        Plume->SetupAttachment(GetOwner()->GetRootComponent());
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
        constexpr int32 HalfX=420, HalfY=95, Step=5;
        static_assert(HalfX%Step==0 && HalfY%Step==0);
        constexpr int32 Columns=HalfX*2/Step+1, Rows=HalfY*2/Step+1;
        Ground.ProcVertexBuffer.Reserve(Columns*Rows);
        Ground.ProcIndexBuffer.Reserve((Columns-1)*(Rows-1)*6);
        for(int32 Y=-HalfY;Y<=HalfY;Y+=Step)for(int32 X=-HalfX;X<=HalfX;X+=Step){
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
        Bike.Parts[rl::Lot]->SetProcMeshSection(1,Ground);
        Bike.Parts[rl::Lot]->SetMaterial(1,Concrete);
        for(auto& P:Bike.Geometry.parts[rl::Lot].vertices) if(P.material==rl::Road) P.z-=.12f;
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
void URearlineVfxComponent::UpdateSmoke(){
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(!Plume.IsValid())return;
    const auto& S=Bike.Simulation.s;
    const double Now=S.elapsed;
    if(Bike.View.inspect||Bike.Walker.active())Puffs.Reset();
    Puffs.RemoveAll([Now](const FPuff& P){return Now-P.Born>3.65;});
    if(!Bike.View.inspect && S.smoke>.03 && S.burnout && S.wheel[0].contact()){
        auto Origin=S.frame().at(rl::hub(Bike.Simulation.bike(),0,S.wheel[0].compression));
        Origin.z=rl::road(Origin.x,Origin.y)+.07;
        NextCloud=FMath::Max(Now-.1,NextCloud);
        double Spin=rl::sat(std::abs(S.wheel[0].spin)*Bike.Simulation.bike().rearR/25.);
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
        auto D=(Bike.CameraState.eye-Pos).unit();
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
void URearlineVfxComponent::UpdateScrape()
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    const auto& S=Bike.Simulation.s;
    if(!Flecks)return;
    if(Bike.View.inspect || !S.bar.emitted || S.elapsed-S.bar.last>.31){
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
        const auto Offset=rl::cross(B-A,Bike.CameraState.eye-B).unit()*.0029;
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
