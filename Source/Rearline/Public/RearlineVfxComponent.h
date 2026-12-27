#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RideMath.h"
class UProceduralMeshComponent;
#include "RearlineVfxComponent.generated.h"

UCLASS()
class REARLINE_API URearlineVfxComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    void SetupTrack();
    void ResetSmoke() { Puffs.Reset(); NextCloud=0; SmokeAge=0; }
    void UpdateSmoke();
    void UpdateScrape();
    int PuffCount() const { return Puffs.Num(); }
private:
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> Flecks;
    TWeakObjectPtr<UProceduralMeshComponent> Plume;
    struct FPuff { rl::Vec Origin, Drift; double Born,Strength,Seed; };
    TArray<FPuff> Puffs;
    double NextCloud=0;
    double SmokeAge=0;
};
