#include "RearlinePawn.h"
#include "RearlinePresentation.h"
#include "RideContacts.h"
#include "ProceduralMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace {
rl::Rot BlendRotation(rl::Rot A,rl::Rot B,double Alpha)
{
    if(A.w*B.w+rl::dot(A.v,B.v)<0)B={-B.w,-B.v};
    return rl::Rot{rl::mix(A.w,B.w,Alpha),rl::lerp(A.v,B.v,Alpha)}.unit();
}
}

// Walk.pose and the animation blueprint supply directions. The visual bones
// must retain the lengths of the selected skin, including between keyframes.
void ARearlinePawn::RestoreStature()
{
    using namespace rl;
    auto& B=Geometry.bones;
    const auto& Profile=anatomy(LoadedRider);
    const Vec Axis=(B.chest-B.hip).unit();
    const Vec Lift=B.hip+Axis*Profile.back-B.chest;
    B.chest+=Lift;B.helmet+=Lift;
    const Vec Center=(B.shoulder[0]+B.shoulder[1])*.5+Lift;
    const Vec Across=(B.shoulder[1]-B.shoulder[0]).unit();
    for(int J=0;J<2;++J){
        const Vec Arm=(B.elbow[J]-B.shoulder[J]).unit();
        const Vec Sleeve=(B.wrist[J]-B.elbow[J]).unit();
        B.shoulder[J]=Center+Across*((J?1.:-1.)*Profile.shoulder);
        B.elbow[J]=B.shoulder[J]+Arm*Profile.upper;
        B.wrist[J]=B.elbow[J]+Sleeve*(Profile.fore+Profile.palm);
    }
}
void ARearlinePawn::ApplyWalkerAnimation()
{
    using namespace rl;
    if(!bWalkerPosePending)return;
    bWalkerPosePending=false;
    if(!Dressed() && Walker.blend==1. && ApplyMannequinPose()){
        WalkerPose.Weight=1.;
        return;
    }
    // The saddle solver still controls the transition and the legacy fallback.
    Parts[Rider]->SetVisibility(true);
    auto Render=[this](){
        if(LoadedRider){PoseRider();if(Dressed())UpdateGear();}
        else if(Geometry.authoredRider)UpdateGear();
    };
    // Read one finalized component-space pose. Removing the reference orientation
    // also removes Manny's mirrored bone axes and the mesh's -90 degree yaw.
    enum { Hip,MidSpine,Thorax,Neck,Head,Left,Right=Left+7,Count=Right+7 };
    static const FName Names[Count]={
        TEXT("pelvis"),TEXT("spine_03"),TEXT("spine_05"),TEXT("neck_01"),TEXT("head"),
        TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("ball_l"),
        TEXT("upperarm_r"),TEXT("lowerarm_r"),TEXT("hand_r"),TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r"),TEXT("ball_r")
    };
    const auto& Transforms=WalkerMesh->GetComponentSpaceTransforms();
    const auto& Ref=WalkerMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    const auto& Bind=Ref.GetRefBonePose();
    const Rot Inv=Simulation.s.rotation.inverse();
    const Rot Facing=Inv*Rot::axis(Z,Walker.facingYaw);
    auto Quat=[](FQuat Q){return Rot{Q.W,{Q.X,Q.Y,Q.Z}};};
    const Rot MeshAxes=Inv*Quat(WalkerMesh->GetComponentQuat());
    auto Offset=[&](FVector V){return MeshAxes*Vec{V.X*.01,V.Y*.01,V.Z*.01};};
    Vec P[Count],Rest[Count];
    Rot Delta[Count];
    for(int I=0;I<Count;++I){
        const int Index=WalkerMesh->GetBoneIndex(Names[I]);
        if(!Transforms.IsValidIndex(Index)||!Bind.IsValidIndex(Index)||Transforms[Index].ContainsNaN()){
            Render();return;
        }
        FTransform Reference=Bind[Index];
        for(int Parent=Ref.GetParentIndex(Index);Parent!=INDEX_NONE;Parent=Ref.GetParentIndex(Parent))
            Reference*=Bind[Parent];
        Rest[I]=Offset(Reference.GetTranslation());
        P[I]=Offset(Transforms[Index].GetTranslation());
        Delta[I]=(MeshAxes*Quat(Transforms[Index].GetRotation()*Reference.GetRotation().Inverse())*MeshAxes.inverse()).unit();
    }
    const double Weight=smooth((Walker.blend-.88)/.12);
    auto& Rig=WalkerPose;
    Rig.Weight=Weight;
    const Vec Up=Facing*Z,Across=Facing*Y,Front=Facing*X;
    auto& B=Geometry.bones;
    auto Target=B;
    // Keep the source pelvis sway, vertical bounce and root offsets. The movement
    // solver supplies the world trajectory (including the ballistic jump) once.
    const auto& Profile=anatomy(LoadedRider);
    const double Scale=(Profile.thigh+Profile.shin+Profile.sole)/std::max(.5,dot(Rest[Hip],Up));
    Vec Origin=Walker.pos;
    Origin.z=Walker.groundZ+Walker.height+WalkerMeshZOffset*.01;
    const Vec Base=Inv*(Origin-Simulation.s.frame().p);
    const double Crouch=Walker.crouchBlend;
    const Rot Lean=Rot::axis(Across,.32*Crouch);
    Target.hip=Base+P[Hip]*Scale-Up*(.315*Crouch)-Front*(.065*Crouch);
    const Vec SpineAxis=(P[Neck]-P[Hip]).unit();
    Target.chest=Target.hip+Lean*SpineAxis*Profile.back;
    Target.headRotation=Delta[Head]*Facing;
    Target.helmet=Target.chest+Lean*(P[Head]-P[Neck])*Scale+Target.headRotation*Vec{.035,0,.104};
    Rig.Pelvis=Delta[Hip]*Facing;
    Rig.Spine=Lean*Delta[MidSpine]*Facing;
    Rig.Chest=Lean*Delta[Thorax]*Facing;
    Rig.Lateral[0]=Rig.Chest*Y;
    double GroundOffset=-10.;
    for(int J=0;J<2;++J){
        const int I=J?Right:Left,K=2+6*J;
        const double Sign=J?1.:-1.;
        auto Axis=[&](int N){return (P[I+N+1]-P[I+N]).unit();};
        const Vec ShoulderCenter=(P[Left]+P[Right])*.5;
        Target.shoulder[J]=Target.chest+Lean*((P[I]-ShoulderCenter).unit()*Profile.shoulder+
            (ShoulderCenter-P[Neck])*Scale);
        // Bring the hands forward for balance and clear the knees in a squat.
        const Rot Arm=Rot::axis(Across,-.15*Crouch);
        const Rot Forearm=Rot::axis(Across,-.87*Crouch);
        Target.elbow[J]=Target.shoulder[J]+Arm*Axis(0)*Profile.upper;
        const Vec RestArm=(Rest[I+2]-Rest[I+1]).unit();
        const Vec LocalArm=Facing.inverse()*RestArm;
        const Rot GripBasis=Rot::axis(Z,std::atan2(LocalArm.y,LocalArm.x))*
            Rot::axis(Y,-std::asin(rl::clamp(LocalArm.z,-1.,1.)));
        Rig.Grip[J]=Forearm*Delta[I+2]*Facing*GripBasis;
        Target.wrist[J]=Target.elbow[J]+Forearm*Axis(1)*Profile.fore+Rig.Grip[J]*Vec{Profile.palm,0,-.012};
        Rig.HandDelta[J]=BlendRotation({},Forearm*Delta[I+2]*Delta[I+1].inverse()*Forearm.inverse(),Weight);
        Rig.ToeDelta[J]=BlendRotation({},Delta[I+6]*Delta[I+5].inverse(),Weight);
        Target.thigh[J]=Target.hip+Rig.Pelvis*Y*(Sign*Profile.pelvis);
        Target.knee[J]=Target.thigh[J]+Axis(3)*Profile.thigh;
        Target.ankle[J]=Target.knee[J]+Axis(4)*Profile.shin;
        Target.shoe[J]=Delta[I+5]*Facing;
        // The unarmed graph has no crouch sequence. Bend the animated stride
        // around the original ankle contacts while retaining upper-body motion.
        if(Crouch>0.){
            Target.ankle[J]+=Up*(.315*Crouch)+Front*(.065*Crouch);
            const Vec Pole=Front+Across*(Sign*.22);
            Target.knee[J]=lerp(Target.knee[J],hinge(Target.thigh[J],Target.ankle[J],Profile.thigh,Profile.shin,Pole,0.,155*deg),Crouch);
        }
        for(int N:{0,1,3,4}){
            const Vec RestAxis=(Rest[I+N+1]-Rest[I+N]).unit();
            const Vec Side=(Across-RestAxis*dot(Across,RestAxis)).unit();
            Rig.Lateral[K+N]=Delta[I+N]*Side;
            if(N==0)Rig.Lateral[K+N]=Arm*Rig.Lateral[K+N];
            if(N==1)Rig.Lateral[K+N]=Forearm*Rig.Lateral[K+N];
        }
        const Vec WorldFoot=Simulation.s.frame().at(Target.ankle[J]);
        for(double XPos:{-.07,.165}){
            const Vec Sole=Target.shoe[J]*Vec{XPos,0,-Profile.sole};
            const double Floor=Walker.floorAt(WorldFoot+Simulation.s.rotation*Sole);
            GroundOffset=std::max(GroundOffset,Floor-WorldFoot.z-dot(Sole,Up));
        }
    }
    const Vec Lift=Up*(Walker.airborne()?0.:std::max(0.,GroundOffset));
    auto Point=[&](Vec A,Vec D){return lerp(A,D+Lift,Weight);};
    B.hip=Point(B.hip,Target.hip);
    B.chest=Point(B.chest,Target.chest);
    B.helmet=Point(B.helmet,Target.helmet);
    B.headRotation=BlendRotation(B.headRotation,Target.headRotation,Weight);
    for(int J=0;J<2;++J){
        B.shoulder[J]=Point(B.shoulder[J],Target.shoulder[J]);
        B.elbow[J]=Point(B.elbow[J],Target.elbow[J]);
        B.wrist[J]=Point(B.wrist[J],Target.wrist[J]);
        B.thigh[J]=Point(B.thigh[J],Target.thigh[J]);
        B.knee[J]=Point(B.knee[J],Target.knee[J]);
        B.ankle[J]=Point(B.ankle[J],Target.ankle[J]);
        B.shoe[J]=BlendRotation(B.shoe[J],Target.shoe[J],Weight);
    }
    const Vec Extend=B.hip+(B.chest-B.hip).unit()*Profile.back-B.chest;
    B.chest+=Extend;B.helmet+=Extend;
    for(int J:{0,1}){B.shoulder[J]+=Extend;B.elbow[J]+=Extend;B.wrist[J]+=Extend;}
    Render();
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
        Gear[I]->SetVisibility(!LoadedRider && !View.inspect && (I!=1 || View.mode!=1 || Walker.active() || Simulation.s.crashed));
    FitGear();
    if(View.inspect)return;
    const auto& B=Geometry.bones;
    auto Segment=[&](int32 Index,rl::Vec Start,rl::Vec End,double Length){
        FVector Dir=ToEngine(End-Start);
        auto Side=Walker.active()?Walker.rightAxis(Simulation):Index==0?(B.shoulder[1]-B.shoulder[0]).unit():rl::Y;
        if(WalkerPose.Weight>0)Side=rl::lerp(Side,WalkerPose.Lateral[Index],WalkerPose.Weight);
        FQuat Rotation=FRotationMatrix::MakeFromZY(Dir.GetSafeNormal(),ToEngine(Side)).ToQuat();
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
        const auto Grip=B.gripRotation[J];
        if(Align.w*Grip.w+rl::dot(Align.v,Grip.v)<0)Align={-Align.w,-Align.v};
        const double Free=FMath::Max(Walker.blend,Simulation.s.posture.released[J]);
        const double T=.32+.68*Free;
        auto Hand=rl::Rot{rl::mix(Grip.w,Align.w,T),rl::lerp(Grip.v,Align.v,T)}.unit();
        if(WalkerPose.Weight>0)Hand=BlendRotation(Hand,WalkerPose.Grip[J],WalkerPose.Weight);
        const auto WristBase=B.wrist[J]+Hand*rl::Vec{-rl::anatomy(LoadedRider).palm,0,.012};
        Segment(K+1,B.elbow[J],WristBase,.274);
        Attach(K+2,B.wrist[J],Hand);
        Segment(K+3,B.thigh[J],B.knee[J],.41);
        Segment(K+4,B.knee[J],B.ankle[J],.408);
        Attach(K+5,B.ankle[J],B.shoe[J]);
    }
    Drape(GetWorld()->GetDeltaSeconds());
}
