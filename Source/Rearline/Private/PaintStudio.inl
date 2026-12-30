// The camera and artwork share the paint bay origin. Simulation stays parked.
void URearlineWorkshopComponent::Studio(bool Enabled){
    if(!Enabled){
        for(auto C:Room)if(C.IsValid())C->DestroyComponent();
        Room.Reset();return;
    }
    if(Room.Num())return;
    const auto& Bike=*CastChecked<ARearlinePawn>(GetOwner());
    const bool Fitting=Bike.Page==ARearlinePawn::Panel::Closet;
    auto* Parent=Bike.Parts[rl::Chassis].Get();
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Refinish.M_Refinish"));
    auto* LED=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Finish/M_RL_LED.M_RL_LED"));
    if(!Base)return;
    FColor Colors[]={FColor(37,39,44),FColor(72,75,78),FColor(19,21,26),FColor(124,86,56),
        FColor(210,172,111),FColor(244,247,255),FColor(62,66,72),FColor(38,48,57)};
    FProcMeshSection Sections[8];
    const FVector Origin(63,0,-1);
    if(Fitting){
        Colors[0]=FColor(26,23,27);Colors[6]=FColor(50,45,46);Colors[7]=FColor(122,73,43);
    }
    auto Face=[&](int Material,FVector A,FVector B,FVector C,FVector D){
        auto& S=Sections[Material];int Start=S.ProcVertexBuffer.Num();
        auto N=((C-A)^(B-A)).GetSafeNormal();
        for(auto Q:{A,B,C,D}){
            auto& V=S.ProcVertexBuffer.AddDefaulted_GetRef();V.Position=Origin+Q;V.Normal=N;
            V.Color=FColor::White;S.SectionLocalBox+=V.Position;
        }
        for(int I:{0,1,2,0,2,3})S.ProcIndexBuffer.Add(Start+I);
    };
    auto Block=[&](int Material,FVector Center,double X,double Y,double Z,double Angle=0.){
        FVector U=FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*(X*.5);
        FVector V=FVector(-FMath::Sin(Angle),FMath::Cos(Angle),0)*(Y*.5);
        FVector W(0,0,Z*.5);
        auto Pair=[&](FVector A,FVector B,FVector C){
            for(double Side:{1.,-1.}){
                FVector P=Center+C*Side;
                Face(Material,P-A-B*Side,P-A+B*Side,P+A+B*Side,P+A-B*Side);
            }
        };
        Pair(U,V,W);Pair(V,W,U);Pair(W,U,V);
    };
    Block(2,{0,0,-14},2000,2000,8);
    Block(0,{0,0,457},2000,2000,10);
    for(int I=-8;I<=8;I++)for(int J=-8;J<=8;J++)
        Block(1,{I*102.,J*102.,-10},101.65,101.65,3);
    auto Ring=[&](int Mat,double R,double Width,double Height){
        for(int I=0;I<128;I++){
            double A=2.*PI*I/128.;
            Block(Mat,{R*FMath::Cos(A),R*FMath::Sin(A),Height},Width,R*.0493,1,A);
        }
    };
    for(int I=0;I<128;I++){
        double A=2.*PI*I/128.,B=2.*PI*(I+1)/128.;
        FVector P(227*FMath::Cos(A),227*FMath::Sin(A),0),Q(227*FMath::Cos(B),227*FMath::Sin(B),0);
        Face(6,{0,0,0},Q,P,P);
        Face(2,P,Q,Q-FVector(0,0,9),P-FVector(0,0,9));
    }
    if(Fitting){Ring(4,128,1,.1);Ring(2,131,3,.1);Ring(4,134,.35,.1);}
    Ring(2,218,10,.1);Ring(4,215,1.3,.25);Ring(5,226,1.6,.15);Ring(2,196,1,.05);
    for(int Wall=0;Wall<4;Wall++){
        double A=PI*.5*Wall;
        auto Panel=[&](int Mat,double X,double Y,double Z,double Depth,double Width,double Height){
            Block(Mat,FVector(X,Y,Z).RotateAngleAxis(90.*Wall,FVector::UpVector),Depth,Width,Height,A);
        };
        Panel(2,781,0,225,10,1580,480);
        if(Fitting){
            // Recessed gallery wall: walnut fins, brass reveals, floating elliptical light.
            for(int J=-86;J<=86;J++){
                double U=J*8.6;
                double BayDepth=712+24*FMath::Cos(U*.011);
                Panel(3,BayDepth,U,219,25,5.1,444);
                if(J%19==0)Panel(4,BayDepth-14,U,219,3,2,443);
            }
            Panel(2,650,0,207,36,394,436);
            for(double Side:{-1.,1.}){
                Panel(4,626,Side*197,207,12,4,436);
                Panel(5,641,Side*209,207,6,2,430);
                for(int N=0;N<4;N++){
                    Panel(0,626,Side*(280+N*69),23,130,68,46);
                    Panel(4,560,Side*(280+N*69),38,2,26,.7);
                }
                Panel(2,615,Side*384,48,175,280,4);
                Panel(5,597,Side*384,51,6,275,1);
            }
            for(int J=0;J<180;J++){
                double T=J*PI/90.;
                auto Pt=[&](double Angle,double R){
                    return FVector(624,R*FMath::Cos(Angle),138+R*FMath::Sin(Angle)).RotateAngleAxis(90.*Wall,FVector::UpVector);
                };
                double T2=T+PI/90.;
                auto A0=Pt(T,121),A1=Pt(T,125),B0=Pt(T2,121),B1=Pt(T2,125);
                Face(5,A0,A1,B1,B0);Face(5,B0,B1,A1,A0);
            }
            Panel(5,622,0,3,3,1140,1.3);
            Panel(5,285,0,401,13,580,3);
            continue;
        }
        for(int I=-7;I<=7;I++){
            double Y=I*102.;
            Panel(0,774,Y,221,6,101,436);
            if(FMath::Abs(I)>=4){
                for(int J=0;J<10;J++)Panel(J%3==0?4:3,762,Y-45+10*J,218,17,5,414);
            }else{
                Panel(7,766,Y,230,10,99,224);
                for(int J=0;J<5;J++){
                    Panel(0,737,Y,14+J*18,64,100,17.4);
                    Panel(2,704,Y,20+J*18,3,95,2);
                    Panel(4,701,Y,20+J*18,2,37,.7);
                }
                Panel(2,736,Y,98,78,102,6);
                Panel(5,747,Y,276,24,102,2);
                Panel(0,747,Y,330,43,100,103);
                Panel(4,726,Y,281,3,98,1);
                for(int J=0;J<6;J++){
                    const double H=19+(J*13+I*I)%16;
                    Panel(J%3==0?3:2,725,Y+J*9,101+H*.5,7,7,H);
                    Panel(6,725,Y+J*9,104+H,4,4,6);
                }
            }
        }
        // Inset backlit sign at the centre of each equipment wall.
        Panel(2,718,0,205,5,364,91);
        Panel(4,715,0,161,4,363,1);
        auto SignPoint=[&](FVector2D UV){
            return FVector(714,UV.X*300,204+UV.Y*300).RotateAngleAxis(90.*Wall,FVector::UpVector);
        };
        for(auto& Mark:Artwork(3)){
            auto* P=Mark.P;
            Face(5,SignPoint(P[0]),SignPoint(P[1]),SignPoint(P[2]),SignPoint(P[3]));
            Face(5,SignPoint(P[3]),SignPoint(P[2]),SignPoint(P[1]),SignPoint(P[0]));
        }
        for(int J:{-1,1}){
            Panel(2,702,370*J,220,90,44,460);
            Panel(5,655,370*J,220,6,5,415);
            Panel(4,650,365*J,220,4,2,415);
        }
        Panel(5,697,0,7,6,1520,2);
        Panel(5,699,0,415,6,1530,3);
        Panel(5,280,0,412,15,577,4);
        Panel(1,300,0,420,16,615,20);
    }
    auto* Bay=NewObject<UProceduralMeshComponent>(GetOwner());
    Bay->SetupAttachment(Parent);if(Fitting)Bay->SetRelativeLocation(FVector(0,0,5000));Bay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bay->SetCanEverAffectNavigation(false);Bay->RegisterComponent();Room.Add(Bay);
    for(int I=0;I<8;I++){
        Sections[I].bEnableCollision=false;
        Bay->SetProcMeshSection(I,Sections[I]);
        auto* M=UMaterialInstanceDynamic::Create(Base,Bay);
        M->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(Colors[I]));
        M->SetScalarParameterValue(TEXT("Metal"),I==4?.85f:I==3?.0f:.24f);
        M->SetScalarParameterValue(TEXT("Finish"),I==6?.24f:.42f);
        Bay->SetMaterial(I,I==5&&LED?LED:M);
    }
    auto Light=[&](FVector Location,FVector Target,FColor Tint,float Power,float Width){
        auto* L=NewObject<URectLightComponent>(GetOwner());
        L->SetupAttachment(Parent);L->SetMobility(EComponentMobility::Movable);
        L->SetRelativeLocation(Location+FVector(0,0,Fitting?5000:0));L->SetRelativeRotation((Target-Location).Rotation());
        L->SetSourceWidth(Width);L->SetSourceHeight(85);
        L->SetIntensityUnits(ELightUnits::Lumens);L->SetIntensity(Power);
        L->SetLightColor(FLinearColor::FromSRGBColor(Tint));L->SetAttenuationRadius(1100);
        L->SetCastShadows(Location.Z>350);L->RegisterComponent();Room.Add(L);
    };
    if(Fitting){
        Light({220,-165,271},{65,0,113},FColor(255,236,215),86,165);
        Light({-99,76,237},{65,0,105},FColor(255,176,107),121,112);
        Light({234,133,182},{65,0,117},FColor(187,218,255),39,170);
        Light({-284,0,186},{-560,0,120},FColor(255,152,65),285,195);
        return;
    }
    Light({75,80,400},{65,0,0},FColor(255,244,227),320,300);
    Light({-200,-290,235},{66,0,70},FColor(176,216,255),210,320);
    Light({230,280,160},{70,0,90},FColor(255,214,177),135,190);
}
