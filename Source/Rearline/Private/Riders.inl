#include "RiderPoint.h"
bool ARearlinePawn::LoadRider(int32 Choice){
    if(Choice==LoadedRider)return true;
    if(Choice){
        TArray<uint8> Bytes;
        const FString File=FPaths::ProjectContentDir()/(Choice==1?TEXT("Riders/CJ.rig"):TEXT("Riders/Street.rig"));
        if(!FFileHelper::LoadFileToArray(Bytes,*File)||Bytes.Num()<16||FMemory::Memcmp(Bytes.GetData(),"RUV2",4))return false;
        const uint32* Counts=reinterpret_cast<const uint32*>(Bytes.GetData())+1;
        if(!Counts[0]||Counts[0]>100000||Counts[1]>800000||!Counts[2]||Counts[2]>32||
           16+12*Counts[2]+sizeof(FBoundPoint)*Counts[0]+4*Counts[1]!=size_t(Bytes.Num()))return false;
        auto* Points=reinterpret_cast<FBoundPoint*>(Bytes.GetData()+16+12*Counts[2]);
        for(uint32 I=0;I<Counts[0];++I)
            if(Points[I].Bone[0]>=12||Points[I].Bone[1]>=12)return false;
        const auto* Indices=reinterpret_cast<const uint32*>(Points+Counts[0]);
        uint32 Start=0,First=0;
        TArray<UMaterialInterface*> Materials;
        for(uint32 I=0;I<Counts[2];++I){
            const auto* Range=Counts+3+I*3;
            if(!Range[1]||!Range[2]||Range[1]>Counts[0]-Start||Range[2]>Counts[1]-First||Range[2]%3)return false;
            if(Choice==1 && Range[0]==3)
                for(uint32 J=0;J<Range[1];++J)Points[Start+J].BindCollar();
            for(uint32 J=0;J<Range[2];++J)if(Indices[First+J]>=Range[1])return false;
            FString Path=FString::Printf(TEXT("/Game/Rearline/RiderMaps/M_R%d_%u"),Choice,Range[0]);
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,*Path);
            if(!Mat)return false;
            Materials.Add(Mat);
            Start+=Range[1];First+=Range[2];
        }
        if(Start!=Counts[0]||First!=Counts[1])return false;
        for(int32 I=0;I<Materials.Num();++I)Parts[rl::Rider]->SetMaterial(I,Materials[I]);
        SkinCount=Start;IndexCount=Counts[2];SkinData=MoveTemp(Bytes);
    }else SkinData.Reset();
    Parts[rl::Rider]->ClearAllMeshSections();
    LoadedRider=Choice;
    Simulation.avatar=Choice;
    SelectWalkerBody();
    UE_LOG(LogTemp,Display,TEXT("RIDER_SELECTED id=%d"),Choice);
    return true;
}
void ARearlinePawn::PoseRider(){
    using namespace rl;
    const auto& B=Geometry.bones;
    Basis Bones[12];
    Vec Lateral=Walker.active()?Walker.rightAxis(Simulation):Y;
    auto Limb=[&](Vec A,Vec End){
        Vec Axis=End-A;
        Vec Front=cross(Lateral,Axis.unit()).unit();
        if(Front.norm2()<.5)Front=cross(X,Axis.unit()).unit();
        return Basis{A,Front,cross(Axis.unit(),Front),Axis};
    };
    Vec Side=Lateral;
    Lateral=(B.shoulder[1]-B.shoulder[0]).unit();
    Bones[0]=Limb(B.hip,B.chest);
    const auto& Rig=WalkerPose;
    const double Alpha=Rig.Weight;
    Basis Lower=Bones[0],Middle=Bones[0];
    if(Alpha>0){
        auto Twist=[&](Rot Rotation){
            Lateral=lerp(Side,Rotation*Y,Alpha);
            return Limb(B.hip,B.chest);
        };
        Lower=Twist(Rig.Pelvis);
        Middle=Twist(Rig.Spine);
        Bones[0]=Twist(Rig.Chest);
    }
    Lateral=Side;
    Bones[1]=Basis{}.child(B.helmet,B.headRotation);
    if(LoadedRider==1){
        // The sport helmet socket sits forward of the base of the skull.
        Bones[1].p=B.chest+Bones[0].z.unit()*.078+Bones[1].z*.132+Bones[1].x*.024;
    }
    for(int J=0;J<2;J++){
        int K=2+5*J;
        auto Segment=[&](int Index,Vec Start,Vec End){
            Lateral=Alpha>0?lerp(Side,Rig.Lateral[2+6*J+Index],Alpha):Side;
            return Limb(Start,End);
        };
        Bones[K]=Segment(0,B.shoulder[J],B.elbow[J]);
        Vec Wrist=B.wrist[J]-(B.wrist[J]-B.elbow[J]).unit()*.076;
        if(Alpha>0)Wrist=lerp(Wrist,B.wrist[J]+Rig.Grip[J]*Vec{-.086,0,.012},Alpha);
        Bones[K+1]=Segment(1,B.elbow[J],Wrist);
        Bones[K+2]=Segment(3,B.thigh[J],B.knee[J]);
        Bones[K+3]=Segment(4,B.knee[J],B.ankle[J]);
        // Leg rest frames point down, with their local x pointing forward.
        for(int I:{K+2,K+3}){Bones[I].x=-Bones[I].x;Bones[I].y=-Bones[I].y;}
        Bones[K+4]=Basis{}.child(B.ankle[J],B.shoe[J]);
    }
    const auto* Range=reinterpret_cast<const uint32*>(SkinData.GetData()+16);
    const auto* Data=reinterpret_cast<const FBoundPoint*>(Range+3*IndexCount);
    const auto* Index=reinterpret_cast<const uint32*>(Data+SkinCount);
    const bool HideHead=View.mode==1&&!Walker.active()&&!Simulation.s.crashed;
    auto* Component=Parts[Rider].Get();
    TArray<FProcMeshTangent> Tangents;
    for(int32 Slot=0;Slot<IndexCount;++Slot,Range+=3){
        const int32 Count=Range[1];
        const bool Create=!Component->GetProcMeshSection(Slot);
        TArray<FVector2D> UV;
        TArray<int32> Faces;
        if(Create){UV.Reserve(Count);Faces.Append(reinterpret_cast<const int32*>(Index),Range[2]);}
        UpdatePositions.Reset(Count);UpdateNormals.Reset(Count);Tangents.Reset(Count);
        for(int32 I=0;I<Count;++I){
            const auto& V=Data[I];Vec P,N;
            for(int J=0;J<2;J++){
                double W=J?V.Blend:1.-V.Blend;
                if(W<=0)continue;
                const int Id=V.Bone[J];
                const auto& F=Bones[Id];const float* R=V.Record[J];
                const Vec Local{R[0],R[1],R[2]};
                auto Normal=[&](const Basis& Frame){return Frame.x*R[3]+Frame.y*R[4]+Frame.z.unit()*R[5];};
                Vec Point=F.at(Local),Direction=Normal(F);
                // RUV2 packs the spine, fingers and toes into their parent segments.
                // Split their weights in bind space without changing the riding rig.
                if(Alpha>0 && Id==0){
                    const Basis& A=R[2]<.5?Lower:Middle;
                    const Basis& C=R[2]<.5?Middle:F;
                    const double T=smooth(2.*R[2]-(R[2]<.5?0.:1.));
                    Point=lerp(A.at(Local),C.at(Local),T);
                    Direction=lerp(Normal(A),Normal(C),T);
                }else if(Alpha>0 && (Id==3||Id==8||Id==6||Id==11)){
                    const bool Hand=Id==3||Id==8;
                    const Rot Turn=Hand?Rig.HandDelta[Id>=8]:Rig.ToeDelta[Id>=8];
                    const Vec Pivot=Hand?F.p+F.z:F.at({.12,0,-.055});
                    const double T=Hand?smooth((R[2]-.87)/.23):smooth((R[0]-.10)/.06);
                    Point=lerp(Point,Pivot+Turn*(Point-Pivot),T);
                    Direction=lerp(Direction,Turn*Direction,T);
                }
                if((Id==3||Id==8)&&R[2]>.9&&Alpha<1){
                    // Wrap distal hand vertices around the bar in grip space.
                    // RUV2 has no separate phalanges. Preserve the wrist seam.
                    int SideIndex=Id==8;
                    double hold=(1.-Simulation.s.posture.released[SideIndex])*(1.-Alpha)*
                                (1.-smooth(Simulation.s.fall.age/.24));
                    Vec center=B.wrist[SideIndex];
                    Rot grip=B.gripRotation[SideIndex];
                    Vec p=grip.inverse()*(Point-center);
                    double fraction=smooth((R[2]-.9)/.45)*hold;
                    constexpr double Radius=.018;
                    double angle=clamp((R[2]-1.)*F.z.len()/Radius,0.,pi);
                    Vec radial={std::sin(angle),0,std::cos(angle)};
                    double lever=SideIndex?Simulation.s.input.front:(Simulation.bike().cvt?Simulation.s.input.rear:double(Simulation.s.input.clutch));
                    double leverFinger=std::max(0.,1.-std::abs(p.y)/Radius)*lever;
                    Vec curved=radial*(Radius+std::abs(R[0])*.5)+Y*p.y;
                    curved.x+=leverFinger*Radius;
                    Point=lerp(Point,center+grip*curved,fraction);
                    Direction=lerp(Direction,grip*radial,fraction);
                }
                P+=Point*W;
                N+=Direction*W;
            }
            if(HideHead&&V.Bone[0]==1)P=B.chest;
            N=N.unit();
            const auto& F=Bones[V.Bone[0]];
            Vec T=F.x*V.Tangent[0]+F.y*V.Tangent[1]+F.z.unit()*V.Tangent[2];
            Tangents.Emplace(ToEngine((T-N*dot(N,T)).unit()),V.Tangent[3]<0);
            UpdatePositions.Add(ToEngine(P)*100.);UpdateNormals.Add(ToEngine(N));
            if(Create)UV.Emplace(V.UV[0],V.UV[1]);
        }
        if(Create)Component->CreateMeshSection(Slot,UpdatePositions,Faces,UpdateNormals,UV,{},Tangents,false);
        else Component->UpdateMeshSection(Slot,UpdatePositions,UpdateNormals,{},{},Tangents);
        Data+=Count;Index+=Range[2];
    }
}
