#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Workshop.h"
#include "RearlineWorkshopComponent.generated.h"

UCLASS()
class REARLINE_API URearlineWorkshopComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    FWorkshop& State() { return Shop; }
    const FWorkshop& State() const { return Shop; }
    void BuildFinish();
    void PaintFinish();
    void FlexTail();
    void Studio(bool Enabled);
    void PrintLayers();
    bool AimVinyl(FVector Start,FVector Direction,FVector Right);
    void PreviewPaint(int Swatch,int Kit=-1);
    void DrawBrush(bool Visible);
private:
    TArray<TWeakObjectPtr<USceneComponent>> Room;
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> Prints;
    TWeakObjectPtr<UProceduralMeshComponent> Ghost;
    UProceduralMeshComponent* Project(const FVinyl& Layer,int Pass,bool Pattern=false);
    FWorkshop Shop;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> RailMaterial;
};
