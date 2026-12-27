#include "RearlinePawn.h"
#include "RearlinePresentation.h"
#include "ProceduralMeshComponent.h"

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
        FQuat Rotation=FRotationMatrix::MakeFromZY(Dir.GetSafeNormal(),ToEngine(Walker.active()?Walker.rightAxis(Simulation):Index==0?(B.shoulder[1]-B.shoulder[0]).unit():rl::Y)).ToQuat();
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
        auto Align=rl::Rot::axis(rl::Z,std::atan2(Axis.y,Axis.x))*rl::Rot::axis(rl::Y,-std::asin(rl::clamp(Axis.z,-1.,1.)));
        if(Simulation.s.palm.reach>0 && Axis.x>-.9999)Align=rl::Rot{1.+Axis.x,rl::cross(rl::X,Axis)}.unit();
        if(Align.w*B.wristRotation.w+rl::dot(Align.v,B.wristRotation.v)<0)Align={-Align.w,-Align.v};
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
