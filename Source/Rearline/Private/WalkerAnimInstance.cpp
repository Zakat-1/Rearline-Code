#include "WalkerAnimInstance.h"
#include "Walk.h"

void URearlineWalkerAnimInstance::SyncFromWalk(const rl::Walk& Walker, float DeltaSeconds)
{
    GroundSpeed = float(Walker.vel.len() * 100.);
    VerticalVelocity = float(Walker.vertical * 100.);
    Velocity = FVector(Walker.vel.x * 100., Walker.vel.y * 100., VerticalVelocity);
    bIsMoving = GroundSpeed > 12.f; // Same threshold as Walk::stride.
    Direction = GroundSpeed > KINDA_SMALL_NUMBER
        ? float(FMath::RadiansToDegrees(rl::Walk::angle(std::atan2(Walker.vel.y, Walker.vel.x) - Walker.facingYaw)))
        : 0.f;
    // Walk already smooths angular velocity at the simulation tick rate.
    TurnRate = float(FMath::RadiansToDegrees(Walker.pivot));
    bIsRunning = Walker.state == rl::Walk::State::Run;
    bIsSprinting = Walker.state == rl::Walk::State::Sprint;
    bIsCrouching = Walker.isCrouched;
    CrouchAlpha = float(Walker.crouchBlend);
    bIsAirborne = Walker.airborne();
    bJustJumped = DeltaSeconds > 0.f && (Walker.events & 4) != 0;
    bJustLanded = DeltaSeconds > 0.f && (Walker.events & 8) != 0;
}
