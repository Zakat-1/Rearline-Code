// Two influences per vertex, expressed in the rest frames built by PackRiders.py.
namespace {
struct FBoundPoint {
    float Record[2][6],Blend;
    uint32 Bone[2];
    float UV[2],Tangent[4];
};
static_assert(sizeof(FBoundPoint)==84);
}
bool ARearlinePawn::LoadRider(int32 Choice){
    if(Choice==LoadedRider)return true;
    if(Choice){
        TArray<uint8> Bytes;
        const FString File=FPaths::ProjectContentDir()/(Choice==1?TEXT("Riders/CJ.rig"):TEXT("Riders/Street.rig"));
        if(!FFileHelper::LoadFileToArray(Bytes,*File)||Bytes.Num()<16||FMemory::Memcmp(Bytes.GetData(),"RUV2",4))return false;
        const uint32* Counts=reinterpret_cast<const uint32*>(Bytes.GetData())+1;
        if(!Counts[0]||Counts[0]>100000||Counts[1]>800000||!Counts[2]||Counts[2]>32||
           16+12*Counts[2]+sizeof(FBoundPoint)*Counts[0]+4*Counts[1]!=size_t(Bytes.Num()))return false;
        const auto* Points=reinterpret_cast<const FBoundPoint*>(Counts+3+Counts[2]*3);
        for(uint32 I=0;I<Counts[0];++I)
            if(Points[I].Bone[0]>=12||Points[I].Bone[1]>=12)return false;
        const auto* Indices=reinterpret_cast<const uint32*>(Points+Counts[0]);
        uint32 Start=0,First=0;
        TArray<UMaterialInterface*> Materials;
        for(uint32 I=0;I<Counts[2];++I){
            const auto* Range=Counts+3+I*3;
            if(!Range[1]||!Range[2]||Range[1]>Counts[0]-Start||Range[2]>Counts[1]-First||Range[2]%3)return false;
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
    Lateral=Side;
    Bones[1]=Basis{}.child(B.helmet,B.headRotation);
    for(int J=0;J<2;J++){
        int K=2+5*J;
        Bones[K]=Limb(B.shoulder[J],B.elbow[J]);
        Bones[K+1]=Limb(B.elbow[J],B.wrist[J]-(B.wrist[J]-B.elbow[J]).unit()*.076);
        Bones[K+2]=Limb(B.thigh[J],B.knee[J]);
        Bones[K+3]=Limb(B.knee[J],B.ankle[J]);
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
                const auto& F=Bones[V.Bone[J]];const float* R=V.Record[J];
                P+=F.at({R[0],R[1],R[2]})*W;
                N+=(F.x*R[3]+F.y*R[4]+F.z.unit()*R[5])*W;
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
