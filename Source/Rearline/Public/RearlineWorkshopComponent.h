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
private:
    FWorkshop Shop;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> RailMaterial;
};
