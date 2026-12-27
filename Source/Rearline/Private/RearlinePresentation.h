#pragma once
#include "RideMath.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

inline FVector ToEngine(rl::Vec V) { return FVector(V.x,V.y,V.z); }
// Presentation only. All positions, contact state and wheel speeds come from rl::Ride.
inline void CheckSportMaterials(UStaticMeshComponent* Piece)
{
    const auto& Slots=Piece->GetStaticMesh()->GetStaticMaterials();
    int32 Bound=0;
    for(int32 I=0;I<Slots.Num();++I){
        const FString Key=Slots[I].MaterialSlotName.ToString();
        const bool Finished=Key.StartsWith(TEXT("RL_"));
        const FString Name=(Finished?TEXT("M_"):TEXT("MI_"))+Key;
        if(!Piece->GetMaterial(I) || Piece->GetMaterial(I)->GetName()!=Name){
            const FString Path=FString::Printf(TEXT("/Game/Rearline/%s/%s.%s"),Finished?TEXT("Finish"):TEXT("S01"),*Name,*Name);
            if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,*Path))Piece->SetMaterial(I,Mat);
        }
        if(Piece->GetMaterial(I) && Piece->GetMaterial(I)->GetName()==Name)++Bound;
    }
    UE_LOG(LogTemp,Display,TEXT("REARLINE_FINISH %s bound=%d missing=%d"),*Piece->GetStaticMesh()->GetName(),Bound,Slots.Num()-Bound);
}
