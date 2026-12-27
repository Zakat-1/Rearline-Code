#include "RearlineAudioComponent.h"
#include "RearlinePawn.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"

void URearlineAudioComponent::SetupSound()
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    auto LoadBank=[](const TCHAR* Name){
        FString Path=FString::Printf(TEXT("/Game/Rearline/Drive/%s.%s"),Name,Name);
        return LoadObject<USoundWave>(nullptr,*Path);
    };
    Jog.Add(LoadObject<USoundWave>(nullptr,TEXT("/Game/Rearline/Jog/JogIdle.JogIdle")));
    for(const TCHAR* Name:{TEXT("StreetLow"),TEXT("StreetPipe"),TEXT("StreetPeak"),TEXT("StreetCoast")})
        Jog.Add(LoadBank(Name));
    for(const TCHAR* Name:{TEXT("YZ0"),TEXT("YZ1"),TEXT("YZ2"),TEXT("YZ3"),TEXT("YZCoast"),
                           TEXT("MT0"),TEXT("MT1"),TEXT("MT2"),TEXT("MT3"),TEXT("MTCoast"),TEXT("MTShift")})
        Motorcycle.Add(LoadBank(Name));
    int Index=0;
    for(const TCHAR* Name:{TEXT("YZCut"),TEXT("Pulse"),TEXT("RailGrind"),TEXT("TailRub")}){
        auto* A=NewObject<UAudioComponent>(GetOwner());
        A->SetupAttachment(Bike.Parts[rl::Chassis]);A->SetAutoActivate(false);
        A->SetSound(LoadBank(Name));A->SetVolumeMultiplier(.00001f);A->RegisterComponent();A->Play();
        FX[Index++]=A;
    }
    TyreAudio=NewObject<UAudioComponent>(GetOwner());
    TyreAudio->SetupAttachment(Bike.Parts[rl::Chassis]);
    TyreAudio->SetAutoActivate(false);
    TyreAudio->SetSound(LoadBank(TEXT("TyreSpin")));
    TyreAudio->SetVolumeMultiplier(.0001f);
    TyreAudio->RegisterComponent();
    TyreAudio->Play();
    if(Jog.Num()==5){
        Overrun=NewObject<UAudioComponent>(GetOwner());
        Overrun->SetupAttachment(Bike.Parts[rl::Moving]);
        Overrun->SetAutoActivate(false);
        Overrun->SetSound(Jog[4]);
        Overrun->SetVolumeMultiplier(.001f);
        Overrun->RegisterComponent();
    }
    for(const TCHAR* Name:{TEXT("Engine1760"),TEXT("Engine4200"),TEXT("Engine6920"),TEXT("Engine8940"),TEXT("Air"),TEXT("Road"),TEXT("Touchdown"),TEXT("Slide")}){
        FString Path=FString::Printf(TEXT("/Game/Rearline/Audio/%s.%s"),Name,Name);
        USoundWave* Wave=LoadObject<USoundWave>(nullptr,*Path);
        if(!Wave)return;
        if(Loops.Num()==6){Impacts.Add(Wave);continue;}

        auto* Audio=NewObject<UAudioComponent>(GetOwner());
        Audio->SetupAttachment(Bike.Parts[rl::Chassis]);
        Audio->SetAutoActivate(false);
        Audio->SetSound(Wave);
        Audio->SetVolumeMultiplier(.001f);
        Audio->RegisterComponent();
        Audio->Play();
        Loops.Add(Audio);
    }
}
void URearlineAudioComponent::SelectExhaust(bool bScooter){
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    PipeLoad=0;SoundRev=0;GrindGain=0;
    for(auto& F:FX)if(F.IsValid())F->SetVolumeMultiplier(.00001f);
    if(!Overrun || Loops.Num()<4 || Motorcycle.Num()!=11)return;
    for(int32 I=0;I<4;++I){
        auto* Layer=Loops[I].Get();
        USoundWave* Wave=bScooter?Jog[I].Get():Motorcycle[(Bike.BikeId-1)*5+I].Get();
        if(Layer->GetSound()==Wave)continue;
        Layer->Stop();
        Layer->SetSound(Wave);
        Layer->SetVolumeMultiplier(.001f);
        Layer->Play();
    }
    Overrun->Stop();
    Overrun->SetSound(bScooter?Jog[4].Get():Motorcycle[Bike.BikeId*5-1].Get());
    Overrun->SetVolumeMultiplier(.0001f);
    Overrun->Play();
    if(TyreAudio.IsValid())TyreAudio->SetVolumeMultiplier(.0001f);
}
void URearlineAudioComponent::UpdateSound(bool bLanded,bool bCrash)
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(Bike.Walker.active() && Bike.Walker.events){
        const bool Landing=(Bike.Walker.events&8)!=0, Push=(Bike.Walker.events&4)!=0;
        const double Pace=rl::sat(Bike.Walker.vel.len()/5.85);
        const double Vol=Landing?.25*Bike.Walker.impact:Push?.095:.061+.085*Pace;
        USoundWave* Sample=Landing?Bike.LandSound.Get():Push?Bike.JumpSound.Get():nullptr;
        if(!Landing && !Push){
            int32 Count=0;
            for(const auto& Step:Bike.FootstepSounds)
                if(Step && FMath::RandHelper(++Count)==0)Sample=Step.Get();
        }
        if(Sample){
            const float Pitch=Landing||Push?1.f:FMath::FRandRange(.94f,1.06f);
            UGameplayStatics::PlaySound2D(this,Sample,float(Bike.Hits*Vol),Pitch);
        }else if(Impacts.Num()==2){
            const double Pitch=Landing?1.08:Push?1.79:1.55+.18*Pace+((Bike.Walker.events&1)?.055:-.055)+.035*std::sin(Bike.Walker.clock*11.);
            UGameplayStatics::PlaySound2D(this,Impacts[0],float(Bike.Hits*Vol),float(Pitch));
            if(Landing||Push)UGameplayStatics::PlaySound2D(this,Impacts[1],float(Bike.Hits*Vol*.10),1.96f);
        }
    }
    if(Loops.Num()!=6 || Impacts.Num()!=2)return;
    const auto& S=Bike.Simulation.s;
    const double Dt=GetWorld()->GetDeltaSeconds();
    SoundRev=rl::chase(SoundRev>0?SoundRev:S.rpm(),Bike.Walker.active()?1480.:S.rpm(),32.,Dt);
    const double Rev=SoundRev;
    const double Rate=Bike.bSlowTime?.58:1.;
    const double Level=(Bike.Walker.active()?1./(1.+.26*(Bike.Walker.pos-Bike.Walker.anchor(Bike.Simulation)).len()):1.)*(Bike.View.inspect?.12:(Bike.View.mode==1?.86:.62))*(S.crashed?.15:1.);
    const double Anchors[][4]={{1860,5200,7900,10400},{1750,4300,7350,10500},{1350,4200,6720,9840}};
    const double* Keys=Anchors[Bike.BikeId];
    double Demand=S.input.clutch||S.shiftTime>0||Bike.Walker.active()?0.:S.input.throttle;
    PipeLoad=rl::chase(PipeLoad,Demand*(.72+.28*rl::sat(.13*S.accel+.4*S.smoke+.014*S.speed)),Demand>PipeLoad?18.:10.,Dt);
    const double Cut=rl::smooth((Rev/Bike.Simulation.bike().redline-.924)/.065)*PipeLoad;
    const double Grind=rl::sat(S.bar.load/400)*rl::sat(S.bar.slip/6.);
    GrindGain=rl::chase(GrindGain,Grind,Grind>GrindGain?62.:13.,Dt);
    const double Glove=rl::sat(S.palm.load/32.)*rl::sat(S.palm.slip/6.);
    double Amps[]={Bike.BikeId==1?Cut*.79:0.,Bike.BikeId==0?.32*PipeLoad*rl::smooth((Rev-3500)/3000.):0.,Bike.Simulation.rail?GrindGain:0.,(Bike.Simulation.rail?0.:GrindGain)+.28*Glove};
    for(int I=0;I<4;++I)if(FX[I].IsValid()){
        FX[I]->SetVolumeMultiplier(float(.00001+Level*(I<2?Bike.Motor:Bike.Hits)*Amps[I]));
        FX[I]->SetPitchMultiplier(float(Rate*(I<2?rl::clamp(Rev/(I?8300.:10500.),.66,1.35):I==3 && Glove>0?1.44+.18*Glove:.76+rl::sat(S.bar.slip/22.)*.64)));
    }
    const double Coast=rl::smooth((Rev-2200)/2400)*(1.-PipeLoad);
    if(Overrun){
        Overrun->SetPitchMultiplier(float(rl::clamp(Rev/(Bike.BikeId==2?6400.:6100.),.56,1.8)*Rate));
        Overrun->SetVolumeMultiplier(float(Bike.Motor*Level*.56*Coast+.00001));
    }
    if(TyreAudio.IsValid()){
        TyreAudio->SetPitchMultiplier(float((.7+.55*rl::sat(S.wheel[0].slip/26.))*Rate));
        TyreAudio->SetVolumeMultiplier(float(.00001+Bike.Wind*Level*.33*S.smoke));
    }
    for(int32 I=0;I<4;++I){
        const double A=I==0?1.:rl::sat((Rev-Keys[I-1])/(Keys[I]-Keys[I-1]));
        const double B=I==3?1.:rl::sat((Keys[I+1]-Rev)/(Keys[I+1]-Keys[I]));
        Loops[I]->SetPitchMultiplier(float(rl::clamp(Rev/Keys[I],.45,1.75)*Rate));
        const double Gain=std::sqrt(rl::smooth(A)*rl::smooth(B))*(.34+.51*PipeLoad)*(1.-Cut*(Bike.BikeId==1?.76:.36*(1.+std::sin(S.elapsed*(Bike.BikeId==0?94.:134.)))))*(1.-.91*Coast);
        Loops[I]->SetVolumeMultiplier(float(.0005+Bike.Motor*Level*Gain));
    }
    Loops[4]->SetVolumeMultiplier(float(.001+Bike.Wind*Level*.28*rl::sat(S.speed/32)));
    Loops[5]->SetVolumeMultiplier(float(.001+Bike.Wind*Level*.152*rl::sat(S.speed/17)*(S.wheel[0].contact()?1.:0.)));
    if(bCrash || bLanded)UGameplayStatics::PlaySound2D(this,Impacts[bCrash?1:0],Bike.Hits*(bCrash?.57f:.37f),float(Rate));
}
void URearlineAudioComponent::PauseAudio(bool Pause){
    for(auto& F:FX)if(F.IsValid())F->SetPaused(Pause);
    for(auto& L:Loops)if(L)L->SetPaused(Pause);
    if(Overrun)Overrun->SetPaused(Pause);
    if(TyreAudio.IsValid())TyreAudio->SetPaused(Pause);
}

FString URearlineAudioComponent::LoopName(int Index) const
{
    return Loops.IsValidIndex(Index) && Loops[Index] ? GetNameSafe(Loops[Index]->GetSound()) : TEXT("missing");
}

void URearlineAudioComponent::OnUpshift(int PreviousGear)
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(Bike.BikeId==2 && Bike.Simulation.s.gear>PreviousGear && Bike.Simulation.s.input.throttle>.42 &&
       Bike.Simulation.s.rpm()>4800 && Motorcycle.Num()==11)
        UGameplayStatics::PlaySound2D(this,Motorcycle[10],Bike.Motor*.35f,Bike.bSlowTime?.58f:1.f);
}

void URearlineAudioComponent::OnRailContact(unsigned OldTouches)
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(Bike.Simulation.rail && Bike.Simulation.s.bar.touches>OldTouches && Impacts.Num()==2 && Bike.Simulation.s.bar.distance>.001){
        const float Volume=.12f+.24f*float(rl::sat(Bike.Simulation.s.bar.impact/2.5));
        UGameplayStatics::PlaySound2D(this,Impacts[1],Bike.Hits*Volume,Bike.bSlowTime?1.12f:2.1f);
    }
}
