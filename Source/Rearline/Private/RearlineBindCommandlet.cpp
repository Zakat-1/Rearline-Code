#include "RearlineBindCommandlet.h"
#if WITH_EDITOR
#include "RiderPoint.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "SkeletalMeshAttributes.h"
#include "StaticToSkeletalMeshConverter.h"
#include "UObject/SavePackage.h"
#include "AssetCompilingManager.h"
#include "BoneWeights.h"

namespace {
using namespace UE::AnimationCore;
const FVector Front(0,1,0),Side(-1,0,0),Up(0,0,1);
const FString Folder=TEXT("/Game/Rearline/Walkers/");
bool SaveWalkerAsset(UObject* Object){
    const FString File=FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    return UPackage::SavePackage(Object->GetOutermost(),Object,*File,Args);
}

struct FBindFrame {
    FVector Origin,X,Y,Z;
    FVector Point(const float* R)const{return Origin+100.*(X*R[0]+Y*R[1])+Z*R[2];}
    FVector Normal(const float* R)const{return (X*R[3]+Y*R[4]+Z.GetSafeNormal()*R[5]).GetSafeNormal();}
};

struct FRiderBuilder {
    const FReferenceSkeleton& Ref;
    FMeshDescription Mesh;
    FSkeletalMeshAttributes Attr;
    TArray<FSkeletalMaterial> Materials;
    TArray<FTransform> Rest;
    FBindFrame Frames[12];
    int32 Joints[12];
    int32 Hands[2],Balls[2];
    TArray<int32> Spine;

    int32 Bone(const TCHAR* Name)const{
        int32 Index=Ref.FindBoneIndex(Name);
        checkf(Index!=INDEX_NONE,TEXT("Missing mannequin bone %s"),Name);
        return Index;
    }
    FVector At(int32 I)const{return Rest[I].GetTranslation();}
    explicit FRiderBuilder(const FReferenceSkeleton& Skeleton):Ref(Skeleton),Attr(Mesh){
        Attr.Register();
        Attr.GetVertexInstanceUVs().SetNumChannels(1);
        Rest=Ref.GetRawRefBonePose();
        for(int32 I=0;I<Rest.Num();++I){
            const auto Id=Attr.CreateBone();
            int32 Parent=Ref.GetRawParentIndex(I);
            Attr.GetBoneNames().Set(Id,Ref.GetBoneName(I));
            Attr.GetBoneParentIndices().Set(Id,Parent);
            Attr.GetBonePoses().Set(Id,Rest[I]);
            if(Parent>=0)Rest[I]*=Rest[Parent];
        }
        for(const TCHAR* Name:{TEXT("pelvis"),TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),TEXT("spine_04"),TEXT("spine_05"),TEXT("neck_01")})
            Spine.Add(Bone(Name));
        Joints[0]=Spine[0];Joints[1]=Bone(TEXT("head"));
        Frames[0]={At(Joints[0]),Front,Side,Up*(At(Spine.Last()).Z-At(Joints[0]).Z)};
        Frames[1]={At(Joints[1])+Front*3.+Up*9.,Front,Side,Up*100.};
        for(int32 J=0;J<2;++J){
            auto Joint=[&](const TCHAR* Name){return Bone(*(FString(Name)+(J?TEXT("_r"):TEXT("_l"))));};
            int32 K=2+J*5;
            Joints[K]=Joint(TEXT("upperarm"));Joints[K+1]=Joint(TEXT("lowerarm"));Hands[J]=Joint(TEXT("hand"));
            Joints[K+2]=Joint(TEXT("thigh"));Joints[K+3]=Joint(TEXT("calf"));Joints[K+4]=Joint(TEXT("foot"));Balls[J]=Joint(TEXT("ball"));
            for(int32 N=0;N<4;++N){
                FVector P=At(Joints[K+N]),D=At(N==1?Hands[J]:Joints[K+N+1])-P;
                FVector XAxis=N<2?(Side^D).GetSafeNormal():(Front-D.GetSafeNormal()*(Front|D.GetSafeNormal())).GetSafeNormal();
                Frames[K+N]={P,XAxis,(D^XAxis).GetSafeNormal(),D};
            }
            Frames[K+4]={At(Joints[K+4]),Front,Side,Up*100.};
        }
    }

    FPolygonGroupID Slot(UMaterialInterface* Material){
        auto Group=Mesh.CreatePolygonGroup();
        const FName Name(*FString::Printf(TEXT("Surface_%d"),Materials.Num()));
        FSkeletalMaterial Entry;
        Entry.MaterialInterface=Material;Entry.MaterialSlotName=Entry.ImportedMaterialSlotName=Name;
        Materials.Add(Entry);
        Attr.GetPolygonGroupMaterialSlotNames().Set(Group,Name);
        return Group;
    }
    using FWeights=TMap<int32,float>;
    void Bind(FWeights& W,int32 Id,FVector P,double Amount)const{
        if(Amount<=0.)return;
        auto Split=[&](int32 A,int32 B,double T){
            T=FMath::Clamp(T,0.,1.);
            if(T<1.)W.FindOrAdd(A)+=float(Amount*(1.-T));
            if(T>0.)W.FindOrAdd(B)+=float(Amount*T);
        };
        if(Id==0){
            int32 N=1;
            while(N<Spine.Num()-2 && P.Z>At(Spine[N]).Z)++N;
            double Z0=At(Spine[N-1]).Z;
            Split(Spine[N-1],Spine[N],(P.Z-Z0)/(At(Spine[N]).Z-Z0));
        }else if(Id==3||Id==8){
            const int32 Hand=Hands[Id>=7];
            Split(Joints[Id],Hand,(((P-At(Hand))|Frames[Id].Z.GetSafeNormal())+3.)/5.);
        }else if(Id==6||Id==11){
            const int32 Toe=Balls[Id>=7];
            Split(Joints[Id],Toe,((P-At(Toe))|Front)/5.+.5);
        }else W.FindOrAdd(Joints[Id])+=float(Amount);
    }
    FVertexID Vertex(FVector P,const FWeights& W){
        const auto V=Mesh.CreateVertex();
        Attr.GetVertexPositions().Set(V,FVector3f(P));
        TArray<FBoneWeight,TInlineAllocator<8>> Weights;
        for(auto Pair:W)Weights.Emplace(Pair.Key,Pair.Value);
        Attr.GetVertexSkinWeights().Set(V,FBoneWeights::Create(MakeArrayView(Weights)));
        return V;
    }
    FVertexInstanceID Corner(FVertexID V,FVector Normal,FVector2f UV){
        const auto I=Mesh.CreateVertexInstance(V);
        Attr.GetVertexInstanceNormals().Set(I,FVector3f(Normal));
        Attr.GetVertexInstanceUVs().Set(I,0,UV);
        Attr.GetVertexInstanceColors().Set(I,FVector4f(1,1,1,1));
        return I;
    }
    bool Skin(int32 Choice){
        if(Choice==1)Frames[1].Origin+=Up*2.35-Front*2.8;
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()+(Choice==1?TEXT("Riders/CJ.rig"):TEXT("Riders/Street.rig"))))
            ||Bytes.Num()<16||FMemory::Memcmp(Bytes.GetData(),"RUV2",4))return false;
        const uint32* Counts=reinterpret_cast<const uint32*>(Bytes.GetData()+4);
        if(Counts[2]>32||Counts[0]>100000||Counts[1]>800000||
            16+12*Counts[2]+sizeof(FBoundPoint)*Counts[0]+4*Counts[1]!=size_t(Bytes.Num()))return false;
        const uint32* Range=Counts+3;
        const auto* Data=reinterpret_cast<const FBoundPoint*>(Range+3*Counts[2]);
        const auto* Tri=reinterpret_cast<const uint32*>(Data+Counts[0]);
        uint32 Start=0,First=0;
        for(uint32 Section=0;Section<Counts[2];++Section,Range+=3){
            if(Range[1]>Counts[0]-Start||Range[2]>Counts[1]-First||Range[2]%3)return false;
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Rearline/RiderMaps/M_R%d_%u"),Choice,Range[0]));
            if(!Mat)return false;
            const auto Group=Slot(Mat);
            TArray<FVertexID> Vertices;
            TArray<FVector> Normals;
            for(uint32 I=0;I<Range[1];++I){
                auto V=Data[Start+I];
                if(V.Bone[0]>=12||V.Bone[1]>=12||!(V.Blend>=0&&V.Blend<=1))return false;
                const bool Collar=Choice==1 && Range[0]==3;
                if(Collar)V.BindCollar();
                const auto& A=Frames[V.Bone[0]];
                const auto& B=Frames[V.Bone[1]];
                FVector P=FMath::Lerp(A.Point(V.Record[0]),B.Point(V.Record[1]),V.Blend);
                // Allow the tank top to cover the trapezius in the reference pose.
                if(Choice==1 && Range[0]==8){
                    const double Cover=FMath::SmoothStep(-6.,2.,P.Z-At(Spine.Last()).Z);
                    P+=Up*(.85*Cover)+Side*(.035*(P|Side)*Cover)+Front*(.06*((P-Frames[0].Origin)|Front)*Cover);
                }
                FWeights W;
                if(Collar && V.Bone[0]==1 && V.Blend<.001f){
                    W.Add(Joints[1],1.f);
                }else if(Collar && P.Z>At(Spine.Last()).Z-4.){
                    const int32 Chain[]={Spine[5],Spine.Last(),Bone(TEXT("neck_02")),Joints[1]};
                    int32 N=1;
                    while(N<3 && P.Z>At(Chain[N]).Z)++N;
                    const double Z0=At(Chain[N-1]).Z;
                    const float T=float(FMath::Clamp((P.Z-Z0)/FMath::Max(1.,At(Chain[N]).Z-Z0),0.,1.));
                    if(T<1.f)W.Add(Chain[N-1],1.f-T);
                    if(T>0.f)W.Add(Chain[N],T);
                }else{
                    Bind(W,V.Bone[0],P,1.-V.Blend);Bind(W,V.Bone[1],P,V.Blend);
                }
                Vertices.Add(Vertex(P,W));
                Normals.Add(FMath::Lerp(A.Normal(V.Record[0]),B.Normal(V.Record[1]),V.Blend).GetSafeNormal());
            }
            for(uint32 I=0;I<Range[2];I+=3){
                FVertexInstanceID Face[3];
                for(int N=0;N<3;++N){
                    const uint32 T=Tri[First+I+N];
                    if(T>=Range[1])return false;
                    const float* UV=Data[Start+T].UV;
                    Face[N]=Corner(Vertices[T],Normals[T],{UV[0],UV[1]});
                }
                Mesh.CreateTriangle(Group,Face);
            }
            Start+=Range[1];First+=Range[2];
        }
        return Start==Counts[0]&&First==Counts[1];
    }
    bool Gear(){
        const TCHAR* Keys[]={TEXT("Torso"),TEXT("Helmet"),TEXT("Sleeve"),TEXT("Forearm"),TEXT("Glove"),TEXT("Thigh"),TEXT("Shin"),TEXT("Boot"),
            TEXT("SleeveRight"),TEXT("ForearmRight"),TEXT("GloveRight"),TEXT("ThighRight"),TEXT("ShinRight"),TEXT("BootRight")};
        for(int I=0;I<14;++I){
            UStaticMesh* Piece=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Rearline/Finish/SM_S01_R_%s"),Keys[I]));
            if(!Piece||!Piece->GetMeshDescription(0))return false;
            const auto& Src=*Piece->GetMeshDescription(0);
            FStaticMeshConstAttributes Input(Src);
            const int N=I<2?-1:(I-2)%6,J=I>=8;
            const int Id=I<2?I:2+5*J+N-(N>=2);
            const auto& Frame=Frames[Id];
            FVector Origin=Frame.Origin;
            FQuat Rotation=FRotationMatrix::MakeFromXY(Front,Side).ToQuat();
            double Scale=1.;
            if(N==2){
                Rotation=FRotationMatrix::MakeFromXY(Frame.Z,Side).ToQuat();
                Origin=At(Hands[J])+Rotation.RotateVector({8.6,0,-1.2});
            }else if(I!=1&&N!=5){
                Rotation=FRotationMatrix::MakeFromZY(Frame.Z,Side).ToQuat();
                const double Lengths[]={32.3,27.4,1.,41.,40.8,1.};
                Scale=Frame.Z.Size()/(I==0?41.5:Lengths[N]);
            }
            TMap<FPolygonGroupID,FPolygonGroupID> Groups;
            TMap<FVertexID,FVertexID> Vertices;
            for(auto T:Src.Triangles().GetElementIDs()){
                const auto G=Src.GetTrianglePolygonGroup(T);
                if(!Groups.Contains(G)){
                    const auto Name=Input.GetPolygonGroupMaterialSlotNames().Get(G);
                    const int Index=Piece->GetMaterialIndex(Name);
                    auto* Mat=Index>=0?Piece->GetMaterial(Index):nullptr;
                    if(!Mat)return false;
                    Groups.Add(G,Slot(Mat));
                }
                FVertexInstanceID Face[3];
                int C=0;
                for(auto CornerID:Src.GetTriangleVertexInstances(T)){
                    const auto V=Src.GetVertexInstanceVertex(CornerID);
                    if(!Vertices.Contains(V)){
                        FVector D(Input.GetVertexPositions().Get(V));D.Z*=Scale;
                        const FVector P=Origin+Rotation.RotateVector(D);
                        FWeights W;
                        if(N==2)W.Add(Hands[J],1.f);
                        else if(N==1)W.Add(Joints[Id],1.f);
                        else Bind(W,Id,P,1.);
                        Vertices.Add(V,Vertex(P,W));
                    }
                    const FVector Normal=Rotation.RotateVector(FVector(Input.GetVertexInstanceNormals().Get(CornerID)));
                    Face[C++]=Corner(Vertices[V],Normal,Input.GetVertexInstanceUVs().Get(CornerID,0));
                }
                Mesh.CreateTriangle(Groups[G],Face);
            }
        }
        return true;
    }

    bool Write(USkeletalMesh* Manny,const FString& Name){
        for(auto& SlotData:Materials){
            auto* Original=Cast<UMaterial>(SlotData.MaterialInterface.Get());
            if(!Original)return false;
            const FString Key=TEXT("Skin_")+Original->GetName();
            UPackage* MaterialPackage=CreatePackage(*(Folder+Key));
            MaterialPackage->FullyLoad();
            auto* Skin=FindObject<UMaterial>(MaterialPackage,*Key);
            if(!Skin){
                Skin=DuplicateObject<UMaterial>(Original,MaterialPackage,*Key);
                Skin->SetFlags(RF_Public|RF_Standalone);
                Skin->SetMaterialUsage(MATUSAGE_SkeletalMesh);
                Skin->PostEditChange();
                if(!SaveWalkerAsset(Skin))return false;
            }
            SlotData.MaterialInterface=Skin;
        }
        auto* Package=CreatePackage(*(Folder+Name));
        Package->FullyLoad();
        if(auto* Old=FindObject<USkeletalMesh>(Package,*Name)){
            Old->ClearFlags(RF_Public|RF_Standalone);
            if(!Old->Rename(nullptr,GetTransientPackage(),REN_DontCreateRedirectors|REN_NonTransactional))return false;
        }
        auto* Asset=NewObject<USkeletalMesh>(Package,*Name,RF_Public|RF_Standalone);
        Asset->SetSkeleton(Manny->GetSkeleton());
        FStaticToSkeletalMeshConverter::FInitializationParams Settings;
        Settings.Materials=Materials;
        Settings.bRecomputeTangents=true;
        const FMeshDescription* Sources[]={&Mesh};
        if(!FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions(Asset,Sources,Ref,Settings))return false;
        FAssetCompilingManager::Get().FinishAllCompilation();
        UE_LOG(LogTemp,Display,TEXT("RIDER_BIND asset=%s bones=%d vertices=%d triangles=%d"),*Name,Ref.GetNum(),Mesh.Vertices().Num(),Mesh.Triangles().Num());
        return Asset->GetSkeleton()==Manny->GetSkeleton()&&SaveWalkerAsset(Asset);
    }
};
}
#endif

int32 URearlineBindCommandlet::Main(const FString& Params){
#if WITH_EDITOR
    auto* Manny=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
    if(!Manny)return 1;
    const TCHAR* Names[]={TEXT("SKM_Rearline"),TEXT("SKM_CJ"),TEXT("SKM_Street")};
    for(int I=0;I<3;++I){
        if(FParse::Param(*Params,TEXT("CJOnly"))&&I!=1)continue;
        FRiderBuilder Builder(Manny->GetRefSkeleton());
        if(!(I?Builder.Skin(I):Builder.Gear())||!Builder.Write(Manny,Names[I])){
            UE_LOG(LogTemp,Error,TEXT("RIDER_BIND failed for %s"),Names[I]);
            return 1;
        }
    }
    return 0;
#else
    return 1;
#endif
}
