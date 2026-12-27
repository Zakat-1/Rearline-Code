#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "WalkerAnimInstance.generated.h"

namespace rl { struct Walk; }

UCLASS(Blueprintable, BlueprintType)
class REARLINE_API URearlineWalkerAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    void SyncFromWalk(const rl::Walk& Walker, float DeltaSeconds);

    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    float GroundSpeed = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    FVector Velocity = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    float Direction = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    float TurnRate = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    float VerticalVelocity = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bIsMoving = false;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bIsRunning = false;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bIsSprinting = false;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bIsCrouching = false;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    float CrouchAlpha = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bIsAirborne = false;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bJustJumped = false;
    UPROPERTY(BlueprintReadOnly, Category="Rearline|Walk")
    bool bJustLanded = false;
};
