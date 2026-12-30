// Local-space vinyl. Never modify the source mesh or any collision channels.
FString FVinyl::Encode()const{
    FString S=FString::Printf(TEXT("%d:%d:%.3f:%.3f:%s"),Mesh,Art,Width,Angle,*Ink.ToHex());
    for(auto V:{Center,Normal,Right})S+=FString::Printf(TEXT(":%.6f:%.6f:%.6f"),V.X,V.Y,V.Z);
    return S;
}
bool FVinyl::Read(const FString& Value){
    TArray<FString> A;Value.ParseIntoArray(A,TEXT(":"),false);
    if(A.Num()!=14)return false;
    Mesh=FCString::Atoi(*A[0]);Art=FCString::Atoi(*A[1]);
    Width=FCString::Atof(*A[2]);Angle=FCString::Atof(*A[3]);Ink=FColor::FromHex(A[4]);
    int I=5;
    for(auto* V:{&Center,&Normal,&Right})for(int J=0;J<3;J++)(*V)[J]=FCString::Atod(*A[I++]);
    return Mesh>=0&&Mesh<7&&Art>=0&&Art<PrintCount&&Width>=4&&Width<=125&&FMath::Abs(Angle)<=360&&
        Center.Size()<500&&Normal.IsNormalized()&&Right.IsNormalized()&&FMath::Abs(Normal|Right)<.001;
}
namespace {
struct FMark {
    FVector2D P[4];FBox2D Bounds;
};
// Original condensed racing alphabet. Each pair is a point in a 4 x 6 cell.
const char* Stroke(TCHAR C){
    switch(C){
    case '7':return "004016 1333";
    case '9':return "4640000343";
    case '6':return "400006464303";
    case 'B':return "06003041423303 3344453606";
    case 'M':return "0600234046";
    case 'Z':return "00400646";
    case 'H':return "0006 4046 0343";
    case 'V':return "002640";
    case 'Y':return "002340 2326";
    case 'G':return "4010010516464323";
    case '#':return "2006 4026 0242 0444"; // crossbars
    case L'А':case 'A':return "062046 1434";
    case L'Б':return "400006464303";
    case L'В':return "06003041423303 3344453606";
    case L'Г':return "400006";
    case L'Д':return "05103035 06054546";
    case L'Е':case 'E':return "40000646 0333";
    case L'Ж':return "002346 402306 2026";
    case L'И':return "00064046";
    case L'Й':return "01064146 1030";
    case L'К':case 'K':return "0006 400346";
    case L'Л':return "06103046";
    case L'М':return "0600234046";
    case L'Н':return "0006 4046 0343";
    case L'О':case 'O':return "103041453616050110";
    case L'П':return "06004046";
    case L'Р':case 'P':return "06003041423303";
    case L'С':case 'C':return "401001051646";
    case L'Т':case 'T':return "0040 2026";
    case L'У':return "0023 4006";
    case L'Х':case 'X':return "0046 4006";
    case L'Ч':return "00031343 4046";
    case L'Ш':return "00064640 2026";
    case L'Ы':return "0006262303 4046";
    case L'Э':return "003041453606 1343";
    case L'Ю':return "0006 0323 2040462620";
    case L'Я':return "46401001021343 2306";
    case 'R':return "06003041423303 2346";
    case 'L':return "000646";
    case 'I':case '1':return "2026 1030 1636";
    case 'N':return "06004640";
    case 'S':case '5':return "400003434606";
    case 'U':return "000516364540";
    case 'W':return "0006234640";
    case 'F':return "060040 0333";
    case 'D':return "06003041453606";
    case '0':return "103041453616050110 0531";
    case '2':return "004043030646";
    case '4':return "000444 4046";
    case '-':return "0343";
    case '!':return "2024 2526";
    case ',':return "2536";
    default:return "";
    }
}
TArray<FMark> Artwork(int Art){
    TArray<FMark> Marks;
    using P=FVector2D;
    auto Quad=[&](P A,P B,P C,P D){
        FMark Shape{{A,B,C,D},FBox2D(ForceInit)};
        for(P Q:Shape.P)Shape.Bounds+=Q;
        Marks.Add(Shape);
    };
    if(Art>=40){
        auto Slash=[&](double X,double Y,double W,double H,double D){
            Quad({X,Y},{X+W,Y},{X+W+D,Y+H},{X+D,Y+H});
        };
        switch(Art){
        case 40:
            for(double X:{-.36,-.09,.18}){
                Quad({X,.24},{X+.15,.32},{X+.03,.02},{X-.08,-.06});
                Quad({X-.04,.04},{X+.06,.09},{X-.14,-.32},{X-.11,-.28});
            }break;
        case 41:
            for(int I=0;I<8;I++)Slash(-.5+.062*I,-.13,.034,.26,.16);
            Quad({.15,-.13},{.34,.13},{.5,.13},{.26,-.13});break;
        case 42:
            Quad({-.5,.04},{-.09,.04},{.19,.25},{-.12,-.04});
            Quad({.5,-.04},{.09,-.04},{-.19,-.25},{.12,.04});break;
        case 43:
            for(int I=0;I<13;I++)for(int J=0;J<6;J++){
                double W=.056*(13-I)/13.;
                Slash(-.49+.066*I+.015*J,-.18+.06*J,W,W,.015);
            }break;
        case 44:
            for(int I=0;I<5;I++){
                double Y=.18-.076*I;
                Quad({-.48+.09*I,Y+.07},{.48,Y},{.38,Y-.034},{-.41+.09*I,Y});
            }break;
        case 45:
            for(double X:{-.5,-.22,.06}){
                Slash(X,-.17,.105,.17,.13);Slash(X+.13,0,.105,.17,.13);
            }break;
        }
    }else if(Art==10){
        Quad({-.13,.31},{.21,.31},{-.03,.025},{-.35,-.06});
        Quad({-.35,-.06},{.33,.07},{.05,-.015},{-.02,-.055});
        Quad({.05,.01},{.33,.07},{-.17,-.34},{-.16,-.33});
    }else if(Art==11){
        for(int I=0;I<10;I++)for(int J=0;J<3;J++)if((I+J)%2==0){
            P A(I*.09-.46+J*.024,J*.09-.135);
            Quad(A,A+P(.09,0),A+P(.114,.09),A+P(.024,.09));
        }
    }else if(Art==12){
        for(int I=0;I<3;I++){
            P A(-.5+.29*I,-.20);
            Quad(A,A+P(.18,0),A+P(.42,.4),A+P(.24,.4));
        }
    }else if(Art==13){
        Quad({-.5,.14},{.5,0},{.21,0},{-.32,.045});
        Quad({-.5,-.14},{-.32,-.045},{.21,0},{.5,0});
    }else{
        FString Message=PrintsList[Art];
        if(Art==1)Message=TEXT("ХОРОШИЕ ДЕВОЧКИ|ПОПАДАЮТ В РАЙ,|А ПЛОХИЕ|В ЭТУ МАШИНУ");
        if(Art==2)Message+=TEXT("|НЕ В ПОСТЕЛИ!");
        TArray<FString> Lines;Message.ParseIntoArray(Lines,TEXT("|"));
        int Cols=1;for(auto& L:Lines)Cols=FMath::Max(Cols,L.Len());
        const double Scale=1./(Cols*6.);
        for(int I=0;I<Lines.Num();I++)for(int J=0;J<Lines[I].Len();J++){
            P Base(J*6.-3.*Lines[I].Len()+1,(Lines.Num()-1)*4.5-9.*I+3.);
            P Prev;bool Start=true;
            const char* Path=Stroke(Lines[I][J]);
            while(*Path){
                if(*Path==' '){Start=true;++Path;continue;}
                P Q=(Base+P(Path[0]-'0'+(3-(Path[1]-'0'))*.14,'0'-Path[1]))*Scale;
                Path+=2;
                if(!Start&&!Prev.Equals(Q)){
                    P T=(Q-Prev).GetSafeNormal()*Scale*.58,N(-T.Y,T.X);
                    Quad(Prev-T+N,Prev-T-N,Q+T-N,Q+T+N);
                }
                Start=false;Prev=Q;
            }
        }
    }
    return Marks;
}
struct FCutPoint {FVector P,N;FVector2D UV;};
void ClipMark(const FMark& Mark,const FCutPoint* Tri,int Count,FProcMeshSection& Out,double Offset){
    FCutPoint Buffers[2][10];
    for(int I=0;I<Count;I++)Buffers[0][I]=Tri[I];
    for(int Edge=0;Edge<4;Edge++){
        auto* In=Buffers[Edge%2];auto* Next=Buffers[1-Edge%2];int Size=0;
        auto A=Mark.P[Edge],D=Mark.P[(Edge+1)%4]-A;
        double Sign=(D^(Mark.P[(Edge+2)%4]-A))<0?-1.:1.;
        for(int I=0;I<Count;I++){
            auto& L=In[I];auto& R=In[(I+1)%Count];
            double X=Sign*(D^(L.UV-A)),Y=Sign*(D^(R.UV-A));
            if(X>=0)Next[Size++]=L;
            if((X<0)!=(Y<0)){
                double T=X/(X-Y);
                Next[Size++]={L.P+(R.P-L.P)*T,L.N+(R.N-L.N)*T,L.UV+(R.UV-L.UV)*T};
            }
        }
        Count=Size;if(Count<3)return;
    }
    int Base=Out.ProcVertexBuffer.Num();
    for(int I=0;I<Count;I++){
        auto& V=Out.ProcVertexBuffer.AddDefaulted_GetRef();
        V.Normal=Buffers[0][I].N.GetSafeNormal();
        V.Position=Buffers[0][I].P+V.Normal*Offset;
        V.UV0=Buffers[0][I].UV;V.Color=FColor::White;
        Out.SectionLocalBox+=V.Position;
        if(I>1){Out.ProcIndexBuffer.Add(Base);Out.ProcIndexBuffer.Add(Base+I-1);Out.ProcIndexBuffer.Add(Base+I);}
    }
}
}
UProceduralMeshComponent* URearlineWorkshopComponent::Project(const FVinyl& Layer,int Pass,bool Pattern){
    if(!Shop.Pieces.IsValidIndex(Layer.Mesh))return nullptr;
    auto* Parent=Shop.Pieces[Layer.Mesh].Get();if(!Parent)return nullptr;
    const auto Marks=Artwork(Layer.Art);
    FVector Right=Layer.Right.RotateAngleAxis(Layer.Angle,Layer.Normal);
    FVector Up=Right^Layer.Normal;
    FProcMeshSection Out;Out.bEnableCollision=false;
    for(int Section=0;Section<Parent->GetNumSections();Section++){
        if(Pattern&&!Shop.Slices.ContainsByPredicate([&](const auto& S){
            return S.Mesh.Get()==Parent&&S.Index==Section&&(S.Group==0||S.Group==8||S.Group==12);
        }))continue;
        auto* Buffer=Parent->GetProcMeshSection(Section);if(!Buffer)continue;
        const auto& T=Buffer->ProcIndexBuffer;const auto& V=Buffer->ProcVertexBuffer;
        for(int I=0;I+2<T.Num();I+=3){
            const auto& A=V[T[I]];const auto& B=V[T[I+1]];const auto& C=V[T[I+2]];
            if(FMath::Max3(A.Normal|Layer.Normal,B.Normal|Layer.Normal,C.Normal|Layer.Normal)<=.15)continue;
            double Depth=((A.Position+B.Position+C.Position)/3.-Layer.Center)|Layer.Normal;
            if(!Pattern && FMath::Abs(Depth)>FMath::Clamp(Layer.Width*.18f,2.f,10.f))continue;
            FBox2D Bounds(ForceInit);FCutPoint Points[3];
            for(int J=0;J<3;J++){
                const auto& Vertex=V[T[I+J]];FVector D=Vertex.Position-Layer.Center;
                FVector2D Q((Right|D)/Layer.Width,(Up|D)/Layer.Width);
                Points[J]={Vertex.Position,Vertex.Normal,Q};Bounds+=Q;
            }
            if(Bounds.Min.X>.51||Bounds.Max.X<-.51||Bounds.Min.Y>.36||Bounds.Max.Y<-.36)continue;
            // Cut at the facing boundary, including triangles straddling a curved edge.
            FCutPoint Facing[4];int Count=0;
            for(int J=0;J<3;J++){
                const auto& L=Points[J];const auto& R=Points[(J+1)%3];
                double X=(L.N|Layer.Normal)-.15,Y=(R.N|Layer.Normal)-.15;
                if(X>=0)Facing[Count++]=L;
                if((X<0)!=(Y<0)){
                    double T0=X/(X-Y);
                    Facing[Count++]={L.P+(R.P-L.P)*T0,L.N+(R.N-L.N)*T0,L.UV+(R.UV-L.UV)*T0};
                }
            }
            if(Count<3)continue;
            for(const auto& Shape:Marks)if(Bounds.Intersect(Shape.Bounds))ClipMark(Shape,Facing,Count,Out,.065+Pass*.008);
        }
    }
    if(!Out.ProcIndexBuffer.Num())return nullptr;
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Rearline/Drive/M_Refinish.M_Refinish"));
    if(!Base)return nullptr;
    auto* Decal=NewObject<UProceduralMeshComponent>(GetOwner());
    Decal->SetupAttachment(Parent);Decal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Decal->SetCanEverAffectNavigation(false);Decal->SetCastShadow(false);
    Decal->RegisterComponent();Decal->SetProcMeshSection(0,Out);
    auto* M=UMaterialInstanceDynamic::Create(Base,Decal);
    M->SetVectorParameterValue(TEXT("Tint"),FLinearColor::FromSRGBColor(Layer.Ink));
    M->SetScalarParameterValue(TEXT("Finish"),.31f);M->SetScalarParameterValue(TEXT("Metal"),0.f);
    Decal->SetMaterial(0,M);
    return Decal;
}
void URearlineWorkshopComponent::DrawBrush(bool Visible){
    if(Ghost.IsValid())Ghost->DestroyComponent();
    Ghost.Reset();
    if(Visible)Ghost=Project(Shop.Brush,28);
    Shop.Aiming=Ghost.IsValid();
}
bool URearlineWorkshopComponent::AimVinyl(FVector Start,FVector Direction,FVector Right){
    double Best=1500.;bool Found=false;
    for(int K=0;K<Shop.Pieces.Num();K++){
        auto* Part=Shop.Pieces[K].Get();if(!Part)continue;
        auto Transform=Part->GetComponentTransform();
        auto Origin=Transform.InverseTransformPosition(Start);
        auto Ray=Transform.InverseTransformVector(Direction);
        for(int Section=0;Section<Part->GetNumSections();Section++){
            auto* Buffer=Part->GetProcMeshSection(Section);if(!Buffer)continue;
            auto& Box=Buffer->SectionLocalBox;
            if(!FMath::LineBoxIntersection(Box,Origin,Origin+Ray*Best,Ray*Best))continue;
            const auto& T=Buffer->ProcIndexBuffer;const auto& V=Buffer->ProcVertexBuffer;
            for(int I=0;I+2<T.Num();I+=3){
                const auto& A=V[T[I]];const auto& B=V[T[I+1]];const auto& C=V[T[I+2]];
                FVector E=B.Position-A.Position,F=C.Position-A.Position,H=Ray^F;
                double Det=E|H;if(FMath::Abs(Det)<1.e-9)continue;
                FVector D=Origin-A.Position;double U=(D|H)/Det;if(U<0||U>1)continue;
                FVector Q=D^E;double W=(Ray|Q)/Det;if(W<0||W+U>1)continue;
                double Distance=(F|Q)/Det;if(Distance<=0||Distance>=Best)continue;
                FVector N=(A.Normal*(1-U-W)+B.Normal*U+C.Normal*W).GetSafeNormal();
                if((N|Ray)>=-.05)continue;
                auto Axis=FVector::VectorPlaneProject(Transform.InverseTransformVector(Right),N).GetSafeNormal();
                if(Axis.IsNearlyZero())continue;
                Shop.Brush.Mesh=K;Shop.Brush.Center=Origin+Ray*Distance;
                Shop.Brush.Normal=N;Shop.Brush.Right=Axis;Best=Distance;Found=true;
            }
        }
    }
    DrawBrush(Found);return Shop.Aiming;
}
void URearlineWorkshopComponent::PrintLayers(){
    for(auto M:Prints)if(M.IsValid())M->DestroyComponent();
    Prints.Reset();DrawBrush(false);
    const auto& Bike=*CastChecked<ARearlinePawn>(GetOwner());
    const auto& Spec=Shop.Current[Bike.BikeId];
    int Kit=Shop.KitHover>=0?Shop.KitHover:Spec.Kit;
    if(Kit){
        const int Model=Bike.BikeId;
        const auto& Colors=Collections[Model][Kit];
        const int Shapes[]={41,44,13,45,42,40,10,11,12,43,44,41};
        for(int Side:{-1,1}){
            auto Print=[&](int Art,double X,double Z,float Width,float Tilt,uint32 Color,int Order){
                FVinyl L;L.Center=FVector(X,0,Z);
                L.Normal=FVector(0,Side,0);L.Right=FVector(Side,0,0);
                L.Art=Art;L.Width=Width;L.Angle=Side*Tilt;L.Ink=StudioRGB(Color);
                if(auto* M=Project(L,Order,true))Prints.Add(M);
            };
            const int Shape=Shapes[Kit-1];
            if(Model==1){
                Print(Shape,83,91,67,-11,Colors.Stripe,0);
                Print(Kit%2?13:41,86,84,55,-14,Colors.Accent,1);
                Print(44,23,85,54,10,Colors.Stripe,0);
                Print(22+(Kit-1)%4,18,91,15,7,Kit==4||Kit==8||Kit==10?0x10121a:0xffffff,2);
            }else if(Model==0){
                Print(Shape,18,63,46,16,Colors.Stripe,0);
                Print(13,17,60,44,16,Colors.Accent,1);
                Print(Shapes[(Kit+3)%12],99,76,38,-55,Colors.Accent,0);
            }else{
                Print(Shape,82,82,67,-18,Colors.Stripe,0);
                Print(Shapes[(Kit+4)%12],84,78,43,-17,Colors.Accent,1);
                Print(13,18,75,47,9,Colors.Stripe,0);
            }
        }
    }
    for(int I=0;I<Spec.Layers.Num();I++)if(auto* M=Project(Spec.Layers[I],I+3))Prints.Add(M);
}
void URearlineWorkshopComponent::PreviewPaint(int Swatch,int Kit){
    if(Shop.Preview==Swatch&&Shop.KitHover==Kit)return;
    const bool Reprint=Kit!=Shop.KitHover;
    Shop.Preview=Swatch;Shop.KitHover=Kit;
    PaintFinish();if(Reprint)PrintLayers();
}
