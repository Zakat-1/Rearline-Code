#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ride.h"
struct FMinimalViewInfo;
#include "RearlineQaComponent.generated.h"

UCLASS()
class REARLINE_API URearlineQaComponent : public UActorComponent
{
    GENERATED_BODY()
#if !UE_BUILD_SHIPPING
public:
    void Configure();
    // Unset delegates to the player's menu. Otherwise the value decides whether to end the frame.
    TOptional<bool> BeforeMenu(APlayerController* PC, float DeltaSeconds);
    bool BeforeInput(APlayerController* PC);
    void OverrideControls(APlayerController* PC, float DeltaSeconds, rl::Input& Controls);
    void AfterPose();
    void ApplyCamera(FMinimalViewInfo& OutResult) const;
private:
    int32 WalkFrame=-1;
    int32 MountFrame=-1;
    void ReviewMount(APlayerController* PC);
    int32 Audit=-1, DriveFrame=-1, ReviewFrame=-1;
    bool bCastReview=false, bDragReview=false;
    int32 TestFrame = -1;
    int32 StudioFrame = -1;
    int32 PerfFrame = -1;
    double AudioCheckTime = -1.;
    double LastSample=0;
    TArray<double> FrameTimes;
#endif
};
