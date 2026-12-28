#include "RearlinePawn.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace {
bool SameRig(const USkeletalMesh* Source,const USkeletalMesh* Skin)
{
    if(!Source||!Skin||Source->GetSkeleton()!=Skin->GetSkeleton())return false;
    const auto& A=Source->GetRefSkeleton();
    const auto& B=Skin->GetRefSkeleton();
    if(A.GetNum()!=B.GetNum())return false;
    for(int32 I=0;I<A.GetNum();++I){
        if(A.GetBoneName(I)!=B.GetBoneName(I)||A.GetParentIndex(I)!=B.GetParentIndex(I)||
           !A.GetRefBonePose()[I].Equals(B.GetRefBonePose()[I],.0001))return false;
    }
    return true;
}

// The unarmed graph has no crouch clip. Layer the stance over the evaluated
// pose, retaining foot contacts and the animated rotations of all descendants.
void CrouchPose(const FReferenceSkeleton& Ref,const TArray<FTransform>& Pose,
                TArray<FTransform>& Local,double Alpha)
{
    const FVector Forward(0,1,0),Right(-1,0,0);
    const FVector Drop=FVector(0,0,-31.5*Alpha)-Forward*(6.5*Alpha);
    auto Index=[&](const TCHAR* Name){return Ref.FindBoneIndex(Name);};
    auto Rotate=[&](int32 I,FQuat Change){
        const FQuat Parent=Pose[Ref.GetParentIndex(I)].GetRotation();
        Local[I].SetRotation((Parent.Inverse()*Change*Parent*Local[I].GetRotation()).GetNormalized());
    };
    const int32 Pelvis=Index(TEXT("pelvis"));
    Local[Pelvis].AddToTranslation(Pose[Ref.GetParentIndex(Pelvis)].InverseTransformVector(Drop));
    Rotate(Index(TEXT("spine_01")),FQuat(Right,.30*Alpha));
    Rotate(Index(TEXT("neck_01")),FQuat(Right,-.25*Alpha));
    for(int J=0;J<2;++J){
        auto Joint=[&](const TCHAR* Name){return Index(*(FString(Name)+(J?TEXT("_r"):TEXT("_l"))));};
        Rotate(Joint(TEXT("lowerarm")),FQuat(Right,-.78*Alpha));
        const int32 Thigh=Joint(TEXT("thigh")),Calf=Joint(TEXT("calf")),Foot=Joint(TEXT("foot"));
        const FVector A=Pose[Thigh].GetTranslation(),B=Pose[Calf].GetTranslation(),C=Pose[Foot].GetTranslation();
        const FVector Leg=C-A-Drop,Axis=Leg.GetSafeNormal();
        const double Upper=(B-A).Size(),Lower=(C-B).Size();
        const double Reach=FMath::Clamp(Leg.Size(),1.,Upper+Lower-.001);
        const double Along=(Upper*Upper-Lower*Lower+Reach*Reach)/(2.*Reach);
        const FVector Bend=FVector::VectorPlaneProject(Forward+Right*(J?.23:-.23),Axis).GetSafeNormal();
        const FVector Knee=Axis*Along+Bend*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Along*Along));
        const FQuat UpperTurn=FQuat::FindBetweenVectors(B-A,Knee);
        const FQuat LowerTurn=FQuat::FindBetweenVectors(C-B,Axis*Reach-Knee);
        Rotate(Thigh,UpperTurn);
        Rotate(Calf,UpperTurn.Inverse()*LowerTurn);
        Rotate(Foot,LowerTurn.Inverse());
    }
}
}

void ARearlinePawn::SelectWalkerBody()
{
    if(BoundRider==LoadedRider&&WalkerBody.IsValid())return;
    if(WalkerBody.IsValid())WalkerBody->SetVisibility(false);
    BoundRider=INDEX_NONE;
    const TCHAR* Names[]={TEXT("SKM_Rearline"),TEXT("SKM_CJ"),TEXT("SKM_Street")};
    if(LoadedRider<0||LoadedRider>=3)return;
    const FString Path=FString(TEXT("/Game/Rearline/Walkers/"))+Names[LoadedRider];
    auto* Skin=LoadObject<USkeletalMesh>(nullptr,*Path);
    if(!SameRig(WalkerMesh->GetSkeletalMeshAsset(),Skin)){
        UE_LOG(LogTemp,Error,TEXT("WALKER_RIG_MISMATCH %s source=%s"),*Path,*GetNameSafe(WalkerMesh->GetSkeletalMeshAsset()));
        return;
    }
    if(!WalkerBody.IsValid()){
        auto* Body=NewObject<UPoseableMeshComponent>(this);
        Body->SetupAttachment(RootComponent);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Body->SetCanEverAffectNavigation(false);
        Body->SetVisibility(false);
        AddInstanceComponent(Body);
        Body->RegisterComponent();
        Body->SetComponentTickEnabled(false);
        WalkerBody=Body;
        WalkerMesh->SetForcedLOD(1);
    }
    WalkerBody->SetSkinnedAssetAndUpdate(Skin,true);
    BoundRider=LoadedRider;
    UE_LOG(LogTemp,Display,TEXT("WALKER_RIG rider=%d asset=%s bones=%d"),BoundRider,*Skin->GetName(),Skin->GetRefSkeleton().GetNum());
}

bool ARearlinePawn::ApplyMannequinPose()
{
    auto* Body=WalkerBody.Get();
    if(!Body||BoundRider!=LoadedRider)return false;
    const auto& Pose=WalkerMesh->GetComponentSpaceTransforms();
    const auto& Source=WalkerMesh->GetBoneSpaceTransforms();
    if(Source.Num()!=Body->BoneSpaceTransforms.Num()||Pose.Num()!=Source.Num()){
        Body->SetVisibility(false);
        return false;
    }
    Body->SetWorldTransform(WalkerMesh->GetComponentTransform());
    Body->BoneSpaceTransforms=Source;
    if(Walker.crouchBlend>.001)
        CrouchPose(WalkerMesh->GetSkeletalMeshAsset()->GetRefSkeleton(),Pose,Body->BoneSpaceTransforms,Walker.crouchBlend);
    Body->RefreshBoneTransforms();
    Body->SetVisibility(true);
    return true;
}
