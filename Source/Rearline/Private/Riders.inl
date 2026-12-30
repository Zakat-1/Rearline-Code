#include "RideContacts.h"
#include "RiderPoint.h"
namespace {
bool ReadSuit(int Choice,TArray<uint8>& Bytes,TArray<UMaterialInterface*>* Slots,const TCHAR* Pattern=nullptr){
        const FString File=Pattern?FPaths::ProjectContentDir()/Pattern:FPaths::ProjectContentDir()/(Choice==1?TEXT("Riders/CJ.rig"):TEXT("Riders/Street.rig"));
        if(!FFileHelper::LoadFileToArray(Bytes,*File)||Bytes.Num()<16||FMemory::Memcmp(Bytes.GetData(),"RUV2",4))return false;
        const uint32* Counts=reinterpret_cast<const uint32*>(Bytes.GetData())+1;
        if(!Counts[0]||Counts[0]>100000||Counts[1]>800000||!Counts[2]||Counts[2]>32||
           16+12*Counts[2]+sizeof(FBoundPoint)*Counts[0]+4*Counts[1]!=size_t(Bytes.Num()))return false;
        auto* Points=reinterpret_cast<FBoundPoint*>(Bytes.GetData()+16+12*Counts[2]);
        for(uint32 I=0;I<Counts[0];++I)
            if(Points[I].Bone[0]>=12||Points[I].Bone[1]>=12)return false;
        const auto* Indices=reinterpret_cast<const uint32*>(Points+Counts[0]);
        uint32 Start=0,First=0;

        for(uint32 I=0;I<Counts[2];++I){
            const auto* Range=Counts+3+I*3;
            if(!Range[1]||!Range[2]||Range[1]>Counts[0]-Start||Range[2]>Counts[1]-First||Range[2]%3)return false;
            if(Choice==1 && Range[0]==3)
                for(uint32 J=0;J<Range[1];++J)Points[Start+J].BindCollar();
            for(uint32 J=0;J<Range[2];++J)if(Indices[First+J]>=Range[1])return false;
            if(Slots){
            FString Path=FString::Printf(TEXT("/Game/Rearline/RiderMaps/M_R%d_%u"),Choice,Range[0]);
            const uint32 Slot=Range[0];
            const bool Detail=Choice==1?(Slot==1||Slot==2||Slot==3||Slot==7):Slot<=2;
            if(Detail)Path=FString::Printf(TEXT("/Game/Rearline/Textiles/M_Detail_R%d_%u"),Choice,Slot);
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,*Path);
            if(!Mat&&Detail){
                UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED %s"),*Path);
                Path=FString::Printf(TEXT("/Game/Rearline/RiderMaps/M_R%d_%u"),Choice,Slot);
                Mat=LoadObject<UMaterialInterface>(nullptr,*Path);
            }
            if(!Mat)return false;
            Slots->Add(Mat);
            }
            Start+=Range[1];First+=Range[2];
        }
        if(Start!=Counts[0]||First!=Counts[1])return false;
        return true;
}
}
bool ARearlinePawn::LoadRider(int32 Choice){
    if(Choice==LoadedRider){Simulation.avatar=Choice;return true;}
    if(Choice){
        TArray<UMaterialInterface*> Materials;
        TArray<uint8> Bytes;
        if(!ReadSuit(Choice,Bytes,&Materials))return false;
        const uint32* Counts=reinterpret_cast<const uint32*>(Bytes.GetData())+1;
        for(int32 I=0;I<Materials.Num();++I)Parts[rl::Rider]->SetMaterial(I,Materials[I]);
        SkinCount=Counts[0];IndexCount=Counts[2];SkinData=MoveTemp(Bytes);
    }else SkinData.Reset();
    Tailoring.Reset();PortraitData.Reset();bPortrait=false;FabricKey=-1;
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
    // RUV2 vertical coordinates are normalised by the original bind length.
    Bones[0].z=Bones[0].z.unit()*anatomy(LoadedRider).back;
    const auto& Rig=WalkerPose;
    const double Alpha=Rig.Weight;
    Basis Lower=Bones[0],Middle=Bones[0];
    if(Alpha>0){
        auto Twist=[&](Rot Rotation){
            Lateral=lerp(Side,Rotation*Y,Alpha);
            auto Frame=Limb(B.hip,B.chest);
            Frame.z=Frame.z.unit()*anatomy(LoadedRider).back;
            return Frame;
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
        Vec Wrist=B.wrist[J]-(B.wrist[J]-B.elbow[J]).unit()*anatomy(LoadedRider).palm;
        if(Alpha>0)Wrist=lerp(Wrist,B.wrist[J]+Rig.Grip[J]*Vec{-anatomy(LoadedRider).palm,0,.012},Alpha);
        Bones[K+1]=Segment(1,B.elbow[J],Wrist);
        Bones[K+2]=Segment(3,B.thigh[J],B.knee[J]);
        Bones[K+3]=Segment(4,B.knee[J],B.ankle[J]);
        // Leg rest frames point down, with their local x pointing forward.
        for(int I:{K+2,K+3}){Bones[I].x=-Bones[I].x;Bones[I].y=-Bones[I].y;}
        Bones[K+4]=Basis{}.child(B.ankle[J],B.shoe[J]);
    }
    const auto& Wear=Outfit[LoadedRider];
    // Sample the vehicle envelope once per leg. Keep boot soles rigid and
    // fade the cuff correction into the knee as the foot lifts off the peg.
    const auto& Shell=bodywork(Simulation.vehicle);
    double Ease[2]{},Flex[2]{};
    for(int Leg=0;Leg<2;++Leg){
        const Vec Shin=B.ankle[Leg]-B.knee[Leg];
        Flex[Leg]=smooth(.5*(1.-dot(Shin.unit(),(B.knee[Leg]-B.thigh[Leg]).unit())));
        if(Walker.active()||Simulation.s.crashed)continue;
        const double Sign=Leg?1.:-1.;
        for(double T:{.55,.72,.86,1.}){
            const Vec Sample=B.knee[Leg]+Shin*T;
            const double Width=Shell.halfWidth(Sample);
            if(Width>0)Ease[Leg]=std::max(Ease[Leg],Width+.043-Sign*Sample.y);
        }
        Ease[Leg]=clamp(Ease[Leg],0.,.061)*smooth((Sign*B.ankle[Leg].y-.055)/.075);
    }
    auto* Component=Parts[Rider].Get();
    // Hysteresis prevents rebuilding the mesh every frame near the threshold.
    const double Distance=(CameraState.eye-Geometry.frame[Rider].at(B.chest)).len();
    const bool Close=LoadedRider&&(Page==Panel::Closet||
        (View.mode!=1&&Distance<(bPortrait?2.45:2.05)));
    if(Close&&!PortraitData.Num()){
        const TCHAR* NearFile=LoadedRider==1?TEXT("Riders/CJNear.cut"):TEXT("Riders/StreetNear.cut");
        if(!ReadSuit(LoadedRider,PortraitData,nullptr,NearFile)){
            UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED portrait"));
            PortraitData.Reset();
        }
    }
    const bool Detail=Close&&PortraitData.Num()>0;
    if(bPortrait!=Detail){Component->ClearAllMeshSections();bPortrait=Detail;}
    const auto& ActiveSkin=bPortrait?PortraitData:SkinData;
    const int CurrentKey=Wear[2]*16+Wear[3];
    if(FabricKey!=CurrentKey){
        Component->ClearAllMeshSections();FabricKey=CurrentKey;
        const TCHAR* Pattern[]={TEXT("Riders/Circuit.cut"),TEXT("Riders/West.cut"),TEXT("Riders/Alpine.cut")};
        if(CurrentKey&&!Tailoring.Num()&&!ReadSuit(0,Tailoring,nullptr,Pattern[LoadedRider])){
            Tailoring.Reset();UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED lower"));
        }
    }

    for(int Pass=0;Pass<=1;Pass++){
    if(Pass?(!CurrentKey||!Tailoring.Num()):!LoadedRider)continue;
    const auto* Header=reinterpret_cast<const uint32*>((Pass?Tailoring:ActiveSkin).GetData());
    const int SectionCount=Header[3];
    const auto* Range=Header+4;
    const auto* Data=reinterpret_cast<const FBoundPoint*>(Range+3*SectionCount);
    const auto* Index=reinterpret_cast<const uint32*>(Data+Header[1]);
    const bool HideHead=View.mode==1&&!Walker.active()&&!Simulation.s.crashed;
    TArray<FProcMeshTangent> Tangents;
    for(int32 SourceSlot=0;SourceSlot<SectionCount;++SourceSlot,Range+=3){
        const int32 Count=Range[1];
        const bool Boots=Range[0]==0;
        const int Option=Boots?Wear[3]:Range[0]==4?Wear[2]:0;
        if((Pass&&!Option)||(!Pass&&LoadedRider==1&&Option)){
            Data+=Count;Index+=Range[2];continue;
        }
        const int Slot=Pass?(LoadedRider?IndexCount:0)+(Boots?0:1):SourceSlot;
        const bool Hair=LoadedRider==1?Range[0]==1:(Range[0]==1||Range[0]==2);
        const bool Hidden=!Pass&&((LoadedRider==1&&Range[0]==8&&Wear[0])||
            (LoadedRider==2&&Range[0]==3&&Wear[2])||(Hair&&(Wear[4]||HideHead)));
        auto* Existing=Component->GetProcMeshSection(Slot);
        if(Hidden){
            if(Existing)Component->SetMeshSectionVisible(Slot,false);
            Data+=Count;Index+=Range[2];continue;
        }
        // Creating a later section can leave an empty slot for hidden hair.
        const bool Create=!Existing||Existing->ProcVertexBuffer.IsEmpty();
        TArray<FVector2D> UV;
        TArray<int32> Faces;
        const bool Authored=Pass&&Option==1;
        bool Textured=false;
        if(Create&&Pass){
            UMaterialInterface* Mat=Authored?LoadObject<UMaterialInterface>(nullptr,Boots?TEXT("/Game/Rearline/RiderMaps/M_R1_0.M_R1_0"):TEXT("/Game/Rearline/RiderMaps/M_R1_4.M_R1_4")):Surface.Get();
            if(!Authored){
                const TCHAR* Collection[]={TEXT("Circuit"),TEXT("West"),TEXT("Alpine")};
                const FString Path=FString::Printf(TEXT("/Game/Rearline/Textiles/M_%s%s"),Collection[LoadedRider],Boots?TEXT("Boot"):TEXT("Twill"));
                auto* Finish=LoadObject<UMaterialInterface>(nullptr,*Path);
                if(Finish){Textured=true;Mat=Finish;}
                else UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED denim"));
            }
            Component->SetMaterial(Slot,Mat);
        }
        TArray<FColor> Dyes;
        if(Create){UV.Reserve(Count);Faces.Append(reinterpret_cast<const int32*>(Index),Range[2]);}
        UpdatePositions.Reset(Count);UpdateNormals.Reset(Count);Tangents.Reset(Count);
        for(int32 I=0;I<Count;++I){
            const auto& V=Data[I];Vec P,N,FirstPoint;
            for(int J=0;J<2;J++){
                double W=J?V.Blend:1.-V.Blend;
                if(W<=0)continue;
                const int Id=V.Bone[J];
                const auto& F=Bones[Id];const float* R=V.Record[J];
                Vec Local{R[0],R[1],R[2]};
                // Mask the base clothing in bind space. Preserve skin at the
                // collar, wrists and boot openings across mixed bone weights.

                const int LimbId=Id>=7?Id-5:Id;
                double Inner=1;
                if(!Pass&&Id==0&&Wear[0]){
                    // Only trim vertices outside the garment lining. Scaling an entire
                    // torso also pulls the pelvis and exposed collar into the spine.
                    const bool Fitted=LoadedRider==1;
                    const double Depth=(Wear[0]==1||Wear[0]==4?.128:.115)*(Fitted?.91:1.);
                    const double Width=Fitted?.148:Wear[0]==3?.163:.187;
                    const double Radius=std::hypot(Local.x/Depth,Local.y/Width);
                    const double Collar=smooth((Local.z-1.10)/.09);
                    const double Neck=smooth((Local.z-.95)/.14)*(1.-Collar);
                    Inner=mix(1./std::max(1.,Radius),1.,Collar);
                    if(Fitted)Inner=mix(Inner,1./std::max(1.,std::hypot(Local.x/.073,Local.y/.063)),Collar);
                    if(Wear[0]!=3)Inner=mix(Inner,1./std::max(1.,std::hypot(Local.x/.073,Local.y/.063)),Neck);
                    if(Wear[0]!=3&&std::abs(Local.y)>.095){
                        const double Covered=smooth((std::abs(Local.y)-.095)/.045)*smooth((Local.z-.8)/.18);
                        Local.z-=Covered*std::max(0.,Local.z-.965);
                    }
                }
                if(Id==1&&Wear[4]){Inner=.35;Local.z*=.5;}
                if(LimbId==2&&Wear[0]&&Wear[0]!=3){
                    const double SleeveExit=Wear[0]==2?(LoadedRider==1?smooth((Local.z-.39)/.14):smooth((Local.z-.35)/.21)):0.;
                    Inner=mix(.43,1.,SleeveExit);
                    // Tuck just the hidden shoulder cap into the armhole.
                    Local.z+=.105*(1.-smooth((Local.z+.21)/.48));
                }
                if(LimbId==2&&Wear[0]==3)
                    Inner=1.-.15*smooth((.29-Local.z)/.37);
                if(LimbId==3&&(Wear[0]==1||Wear[0]==4))Inner=.5+.5*smooth((Local.z-.78)/.21);
                if(!Pass&&(LimbId==4||LimbId==5)&&Wear[2])Inner=.49;
                if(!Pass&&LimbId==6&&Wear[3]){Inner=.35;Local.z*=.45;}
                if(!Pass&&LimbId==5&&Wear[3])Inner*=1.-.6*smooth((Local.z-.81)/.18);
                if(Pass&&!Boots&&Wear[0]){
                    // Tuck the waistband under the top and blend out towards the knees.
                    if(!Id)Inner=Wear[0]==3?.73:.80;
                    if(LimbId==4)Inner=.84+.16*smooth(Local.z/.38);
                }
                if(Pass&&!Boots&&LimbId>=4&&LimbId<=5&&Option>=4&&Option<=6)Inner*=1.06;

                if(Pass&&!Boots&&(LimbId==4||LimbId==5)){
                    const double Joint=LimbId==4?Local.z-1.:Local.z;
                    const double Stretch=Flex[Id>=7]*(1.-smooth(std::abs(Joint)/.42));
                    // Cloth bunches behind a flexed knee, with a shallower front crease.
                    const double Fold=std::sin(34.*Joint+Local.y*21.);
                    Inner+=Stretch*(.042+Fold*(.018+.046*smooth(-Local.x/.08)));
                }
                Local.x*=Inner;Local.y*=Inner;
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
                if((Id==3||Id==8)&&R[2]>.72 && Alpha<1 && Walker.blend<1){
                    // Rigid bend about the palm rather than collapsing fingertips onto a ring.
                    const int JHand=Id==8;
                    const double hold=(1.-Simulation.s.posture.released[JHand])*(1.-Walker.blend)*
                                (1.-smooth(Simulation.s.fall.age/.24));
                    // Principal axes measured in the two forearm bind spaces.
                    // Reflect the basis across the rider, then wrap arc length
                    // around the grip. A released hand retains its free pose.
                    const double SideSign=JHand?1.:-1.;
                    const Vec Long=LoadedRider==1?Vec{.201,-.196*SideSign,.960}.unit():Vec{.28,0,.96};
                    const Vec Out=LoadedRider==1?Vec{-.086,.973*SideSign,.216}:
                                                     Vec{-.68,.71*SideSign,.20};
                    const Vec Wide=cross(Out,Long).unit();
                    const Vec Back=cross(Long,Wide);
                    const auto& Body=anatomy(LoadedRider);
                    Vec Hand{R[0],R[1],(R[2]-1)*Body.fore};
                    if(LoadedRider==2)Hand-=Vec{.018,-.012*SideSign,0};
                    const double Run=dot(Hand,Long)-Body.palm;
                    const double Width=dot(Hand,Wide);
                    const double Thickness=dot(Hand,Back);
                    constexpr double Radius=.029;
                    const double Arc=clamp(Run/Radius,0.,3.85);
                    const Rot Grip=B.gripRotation[JHand];
                    const Vec Radial=Grip*Vec{std::sin(Arc),0,std::cos(Arc)};
                    const Vec Axis=Grip*Y;
                    const Vec Tangent=cross(Axis,Radial);
                    const Vec Approach=(B.wrist[JHand]-B.elbow[JHand]).unit();
                    const double Bend=smooth(-Run/Body.palm);
                    const Vec Target=B.wrist[JHand]+Axis*Width+lerp(Tangent,Approach,Bend)*std::min(Run,0.)+
                        Radial*(Radius+.014*std::tanh(Thickness/.018));
                    const double Influence=hold*smooth((R[2]-.72)/.39);
                    Point=lerp(Point,Target,Influence);
                    const Vec LocalN{R[3],R[4],R[5]};
                    Direction=lerp(Direction,Tangent*dot(LocalN,Long)+Axis*dot(LocalN,Wide)+Radial*dot(LocalN,Back),Influence);
                }
                if(!J)FirstPoint=Point;
                P+=Point*W;
                N+=Direction*W;
            }
            if(V.Blend>0.001f){
                // Linear skinning loses radius on bent joints. Restore the weighted
                // distance to the joint, leaving rigidly bound contact points alone.
                const uint32 A=FMath::Min(V.Bone[0],V.Bone[1]);
                const uint32 C=FMath::Max(V.Bone[0],V.Bone[1]);
                const bool Hinge=(C==3||C==5||C==8||C==10)&&A+1==C;
                const bool Socket=A==0&&(C==2||C==4||C==7||C==9);
                if(Hinge||Socket){
                    const Vec Center=Bones[C].p;
                    const Vec R=P-Center;
                    const double Length=R.len();
                    if(Length>.001){
                        const Vec Other=(P-FirstPoint*(1.-V.Blend))/V.Blend;
                        const double Radius=mix((FirstPoint-Center).len(),(Other-Center).len(),V.Blend);
                        const double Support=1.-smooth(Length/(Socket?.22:.16));
                        P+=R*(std::min(.28,Radius/Length-1.)*Support);
                    }
                }
            }
            if(Pass||(LoadedRider==1&&(Boots||Range[0]==4))){
                double Shift=0.;
                for(int J=0;J<2;++J){
                    const int Id=V.Bone[J],Leg=Id>=7,LimbId=Id-5*Leg;
                    if(LimbId<5)continue;
                    const double Along=LimbId==6?1.:smooth((V.Record[J][2]-.10)/.74);
                    Shift+=(J?V.Blend:1.-V.Blend)*(Leg?1.:-1.)*Ease[Leg]*Along;
                }
                P.y+=Boots?clamp(Shift,-.012,.012):Shift;
            }
            if(HideHead&&V.Bone[0]==1)P=B.chest;
            N=N.unit();
            const auto& F=Bones[V.Bone[0]];
            Vec T=F.x*V.Tangent[0]+F.y*V.Tangent[1]+F.z.unit()*V.Tangent[2];
            Tangents.Emplace(ToEngine((T-N*dot(N,T)).unit()),V.Tangent[3]<0);
            UpdatePositions.Add(ToEngine(P)*100.);UpdateNormals.Add(ToEngine(N));
            if(Create&&Pass&&!Authored){
                constexpr uint32 Dye[]={0,0x263953,0x171820,0x47658a,0x54583b,0x2d303a,0x90705f,0xabc0cf,0x432647};
                constexpr uint32 Shoe[]={0,0x171820,0xe7e6df,0x244698,0x991e3d,0x7331aa,0x125447,0xf56a27,0x78846c,0xdc3281,0x555860,0xc0e63e,0x85c5ed};
                uint32 RGB=Boots?Shoe[Option]:Dye[Option];
                const auto* R=V.Record[0];
                if(Boots&&V.Bone[0]>=6&&R[2]<-.062)RGB=Option%2?0xe8e8df:0x15161a;
                if(Boots&&V.Tangent[3]>1.5f)RGB=Option==2?0x282831:0xf2eee6;
                auto C=FLinearColor::FromSRGBColor(FColor(RGB>>16,(RGB>>8)&255,RGB&255));
                C.A=1;Dyes.Add(C.ToFColor(false));if(Textured)UV.Emplace(V.UV[0],V.UV[1]);else UV.Emplace(Boots?.52:.88,0);
            }else if(Create)UV.Emplace(V.UV[0],V.UV[1]);
        }
        if(Create)Component->CreateMeshSection(Slot,UpdatePositions,Faces,UpdateNormals,UV,Dyes,Tangents,false);
        else Component->UpdateMeshSection(Slot,UpdatePositions,UpdateNormals,{},{},Tangents);
        if(!Pass)Component->SetMeshSectionVisible(Slot,true);
        Data+=Count;Index+=Range[2];
    }
    }
}
