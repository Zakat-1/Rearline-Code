#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
class UAudioComponent;
class USoundWave;
#include "RearlineAudioComponent.generated.h"

UCLASS()
class REARLINE_API URearlineAudioComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    void SetupSound();
    void SelectExhaust(bool bScooter);
    void UpdateSound(bool bLanded, bool bCrash);
    void PauseAudio(bool Pause);
    void OnUpshift(int PreviousGear);
    void OnRailContact(unsigned OldTouches);
    int JogCount() const { return Jog.Num(); }
    int LoopCount() const { return Loops.Num(); }
    FString LoopName(int Index) const;
private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UAudioComponent>> Loops;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundWave>> Impacts;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundWave>> Jog;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USoundWave>> Motorcycle;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Overrun;
    double PipeLoad=0;
    TWeakObjectPtr<UAudioComponent> FX[4];
    TWeakObjectPtr<UAudioComponent> TyreAudio;
    double SoundRev=0, GrindGain=0;
};
