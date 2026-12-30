#include "RearlineQaComponent.h"
#if !UE_BUILD_SHIPPING
#include "RearlinePawn.h"
#include "RearlinePaint.h"
#include "RideContacts.h"
#include "RearlineWorkshopComponent.h"
#include "RearlineAudioComponent.h"
#include "RearlineVfxComponent.h"
#include "RearlinePresentation.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraTypes.h"
#include "UnrealClient.h"
#include "Misc/ConfigCacheIni.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

void URearlineQaComponent::Configure()
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(FParse::Param(FCommandLine::Get(),TEXT("WalkReview"))){ WalkFrame=0;Bike.bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("MountReview"))){ MountFrame=0;Bike.bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("WardrobeSweep"))) { Audit=0;Bike.bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("FitReview"))){ Audit=0;Bike.bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("WorkshopReview"))){ Audit=0;Bike.bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("CircleReview"))) DriveFrame=1000;
    if(FParse::Param(FCommandLine::Get(),TEXT("DriveReview"))) DriveFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("MenuReview"))) ReviewFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlineCheck"))) TestFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlineStudio"))){ StudioFrame=0; Bike.bHideInstruments=true; }
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlinePerf"))) PerfFrame=0;
    if(PerfFrame>=0)Bike.Simulation.assist=rl::Assist::Training;
    if(FParse::Param(FCommandLine::Get(),TEXT("RearlineAudioCheck")))AudioCheckTime=0.;
    bCastReview=FParse::Param(FCommandLine::Get(),TEXT("CastReview"));
    bDragReview=FParse::Param(FCommandLine::Get(),TEXT("DragReview"));
}

void URearlineQaComponent::ReviewMount(APlayerController* PC)
{
    auto& Bike=*CastChecked<ARearlinePawn>(GetOwner());
    constexpr int Frames=246;
    const int Case=MountFrame/Frames, F=MountFrame++%Frames;
    if(Case>=9){UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);return;}
    auto& W=Bike.Walker;
    if(F==0){
        Bike.BikeId=Case%3;
        Bike.RiderChoice=Case/3;
        if(!Bike.LoadRider(Bike.RiderChoice))UE_LOG(LogTemp,Error,TEXT("RIDER_LOAD_FAILED"));
        Bike.RestartRide(!Bike.BikeId);
        Bike.Simulation.advance(1.46,rl::Input{});
        W.toggle(Bike.Simulation);
    }
    if(F==120)W.toggle(Bike.Simulation);
    const double Before=W.blend;
    W.step(Bike.Simulation,1./60.,0,0,0,false,false);
    Bike.Pose(1.f/60.f);
    for(double Mark:{.29,.50,.71}){
        if((Before<Mark && W.blend>=Mark)||(Before>Mark && W.blend<=Mark)){
            UE_LOG(LogTemp,Display,TEXT("MOUNT_QA bike=%d rider=%d out=%d blend=%.3f"),Bike.BikeId,Bike.LoadedRider,W.out,W.blend);
            FScreenshotRequest::RequestScreenshot(false);
        }
    }
    if(F==Frames-1 && W.active())UE_LOG(LogTemp,Error,TEXT("MOUNT_INCOMPLETE"));
}

TOptional<bool> URearlineQaComponent::BeforeMenu(APlayerController* PC, float DeltaSeconds)
{
    if(MountFrame>=0){ReviewMount(PC);return true;}
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(WalkFrame>=0){
        const int F=WalkFrame%420,Choice=WalkFrame++/420;
        if(Choice>=3){UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);return true;}
        auto& W=Bike.Walker;
        if(!F){
            // This audit compares the stock skeletal skin to the mannequin.
            // A saved custom outfit selects the separate procedural rig.
            for(int& Item:Bike.Outfit[Choice])Item=0;
            Bike.RiderChoice=Choice;
            if(!Bike.LoadRider(Choice))UE_LOG(LogTemp,Error,TEXT("RIDER_LOAD_FAILED"));
            Bike.RestartRide(!Bike.BikeId);
            W.toggle(Bike.Simulation);
            for(int I=0;I<115;++I)W.step(Bike.Simulation,1./60.,0,0,0,false,false);
        }
        if(F>0){
            const auto* Body=Bike.WalkerBody.Get();
            if(!Body||!Body->IsVisible()||Bike.BoundRider!=Choice||Bike.WalkerMesh->IsVisible()){
                UE_LOG(LogTemp,Error,TEXT("BODY_QA_FAILED rider=%d frame=%d"),Choice,F);
            }else{
                const auto& Source=Bike.WalkerMesh->GetComponentSpaceTransforms();
                const auto& Skin=Body->GetComponentSpaceTransforms();
                int32 Matched=0;
                for(int32 I=0;I<Skin.Num();++I)
                    if(Source.IsValidIndex(I)&&Skin[I].Equals(Source[I],.001))++Matched;
                auto Loc=[&](const TCHAR* Name){return Skin[Body->GetBoneIndex(Name)].GetTranslation();};
                const auto Hip=Loc(TEXT("pelvis"));
                UE_LOG(LogTemp,Display,TEXT("BODY_QA rider=%d frame=%d weight=%.2f hip=%.4f head=%.4f elbow=%.4f foot=%.4f crouch=%.2f air=%d bones=%d matched=%d"),
                    Choice,F,Bike.WalkerPose.Weight,Hip.Z,Loc(TEXT("head")).Z,Loc(TEXT("lowerarm_l")).Y-Hip.Y,
                    Loc(TEXT("foot_l")).Y-Hip.Y,W.crouchBlend,W.airborne(),Skin.Num(),Matched);
            }
        }
        W.step(Bike.Simulation,1./60.,(F>=45&&F<265)||F>=350?1.:0.,0,0,F>=120&&F<265,F==201,F>=165&&F<265,F==304);
        Bike.Pose(1.f/60.f);
        if(F==40||F==94||F==158||F==193||F==218||F==249||F==282||F==344||F==399||
           (Choice==1&&(F==12||F==22||F==32)))
            FScreenshotRequest::RequestScreenshot(false);
        return true;
    }
    auto& Shop=Bike.Workshop->State();
    if(Audit>=0){
        // Baseline must use stock meshes even if a player saved a custom outfit.
        // Tests 60-68 equip and validate the separate procedural render path.
        if(!Audit)for(auto& Set:Bike.Outfit)for(int& Item:Set)Item=0;
        if(FParse::Param(FCommandLine::Get(),TEXT("WardrobeSweep"))){
            // Exercise every shoe / trouser / top combination on all avatars.
            // Cycle the remaining material slots without writing user settings.
            constexpr int PerRider=13*9*5;
            if(Audit>=3*PerRider){
                UE_LOG(LogTemp,Display,TEXT("WARDROBE_DONE %d"),Audit);
                UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
                return true;
            }
            const int Id=Audit/PerRider,Case=Audit%PerRider;
            Bike.Page=ARearlinePawn::Panel::Ride;
            Bike.RiderChoice=Id;
            if(!Case||Case%(13*9)==0){
                Bike.LoadRider(Id);
                Bike.BikeId=(Case/(13*9)+Id)%3;
                Bike.RestartRide(Bike.BikeId==0);
                Bike.Simulation.advance(1.6,{});
            }
            auto& O=Bike.Outfit[Id];
            O[0]=Case/(13*9); O[1]=Case%12;
            O[2]=(Case/13)%9;O[3]=Case%13;
            O[4]=Case%5;O[5]=Case%6;
            Bike.View.mode=5;Bike.View.inspect=false;
            Bike.Pose(DeltaSeconds);
            auto* Mesh=Bike.Parts[rl::Rider].Get();
            const int First=Id?int(Bike.IndexCount):0;
            const auto Valid=[&](int Slot){
                const auto* Section=Mesh->GetProcMeshSection(Slot);
                return Section&&Section->ProcVertexBuffer.Num()>0&&Section->ProcIndexBuffer.Num()>0&&
                       Section->SectionLocalBox.IsValid&&Mesh->GetMaterial(Slot)!=nullptr;
            };
            if(Bike.LoadedRider!=Id||(O[0]&&!Bike.Jersey.IsValid())||
               (O[3]&&!Valid(First))||(O[2]&&!Valid(First+1)))
                UE_LOG(LogTemp,Error,TEXT("WARDROBE_BAD id=%d case=%d"),Id,Case);
            ++Audit;
            return true;
        }
        int Test=Audit/16,F=Audit++%16;
        auto CheckStature=[&](){
            const auto& Body=Bike.Geometry.bones;
            const double Target=rl::anatomy(Bike.LoadedRider).back;
            const double Length=(Body.chest-Body.hip).len();
            UE_LOG(LogTemp,Display,TEXT("STATURE rider=%d bike=%d case=%d length=%.5f target=%.5f"),Bike.LoadedRider,Bike.BikeId,Test,Length,Target);
            if(!FMath::IsFinite(Length)||FMath::Abs(Length-Target)>.001)
                UE_LOG(LogTemp,Error,TEXT("STATURE_FAILED case=%d"),Test);
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("FitReview"))){
            if(Test>=9){UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);return true;}
            const int Id=Test/3;
            if(!F){
                Bike.Page=ARearlinePawn::Panel::Ride;
                Bike.RiderChoice=Id;
                Bike.LoadRider(Id);
                Bike.BikeId=Test%3;
                auto& O=Bike.Outfit[Id];
                O[0]=1+(Id+Bike.BikeId)%3;
                O[1]=Id==0?2:Id==1?3:5;
                O[2]=Id==1?3:2;
                O[3]=Id==0?3:2;
                O[4]=Id?0:3;
                Bike.View.mode=5;Bike.View.inspect=false;
                Bike.RestartRide(Bike.BikeId==0);
                Bike.Simulation.advance(1.6,{});
            }
            Bike.Pose(DeltaSeconds);
            if(F==13){
                CheckStature();
                if(!Bike.Jersey.IsValid()||Bike.PatternNow.Num()!=Bike.PatternRest.Num()||Bike.PatternNow.Num()<10000)
                    UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED fit=%d"),Test);
                FScreenshotRequest::RequestScreenshot(false);
            }
            return true;
        }
        if(Test>=60&&Test<63){
            int Id=Test-60;
            if(!F){
                Bike.RiderChoice=Id;Bike.LoadRider(Id);
                auto& O=Bike.Outfit[Id];O[0]=1+Id;O[1]=Id==1?1:2;O[2]=Id==2?4:1;O[3]=Id==1?2:1;O[4]=Id?0:3;O[5]=Id+1;
                Bike.Page=ARearlinePawn::Panel::Closet;Bike.Row=1;
                TGuardValue<FString> Guard(GGameUserSettingsIni,FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ClosetTest.ini")));
                FConfigFile Empty;GConfig->SetFile(GGameUserSettingsIni,&Empty);
                Bike.StoreOptions(true);for(int& Item:O)Item=0;
                GConfig->UnloadFile(GGameUserSettingsIni);GConfig->LoadFile(GGameUserSettingsIni,&Empty);Bike.StoreOptions(false);
                if(O[0]!=1+Id||O[5]!=Id+1||O[2]!=(Id==2?4:1)||O[3]!=(Id==1?2:1))UE_LOG(LogTemp,Error,TEXT("OUTFIT_SAVE_FAILED"));Bike.GarageYaw=.25f;Bike.View.inspect=false;
                Bike.RestartRide(!Bike.BikeId);
            }
            Bike.Pose(DeltaSeconds);
            if(F==13){
                CheckStature();
                UE_LOG(LogTemp,Display,TEXT("CLOSET_QA rider=%d meshes=%d"),Bike.LoadedRider,Bike.Clothing.Num());
                FScreenshotRequest::RequestScreenshot(false);
            }
            return true;
        }
        if(Test>=63&&Test<69){
            const int Id=(Test-63)%3;
            if(!F){
                Bike.Page=ARearlinePawn::Panel::Ride;Bike.RiderChoice=Id;Bike.LoadRider(Id);
                Bike.BikeId=Id;Bike.View.inspect=false;Bike.View.mode=5;
                Bike.RestartRide(Id==0);
                if(Test>=66){
                    Bike.Walker.toggle(Bike.Simulation);
                    for(int I=0;I<105;I++)Bike.Walker.step(Bike.Simulation,1./60.,0,0,0,false,false);
                }
            }
            if(Test>=66)Bike.Walker.step(Bike.Simulation,1./60.,1,0,0,false,false);
            Bike.Pose(DeltaSeconds);
            if(F==13){
                CheckStature();
                if(!Bike.Parts[rl::Rider]->IsVisible()||!Bike.Jersey.IsValid()||!Bike.Jersey->IsVisible()||
                   Bike.PatternNow.Num()<10000||Bike.PatternNow.Num()!=Bike.PatternRest.Num())
                    UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED rider=%d walking=%d"),Id,Test>=66);
                UE_LOG(LogTemp,Display,TEXT("WEAR_TEST id=%d walk=%d sections=%d"),Id,Test>=66,Bike.Parts[rl::Rider]->GetNumSections());
                FScreenshotRequest::RequestScreenshot(false);
            }
            return true;
        }
        if(Test>=69){UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);return true;}
        int K=Test<48?Test%16:16+(Test-48)%4;
        if(!F){
            Bike.BikeId=Test<48?Test/16:(Test-48)/4;Shop.Current[Bike.BikeId]=FFinishSpec{};
            if(bCastReview){
                int32 Forced=-1;
                FParse::Value(FCommandLine::Get(),TEXT("MatrixRider="),Forced);
                Bike.RiderChoice=Forced>=0&&Forced<3?Forced:K==13?Bike.BikeId:(K==17||K==19)?1:K==18||K==16||K==2?2:0;
                if(!Bike.LoadRider(Bike.RiderChoice))UE_LOG(LogTemp,Error,TEXT("RIDER_LOAD_FAILED"));
            }
            if(K==14){Bike.Page=ARearlinePawn::Panel::Paint;Shop.Current[Bike.BikeId].Paint[0]=FColor::Red;Shop.Current[Bike.BikeId].Paint[2]=FColor::Green;Shop.Current[Bike.BikeId].Rail=false;}
            if(K!=14)Bike.Page=ARearlinePawn::Panel::Ride;
            Bike.View.mode=5;Bike.View.inspect=K==14;Bike.RestartRide(!Bike.BikeId);
            rl::Input U;
            if(K<11)U.stance=rl::Stance(K);
            if(K==16||K==19)U.stance=rl::Stance::CrossKnee;
            if(K==11)U.stance=rl::Stance::SeatStand;
            if(K==12 || K==7){U.stance=rl::Stance::Outrigger;U.side=K==12?1.:-1.;}
            Bike.Simulation.advance(1.46,U);
            if(K==7||K==12){Bike.View.mode=4;Bike.View.azimuth=rl::pi;Bike.View.elevation=.146;Bike.View.distance=3.33;}
            if(K==11||K==16){
                U.throttle=1;U.forward=-1;
                for(int Step=0;Step<760 && Bike.Simulation.s.pitch<(K==16?.795:.53);++Step)Bike.Simulation.advance(rl::Ride::dt,U);
                Bike.View.mode=4;Bike.View.azimuth=K==16?2.91:rl::pi/2;Bike.View.elevation=K==16?.035:.12;Bike.View.distance=K==16?3.4:3.96;
            }
            if(K>=17){
                Bike.Simulation.s.pos.x+=32;
                const auto& S=Bike.Simulation.s;
                for(int Step=0;Step<180;Step++){
                    const double Pitch=S.pitch-.24*rl::dot(S.omega,S.frame().y);
                    const double Goal=Bike.BikeId?.96:.85;
                    U.forward=Pitch<Goal?-1:Pitch>Goal+.08?1:0;
                    U.throttle=Pitch<Goal+.06;U.rear=Pitch>Goal+.10?.6:0;
                    U.reach=K==17 || (K==18 && Step>=130);
                    U.releaseLeft=U.reach && K==17;
                    U.releaseRight=U.reach && K==18;
                    U.steer=K==19&&Step>=130?1.:0.;
                    Bike.Simulation.advance(1./60,U);
                    if(S.palm.load>1. && S.palm.reach==1)break;
                }
                Bike.View.mode=4;Bike.View.azimuth=S.heading+rl::pi+(K==17?.26:K==18?-.32:0.);
                Bike.View.elevation=.13;Bike.View.distance=3.12;
                if(K!=19&&bCastReview){
                    Bike.View.azimuth=S.heading+(K==17?-2.18:2.18);
                    Bike.View.distance=3.5;
                }
                UE_LOG(LogTemp,Display,TEXT("TOUCH model=%d case=%d load=%.3f weave=%.2f"),Bike.BikeId,K,S.palm.load,S.weave);
            }
            if(K<=5 && bDragReview){
                Bike.RestartRide(!Bike.BikeId);
                Bike.Simulation.s.pos.x+=32;
                rl::Input Drag;
                for(int Step=0;Step<165;++Step){
                    const auto& Body=Bike.Simulation.s;
                    const double Pitch=Body.pitch-.24*rl::dot(Body.omega,Body.frame().y);
                    const double Goal=Bike.BikeId?.96:.85;
                    Drag.forward=Pitch<Goal?-1:Pitch>Goal+.08?1:0;
                    Drag.throttle=Pitch<Goal+.06;Drag.rear=Pitch>Goal+.10?.6:0;
                    Drag.reach=Drag.releaseLeft=Step>=130;
                    Bike.Simulation.advance(1./60,Drag);
                    if(Bike.Simulation.s.palm.reach>=K*.2 && Step>=130)break;
                }
                Bike.View.mode=4;Bike.View.azimuth=Bike.Simulation.s.heading-2.75;
                Bike.View.elevation=.28;Bike.View.distance=3.45;
            }
            if(K==13){
                Bike.Walker.toggle(Bike.Simulation);
                const int Extra=FMath::RoundToInt(60.*(rl::Walk::transferTime(Bike.BikeId)-(Bike.BikeId?1.05:.97)));
                for(int I=-Extra;I<110;++I)Bike.Walker.step(Bike.Simulation,1./60.,1,0,0,Bike.BikeId>0,Bike.BikeId==2 && I==82);
                Bike.Walker.camYaw=Bike.Walker.yaw-=1.29;
            }
            if(K==15){
                if(Bike.BikeId==1){Shop.Current[1].Rail=false;Bike.RestartRide(false);}
                U.forward=-1;U.throttle=1;
                for(int Step=0;Step<1000&&Bike.Simulation.s.flex<.73&&Bike.Simulation.s.pitch<1.17;++Step)Bike.Simulation.advance(rl::Ride::dt,U);
                if(Bike.BikeId==1)while(Bike.Simulation.s.elapsed<3 && Bike.Simulation.s.flex<.73)Bike.Simulation.advance(rl::Ride::dt,U);
            }
            if(K==14){
                const int Model=Bike.BikeId;
                auto& Finish=Shop.Current[Model];
                Shop.Select(Model==0?2:Model==1?0:7,Model);
                Shop.Library=false;Shop.Tool=Model;Shop.Wide=true;Bike.GarageYaw=1.21f;Shop.Elevation=.19f;
                const FString Legacy=Finish.Encode();
                FFinishSpec Old;Old.Decode(Legacy);
                bool Valid=Legacy.Len()==105&&Legacy==Old.Encode();
                Bike.Workshop->PreviewPaint(85);
                Valid&=Finish.Encode()==Legacy;
                Bike.Workshop->PreviewPaint(-1);
                Bike.Workshop->PreviewPaint(-1,4);
                Valid&=Finish.Encode()==Legacy;
                Bike.Workshop->PreviewPaint(-1);
                Finish=FFinishSpec{};Finish.Rail=false;Finish.Kit=Model==0?11:Model==1?1:2;
                const FTransform Chassis=Bike.Parts[rl::Chassis]->GetComponentTransform();
                bool Placed=false;
                for(int Z=Model==1?94:74;Z>30&&!Placed;Z-=6)for(int X=14;X<112&&!Placed;X+=11){
                    Placed=Bike.Workshop->AimVinyl(Chassis.TransformPosition(FVector(X,250,Z)),
                        Chassis.TransformVectorNoScale(FVector(0,-1,0)),Chassis.TransformVectorNoScale(FVector(1,0,0)));
                }
                Valid&=Placed;
                if(Placed){
                    for(int Art=0;Art<PrintCount;Art++){
                        Shop.Brush.Art=Art;Shop.Brush.Width=32;Shop.Brush.Angle=Art*3;
                        Bike.Workshop->DrawBrush(true);Valid&=Shop.Aiming;
                    }
                    Shop.Brush.Art=14;Shop.Brush.Angle=0;Shop.Brush.Width=Model?15:23;
                    if(Model==1)Bike.Workshop->AimVinyl(Chassis.TransformPosition(FVector(78,250,94)),Chassis.TransformVectorNoScale(FVector(0,-1,0)),Chassis.TransformVectorNoScale(FVector(1,0,0)));
                    Finish.Layers.Add(Shop.Brush);Shop.Selected=0;
                }
                UE_LOG(LogTemp,Display,TEXT("VINYL_QA bike=%d verified=%d placed=%d"),Model,Valid,Placed);
                Bike.Workshop->PaintFinish();Bike.Workshop->PrintLayers();
                Shop.Focus(Bike.BikeId,0);
                TGuardValue<FString> Guard(GGameUserSettingsIni,FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("WorkshopTest.ini")));
                FConfigFile Empty;
                GConfig->SetFile(GGameUserSettingsIni,&Empty);
                Shop.Names[Bike.BikeId].Reset();
                Shop.Draft=TEXT("GREEN");Shop.Save(Bike.BikeId,6);Shop.Draft=TEXT("TEST");Shop.Save(Bike.BikeId,8);
                GConfig->UnloadFile(GGameUserSettingsIni);GConfig->LoadFile(GGameUserSettingsIni,&Empty);
                FWorkshop Other;Other.Config(false);Other.Current[Bike.BikeId]=FFinishSpec{};Other.Save(Bike.BikeId,7);
                bool Ok=Other.Names[Bike.BikeId].Num()==1 && Other.Names[Bike.BikeId][0].EndsWith(TEXT("_TEST")) && Other.Current[Bike.BikeId].Encode()==Shop.Current[Bike.BikeId].Encode();
                Other.Save(Bike.BikeId,9);Ok&=Other.Names[Bike.BikeId].Num()==0;
                Bike.StoreOptions(true);GConfig->UnloadFile(GGameUserSettingsIni);GConfig->LoadFile(GGameUserSettingsIni,&Empty);Bike.View.mode=1;Bike.StoreOptions(false);
                UE_LOG(LogTemp,Display,TEXT("PRESET_TEST bike=%d valid=%d camera=%d"),Bike.BikeId,Ok,Bike.View.mode);
            }
        }
        Bike.Pose(DeltaSeconds);
        if(F==13){
            if(K==0)CheckStature();
            if(K==13){
                const bool bVisible=Bike.WalkerBody.IsValid() && Bike.WalkerBody->IsVisible()
                    && Bike.BoundRider==Bike.LoadedRider;
                UE_LOG(LogTemp,Display,TEXT("WALKER_QA rider=%d visible=%d mannequin=%d anim=%s"),
                    Bike.LoadedRider,bVisible,Bike.WalkerMesh->IsVisible(),*GetNameSafe(Bike.WalkerMesh->GetAnimInstance()));
            }
            UE_LOG(LogTemp,Display,TEXT("WORKSHOT %d model=%d stance=%d crashed=%d"),Test,Bike.BikeId,K,Bike.Simulation.s.crashed);
            FScreenshotRequest::RequestScreenshot(false);
        }
        return true;
    }
    if(ReviewFrame>=0){
        int F=++ReviewFrame;
        if(F==105)Bike.ShowPanel(ARearlinePawn::Panel::Home);
        if(F==149){Bike.Row=1;Bike.Accept();Bike.Row=1;Bike.Preview();}
        if(F==197){Bike.Row=2;Bike.Preview();}
        if(F==246)Bike.Accept();
        if(F==327){Bike.ShowPanel(ARearlinePawn::Panel::Home);Bike.Row=3;Bike.Accept();}
        if(F==371){Bike.Back();Bike.Row=1;Bike.Accept();Bike.Row=1;Bike.Preview();Bike.Accept();}
        if(F==94||F==144||F==190||F==239||F==320||F==365||F==454){
            UE_LOG(LogTemp,Display,TEXT("MENU_QA frame=%d page=%d bike=%d imported=%d time=%.4f"),F,int(Bike.Page),Bike.BikeId,Bike.ImportedActive,Bike.Simulation.s.elapsed);
            FScreenshotRequest::RequestScreenshot(false);
        }
        if(F==457){
            const auto Time=Bike.Simulation.s.elapsed;
            const auto Speed=Bike.Simulation.s.speed;
            Bike.ShowPanel(ARearlinePawn::Panel::Home);Bike.Row=1;Bike.Accept();Bike.Row=2;Bike.Preview();Bike.Back();
            const bool Restored=Bike.Page==ARearlinePawn::Panel::Home && Bike.BikeId==1 && Bike.ImportedActive && Bike.Simulation.s.elapsed==Time && Bike.Simulation.s.speed==Speed;
            UE_LOG(LogTemp,Display,TEXT("MENU_QA garage_restore=%d"),int(Restored));
            Bike.Back();
        }
        if(F==462){Bike.ShowPanel(ARearlinePawn::Panel::Home);Bike.Row=7;Bike.Accept();Bike.Row=1;Bike.Accept();}
        return Bike.Page!=ARearlinePawn::Panel::Ride;
    }
    return {};
}

bool URearlineQaComponent::BeforeInput(APlayerController* PC)
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    // Verification only. Photographs use the actual unmodified riding pose.
    if(StudioFrame>=0 && ++StudioFrame%72==62)FScreenshotRequest::RequestScreenshot(false);
    if(PerfFrame>=0){
        const double Now=FPlatformTime::Seconds();
        if(PerfFrame>=180)FrameTimes.Add(1000.*(Now-LastSample));
        LastSample=Now;
        if(FrameTimes.Num()==1200){
            double Total=0.;
            for(double Ms:FrameTimes)Total+=Ms;
            FrameTimes.Sort();
            UE_LOG(LogTemp,Display,TEXT("REARLINE_PERF frames=1200 quality=%d avgfps=%.2f medianMs=%.2f p95Ms=%.2f p99Ms=%.2f"),
                Bike.GraphicsLevel,1200000./Total,FrameTimes[599],FrameTimes[1139],FrameTimes[1187]);
            UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
            return true;
        }
        if(PerfFrame==180 || PerfFrame==780)Bike.RestartRide(true);
        if(PerfFrame==440 || PerfFrame==1080){Bike.View.mode=5;Bike.View.intro=0;Bike.View.snap=true;}
        ++PerfFrame;
    }
    if(TestFrame>=0)
    {
        ++TestFrame;
        if(TestFrame==100)Bike.Simulation.assist=rl::Assist::Training;
        if(TestFrame==60 || TestFrame==100) { Bike.View.inspect=!Bike.View.inspect; Bike.View.snap=true; }
        if(TestFrame==148 || TestFrame==418) { Bike.View.mode=5; Bike.View.intro=0; Bike.View.snap=true; }
        if(TestFrame==255) { Bike.View.mode=1; Bike.View.snap=true; }
        if(TestFrame==290) { Bike.View.mode=0; Bike.View.snap=true; }
        if(TestFrame==345) Bike.RestartRide(false);
        if(TestFrame==541 || TestFrame==1101 || TestFrame==1621 || TestFrame==1921 || TestFrame==2191 || TestFrame==2358 || TestFrame==2521){
            Bike.Simulation.assist=TestFrame>=2191 && TestFrame<2521?rl::Assist::Training:rl::Assist::Sport;
            Bike.RestartRide(true);
            Bike.View.mode=5; Bike.View.intro=0; Bike.View.snap=true;
        }
    }
    return false;
}

void URearlineQaComponent::OverrideControls(APlayerController* PC, float DeltaSeconds, rl::Input& Controls)
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(TestFrame>=0)
    {
        Controls={};
        const bool Throttle=(TestFrame>=100 && TestFrame<275) || TestFrame>=380;
        Controls.throttle=Throttle?1.:0.;
        Controls.forward=Throttle?-1.:0.;
        if(TestFrame>=275 && TestFrame<345) {Controls.rear=.25; Controls.stance=rl::Stance::Knee;}
        if(TestFrame>960 && TestFrame<1101){Controls={};Controls.forward=1.;}
        if(TestFrame>1520 && TestFrame<1621)Controls={};
        if(TestFrame>=1621 && TestFrame<2191){
            Controls={};
            if(TestFrame<1746 || (TestFrame>=1921 && TestFrame<2076))Controls.throttle=1;
            else if(TestFrame<1830 || TestFrame>=2076)Controls.front=1;
        }
        if(TestFrame>=2236)Controls.stance=rl::Stance::SplitRack;
        if(TestFrame>=2320)Controls.stance=rl::Stance::SeatRack;
        if(TestFrame>=2358)Controls.stance=TestFrame<2403?rl::Stance::Seat:rl::Stance::SeatStand;
        if(TestFrame>=2521){
            Controls={};
            Controls.throttle=1.;
            if(TestFrame<=3120)Controls.forward=(TestFrame-2521)%120<115?-1.:0.;
            else Controls.forward=1.;
        }
    }
    if(PerfFrame>=0){
        Controls={};
        Controls.throttle=1;
        Controls.forward=-1;
    }
    if(DriveFrame>=1000){
        const int F=++DriveFrame-1000;
        if(F==1 || F==261 || F==521){
            Bike.BikeId=F/260; Bike.RestartRide(Bike.BikeId==0);Bike.View.mode=5;Bike.View.intro=0;Bike.View.snap=true;
            Bike.Simulation.s.pos.x+=32;
        }
        const auto& RunState=Bike.Simulation.s;
        auto Axle=RunState.frame().y;
        auto Side=rl::cross(rl::Z,rl::cross(Axle,rl::Z).unit());
        const double Target=Bike.BikeId==0?.77:Bike.BikeId==1?.99:1.098;
        Controls={};Controls.throttle=1;Controls.side=Controls.steer=1;
        Controls.forward=RunState.pitch-.24*rl::dot(RunState.omega,Side)<Target?-1:0;
        if(F==221||F==481||F==1091){
            UE_LOG(LogTemp,Display,TEXT("CIRCLE_QA bike=%d arc=%.1f foot=%.1f crash=%d"),Bike.BikeId,RunState.arc/rl::deg,RunState.footLoad,RunState.crashed);
            FScreenshotRequest::RequestScreenshot(false);
        }
        if(F>=1100)UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
    }else if(DriveFrame>=0){
        int F=++DriveFrame;
        if(F==1 || F==181 || F==361){
            Bike.BikeId=F/180; Bike.RestartRide(Bike.BikeId==0);Bike.View.mode=5;Bike.View.intro=0;Bike.View.snap=true;
        }
        Controls={};
        if(F%180>=25 && F%180<155){
            Controls.throttle=1;
            Controls.forward=Controls.front=1;
        }
        if(F%180==142){
            UE_LOG(LogTemp,Display,TEXT("DRIVE_QA id=%d gearCount=%d smoke=%.2f particles=%d speed=%.2f wave=%s"),Bike.BikeId,Bike.Simulation.bike().gears,Bike.Simulation.s.smoke,Bike.Vfx->PuffCount(),Bike.Simulation.s.speed,*Bike.Audio->LoopName(2));
            FScreenshotRequest::RequestScreenshot(false);
        }
        if(F==10)UAudioMixerBlueprintLibrary::StartRecordingOutput(this,20.f);
        if(F==530)UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("DriveMix"),TEXT(""));
        if(F==635)UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
    }
    if(AudioCheckTime>=0.){
        // Dedicated sound test. Only record UE's own master submix.
        const double Before=AudioCheckTime;
        AudioCheckTime+=DeltaSeconds;
        const double T=AudioCheckTime;
        if(Before<1. && T>=1.)UAudioMixerBlueprintLibrary::StartRecordingOutput(this,8.f);
        Controls={};
        if((T>=2. && T<3.45) || (T>=4.5 && T<5.8))Controls.throttle=1.;
        if(T>=6.15)Controls.rear=1.;
        if(Before<8.5 && T>=8.5){
            UAudioMixerBlueprintLibrary::StopRecordingOutput(this,EAudioRecordingExportType::WavFile,TEXT("S01-InGame"),TEXT(""));
            UE_LOG(LogTemp,Display,TEXT("REARLINE_AUDIO exported"));
        }
        if(T>=10.5)UKismetSystemLibrary::QuitGame(this,PC,EQuitPreference::Quit,false);
    }
}

void URearlineQaComponent::AfterPose()
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(TestFrame==52 || TestFrame==91 || TestFrame==232 || TestFrame==272 || TestFrame==336 || TestFrame==374 || TestFrame==492 ||
       TestFrame==940 || TestFrame==1090 || TestFrame==1610 || TestFrame==1825 || TestFrame==1919 ||
       TestFrame==2176 || TestFrame==2307 || TestFrame==2356 || TestFrame==2474 ||
       TestFrame==3120 || TestFrame==3220)
    {
        UE_LOG(LogTemp,Display,TEXT("REARLINE_FRAME %d id=%d lift=%.2f speed=%.2f run=%.2f crash=%d scrape=%.3f back=%d front=%d"),TestFrame,Bike.Simulation.vehicle,Bike.LiftDegrees,Bike.SpeedKmh,Bike.Simulation.s.run.time,Bike.Simulation.s.crashed,Bike.Simulation.s.bar.distance,Bike.Simulation.s.backwards,Bike.Simulation.s.wheel[1].contact());
        FScreenshotRequest::RequestScreenshot(false);
        const auto& S=Bike.Simulation.s;
        UE_LOG(LogTemp,Display,TEXT("REARLINE_STUNT %d rear=%.3f stoppie=%d over=%d sparks=%u stance=%d wave=%s"),TestFrame,S.wheel[0].gap,S.stoppie,S.overBars,S.bar.emitted,int(S.input.stance),*Bike.Audio->LoopName(0));
    }
}

void URearlineQaComponent::ApplyCamera(FMinimalViewInfo& OutResult) const
{
    auto& Bike = *CastChecked<ARearlinePawn>(GetOwner());
    if(WalkFrame>=0){
        const auto Aim=ToEngine(Bike.Walker.pos+rl::Z*(.9+Bike.Walker.height*.7))*100.;
        OutResult.Location=Aim+FVector(168,-302,52);
        OutResult.Rotation=(Aim-OutResult.Location).Rotation();
        OutResult.FOV=65.f;
        if(WalkFrame>420&&WalkFrame<=455){
            const FVector Focus=ToEngine(Bike.Walker.pos)*100.+FVector(0,0,158);
            const FVector Eye=WalkFrame<=436?FVector(103,-30,3):WalkFrame<=447?FVector(22,-112,7):FVector(-98,-54,11);
            OutResult.Location=Focus+Eye;
            OutResult.Rotation=(-Eye).Rotation();
            OutResult.FOV=49.f;
        }
    }
    if(MountFrame>=0){
        const auto& Root=Bike.Geometry.frame[rl::Chassis];
        const double Side=Bike.Walker.out?-1.:1.;
        OutResult.Location=ToEngine(Root.at({-1.42,Side*3.1,1.67}))*100.;
        OutResult.Rotation=(ToEngine(Root.at({.43,-.14,.91}))*100.-OutResult.Location).Rotation();
        OutResult.FOV=56.f;
    }
    if(Audit>0&&FParse::Param(FCommandLine::Get(),TEXT("FitReview"))){
        const auto& Root=Bike.Geometry.frame[rl::Rider];
        const auto Aim=ToEngine(Root.at(Bike.Geometry.bones.hip))*100.+FVector(0,0,20);
        OutResult.Location=Aim+ToEngine(Root.dir({1.14,2.52,.47}))*100.;
        OutResult.Rotation=(Aim-OutResult.Location).Rotation();
        OutResult.FOV=49;
        return;
    }
    if(Audit>63*16&&Audit<=69*16){
        const auto Aim=ToEngine(Bike.Geometry.frame[rl::Rider].at(Bike.Geometry.bones.hip))*100.+FVector(0,0,9);
        OutResult.Location=Aim+FVector(181,Bike.Walker.active()?-285:285,38);
        OutResult.Rotation=(Aim-OutResult.Location).Rotation();OutResult.FOV=59;
    }
    if(StudioFrame>=0)
    {
        struct FInspection { rl::Vec Eye, Aim; float Fov; };
        const FInspection Shots[]={
            {{3.70,3.54,1.52},{.55,0,.865},39.f},
            {{1.61,1.29,1.705},{.514,0,1.44},39.f},
            {{-1.10,1.25,1.48},{.243,0,1.22},38.f},
            {{1.04,1.20,.61},{.614,.155,.516},39.f},
            {{1.29,.82,1.40},{.952,.302,1.137},37.f},
            {{.78,3.98,1.08},{.565,0,.863},47.f}
        };
        const auto& Shot=Shots[FMath::Clamp(StudioFrame/72,0,5)];
        const auto& Basis=Bike.Geometry.frame[rl::Rider];
        OutResult.Location=ToEngine(Basis.at(Shot.Eye))*100.;
        OutResult.Rotation=(ToEngine(Basis.at(Shot.Aim))*100.-OutResult.Location).Rotation();
        OutResult.FOV=Shot.Fov;
    }
}
#endif
