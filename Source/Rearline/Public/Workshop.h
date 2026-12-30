#pragma once
#include "CoreMinimal.h"
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FVinyl {
    int Mesh=0,Art=0;
    FVector Center=FVector::ZeroVector, Normal=FVector::UpVector, Right=FVector::RightVector;
    float Width=30,Angle=0;
    FColor Ink=FColor::White;
    FString Encode()const;
    bool Read(const FString& Value);
};
struct FFinishSpec {
    TArray<FVinyl> Layers;
    int Kit=0;
    bool Rail=true;
    FColor Paint[13]{};
    FString Encode()const{
        FString Text=Rail?TEXT("1"):TEXT("0");
        for(auto C:Paint)Text+=C.ToHex();
        if(Kit || Layers.Num()){
            Text+=FString::Printf(TEXT("|%d"),Kit);
            for(const auto& Layer:Layers)Text+=TEXT("|")+Layer.Encode();
        }
        return Text;
    }
    void Decode(const FString& Text){
        if(Text.Len()<105)return;
        Kit=0;Layers.Reset();
        TArray<FString> Fields;
        Text.ParseIntoArray(Fields,TEXT("|"),false);
        if(Fields.Num()>1)Kit=FMath::Clamp(FCString::Atoi(*Fields[1]),0,12);
        for(int I=2;I<Fields.Num()&&Layers.Num()<24;I++){
            FVinyl V;if(V.Read(Fields[I]))Layers.Add(V);
        }
        Rail=Text[0]=='1';
        for(int I=0;I<13;++I)Paint[I]=FColor::FromHex(Text.Mid(1+8*I,8));
    }
};
struct FWorkshop {
    struct FSlice {
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        int Index=0, Group=0;
        TWeakObjectPtr<UMaterialInterface> Original;
        TWeakObjectPtr<UMaterialInstanceDynamic> Color;
        TArray<FVector> Rest;
    };
    FFinishSpec Current[3];
    TArray<FSlice> Slices;
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> Pieces;
    TArray<FString> Names[3];
    int Sheet=0,Tool=0,Art=0,Selected=-1,Palette=0,Preview=-1,KitHover=-1;
    float Elevation=.29f;
    FVinyl Brush;
    bool Aiming=false;
    int Part=0,Slot=0,Editing=0;
    FString Draft;
    bool Library=false,Wide=false;
    int Swatch=-1,Drag=0,Hover=-1;
    float Hue=211,Sat=.85f,Light=.95f,Zoom=1;
    FVector Aim=FVector(65,0,66);
    float Depth=355;
    void Select(int NewPart,int Bike);
    void Focus(int Bike,float Dt);
    FString ColorName() const;
    double LastFlex=-1,LastWear=-1;
    void Config(bool Write);
    void Save(int Id,int Action);
};
