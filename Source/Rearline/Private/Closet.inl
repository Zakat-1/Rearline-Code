#include "Components/PoseableMeshComponent.h"
#include "RearlinePresentation.h"
void ARearlinePawn::Dress(){
    // Pose in the bay, independent of the player's parked walk state.
    Walker={};Walker.out=true;Walker.blend=1;
    Walker.pos=Simulation.s.frame().at({.63,0,0});
    for(int I=0;I<2;I++)Walker.foot[I].point=Walker.pos+rl::Vec{I?.055:-.055,I?.128:-.128,rl::Walk::sole};
    Walker.clock=StudioClock;
    Walker.pose(Simulation,Geometry,CameraState);
    auto& Body=Geometry.bones;
    const double Rest=FMath::Sin(StudioClock*1.65);
    Body.hip.y+=.023+.006*Rest;
    Body.chest.y+=.014;Body.chest.z+=.003*Rest;
    Body.helmet.y+=.012;
    for(int I=0;I<2;I++){
        double Sign=I?1.:-1.;
        Body.shoulder[I].z+=.003*Rest-Sign*.009;
        Body.elbow[I].y+=Sign*.018;Body.wrist[I].y+=Sign*.033;
        Body.wrist[I].x+=.019*Sign+.008*Rest;
    }
    RestoreStature();
    WalkerPose.Weight=0;bWalkerPosePending=false;
    if(WalkerBody.IsValid())WalkerBody->SetVisibility(false);
    Parts[rl::Rider]->SetWorldLocation(Parts[rl::Chassis]->GetComponentLocation()+FVector(0,0,5000));
    Parts[rl::Rider]->SetVisibility(true);
    if(LoadedRider)PoseRider();
    UpdateGear();
}
void ARearlinePawn::FitGear(){
    if(Gear.Num()!=14)return;
    if(!LoadedRider&&!View.inspect&&(Outfit[0][2]||Outfit[0][3]||FabricKey>0))PoseRider();
    const auto& O=Outfit[LoadedRider];
    const int Top=O[0],Pants=O[2],Shoes=O[3],Head=O[4];
    const bool Hide=View.inspect;
    const bool Pov=View.mode==1&&!Walker.active()&&!Simulation.s.crashed;
    FString Key=FString::FromInt(LoadedRider);
    for(int V:O)Key+=FString::Printf(TEXT("_%d"),V);
    if(Top)Gear[0]->SetVisibility(false);
    if(Head)Gear[1]->SetVisibility(false);
    for(int K:{2,8}){
        if(Top){Gear[K]->SetVisibility(false);Gear[K+1]->SetVisibility(false);}
        if(Pants){Gear[K+3]->SetVisibility(false);Gear[K+4]->SetVisibility(false);}
        if(Shoes)Gear[K+5]->SetVisibility(false);
    }
    if(Key==Worn){
        for(auto M:Clothing)if(M.IsValid())M->SetVisibility(!Hide&&(!Pov||M->GetAttachParent()!=Gear[1].Get()));
        return;
    }
    for(auto M:Clothing)if(M.IsValid())M->DestroyComponent();
    Clothing.Reset();Worn=Key;Jersey.Reset();PatternRest.Reset();PatternNormals.Reset();SleeveWeight.Reset();
    Hem=HemVelocity=FVector::ZeroVector;
    if(!Dressed())return;
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Refinish.M_Refinish"));
    if(!Base)return;
    auto Add=[&](int Part,FProcMeshSection& S,uint32 Color,float Rough=.86f){
        auto* M=NewObject<UProceduralMeshComponent>(this);
        M->SetupAttachment(Gear[Part]);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCanEverAffectNavigation(false);M->RegisterComponent();
        S.bEnableCollision=false;
        if(Surface&&Rough>.75f&&Part!=1){
            auto Dye=FLinearColor::FromSRGBColor(StudioRGB(Color));
            int Vertex=0;
            const bool Textile=Part==0&&SleeveWeight.Num()&&!Jersey.IsValid();
            for(auto& Point:S.ProcVertexBuffer){
                const auto& P=Point.Position;
                float Noise=float(FMath::PerlinNoise3D(P*.8)*.055+FMath::PerlinNoise3D(P*2.7)*.055);
                auto T=Dye*((Textile?1.f:.78f)+Noise);
                if(Part==0&&Top==4){
                    double Sleeve=(FMath::Abs(P.Y)-19)*.380188+(41.5-P.Z)*.924909;
                    if((FMath::Abs(P.Y)>22&&Sleeve>10&&Sleeve<13)||P.Z<-4.5)T=FLinearColor(.74f,.72f,.66f);
                }
                if(Textile){
                    if(SleeveWeight[Vertex]<0)T=O[1]==1?FLinearColor(.025f,.025f,.03f):FLinearColor(.94f,.94f,.91f);
                    Point.UV0=FVector2D(.5+(P.Y+.22*P.X)/64.,(53.-P.Z)/64.);
                }else Point.UV0=FVector2D(Rough,0);
                ++Vertex;
                T.A=1.f;Point.Color=T.ToFColor(false);
            }
            if(Part==0&&SleeveWeight.Num()&&!Jersey.IsValid()){
                Jersey=M;
                for(auto& Point:S.ProcVertexBuffer){PatternRest.Add(Point.Position);PatternNormals.Add(Point.Normal);}
            }
            M->SetProcMeshSection(0,S);
            UMaterialInterface* Material=Surface.Get();
            if(Textile){
                const TCHAR* Styles[]={TEXT("/Game/Rearline/Textiles/M_Circuit"),TEXT("/Game/Rearline/Textiles/M_West"),TEXT("/Game/Rearline/Textiles/M_Alpine")};
                Material=LoadObject<UMaterialInterface>(nullptr,Styles[LoadedRider]);
                if(!Material)UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED textile"));
            }
            M->SetMaterial(0,Material);
            M->SetVisibility(!Hide);Clothing.Add(M);return;
        }
        M->SetProcMeshSection(0,S);
        auto* Fabric=UMaterialInstanceDynamic::Create(Base,M);
        Fabric->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(StudioRGB(Color)));
        Fabric->SetScalarParameterValue(TEXT("Finish"),Rough);
        Fabric->SetScalarParameterValue(TEXT("Metal"),Rough<.15f?.78f:0.f);
        M->SetMaterial(0,Fabric);M->SetVisibility(!Hide&&(!Pov||Part!=1));Clothing.Add(M);
    };
    struct Ring {double Z,X,Y,Shift=0;};
    auto Cut=[&](int Part,uint32 Color,std::initializer_list<Ring> Profile,float Rough=.86f){
        FProcMeshSection S;
        constexpr int N=64;
        int Start=0;
        TArray<Ring> Rows;
        for(auto R:Profile){
            if(Rows.Num()&&Rough>.75f){
                auto Last=Rows.Last();
                int Steps=FMath::CeilToInt(R.Z-Last.Z);
                for(int Step=1;Step<Steps;Step++){
                    double T=double(Step)/Steps;
                    Rows.Add({Last.Z+(R.Z-Last.Z)*T,Last.X+(R.X-Last.X)*T,Last.Y+(R.Y-Last.Y)*T,Last.Shift+(R.Shift-Last.Shift)*T});
                }
            }
            Rows.Add(R);
        }
        for(auto R:Rows){
            for(int J=0;J<N;++J){
                double A=2.*PI*J/N,C=FMath::Cos(A),D=FMath::Sin(A);
                double Fold=Rough>.75f?.018*FMath::Cos(9*A+R.Z*.25)+.012*FMath::Sin(13*A-R.Z*.46):0.;
                if(Part==0&&R.Z<22&&R.Z>0){
                    double Phase=R.Z*1.14+3*FMath::Sin(A*2.)+2*FMath::Sin(A*3.+R.Z*.09);
                    double Crease=FMath::Pow(.5+.5*FMath::Cos(Phase),5.);
                    Fold+=(.021-.072*Crease)*FMath::Sin(R.Z*PI/22.);
                }
                auto& V=S.ProcVertexBuffer.AddDefaulted_GetRef();
                V.Position={R.Shift+R.X*C*(1+Fold),R.Y*D*(1+Fold),R.Z};
                if(Part==2||Part==8||Part==3||Part==9){
                    const bool Upper=Part==2||Part==8;
                    const double Outer=(Part>=8?1.:-1.)*D;
                    const auto Bell=[](double U){return FMath::Exp(-U*U);};
                    const double Flexor=Bell((R.Z-(Upper?15.:8.))/(Upper?8.:6.))*FMath::Max(0.,-C);
                    const double Extensor=Bell((R.Z-(Upper?12.:6.))/8.)*FMath::Max(0.,Outer);
                    const double Tendon=Bell((R.Z-21.)/6.)*FMath::Cos(4.*A+.07*R.Z);
                    V.Position.X+=C*(Flexor*.82+Extensor*.31+Tendon*.12);
                    V.Position.Y+=D*(Extensor*.58-Flexor*.32+Tendon*.15);
                }
                V.Color=FColor::White;V.Normal=FVector(C/R.X,D/R.Y,0).GetSafeNormal();S.SectionLocalBox+=V.Position;
                if(Start){
                    int L=Start+J,H=Start+(J+1)%N;
                    for(int Id:{L-N,L,H,H,H-N,L-N})S.ProcIndexBuffer.Add(Id);
                }
            }
            Start+=N;
        }
        for(int I=N;I<Start-N;I++){
            auto& V=S.ProcVertexBuffer[I];
            auto Along=S.ProcVertexBuffer[I+N].Position-S.ProcVertexBuffer[I-N].Position;
            auto Around=S.ProcVertexBuffer[I+(I%N==N-1?1-N:1)].Position-S.ProcVertexBuffer[I+(I%N==0?N-1:-1)].Position;
            V.Normal=(Around^Along).GetSafeNormal();
        }
        Add(Part,S,Color,Rough);
    };
    const uint32 Cloth[]={0x191b22,0xe5e2d9,0x293d84,0x871f39,0x54329a,0x126b6b,0xf57827,0x87907a,0xea5098,0x434855,0xb7e827,0x93c4e7};
    const uint32 Fabric=Cloth[O[1]],Skin=LoadedRider==1?0x774832:0xbc886b;
    bool Hood=Top==1||Top==4;
    auto ImportCut=[&](const TCHAR* Name,int Part,uint32 Paint,float Finish){
        TArray<uint8> Bytes;
        const FString File=FPaths::ProjectContentDir()/TEXT("Riders")/Name;
        if(!FFileHelper::LoadFileToArray(Bytes,*File)||Bytes.Num()<12||FMemory::Memcmp(Bytes.GetData(),"CUT1",4))return false;
        const uint32* H=reinterpret_cast<const uint32*>(Bytes.GetData());
        const int32 Count=H[1],Tris=H[2];
        if(Count<3||Count>100000||Tris<1||Tris>300000||Bytes.Num()!=12+28*Count+12*Tris)return false;
        const auto* Indices=H+3+Count*7;
        for(int I=0;I<Tris*3;I++)if(Indices[I]>=uint32(Count))return false;
        FProcMeshSection S;
        S.ProcIndexBuffer.Append(Indices,Tris*3);
        S.ProcVertexBuffer.Reserve(Count);
        for(int I=0;I<Count;I++){
            const float* P=reinterpret_cast<const float*>(H+3+7*I);
            auto& V=S.ProcVertexBuffer.AddDefaulted_GetRef();
            V.Position={P[0],P[1],P[2]};V.Normal={P[3],P[4],P[5]};
            V.Color=FColor::White;
            V.Tangent=FProcMeshTangent((FVector::RightVector-V.Normal*V.Normal.Y).GetSafeNormal(),false);
            S.SectionLocalBox+=V.Position;
            if(Part==0)SleeveWeight.Add(P[6]);
        }
        Add(Part,S,Paint,Finish);
        return true;
    };
    if(Top){
        const TCHAR* Suffix[]={TEXT(".cut"),TEXT("CJ.cut"),TEXT("Street.cut")};
        FString CutName=FString(Top==4?TEXT("Stripe"):Hood?TEXT("Heavy"):Top==2?TEXT("Box"):TEXT("Track"))+Suffix[LoadedRider];
        if(!ImportCut(*CutName,0,Fabric,.86f)){
            UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED %d"),Top);
            Gear[0]->SetVisibility(!LoadedRider&&!Hide);
            return;
        }
        const double W=(Top==4?21.5:Hood?22.:Top==2?20.5:19.)+(LoadedRider==1?.35:LoadedRider==2?1.1:0.);
        const double Depth=(Hood?14.5:13.5)+(LoadedRider==1?.65:LoadedRider==2?.95:0.);
        if(!LoadedRider)Cut(0,0x15161a,{{43,8,9},{47,7,8},{54,6,7},{56,5,6}},.65f);
        if(Hood){
            FProcMeshSection Cord;
            for(double Side:{-1.,1.}){
                for(int I=0;I<=32;I++){
                    const double T=I/32.;
                    double Z=48-(15+Side*1.6)*T;
                    double X=Depth+.4-6.1*FMath::Pow(1.-T,3.);
                    double Y=Side*(6.1+.4*FMath::Sin(T*6.));
                    int Start=Cord.ProcVertexBuffer.Num();
                    for(int J=0;J<10;J++){
                        double A=2*PI*J/10.,R=I>=30?.32:.21;
                        auto& V=Cord.ProcVertexBuffer.AddDefaulted_GetRef();
                        V.Normal={FMath::Cos(A),FMath::Sin(A),0};
                        V.Position=FVector(X,Y,Z)+V.Normal*R;V.Color=FColor::White;Cord.SectionLocalBox+=V.Position;
                        if(I){int L=Start+J,H=Start+(J+1)%10;
                            for(int K:{L-10,H,L,L-10,H-10,H})Cord.ProcIndexBuffer.Add(K);}
                    }
                }
            }
            Add(0,Cord,O[1]==1?0x28272a:0xd9d8d1,.71f);
        }
        if(O[5]){
            FProcMeshSection S;
            for(auto& Mark:Artwork(13+O[5])){
                int Start=S.ProcVertexBuffer.Num();
                for(auto UV:Mark.P){
                    auto& V=S.ProcVertexBuffer.AddDefaulted_GetRef();
                    double Y=-UV.X*25,Z=23+UV.Y*25;
                    V.Position={(Depth+.39)*FMath::Sqrt(1-Y*Y/(W*W)),Y,Z};
                    V.Normal=FVector(1,Y/W,0).GetSafeNormal();V.Color=FColor::White;S.SectionLocalBox+=V.Position;
                }
                for(int I:{0,1,2,0,2,3,2,1,0,3,2,0})S.ProcIndexBuffer.Add(Start+I);
            }
            Add(0,S, O[1]==1||O[1]>=10?0x151822:0xf8f8ef,.62f);
        }
    }
    for(int K:{2,8}){
        if(Top){
            if(!LoadedRider&&Top==3)Cut(K,Skin,{{-6,1,1},{-4,5,5},{1,7,7},{8,7.2,6.8},{14,6.6,5.5},{20,6.3,5.2},{26,5.7,4.7},{31,5.,4.8},{34,4.,4.2},{37,1,1}},.64f);
            if(!LoadedRider&&Top==2)Cut(K,Skin,{{13,5.9,5.6},{20,6.3,5.2},{26,5.7,4.7},{31,5.,4.8},{34,4.,4.2},{37,1,1}},.64f);
            if(!LoadedRider&&!Hood)Cut(K+1,Skin,{{-4,2,2},{0,4.9,4.5},{4,5.4,4.9},{9,5.3,4.7},{14,4.7,4.2},{20,3.7,3.6},{25,3.1,3.7},{30,2.7,3.2}},.64f);
        }
    }
    if(Head){
        Cut(1,0x16171b,{{-24,4,5,-4},{-22,5.5,6,-3.6},{-20,6.2,6.5,-3.2},{-18,6.6,6.8,-2.8},{-16,6.4,6.7,-2.2},{-14,6.6,7,-1.7},{-12,7,7,-1},{-11,7.6,7.5,1},{-10,8,8,2},{-9,9,8.5,2},{-8,10,9,2},{-4,11,10,2},{0,12,10,1},{7,12,10},{12,8,8},{15,1,1}});
        if(Head>1){
            FProcMeshSection Dome;
            constexpr int Segments=72,Levels=28;
            for(int H=0;H<=Levels;++H){
                const double T=H*(PI*.5)/Levels,C=FMath::Max(.001,FMath::Cos(T)),Z=FMath::Sin(T);
                for(int J=0;J<Segments;++J){
                    const double A=J*2.*PI/Segments,X=FMath::Cos(A),Y=FMath::Sin(A);
                    auto& V=Dome.ProcVertexBuffer.AddDefaulted_GetRef();
                    V.Position={15.35*C*X-.8*Z,13.35*C*Y,.55+15.2*Z};
                    V.Normal=FVector(C*X/15.35,C*Y/13.35,(Z+.8*C*X/15.35)/15.2).GetSafeNormal();
                    V.Color=FColor::White;
                    Dome.SectionLocalBox+=V.Position;
                    if(H){
                        const int L=H*Segments+J,R=H*Segments+(J+1)%Segments;
                        for(int Id:{L-Segments,L,R,R,R-Segments,L-Segments})Dome.ProcIndexBuffer.Add(Id);
                    }
                }
            }
            Add(1,Dome,Head==4?0xf0f0eb:0x171b23,.36f);
            Cut(1,0x111215,{{-.45,14.8,13.0},{-.32,16.9,14.3},{-.1,17.15,14.48},{.2,17.1,14.46},{.4,16.9,14.3},{.83,15.2,13.2}},.54f);
            Cut(1,0x24252a,{{-4.8,12.4,11.8,-.4},{-.6,12.4,11.8,-.4}},.6f);
        }
        if(!ImportCut(TEXT("rim.cut"),1,0x151721,.34f) ||
           !ImportCut(TEXT("glass.cut"),1,Head==3?0x0472b9:Head==4?0xde5827:0x282f38,.09f))
            UE_LOG(LogTemp,Error,TEXT("GARMENT_LOAD_FAILED optics"));
    }
}
void ARearlinePawn::Drape(float Dt){
    if(!Jersey.IsValid()||View.inspect||Dt<=0||!PatternRest.Num())return;
    const auto& Motion=Simulation.s;
    const double Speed=Walker.active()?Walker.vel.len():Motion.speed;
    const double Airflow=FMath::Clamp(Speed*Speed/625.,0.,1.);
    const auto Inertia=Walker.active()?Walker.accel:rl::Vec{Motion.accel,Motion.omega.z*Speed,Motion.bump};
    const double Clock=Page==Panel::Closet?StudioClock:Walker.active()?Walker.clock:Motion.elapsed;
    FVector Goal=FVector(-Inertia.x*.08-Airflow,-Inertia.y*.09,-Inertia.z*.06+Airflow).GetClampedToMaxSize(1.7);
    if(Page==Panel::Closet)Goal=FVector(.12*FMath::Sin(Clock*1.65),0,0);
    // Closed-form critical damping. The neckline stays pinned to the shoulders.
    constexpr double Rate=14.;
    FVector Error=Hem-Goal,Blend=HemVelocity+Error*Rate;
    double Decay=FMath::Exp(-Rate*Dt);
    Hem=Goal+(Error+Blend*Dt)*Decay;
    HemVelocity=(HemVelocity-Blend*(Rate*Dt))*Decay;
    // Each sleeve is bound to the same rest pose as Tailor.py. Transform its
    // elbow overlap by both segments, then blend the armhole into the yoke.
    const auto Root=Gear[0]->GetRelativeTransform();
    FTransform Frames[4];
    for(int K=0;K<4;K++)Frames[K]=Gear[(K<2?2:8)+K%2]->GetRelativeTransform();
    PatternNow.SetNumUninitialized(PatternRest.Num());
    PatternDeformed.SetNumUninitialized(PatternRest.Num());
    // Lift and gather the front hem on the lap. Compute the fold in the
    // torso frame so standing releases it even when the bike is pitched.
    double Lap[2]{};
    for(int Side=0;Side<2;Side++){
        const auto& Body=Geometry.bones;
        const auto Axis=ToEngine((Body.knee[Side]-Body.thigh[Side]).unit());
        Lap[Side]=FMath::SmoothStep(.18,.93,Root.InverseTransformVectorNoScale(Axis).X);
    }
    double ElbowFlex[2]{};
    for(int J=0;J<2;++J){
        const auto& B=Geometry.bones;
        ElbowFlex[J]=rl::smooth(.5*(1.-rl::dot((B.elbow[J]-B.shoulder[J]).unit(),(B.wrist[J]-B.elbow[J]).unit())));
    }
    for(int I=0;I<PatternRest.Num();I++){
        FVector P=PatternRest[I],N=PatternNormals[I];
        const double W=FMath::Max(0.f,SleeveWeight[I]);
        if(W>0){
            const int Arm=P.Y>0?2:0;
            const double Side=Arm?1.:-1.;
            constexpr double C=.92490905986,S=.38018841512;
            const FVector Along(0,Side*S,-C),Across(0,C,Side*S);
            const double FromElbow=((P-FVector(0,Side*19,41.5))|Along)-32.3;
            if(FMath::Abs(FromElbow)<11.){
                const double Bunch=ElbowFlex[Arm/2]*W*(1.-FMath::SmoothStep(0.,11.,FMath::Abs(FromElbow)));
                P+=N*(Bunch*(.32+.51*FMath::Sin(FromElbow*1.35+.27*P.X)));
            }
            const FVector D=P-FVector(0,Side*19,41.5);
            const double Length=D|Along;
            const double Flex=FMath::SmoothStep(26.,38.,Length);
            FVector A(-D.X,D|Across,Length),B=A;B.Z-=32.3;
            FVector M(-N.X,N|Across,N|Along);
            const FVector Placed=FMath::Lerp(Frames[Arm].TransformPosition(A),Frames[Arm+1].TransformPosition(B),Flex);
            const FVector Facing=FMath::Lerp(Frames[Arm].TransformVectorNoScale(M),Frames[Arm+1].TransformVectorNoScale(M),Flex);
            P=FMath::Lerp(P,Root.InverseTransformPosition(Placed),W);
            N=FMath::Lerp(N,Root.InverseTransformVectorNoScale(Facing),W).GetSafeNormal();
        }
        double Free=(1.-W)*(1.-FMath::SmoothStep(-6.,22.,P.Z));
        if(Free>0.){
            // Ease the hem over the hip seam. Blend both leg lifts across the centre front.
            const double Ease=Free*(1.-FMath::SmoothStep(-5.,9.,P.Z));
            P.Y*=1.+Ease*(Outfit[LoadedRider][0]==3?.115:.085);
            P.X*=1.+Ease*.075;
            const double Lift=FMath::Lerp(Lap[0],Lap[1],FMath::SmoothStep(-6.,6.,P.Y));
            const double Tuck=Lift*FMath::SmoothStep(-12.,9.,P.X)*Free;
            const double Fold=FMath::Sin(P.Z*1.65+.35*P.Y);
            P.Z+=Tuck*(10.5-.36*P.Z);
            P.X+=Tuck*(1.15+.62*Fold);
            double Wave=FMath::Sin(Clock*16.+P.Y*.34+P.Z*.39);
            P+=(Hem+FVector(.45*Wave,0,.65*Wave)*Airflow)*Free;
        }
        PatternNow[I]=P;
        PatternDeformed[I]=N;
    }
    Jersey->UpdateMeshSection(0,PatternNow,PatternDeformed,TArray<FVector2D>{},TArray<FColor>{},TArray<FProcMeshTangent>{});
}
