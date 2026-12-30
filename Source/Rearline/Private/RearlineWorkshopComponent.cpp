#include "RearlineWorkshopComponent.h"
#include "RearlinePawn.h"
#include "RearlinePaint.h"
#include "Misc/ConfigCacheIni.h"
#include "KismetProceduralMeshLibrary.h"
#include "StaticMeshResources.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "Components/RectLightComponent.h"
#include "Misc/FileHelper.h"
#include "Vinyl.inl"
#include "PaintStudio.inl"
#include "Closet.inl"
namespace {
// Vehicles use joined meshes. Split in component space (centimetres), retaining UV seams.
int PaintGroup(int Id,int Piece,const FString& Name,FVector P){
    double X=P.X,Y=FMath::Abs(P.Y),Z=P.Z;
    if(Id==2 && (Name.EndsWith(TEXT("43M"))||Name.EndsWith(TEXT("45M"))||Name.EndsWith(TEXT("03M"))||Name.EndsWith(TEXT("14M"))||Name.EndsWith(TEXT("30M"))||Name.EndsWith(TEXT("28M"))))return -1;
    if(Piece==rl::FrontWheel||Piece==rl::RearWheel){
        double D=FMath::Sqrt(X*X+Z*Z);
        if(D<6.2)return 3;
        if(!Id)return Name.EndsWith(TEXT("Rim"))?2:-1;
        if(D<(Id==1?(Piece==rl::RearWheel?25.5:28.):22.) && (D>15.8||Y<3.6))return 2;
        return -1;
    }
    if(Piece==rl::Steering){
        if(Z>(Id==1?116:Id==2?98:103))return 4;
        if(Id==1&&X>129&&Z>69)return 8;
        return Z>76?9:10;
    }
    if(Piece==rl::Fork)return X>(Id?131:114)&&Z>(Id?56:40)?8:10;
    if(Piece==rl::Moving)return 11;
    if(!Id){
        if(X<-25.2 || (X<-19 && Z<64 && Z>55 && Y<14))return 5;
        if(X<0&&Y>16&&Z>56&&Z<64)return 6;
        if(Name.EndsWith(TEXT("Seat")))return 7;
        if(Name.EndsWith(TEXT("Lunar")))return 0;
        if(Name.EndsWith(TEXT("Cobalt")))return 12;
        if(Z<37&&Y>12)return 11;
        if(Name.EndsWith(TEXT("Powder"))||Name.EndsWith(TEXT("Alloy")))return 1;
        if(Z<54)return 9;
        return -1;
    }
    if(X<24&&Z>(Id==1?93:78))return 8;
    if(X<48&&Y>10&&Z<(Id==1?94:60))return 11;
    if(X>32&&X<78&&Y>12&&Z>31&&Z<51)return 6;
    if(Z>(Id==1?90:78)&&X<(Id==1?78:70)&&Y<14)return 7;
    if(Z>74 && Y>12)return 12;
    if(Z>70)return 0;
    if(Z<39)return 9;
    return 1;
}
}
void FWorkshop::Config(bool Write){
    for(int I=0;I<3;++I){
        FString Section=FString::Printf(TEXT("Rearline.Paint%d"),I);
        if(Write){
            GConfig->SetString(*Section,TEXT("Current"),*Current[I].Encode(),GGameUserSettingsIni);
            GConfig->SetArray(*Section,TEXT("Looks"),Names[I],GGameUserSettingsIni);
        }else{
            FString Value;
            GConfig->GetString(*Section,TEXT("Current"),Value,GGameUserSettingsIni);
            Current[I].Decode(Value);
            GConfig->GetArray(*Section,TEXT("Looks"),Names[I],GGameUserSettingsIni);
            Names[I].RemoveAll([](const FString& Entry){return Entry.Len()<107||!Entry.Contains(TEXT("_"));});
        }
    }
    if(Write)GConfig->Flush(false,GGameUserSettingsIni);
}
void FWorkshop::Save(int Id,int Action){
    auto& Items=Names[Id];
    if(Action==6 && !Draft.IsEmpty()){
        Items.Add(Current[Id].Encode()+TEXT("_")+Draft);Slot=Items.Num()-1;
    }else if(Items.IsValidIndex(Slot)){
        if(Action==7)Current[Id].Decode(Items[Slot].Left(Items[Slot].Find(TEXT("_"))));
        if(Action==8 && !Draft.IsEmpty())Items[Slot]=Items[Slot].Left(Items[Slot].Find(TEXT("_"))+1)+Draft;
        if(Action==9){Items.RemoveAt(Slot);Slot=0;}
    }
    Config(true);
}
void URearlineWorkshopComponent::BuildFinish(){
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    DrawBrush(false);Shop.Preview=Shop.KitHover=Shop.Selected=-1;
    for(auto M:Prints)if(M.IsValid())M->DestroyComponent();
    Prints.Reset();
    for(auto M:Shop.Pieces)if(M.IsValid())M->DestroyComponent();
    Shop.Pieces.Reset();Shop.Slices.Reset();Shop.LastFlex=-1;
    const auto& Spec=Shop.Current[Bike.BikeId];
    bool Custom=!Spec.Rail||Spec.Kit||Spec.Layers.Num();
    for(auto C:Spec.Paint)Custom|=C.A>0;
    if(!Custom && Bike.Page!=ARearlinePawn::Panel::Paint)return;
    for(int PartId=rl::Chassis;PartId<=(Bike.BikeId?rl::FrontWheel:rl::Moving);++PartId){
        UStaticMeshComponent* Obj=Bike.BikeId?(Bike.ImportedActive?Bike.Imported[(Bike.BikeId-1)*5+PartId-1].Get():nullptr):(Bike.bDetailedScooter?Bike.ModelParts[PartId].Get():nullptr);
        if(!Obj||!Obj->GetStaticMesh())continue;
        UStaticMesh* Asset=Obj->GetStaticMesh();
        if(!Asset->bAllowCPUAccess||!Asset->GetRenderData())continue;
        UProceduralMeshComponent* Mesh=NewObject<UProceduralMeshComponent>(GetOwner());
        Mesh->SetupAttachment(Bike.Parts[PartId]);Mesh->SetRelativeTransform(Obj->GetRelativeTransform());
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCanEverAffectNavigation(false);Mesh->RegisterComponent();
        Shop.Pieces.Add(Mesh);
        const auto& Sections=Asset->GetRenderData()->LODResources[0].Sections;
        int Index=0;
        for(int I=0;I<Sections.Num();I++){
            auto* Original=Obj->GetMaterial(Sections[I].MaterialIndex);
            FString Name=GetNameSafe(Original);
            TArray<FVector> V,N;TArray<FVector2D> UV;TArray<int32> Tri;TArray<FProcMeshTangent> T;
            UKismetProceduralMeshLibrary::GetSectionFromStaticMesh(Asset,0,I,V,Tri,N,UV,T);
            TArray<int32> Groups[14];
            // Label entire connected shells instead of cutting through fairings along a plane.
            TArray<int> Parent;
            TArray<FBox> Bounds;
            TArray<double> Outer;
            auto Root=[&](int A){while(A!=Parent[A]){Parent[A]=Parent[Parent[A]];A=Parent[A];}return A;};
            if(Bike.BikeId){
                for(int K=0;K<V.Num();++K){Parent.Add(K);Bounds.Add(FBox(ForceInit));Outer.Add(0.);}
                TMap<FIntVector,int> Weld;
                for(int K=0;K<V.Num();++K){
                    auto Key=FIntVector(FMath::RoundToInt(V[K].X*500.),FMath::RoundToInt(V[K].Y*500.),FMath::RoundToInt(V[K].Z*500.));
                    if(int* Prev=Weld.Find(Key))Parent[K]=*Prev;else Weld.Add(Key,K);
                }
                for(int K=0;K+2<Tri.Num();K+=3){
                    int A=Root(Tri[K]);
                    for(int J=1;J<3;++J){int B=Root(Tri[K+J]);Parent[B]=A;}
                }
                for(int K=0;K<V.Num();++K){
                    int A=Root(K);Bounds[A]+=V[K];
                    Outer[A]=FMath::Max(Outer[A],FMath::Sqrt(V[K].X*V[K].X+V[K].Z*V[K].Z));
                }
            }
            for(int K=0;K+2<Tri.Num();K+=3){
                int A=Bike.BikeId?Root(Tri[K]):0;
                FVector Center=Bike.BikeId?Bounds[A].GetCenter():(V[Tri[K]]+V[Tri[K+1]]+V[Tri[K+2]])/3.;
                int G=PaintGroup(Bike.BikeId,PartId,Name,Center);
                if(Bike.BikeId && (PartId==rl::FrontWheel||PartId==rl::RearWheel)){
                    double Rim=Bike.BikeId==2?24.8:(PartId==rl::FrontWheel?29.:26.);
                    if(Bike.BikeId==2)G=Name.EndsWith(TEXT("42M"))?(Outer[A]<8.?3:2):Outer[A]<7.?3:-1;
                    else G=Outer[A]>Rim?-1:Outer[A]<9.?3:Outer[A]<17.?-1:2;
                }
                if(Bike.BikeId==1 && PartId==rl::Chassis){
                    // Both YZ textures use the same UV layout. Coordinates below are in 1/256 atlas units.
                    auto Sample=(UV[Tri[K]]+UV[Tri[K+1]]+UV[Tri[K+2]])*(256./3.);
                    auto Pos=(V[Tri[K]]+V[Tri[K+1]]+V[Tri[K+2]])/3.;
                    double U=Sample.X,Vt=Sample.Y;
                    if(U>=50 && U<=128 && Vt>=50 && Vt<=67)G=7;
                    else if(Pos.Z>82 && Pos.X<24)G=8;
                    else if(U>75 && U<108 && Vt>14 && Vt<44 && Pos.Z>66)G=12;
                    else if(Pos.Z>65 && Vt<=110 && U<164)G=0;
                    else if(G==0||G==8||G==7||G==12)G=1;
                }
                if(Bike.BikeId==1&&PartId==rl::Steering&&Center.X>130.&&Center.Z<105.)G=8;
                if(Bike.BikeId==2 && PartId==rl::Chassis){
                    if(Name.EndsWith(TEXT("07M")))G=0;
                    if(Name.EndsWith(TEXT("08M")))G=12;
                }
                if(G!=5||Spec.Rail)Groups[G+1].Append(Tri.GetData()+K,3);
            }
            for(int G=-1;G<13;++G){
                if(!Groups[G+1].Num())continue;
                TArray<int> Map;Map.Init(-1,V.Num());
                FProcMeshSection S;
                for(int K:Groups[G+1]){
                    if(Map[K]<0){
                        Map[K]=S.ProcVertexBuffer.Num();
                        auto& Out=S.ProcVertexBuffer.AddDefaulted_GetRef();
                        Out.Position=V[K];Out.Normal=N[K];Out.Tangent=T[K];Out.UV0=UV[K];Out.Color=FColor::White;
                        S.SectionLocalBox+=Out.Position;
                    }
                    S.ProcIndexBuffer.Add(Map[K]);
                }
                Mesh->SetProcMeshSection(Index,S);Mesh->SetMaterial(Index,Original);
                if(G>=0){
                    auto& Piece=Shop.Slices.AddDefaulted_GetRef();
                    Piece.Mesh=Mesh;Piece.Index=Index;Piece.Group=G;Piece.Original=Original;
                    if(Bike.BikeId==1&&PartId==rl::Chassis&&G==8)
                        for(auto& A:S.ProcVertexBuffer)Piece.Rest.Add(A.Position);
                }
                ++Index;
            }
        }
        if(Index)Obj->SetVisibility(false);
    }
    int Mask=0;
    for(const auto& Slice:Shop.Slices){
        Mask|=1<<Slice.Group;
        if(Slice.Rest.Num()){
            FBox Box(Slice.Rest);UE_LOG(LogTemp,Display,TEXT("TAIL %s"),*Box.ToString());
            for(auto Pt:Slice.Rest)if(Pt.X<Box.Min.X+.2){UE_LOG(LogTemp,Display,TEXT("TIP %s"),*Pt.ToString());break;}
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FINISH bike=%d slices=%d rail=%d mask=%x"),Bike.BikeId,Shop.Slices.Num(),Spec.Rail,Mask);
    PaintFinish();PrintLayers();
}
void URearlineWorkshopComponent::PaintFinish(){
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Refinish.M_Refinish"));
    if(!Mat)return;
    auto& Spec=Shop.Current[Bike.BikeId];
    for(auto& Piece:Shop.Slices){
        int G=Piece.Group;
        auto C=Spec.Paint[G];
        const int Kit=Shop.KitHover>=0?Shop.KitHover:Spec.Kit;
        const auto& Kits=Collections[Bike.BikeId];
        if(Kit&&(Shop.KitHover>0||!C.A)){
            if(G==0||G==8||G==12)C=StudioRGB(Kits[Kit].Body);
            if(G==1||G==2)C=StudioRGB(Kits[Kit].Trim);
            if(G==3)C=StudioRGB(Kits[Kit].Accent);
        }
        if(Shop.Preview>=0&&G==Shop.Part)C=StudioColor(Shop.Preview);
        if(!C.A){Piece.Mesh->SetMaterial(Piece.Index,Piece.Original.Get());continue;}
        if(!Piece.Color.IsValid())Piece.Color=UMaterialInstanceDynamic::Create(Mat,this);
        Piece.Color->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(C));
        Piece.Color->SetScalarParameterValue(TEXT("Metal"),G==7?0.f:G==0||G==8||G==9||G==12?.21f:.78f);
        Piece.Color->SetScalarParameterValue(TEXT("Finish"),G==7?.72f:.26f);
        Piece.Mesh->SetMaterial(Piece.Index,Piece.Color.Get());
    }
    if(Bike.BikeId && Spec.Rail){
        const FColor RailTint=Shop.Preview>=0&&Shop.Part==5?StudioColor(Shop.Preview):Spec.Paint[5];
        if(RailTint.A){
            if(!RailMaterial) RailMaterial=UMaterialInstanceDynamic::Create(Mat,this);
            if(!RailMaterial) return;
            RailMaterial->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(RailTint));
            Bike.Parts[rl::Chassis]->SetMaterial(0,RailMaterial);
        }else Bike.Parts[rl::Chassis]->SetMaterial(0,Bike.Surface);
    }
}
void URearlineWorkshopComponent::FlexTail(){
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(Bike.BikeId!=1||Bike.Simulation.rail)return;
    double Flex=Bike.Simulation.s.flex,Wear=Bike.Simulation.wear;
    if(FMath::Abs(Flex-Shop.LastFlex)<.003 && FMath::Abs(Wear-Shop.LastWear)<.001)return;
    Shop.LastFlex=Flex;Shop.LastWear=Wear;
    for(auto& Piece:Shop.Slices)if(Piece.Rest.Num()){
        TArray<FVector> Points=Piece.Rest;
        for(auto& P:Points){
            double W=rl::smooth((9.-P.X)/34.)*rl::smooth((P.Z-88.)/10.);
            P.X+=W*(1.8*Flex+Wear*(5.4+.22*std::sin(5.*P.Y)));
            P.Z+=W*4.2*Flex;
            P.Y*=1.-.18*W*Wear;
        }
        Piece.Mesh->UpdateMeshSection(Piece.Index,Points,TArray<FVector>(),TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
    }
}
FString FWorkshop::ColorName()const{return Swatch<0?(Swatch==-1?TEXT("Заводской"):TEXT("Свой цвет")):Swatch<32?Chips[Swatch].Name:TEXT("Спектр");}
void FWorkshop::Select(int NewPart,int Bike){
    Part=(NewPart+13)%13;Wide=false;Zoom=1;
    FColor C=Current[Bike].Paint[Part];
    Swatch=C.A?-2:-1;
    for(int I=0;I<160;++I)if(C==StudioColor(I))Swatch=I;
    if(C.A){
        auto HSV=FLinearColor(C.R/255.f,C.G/255.f,C.B/255.f).LinearRGBToHSV();
        if(HSV.G>.001f)Hue=HSV.R;
        Sat=HSV.G;Light=HSV.B;
    }
}
void FWorkshop::Focus(int Bike,float Dt){
    const double L=rl::spec(Bike).base*100.,Z=Bike==0?24.:32.,H=Bike==0?78.:Bike==1?93.:82.;
    const FVector Centers[]={{Bike?82.:101.,0,H},{56,0,58},{L,0,Z},{L,0,Z},{L-30,0,H+32},{-29,0,Bike?98.:70.},{Bike?57.:-11.,0,Bike?41.:60.},{Bike?50.:20.,0,H},{L,0,Bike==1?89.:Z+22},{80,0,55},{L-7,0,Z+22},{20,0,Bike==1?78.:38.},{Bike?74.:108.,0,H+4}};
    const float Distance[]={209,183,145,98,148,132,110,149,155,167,155,170,174};
    const bool Full=Wide||Library||Tool==1;
    double A=Dt<=0?1.:1.-std::exp(-10.*Dt);
    Aim+=( (Full?FVector(61,0,75):Centers[Part])-Aim)*A;
    Depth+=((Full?319.:Distance[Part])*Zoom-Depth)*A;
}
