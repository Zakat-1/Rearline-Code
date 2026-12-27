#include "KismetProceduralMeshLibrary.h"
#include "StaticMeshResources.h"
namespace {
const TCHAR* FinishNames[]={TEXT("Пластик"),TEXT("Рама"),TEXT("Диски"),TEXT("Ступицы"),TEXT("Руль"),TEXT("Бугель"),TEXT("Подножки"),TEXT("Сиденье"),TEXT("Крылья"),TEXT("Защита"),TEXT("Вилка"),TEXT("Выхлоп"),TEXT("Акцент")};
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
            Names[I].RemoveAll([](const FString& Entry){return Entry.Len()<107||Entry[105]!='_';});
        }
    }
    if(Write)GConfig->Flush(false,GGameUserSettingsIni);
}
void FWorkshop::Save(int Id,int Action){
    auto& Items=Names[Id];
    if(Action==6 && !Draft.IsEmpty()){
        Items.Add(Current[Id].Encode()+TEXT("_")+Draft);Slot=Items.Num()-1;
    }else if(Items.IsValidIndex(Slot)){
        if(Action==7)Current[Id].Decode(Items[Slot].Left(105));
        if(Action==8 && !Draft.IsEmpty())Items[Slot]=Items[Slot].Left(106)+Draft;
        if(Action==9){Items.RemoveAt(Slot);Slot=0;}
    }
    Config(true);
}
void ARearlinePawn::BuildFinish(){
    for(auto M:Shop.Pieces)if(M.IsValid())M->DestroyComponent();
    Shop.Pieces.Reset();Shop.Slices.Reset();Shop.LastFlex=-1;
    const auto& Spec=Shop.Current[BikeId];
    bool Custom=!Spec.Rail;
    for(auto C:Spec.Paint)Custom|=C.A>0;
    if(!Custom && Page!=Panel::Paint)return;
    for(int PartId=rl::Chassis;PartId<=(BikeId?rl::FrontWheel:rl::Moving);++PartId){
        UStaticMeshComponent* Obj=BikeId?(ImportedActive?Imported[(BikeId-1)*5+PartId-1].Get():nullptr):(bDetailedScooter?ModelParts[PartId].Get():nullptr);
        if(!Obj||!Obj->GetStaticMesh())continue;
        UStaticMesh* Asset=Obj->GetStaticMesh();
        if(!Asset->bAllowCPUAccess||!Asset->GetRenderData())continue;
        UProceduralMeshComponent* Mesh=NewObject<UProceduralMeshComponent>(this);
        Mesh->SetupAttachment(Parts[PartId]);Mesh->SetRelativeTransform(Obj->GetRelativeTransform());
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
            if(BikeId){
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
                int A=BikeId?Root(Tri[K]):0;
                FVector Center=BikeId?Bounds[A].GetCenter():(V[Tri[K]]+V[Tri[K+1]]+V[Tri[K+2]])/3.;
                int G=PaintGroup(BikeId,PartId,Name,Center);
                if(BikeId && (PartId==rl::FrontWheel||PartId==rl::RearWheel)){
                    double Rim=BikeId==2?24.8:(PartId==rl::FrontWheel?29.:26.);
                    if(BikeId==2)G=Name.EndsWith(TEXT("42M"))?(Outer[A]<8.?3:2):Outer[A]<7.?3:-1;
                    else G=Outer[A]>Rim?-1:Outer[A]<9.?3:Outer[A]<17.?-1:2;
                }
                if(BikeId==1 && PartId==rl::Chassis){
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
                if(BikeId==1&&PartId==rl::Steering&&Center.X>130.&&Center.Z<105.)G=8;
                if(BikeId==2 && PartId==rl::Chassis){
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
                    if(BikeId==1&&PartId==rl::Chassis&&G==8)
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
    UE_LOG(LogTemp,Display,TEXT("FINISH bike=%d slices=%d rail=%d mask=%x"),BikeId,Shop.Slices.Num(),Spec.Rail,Mask);
    PaintFinish();
}
void ARearlinePawn::PaintFinish(){
    auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Refinish.M_Refinish"));
    if(!Mat)return;
    auto& Spec=Shop.Current[BikeId];
    for(auto& Piece:Shop.Slices){
        int G=Piece.Group;
        auto C=Spec.Paint[G];
        if(!C.A){Piece.Mesh->SetMaterial(Piece.Index,Piece.Original.Get());continue;}
        if(!Piece.Color.IsValid())Piece.Color=UMaterialInstanceDynamic::Create(Mat,this);
        Piece.Color->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(C));
        Piece.Color->SetScalarParameterValue(TEXT("Metal"),G==7?0.f:G==0||G==8||G==9||G==12?.21f:.78f);
        Piece.Color->SetScalarParameterValue(TEXT("Finish"),G==7?.72f:.26f);
        Piece.Mesh->SetMaterial(Piece.Index,Piece.Color.Get());
    }
    if(BikeId && Spec.Rail){
        if(Spec.Paint[5].A){
            auto* Tube=UMaterialInstanceDynamic::Create(Mat,this);
            Tube->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(Spec.Paint[5]));
            Parts[rl::Chassis]->SetMaterial(0,Tube);
        }else Parts[rl::Chassis]->SetMaterial(0,Surface);
    }
}
void ARearlinePawn::FlexTail(){
    if(BikeId!=1||Simulation.rail)return;
    double Flex=Simulation.s.flex,Wear=Simulation.wear;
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
namespace {
struct FChip { uint32 RGB;const TCHAR* Name; FColor Value()const{return FColor(RGB>>16,(RGB>>8)&255,RGB&255,255);} };
const FChip Chips[]={
{0xf6f7f2,TEXT("Фарфор")},{0xc7d0de,TEXT("Серебро")},{0x808990,TEXT("Титан")},{0x464f58,TEXT("Графит")},{0x171b23,TEXT("Уголь")},{0x050608,TEXT("Чёрный")},{0x937461,TEXT("Бронза")},{0xe9c581,TEXT("Шампань")},
{0x921e3a,TEXT("Вишня")},{0xe21a36,TEXT("Рубин")},{0xff4332,TEXT("Коралл")},{0xff700d,TEXT("Апельсин")},{0xffaa09,TEXT("Янтарь")},{0xffdc27,TEXT("Лимон")},{0xc5f436,TEXT("Лайм")},{0x45ce6e,TEXT("Зелёный")},
{0x075542,TEXT("Малахит")},{0x02af84,TEXT("Нефрит")},{0x1de4d9,TEXT("Бирюза")},{0x67ccff,TEXT("Лёд")},{0x0689f0,TEXT("Лазурь")},{0x1644ef,TEXT("Кобальт")},{0x17247a,TEXT("Индиго")},{0x131936,TEXT("Полночь")},
{0x512588,TEXT("Слива")},{0x8138ed,TEXT("Аметист")},{0xb59af4,TEXT("Лаванда")},{0xe331d8,TEXT("Орхидея")},{0xfc347f,TEXT("Фуксия")},{0xff9fa7,TEXT("Сакура")},{0xd8b898,TEXT("Песок")},{0x68764d,TEXT("Хаки")}};
FColor MixPaint(float H,float S,float V){
    return FLinearColor(H,S,V,1).HSVToLinearRGB().ToFColor(false);
}
}
FString FWorkshop::ColorName()const{return Swatch<0?(Swatch==-1?TEXT("Заводской"):TEXT("Свой цвет")):Chips[Swatch].Name;}
void FWorkshop::Select(int NewPart,int Bike){
    Part=(NewPart+13)%13;Wide=false;Zoom=1;
    FColor C=Current[Bike].Paint[Part];
    Swatch=C.A?-2:-1;
    for(int I=0;I<32;++I)if(C==Chips[I].Value())Swatch=I;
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
    const bool Full=Wide||Library;
    double A=Dt<=0?1.:1.-std::exp(-10.*Dt);
    Aim+=( (Full?FVector(61,0,75):Centers[Part])-Aim)*A;
    Depth+=((Full?341.:Distance[Part])*Zoom-Depth)*A;
}
