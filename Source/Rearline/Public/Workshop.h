#pragma once
#include "CoreMinimal.h"
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FFinishSpec {
    bool Rail=true;
    FColor Paint[13]{};
    FString Encode()const{
        FString Text=Rail?TEXT("1"):TEXT("0");
        for(auto C:Paint)Text+=C.ToHex();
        return Text;
    }
    void Decode(const FString& Text){
        if(Text.Len()!=105)return;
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
