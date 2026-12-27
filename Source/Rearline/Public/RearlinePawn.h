#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Walk.h"
#include "Workshop.h"
#include "RearlinePawn.generated.h"

class UProceduralMeshComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UMaterialInterface;
class UAudioComponent;
class USoundWave;

UCLASS(Blueprintable)
class REARLINE_API ARearlinePawn : public APawn
{
    GENERATED_BODY()
public:
    ARearlinePawn();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rearline")
    TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rearline")
    bool bStartOnScooter = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rearline", meta=(ClampMin="0.4",ClampMax="2.0"))
    float InputResponse = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rearline", meta=(ClampMin="45",ClampMax="95"))
    float FieldOfView = 66.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Rearline", meta=(ClampMin="0",ClampMax="1"))
    float HorizonStability = .82f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline")
    float SpeedKmh = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline")
    float LiftDegrees = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline")
    float BalanceDegrees = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Rearline")
    bool bHideInstruments = false;

    UFUNCTION(BlueprintCallable, Category="Rearline")
    void RestartRide(bool bScooter);
    UFUNCTION(BlueprintCallable, Category="Rearline")
    void NextCamera();
    UFUNCTION(BlueprintCallable, Category="Rearline")
    void ApplyQuality(int32 Level);
    UPROPERTY(BlueprintReadOnly, Category="Rearline")
    int32 GraphicsLevel = -1;
    UFUNCTION(BlueprintImplementableEvent, Category="Rearline")
    void OnWheelieEnded(float Seconds, float Meters, float PeakAngle);
    UFUNCTION(BlueprintImplementableEvent, Category="Rearline")
    void OnCrash(bool bBoundary);
    const rl::Ride& GetRide() const { return Simulation; }
    bool IsInspecting() const { return View.inspect; }

private:
    friend class ARearlineHUD;
    enum class Panel { Ride, Home, Garage, Display, Control, Audio, Quit, Keys, Extra, Video, Paint };
    Panel Page=Panel::Ride;
    int32 Row=0, BikeId=0, BeforeBike=0, ReviewFrame=-1;
    rl::Ride BeforeRide;
    rl::View BeforeView;
    float Motor=1.f, Wind=1.f, Hits=1.f, Blur=.14f, Look=1.f;
    float PointerX=-1.f,PointerY=-1.f;
    bool Tips=true, Minimal=false, Listening=false;
    float DeadZone=.13f, Curve=1.35f, GarageYaw=.99f, GarageDistance=4.2f;
    int KeyGroup=0;
    TMap<FKey,FKey> Rebind;
    FKey Binding(FKey Action) const;
    FString BindingLabel(FKey Action) const;
    void StoreOptions(bool Write);
    void ShowPanel(Panel Target);
    void Adjust(int Direction);
    void Accept();
    void Back();
    void Preview();
    void PauseAudio(bool Pause);
    bool MenuInput(APlayerController* PC,float Dt);
    TArray<FString> Rows() const;
    FString RowValue(int I) const;
    FString Label() const;
    // Registered subcomponents are owned by the pawn. Keep the lookup out of BP serialization.
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Imported;
    bool ImportedActive=false;
    void LoadYamaha();
    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Parts;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> ModelParts;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Gear;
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
    void SelectExhaust(bool bScooter);
    int32 TestFrame = -1;
    int32 StudioFrame = -1;
    int32 PerfFrame = -1;
    double AudioCheckTime = -1.;
    double LastSample=0;
    TArray<double> FrameTimes;
    void SetupTrack();
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> Flecks;
    TWeakObjectPtr<UProceduralMeshComponent> Plume;
    TWeakObjectPtr<UAudioComponent> TyreAudio;
    struct FPuff { rl::Vec Origin, Drift; double Born,Strength,Seed; };
    TArray<FPuff> Puffs;
    double NextCloud=0;
    int32 DriveFrame=-1;
    void UpdateSmoke();
    void UpdateScrape();
    void SetupGear();
    void UpdateGear();
    void SetupSound();
    void UpdateSound(bool bLanded, bool bCrash);
    bool bDetailedScooter = false;
    TArray<FVector> UpdatePositions;
    TArray<FVector> UpdateNormals;
    FWorkshop Shop;
    int Audit=-1;
    void BuildFinish();
    void PaintFinish();
    void FlexTail();
    rl::Walk Walker,Parked;
    TWeakObjectPtr<UAudioComponent> FX[4];
    double SoundRev=0,SmokeAge=0,GrindGain=0;
    rl::Ride Simulation;
    rl::Scene Geometry;
    rl::View View;
    rl::Camera CameraState;
    bool bSlowTime = false;
    void Upload(int32 Part);
    void UpdateGeometry(int32 Part);
    void LoadScooter();
    void Pose(float DeltaSeconds);

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rearline|Walk")
    TObjectPtr<USkeletalMeshComponent> WalkerMesh;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Rearline|Walk")
    float WalkerMeshYawOffset = -90.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Rearline|Walk")
    float WalkerMeshZOffset = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rearline|Audio")
    TArray<TObjectPtr<USoundWave>> FootstepSounds;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rearline|Audio")
    TObjectPtr<USoundWave> JumpSound;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Rearline|Audio")
    TObjectPtr<USoundWave> LandSound;
};

UCLASS()
class REARLINE_API ARearlineHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS()
class REARLINE_API ARearlineMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARearlineMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};
