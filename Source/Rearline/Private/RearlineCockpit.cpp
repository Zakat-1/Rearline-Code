#include "RearlinePawn.h"
#include "RearlineAudioComponent.h"
#include "RearlineWorkshopComponent.h"
#include "RearlinePaint.h"
#include "CanvasItem.h"
#include "Fonts/CompositeFont.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Misc/ConfigCacheIni.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ProceduralMeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"

namespace {
constexpr int ItemsPerSlot[]={3,5,12,9,13,5,6};
const TCHAR* ClosetItems[7][13]={
{TEXT("Rearline"),TEXT("CJ"),TEXT("Street")},
{TEXT("Оригинал"),TEXT("Худи / Heavy"),TEXT("Футболка / Box"),TEXT("Майка / Track"),TEXT("Худи / Stripe")},
{TEXT("Уголь"),TEXT("Молоко"),TEXT("Индиго"),TEXT("Бордо"),TEXT("Ирис"),TEXT("Хвоя"),TEXT("Апельсин"),TEXT("Олива"),TEXT("Фуксия"),TEXT("Графит"),TEXT("Лайм"),TEXT("Лёд")},
{TEXT("Оригинал"),TEXT("Джинсы / Raw"),TEXT("Джинсы / Black"),TEXT("Джинсы / Wash"),TEXT("Relax / Olive"),TEXT("Relax / Night"),TEXT("Relax / Sand"),TEXT("Denim / Ice"),TEXT("Denim / Plum")},
{TEXT("Оригинал"),TEXT("Low / Black"),TEXT("Low / White"),TEXT("Low / Indigo"),TEXT("Low / Wine"),TEXT("Low / Iris"),TEXT("Low / Pine"),TEXT("Street / Orange"),TEXT("Street / Olive"),TEXT("Street / Pink"),TEXT("Street / Grey"),TEXT("Street / Lime"),TEXT("Street / Ice")},
{TEXT("Оригинал"),TEXT("Маска / Smoke"),TEXT("Каска / Black"),TEXT("Каска / Cobalt"),TEXT("Каска / Flame")},
{TEXT("Без принта"),TEXT("757 TEAM"),TEXT("FZM STUNT"),TEXT("WHEELIE BOYZ"),TEXT("REVIVAL"),TEXT("WOW BOYS")}};
}
const TCHAR* FinishNames[]={TEXT("Пластик"),TEXT("Рама"),TEXT("Диски"),TEXT("Ступицы"),TEXT("Руль"),TEXT("Бугель"),TEXT("Подножки"),TEXT("Сиденье"),TEXT("Крылья"),TEXT("Защита"),TEXT("Вилка"),TEXT("Выхлоп"),TEXT("Акцент")};
// Player-facing settings and pause state. Simulation steps never consume menu input.
namespace {
constexpr int32 RampSize=128;

UTexture2D* MakeHudTexture(int32 Width,int32 Height,const FColor* Pixels){
    auto* Texture=UTexture2D::CreateTransient(Width,Height,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels),Width*Height*sizeof(FColor)));
    Texture->NeverStream=true;
    Texture->SRGB=true;
    Texture->Filter=TF_Bilinear;
    Texture->AddressX=TA_Clamp;
    Texture->AddressY=TA_Clamp;
    Texture->UpdateResource();
    return Texture;
}

template<typename Sample>
UTexture2D* MakeHudRamp(bool Vertical,Sample ColorAt){
    FColor Pixels[RampSize];
    for(int32 I=0;I<RampSize;++I)Pixels[I]=ColorAt(float(I)/(RampSize-1));
    return MakeHudTexture(Vertical?1:RampSize,Vertical?RampSize:1,Pixels);
}

void UpdatePaintSquare(TObjectPtr<UTexture2D>& Texture,float Hue){
    TArray<FColor> Pixels;
    Pixels.Reserve(RampSize*RampSize);
    for(int32 Y=0;Y<RampSize;++Y)
        for(int32 X=0;X<RampSize;++X)
            Pixels.Add(MixPaint(Hue,float(X)/(RampSize-1),1.f-float(Y)/(RampSize-1)));
    if(!Texture){
        Texture=MakeHudTexture(RampSize,RampSize,Pixels.GetData());
        return;
    }
    // Keep the upload alive until the render thread has consumed it.
    static const FUpdateTextureRegion2D Region(0,0,0,0,RampSize,RampSize);
    auto* Data=reinterpret_cast<uint8*>(Pixels.GetData());
    Texture->UpdateTextureRegions(0,1,&Region,RampSize*sizeof(FColor),sizeof(FColor),Data,
        [Upload=MoveTemp(Pixels)](uint8*,const FUpdateTextureRegion2D*){});
}

struct FInstrumentText : public FCanvasTextItem {
    using FCanvasTextItem::FCanvasTextItem;
    using FCanvasTextItem::GetTextSize;
};
const TCHAR* Models[]={TEXT("REARLINE S-01"),TEXT("Yamaha YZ450F"),TEXT("Yamaha MT-09 SP")};
const TCHAR* Assists[]={TEXT("Новичок"),TEXT("Спорт"),TEXT("Симулятор")};
const TCHAR* QualityNames[]={TEXT("Низкое"),TEXT("Среднее"),TEXT("Высокое"),TEXT("Ультра")};
const TCHAR* SwitchLabel(bool B){return B?TEXT("Вкл"):TEXT("Выкл");}
int Cycle(int I,int D,int N){return (I+D+N)%N;}
constexpr int FrameCaps[]={0,30,60,90,120,144,165,240};
const FIntPoint Sizes[]={{1280,720},{1600,900},{1920,1080},{2560,1440},{3840,2160}};
float MenuScale(float W,float H){return FMath::Max(.25f,FMath::Min(W/1280.f,H/720.f));}
}
struct FRideKey { FKey Key; const TCHAR* Name; };
static const TArray<FRideKey>& RideKeys(){
    static const TArray<FRideKey> List={
        {EKeys::W,TEXT("Газ")},
        {EKeys::S,TEXT("Задний тормоз")},
        {EKeys::SpaceBar,TEXT("Передний тормоз / прыжок")},
        {EKeys::A,TEXT("Руль влево")},
        {EKeys::D,TEXT("Руль вправо")},
        {EKeys::LeftShift,TEXT("Сцепление / спринт")},
        {EKeys::Q,TEXT("Передача ниже")},
        {EKeys::E,TEXT("Передача выше")},
        {EKeys::Up,TEXT("Вес вперёд")},
        {EKeys::Down,TEXT("Вес назад")},
        {EKeys::Left,TEXT("Вес влево")},
        {EKeys::Right,TEXT("Вес вправо")},
        {EKeys::Z,TEXT("Левая рука")},
        {EKeys::X,TEXT("Правая рука")},
        {EKeys::F,TEXT("Площадка и бугель")},
        {EKeys::G,TEXT("Сиденье и бугель")},
        {EKeys::One,TEXT("Сидя")},
        {EKeys::Two,TEXT("На подножках")},
        {EKeys::Three,TEXT("Стойка на сиденье")},
        {EKeys::Four,TEXT("На колене")},
        {EKeys::Five,TEXT("Два колена")},
        {EKeys::Six,TEXT("На корточках")},
        {EKeys::L,TEXT("Слезть / сесть")},
        {EKeys::K,TEXT("Перепрыжки")},
        {EKeys::P,TEXT("Круг на упоре")},
        {EKeys::Seven,TEXT("Боком")},
        {EKeys::Eight,TEXT("Голень поперёк седла")},
        {EKeys::LeftControl,TEXT("Присед / касание рукой")},
        {EKeys::C,TEXT("Камера / присед")},
        {EKeys::B,TEXT("Вид сбоку")},
        {EKeys::V,TEXT("Свободный обзор")},
        {EKeys::F2,TEXT("Осмотр")},
        {EKeys::H,TEXT("Телеметрия")},
        {EKeys::R,TEXT("На старт")},
        {EKeys::T,TEXT("Замедление")},
        {EKeys::Tab,TEXT("Сменить технику")},
        {EKeys::M,TEXT("Режим помощи")},
        {EKeys::F5,TEXT("Низкое качество")},
        {EKeys::F6,TEXT("Среднее качество")},
        {EKeys::F7,TEXT("Высокое качество")},
        {EKeys::F8,TEXT("Ультра")},
        {EKeys::LeftAlt,TEXT("Медленный шаг")}
    };
    return List;
}
FKey ARearlinePawn::Binding(FKey Action) const {
    const FKey* K=Rebind.Find(Action);
    return K?*K:Action;
}
FString ARearlinePawn::BindingLabel(FKey Action) const {
    FKey K=Binding(Action);
    if(K==EKeys::Down)return TEXT("↓");
    if(K==EKeys::Up)return TEXT("↑");
    return K.GetDisplayName().ToString();
}
void ARearlinePawn::LoadYamaha(){
    for(const TCHAR* Id:{TEXT("YZ"),TEXT("MT")}){
        int PartIndex=rl::Chassis;
        for(const TCHAR* Part:{TEXT("Chassis"),TEXT("Steering"),TEXT("Fork"),TEXT("Rear"),TEXT("Front")}){
            FString Key=FString::Printf(TEXT("SM_%s_%s"),Id,Part);
            UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Rearline/Yamaha/%s.%s"),*Key,*Key));
            UStaticMeshComponent* Obj=nullptr;
            if(Mesh){
                Obj=NewObject<UStaticMeshComponent>(this);
                Obj->SetupAttachment(Parts[PartIndex]);
                Obj->SetMobility(EComponentMobility::Movable);
                Obj->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Obj->SetCanEverAffectNavigation(false);
                Obj->SetStaticMesh(Mesh); Obj->SetVisibility(false); Obj->RegisterComponent();
            }
            Imported.Add(Obj); ++PartIndex;
        }
    }
}
FString ARearlinePawn::Label() const {return Models[BikeId];}
void ARearlinePawn::StoreOptions(bool Write){
    const TCHAR* Section=TEXT("Rearline.Player");
    auto Number=[&](const TCHAR* Key,float& Value,float Lo,float Hi){
        if(Write) GConfig->SetFloat(Section,Key,Value,GGameUserSettingsIni);
        else {GConfig->GetFloat(Section,Key,Value,GGameUserSettingsIni);Value=FMath::Clamp(Value,Lo,Hi);}
    };
    auto Flag=[&](const TCHAR* Key,bool& Value){
        if(Write) GConfig->SetBool(Section,Key,Value,GGameUserSettingsIni);
        else GConfig->GetBool(Section,Key,Value,GGameUserSettingsIni);
    };
    for(int A=0;A<3;A++)for(int J=0;J<6;J++){
        float Value=Outfit[A][J];Number(*FString::Printf(TEXT("Outfit%d_%d"),A,J),Value,0,ItemsPerSlot[J+1]-1);
        Outfit[A][J]=FMath::IsFinite(Value)?int(Value):0;
    }
    float Avatar=RiderChoice;Number(TEXT("Rider"),Avatar,0,2);RiderChoice=int(Avatar);
    float Angle=View.mode;Number(TEXT("CameraMode"),Angle,0,5); View.mode=int(Angle);
    Number(TEXT("Fov"),FieldOfView,45,95);Number(TEXT("Horizon"),HorizonStability,0,1);
    Number(TEXT("Response"),InputResponse,.4f,2);Number(TEXT("Look"),Look,.2f,2);
    Number(TEXT("Engine"),Motor,0,1);Number(TEXT("Road"),Wind,0,1);Number(TEXT("Impact"),Hits,0,1);
    Number(TEXT("Blur"),Blur,0,.5);
    Flag(TEXT("Hints"),Tips);Flag(TEXT("Compact"),Minimal);Flag(TEXT("Hidden"),bHideInstruments);
    float Mode=int(Simulation.assist);Number(TEXT("Assist"),Mode,0,2);Simulation.assist=rl::Assist(int(Mode));
    Number(TEXT("DeadZone"),DeadZone,0,.4f);Number(TEXT("Curve"),Curve,.6f,2.f);
    float Dist=View.distance,Height=View.height,Follow=View.smoothing;
    Number(TEXT("Distance"),Dist,1.35f,6.f);Number(TEXT("CameraHeight"),Height,.45f,2.f);Number(TEXT("Follow"),Follow,2,20);
    View.distance=Dist;View.height=Height;View.smoothing=Follow;
    for(const auto& Act:RideKeys()){
        FString Key=TEXT("Bind_")+Act.Key.ToString(),Value;
        if(Write)GConfig->SetString(Section,*Key,*Binding(Act.Key).ToString(),GGameUserSettingsIni);
        else if(GConfig->GetString(Section,*Key,Value,GGameUserSettingsIni)){
            FKey Chosen{FName(*Value)};
            if(Chosen.IsValid() && Chosen!=EKeys::Escape) Rebind.Add(Act.Key,Chosen);
        }
    }
    if(Write)GConfig->Flush(false,GGameUserSettingsIni);
}
TArray<FString> ARearlinePawn::Rows() const {
    switch(Page){
    case Panel::Home:return {TEXT("Продолжить"),TEXT("Гараж"),TEXT("Начать заново"),TEXT("Графика"),TEXT("Управление и камера"),TEXT("Звук"),TEXT("Гардероб"),TEXT("Выйти из игры")};
    case Panel::Garage:return {Models[0],Models[1],Models[2]};
    case Panel::Display:return {TEXT("Общее качество"),TEXT("Режим экрана"),TEXT("Разрешение"),TEXT("Лимит FPS"),TEXT("Вертикальная синхр."),TEXT("Текстуры"),TEXT("Тени"),TEXT("Освещение"),TEXT("Отражения"),TEXT("Детали графики")};
    case Panel::Control:return {TEXT("Помощь в езде"),TEXT("Отклик управления"),TEXT("Чувствительность мыши"),TEXT("Угол обзора"),TEXT("Стабилизация"),TEXT("Телеметрия"),TEXT("Подсказки"),TEXT("Камера"),TEXT("Клавиши"),TEXT("Точная настройка")};
    case Panel::Keys:{
        TArray<FString> L={TEXT("Группа")};
        for(int I=0;I<8 && KeyGroup*8+I<RideKeys().Num();++I)L.Add(RideKeys()[KeyGroup*8+I].Name);
        L.Add(TEXT("Вернуть все клавиши"));return L;
    }
    case Panel::Extra:return {TEXT("Дистанция камеры"),TEXT("Высота камеры"),TEXT("Скорость слежения"),TEXT("Мёртвая зона"),TEXT("Кривая стиков")};
    case Panel::Video:return {TEXT("Сглаживание"),TEXT("Эффекты"),TEXT("Постобработка"),TEXT("Дальность прорисовки"),TEXT("Растительность"),TEXT("Детали материалов"),TEXT("Размытие в движении")};
    case Panel::Audio:return {TEXT("Двигатель"),TEXT("Шины и ветер"),TEXT("Удары и скольжение")};
    case Panel::Quit:return {TEXT("Остаться в игре"),TEXT("Выйти на рабочий стол")};
    default:return {};
    }
}
FString ARearlinePawn::RowValue(int I) const {
    auto Percent=[](float X){return FString::Printf(TEXT("%.0f %%"),100*X);};
    if(Page==Panel::Garage){
        const TCHAR* Y[]={TEXT("CVT"),TEXT("2026"),TEXT("2025")};return Y[I];
    }
    if(Page==Panel::Keys){
        if(!I)return FString::Printf(TEXT("%d / %d"),KeyGroup+1,(RideKeys().Num()+7)/8);
        if(I==Rows().Num()-1)return TEXT("Сброс");
        if(Listening && Row==I)return TEXT("Нажми клавишу");
        return BindingLabel(RideKeys()[8*KeyGroup+I-1].Key);
    }
    if(Page==Panel::Extra){
        if(I==3)return Percent(DeadZone);
        return FString::Printf(TEXT("%.2f"),I==0?View.distance:I==1?View.height:I==2?View.smoothing:Curve);
    }
    if(Page==Panel::Video){
        auto* S=UGameUserSettings::GetGameUserSettings();
        int Group[]={S->GetAntiAliasingQuality(),S->GetVisualEffectQuality(),S->GetPostProcessingQuality(),S->GetViewDistanceQuality(),S->GetFoliageQuality(),S->GetShadingQuality()};
        return I==6?Percent(Blur):FString(QualityNames[FMath::Clamp(Group[I],0,3)]);
    }
    if(Page==Panel::Audio)return Percent(I==0?Motor:I==1?Wind:Hits);
    if(Page==Panel::Control){
        switch(I){
        case 0:return Assists[int(Simulation.assist)];
        case 1:return Percent(InputResponse);
        case 2:return Percent(Look);
        case 3:return FString::Printf(TEXT("%.0f°"),FieldOfView);
        case 4:return Percent(HorizonStability);
        case 5:return bHideInstruments?TEXT("Скрыта"):Minimal?TEXT("Краткая"):TEXT("Полная");
        case 6:return SwitchLabel(Tips);
        case 7:return FString::Printf(TEXT("%d / 6"),View.mode+1);
        default:return TEXT("Открыть");
        }
    }
    if(Page==Panel::Display){
        auto* S=UGameUserSettings::GetGameUserSettings();
        auto Grade=[](int V){return V>=0 && V<=3?QualityNames[V]:TEXT("Своя");};
        FIntPoint Size=S->GetScreenResolution();
        switch(I){
        case 0:return Grade(S->GetOverallScalabilityLevel());
        case 1:return S->GetFullscreenMode()==EWindowMode::Windowed?TEXT("В окне"):S->GetFullscreenMode()==EWindowMode::WindowedFullscreen?TEXT("Без рамки"):TEXT("На весь экран");
        case 2:return S->GetFullscreenMode()==EWindowMode::WindowedFullscreen?TEXT("Рабочий стол"):FString::Printf(TEXT("%d × %d"),Size.X,Size.Y);
        case 3:return S->GetFrameRateLimit()>0?FString::FromInt(int(S->GetFrameRateLimit())):TEXT("Без лимита");
        case 4:return SwitchLabel(S->IsVSyncEnabled());
        case 5:return Grade(S->GetTextureQuality());
        case 6:return Grade(S->GetShadowQuality());
        case 7:return Grade(S->GetGlobalIlluminationQuality());
        case 8:return Grade(S->GetReflectionQuality());
        default:return TEXT("Открыть");
        }
    }
    return {};
}
void ARearlinePawn::Preview(){
    BikeId=Row;View.inspect=true;RestartRide(Row==0);Audio->PauseAudio(true);
}
void ARearlinePawn::ShowPanel(Panel Target){
    auto* PC=Cast<APlayerController>(GetController());
    Page=Target;Row=0;
    if(Target==Panel::Ride){
        PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());Audio->PauseAudio(false);
        StoreOptions(true);
    }else{
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        PC->GetMousePosition(PointerX,PointerY);
        Audio->PauseAudio(true);
        if(Target==Panel::Garage){
            Parked=Walker;BeforeRide=Simulation;BeforeView=View;BeforeBike=BikeId;Row=BikeId;Preview();
        }
    }
}
void ARearlinePawn::Back(){
    auto& Shop=Workshop->State();
    if(Page==Panel::Paint){Shop.Config(true);Page=Panel::Garage;Row=BikeId;Preview();return;}
    if(Page==Panel::Home){ ShowPanel(Panel::Ride);return; }
    if(Page==Panel::Keys||Page==Panel::Extra||Page==Panel::Video){
        int ParentRow=Page==Panel::Keys?8:9;
        ShowPanel(Page==Panel::Video?Panel::Display:Panel::Control);Row=ParentRow;return;
    }
    const Panel Prior=Page;
    if(Page==Panel::Garage){
        BikeId=BeforeBike;RestartRide(BikeId==0);Simulation=BeforeRide;Simulation.rail=Geometry.rail;Walker=Parked;View=BeforeView;Pose(0);
    }
    ShowPanel(Panel::Home);
    Row=Prior==Panel::Garage?1:Prior==Panel::Display?3:Prior==Panel::Control?4:Prior==Panel::Audio?5:7;
}
void ARearlinePawn::Adjust(int D){
    if(Page==Panel::Home&&Row==6){
        int Next=Cycle(RiderChoice,D,3);
        if(LoadRider(Next)){RiderChoice=Next;Pose(0);StoreOptions(true);}
        return;
    }
    if(Page==Panel::Garage){ Row=Cycle(Row,D,3);Preview();return; }
    if(Page==Panel::Keys){
        if(!Row)KeyGroup=Cycle(KeyGroup,D,(RideKeys().Num()+7)/8);
        else if(Row==Rows().Num()-1)Rebind.Empty();
        else Listening=true;
        return;
    }
    if(Page==Panel::Extra){
        if(Row==0)View.distance=rl::clamp(View.distance+.15*D,1.35,6);
        if(Row==1)View.height=rl::clamp(View.height+.05*D,.45,2);
        if(Row==2)View.smoothing=rl::clamp(View.smoothing+D,2,20);
        if(Row==3)DeadZone=FMath::Clamp(DeadZone+.01f*D,0.f,.4f);
        if(Row==4)Curve=FMath::Clamp(Curve+.05f*D,.6f,2.f);
        return;
    }
    if(Page==Panel::Video){
        auto* S=UGameUserSettings::GetGameUserSettings();
        auto Step=[&](int Q){return Cycle(Q,D,4);};
        switch(Row){
        case 0:S->SetAntiAliasingQuality(Step(S->GetAntiAliasingQuality()));break;
        case 1:S->SetVisualEffectQuality(Step(S->GetVisualEffectQuality()));break;
        case 2:S->SetPostProcessingQuality(Step(S->GetPostProcessingQuality()));break;
        case 3:S->SetViewDistanceQuality(Step(S->GetViewDistanceQuality()));break;
        case 4:S->SetFoliageQuality(Step(S->GetFoliageQuality()));break;
        case 5:S->SetShadingQuality(Step(S->GetShadingQuality()));break;
        default:Blur=FMath::Clamp(Blur+D*.02f,0.f,.5f);return;
        }
        S->ApplyNonResolutionSettings();S->SaveSettings();return;
    }
    if(Page==Panel::Audio){
        float& Amount=Row==0?Motor:Row==1?Wind:Hits;
        Amount=FMath::Clamp(Amount+D*.05f,0.f,1.f);
    }else if(Page==Panel::Control){
        switch(Row){
        case 0:Simulation.assist=rl::Assist(Cycle(int(Simulation.assist),D,3));break;
        case 1:InputResponse=FMath::Clamp(InputResponse+D*.1f,.4f,2.f);break;
        case 2:Look=FMath::Clamp(Look+D*.1f,.2f,2.f);break;
        case 3:FieldOfView=FMath::Clamp(FieldOfView+D*2.f,45.f,95.f);break;
        case 4:HorizonStability=FMath::Clamp(HorizonStability+D*.05f,0.f,1.f);break;
        case 5:{int Hud=Cycle(bHideInstruments?2:Minimal?1:0,D,3);Minimal=Hud==1;bHideInstruments=Hud==2;break;}
        case 6:Tips=!Tips;break;
        case 8:ShowPanel(Panel::Keys);return;
        case 9:ShowPanel(Panel::Extra);return;
        case 7:View.inspect=false;View.mode=Cycle(View.mode,D,6);View.snap=true;View.intro=0;break;
        }
    }else if(Page==Panel::Display){
        auto* S=UGameUserSettings::GetGameUserSettings();
        auto Step=[&](int Q){return Cycle(FMath::Clamp(Q,0,3),D,4);};
        switch(Row){
        case 0:ApplyQuality(Step(S->GetOverallScalabilityLevel()));return;
        case 1:S->SetFullscreenMode(EWindowMode::Type(Cycle(int(S->GetFullscreenMode()),D,3)));break;
        case 2:{
            if(S->GetFullscreenMode()==EWindowMode::WindowedFullscreen)S->SetFullscreenMode(EWindowMode::Windowed);
            int I=0;for(int J=0;J<5;++J)if(Sizes[J]==S->GetScreenResolution())I=J;
            S->SetScreenResolution(Sizes[Cycle(I,D,5)]);break;}
        case 3:{
            int I=0;for(int J=0;J<8;++J)if(FrameCaps[J]==int(S->GetFrameRateLimit()))I=J;
            S->SetFrameRateLimit(FrameCaps[Cycle(I,D,8)]);break;}
        case 4:S->SetVSyncEnabled(!S->IsVSyncEnabled());break;
        case 5:S->SetTextureQuality(Step(S->GetTextureQuality()));break;
        case 6:S->SetShadowQuality(Step(S->GetShadowQuality()));break;
        case 7:S->SetGlobalIlluminationQuality(Step(S->GetGlobalIlluminationQuality()));break;
        case 8:S->SetReflectionQuality(Step(S->GetReflectionQuality()));break;
        case 9:ShowPanel(Panel::Video);return;
        }
        if(Row==1 || Row==2){S->ApplyResolutionSettings(false);S->ConfirmVideoMode();}
        else S->ApplyNonResolutionSettings();
        S->SaveSettings();
    }
}
void ARearlinePawn::Accept(){
    auto& Shop=Workshop->State();
    if(Page==Panel::Paint){
        if(Row<6)return;
        if(Row!=6 && !Shop.Names[BikeId].IsValidIndex(Shop.Slot))return;
        if(Row==6||Row==8){Shop.Draft.Empty();Shop.Editing=Row;return;}
        Shop.Save(BikeId,Row);
        if(Row==7){Shop.Select(Shop.Part,BikeId);RestartRide(!BikeId);Audio->PauseAudio(true);}
        return;
    }
    if(Page==Panel::Home){
        switch(Row){
        case 0:Back();break;
        case 1:ShowPanel(Panel::Garage);break;
        case 2:View.inspect=false;RestartRide(BikeId==0);Back();break;
        case 3:ShowPanel(Panel::Display);break;
        case 4:ShowPanel(Panel::Control);break;
        case 5:ShowPanel(Panel::Audio);break;
        case 6:
            Parked=Walker;BeforeRide=Simulation;BeforeView=View;
            Page=Panel::Closet;Row=0;TryOn=-1;FitZoom=1;GarageYaw=.32f;View.inspect=false;
            RestartRide(!BikeId);Audio->PauseAudio(true);break;
        case 7:ShowPanel(Panel::Quit);break;
        }
    }else if(Page==Panel::Garage){
        View=BeforeView;View.inspect=false;BikeId=Row;
        if(BikeId==BeforeBike){Back();ShowPanel(Panel::Ride);return;}
        RestartRide(BikeId==0);ShowPanel(Panel::Ride);
    }else if(Page==Panel::Quit){
        if(!Row)Back();
        else {StoreOptions(true);UKismetSystemLibrary::QuitGame(this,Cast<APlayerController>(GetController()),EQuitPreference::Quit,false);}
    }else Adjust(1);
}
bool ARearlinePawn::MenuInput(APlayerController* PC,float Dt){
    auto& Shop=Workshop->State();
    auto Edge=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
    bool Escape=Edge(EKeys::Escape)||Edge(EKeys::Gamepad_Special_Right);
    if(Page==Panel::Ride){
        if(!Escape)return false;
        ShowPanel(Panel::Home);return true;
    }
    if(Listening){
        if(Escape||Edge(EKeys::RightMouseButton)||Edge(EKeys::Gamepad_FaceButton_Right)){Listening=false;return true;}
        TArray<FKey> All;EKeys::GetAllKeys(All);
        for(const auto& Key:All){
            if(!Edge(Key)||Key.IsGamepadKey()||Key.IsMouseButton()||Key.IsAxis1D()||Key==EKeys::MouseScrollUp||Key==EKeys::MouseScrollDown||Key==EKeys::AnyKey)continue;
            FKey Act=RideKeys()[KeyGroup*8+Row-1].Key, Old=Binding(Act);
            for(const auto& Other:RideKeys())if(Binding(Other.Key)==Key){ Rebind.Add(Other.Key,Old);break; }
            Rebind.Add(Act,Key);Listening=false;break;
        }
        return true;
    }
    if(Page==Panel::Closet){
        int Width=0,Height=0;PC->GetViewportSize(Width,Height);
        float Scale=MenuScale(Width,Height),X=0,Y=0;
        PC->GetMousePosition(X,Y);X/=Scale;Y/=Scale;
        bool Click=Edge(EKeys::LeftMouseButton);
        if(Escape||Edge(EKeys::RightMouseButton)||Edge(EKeys::Gamepad_FaceButton_Right)||Edge(EKeys::Enter)||(Click&&X>=28&&X<380&&Y>=650&&Y<700)){
            Page=Panel::Home;Row=6;View=BeforeView;
            RestartRide(!BikeId);Simulation=BeforeRide;Walker=Parked;View=BeforeView;Pose(0);
            Audio->PauseAudio(true);StoreOptions(true);return true;
        }
        FitZoom=FMath::Clamp(FitZoom+.08f*(Edge(EKeys::MouseScrollDown)-Edge(EKeys::MouseScrollUp)),.35f,1.15f);
        GarageYaw+=Dt*1.6f*(PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A)+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX));
        if(Click)PointerX=X;
        if(PC->IsInputKeyDown(EKeys::LeftMouseButton)&&X>415)GarageYaw+=.008f*(X-PointerX);
        PointerX=X;
        StudioClock+=Dt;
        Row=Cycle(Row,int(Edge(EKeys::Down)||Edge(EKeys::Gamepad_DPad_Down))-int(Edge(EKeys::Up)||Edge(EKeys::Gamepad_DPad_Up)),7);
        int Dir=int(Edge(EKeys::Right)||Edge(EKeys::Gamepad_DPad_Right))-int(Edge(EKeys::Left)||Edge(EKeys::Gamepad_DPad_Left));
        if(Click&&X>=32&&X<32+7*114&&Y>=21&&Y<76)Row=int((X-32)/114);
        if(Edge(EKeys::Tab))Row=Cycle(Row,1,7);
        const int Count=ItemsPerSlot[Row];
        int Hover=-1;
        for(int I=0;I<Count;I++){
            float L=32+199*(I%2),T=212+53*(I/2);
            if(X>=L&&X<L+190&&Y>=T&&Y<T+46)Hover=I;
        }
        TryOn=Row?Hover:-1;
        if(Click&&Hover>=0){
            if(!Row){if(LoadRider(Hover))RiderChoice=Hover;}
            else {
                Outfit[RiderChoice][Row-1]=Hover;
                if((Row==2||Row==6)&&!Outfit[RiderChoice][0])Outfit[RiderChoice][0]=2;
            }
        }
        if(Dir&&Row==0){
            int Next=Cycle(RiderChoice,Dir,3);
            if(LoadRider(Next))RiderChoice=Next;
        }else if(Dir){
            auto& O=Outfit[RiderChoice];
            O[Row-1]=Cycle(O[Row-1],Dir,ItemsPerSlot[Row]);
            if((Row==2||Row==6)&&!O[0])O[0]=2;
        }
        if(Edge(EKeys::R)||(Click&&X>=28&&X<380&&Y>=596&&Y<635))for(int& V:Outfit[RiderChoice])V=0;
        auto& OutfitNow=Outfit[RiderChoice];
        int Saved[6];FMemory::Memcpy(Saved,OutfitNow,sizeof(Saved));
        if(TryOn>=0){
            OutfitNow[Row-1]=TryOn;
            if((Row==2||Row==6)&&!OutfitNow[0])OutfitNow[0]=2;
        }
        Pose(Dt);
        FMemory::Memcpy(OutfitNow,Saved,sizeof(Saved));return true;
    }
    if(Page==Panel::Garage && (Edge(EKeys::F)||Edge(EKeys::Gamepad_FaceButton_Top))){
        Page=Panel::Paint;GarageYaw=1.21f;Shop.Elevation=.19f;Shop.Slot=0;Shop.Tool=0;Shop.Sheet=0;Shop.Library=false;Shop.Drag=0;Shop.Select(0,BikeId);Shop.Wide=true;Row=5;RestartRide(!BikeId);Audio->PauseAudio(true);return true;
    }
    if(Page==Panel::Paint){
        if(Shop.Editing){
            if(Escape)Shop.Editing=0;
            else if(Edge(EKeys::Enter)&&Shop.Draft.Len()){Shop.Save(BikeId,Shop.Editing);Shop.Editing=0;}
            else if(Edge(EKeys::BackSpace))Shop.Draft.LeftChopInline(1);
            else if(Shop.Draft.Len()<12){
                for(TCHAR Ch='A';Ch<='Z';Ch++)if(Edge(FKey(FName(*FString::Chr(Ch)))))Shop.Draft.AppendChar(Ch);
                const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
                for(int N=0;N<10;++N)if(Edge(Digits[N]))Shop.Draft.AppendChar('0'+N);
            }
            return true;
        }
        auto& LookSpec=Shop.Current[BikeId];
        int Width=0,Height=0;PC->GetViewportSize(Width,Height);
        float Scale=MenuScale(Width,Height),MX=-1,MY=-1;
        PC->GetMousePosition(MX,MY);MX/=Scale;MY/=Scale;
        const float ScreenW=Width/Scale;
        bool Click=Edge(EKeys::LeftMouseButton);
        auto Hit=[&](float X,float Y,float W,float H){return MX>=X&&MX<X+W&&MY>=Y&&MY<Y+H;};
        if(Escape||Edge(EKeys::RightMouseButton)||Edge(EKeys::Gamepad_FaceButton_Right)||(Click&&Hit(24,651,360,50))){Back();return true;}
        if(Edge(EKeys::Tab)||Edge(EKeys::Gamepad_FaceButton_Top)||(Click&&Hit(28,92,352,43))){
            Workshop->PreviewPaint(-1);Workshop->DrawBrush(false);
            Shop.Tool=Click?FMath::Clamp(int((MX-28)/88),0,3):Cycle(Shop.Tool,1,4);
            Shop.Library=Shop.Tool==3;Shop.Wide=true;Row=5;Shop.Hover=-1;Shop.Drag=0;Shop.Zoom=1;return true;
        }
        const int LR=int(Edge(EKeys::Right)||Edge(EKeys::Gamepad_DPad_Right))-int(Edge(EKeys::Left)||Edge(EKeys::Gamepad_DPad_Left));
        const int UD=int(Edge(EKeys::Down)||Edge(EKeys::Gamepad_DPad_Down))-int(Edge(EKeys::Up)||Edge(EKeys::Gamepad_DPad_Up));
        bool Confirm=Edge(EKeys::Enter)||Edge(EKeys::Gamepad_FaceButton_Bottom);
        if(Edge(EKeys::SpaceBar)||(Click&&Hit(ScreenW-222,31,190,43))){Shop.Wide=!Shop.Wide;Shop.Zoom=1;}
        int Wheel=int(Edge(EKeys::MouseScrollDown))-int(Edge(EKeys::MouseScrollUp));
        if(MX>404&&(Shop.Tool!=2||PC->IsInputKeyDown(EKeys::LeftShift)))Shop.Zoom=FMath::Clamp(Shop.Zoom+Wheel*.09f,.65f,1.8f);
        if(((Click&&Shop.Tool!=2)||Edge(EKeys::MiddleMouseButton))&&MX>404&&MY>90){Shop.Drag=3;PointerX=MX;PointerY=MY;}
        if(!PC->IsInputKeyDown(EKeys::LeftMouseButton)&&!PC->IsInputKeyDown(EKeys::MiddleMouseButton))Shop.Drag=0;
        if(Shop.Drag==3){GarageYaw+=(MX-PointerX)*.009f;Shop.Elevation=FMath::Clamp(Shop.Elevation+(MY-PointerY)*.006f,.045f,1.48f);PointerX=MX;PointerY=MY;}
        GarageYaw+=Dt*1.65f*(PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A)+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX));
        if(Shop.Library){
            int Count=Shop.Names[BikeId].Num();
            Row=5+Cycle(Row-5,UD,Count?5:2);
            if(Click&&Hit(28,183,352,55))Shop.Slot=Count?Cycle(Shop.Slot,MX<204?-1:1,Count):0;
            if(Count&&LR)Shop.Slot=Cycle(Shop.Slot,LR,Count);
            for(int I=0;I<(Count?4:1);++I)if(Click&&Hit(28,258+I*57,352,48)){Row=6+I;Confirm=true;}
            if(Confirm){if(Row==5)Row=Count?7:6;Accept();}
            return true;
        }
        if(Shop.Tool==1){
            int Kit=-1;
            if((Click&&Hit(28,148,352,35))||(Wheel&&MX<404))Shop.Sheet=1-Shop.Sheet;
            if(Hit(28,188,352,37))Kit=0;
            for(int I=0;I<6;I++)if(Hit(28+180*(I%2),236+114*(I/2),172,104))Kit=1+I+6*Shop.Sheet;
            if(UD||LR){Kit=Cycle(LookSpec.Kit,UD?UD:LR,13);Shop.Sheet=Kit>6;Confirm=true;}
            if((Click||Confirm)&&Kit>=0){
                LookSpec.Kit=Kit;
                if(Kit)for(int G:{0,1,2,3,8,12})LookSpec.Paint[G]=FColor(0,0,0,0);
                Shop.Select(Shop.Part,BikeId);Shop.Wide=true;
                Workshop->PaintFinish();Workshop->PrintLayers();
            }
            Workshop->PreviewPaint(-1,Kit);return true;
        }
        if(Shop.Tool==2){
            auto& VinylLayers=LookSpec.Layers;
            auto& Brush=Shop.Brush;
            int& Sel=Shop.Selected;
            bool Change=false;
            if(Click&&Hit(28,153,352,45)){
                Sel=Cycle(Sel+1,MX<204?-1:1,VinylLayers.Num()+1)-1;
                if(VinylLayers.IsValidIndex(Sel))Brush=VinylLayers[Sel];
            }
            if(Click&&Hit(28,211,352,57))Change=true;
            if(Change||LR){Brush.Art=Cycle(Brush.Art,LR?LR:MX<204?-1:1,PrintCount);Change=true;}
            for(int I=0;I<16;I++)if(Click&&Hit(28+44*(I%8),286+33*(I/8),42,31)){
                Brush.Ink=StudioColor(I);Change=true;
            }
            const bool OnModel=MX>411&&MY>90&&MY<Height/Scale-72;
            if(Click&&Hit(28,382,352,32))Shop.Drag=4;
            if(Click&&Hit(28,447,352,32))Shop.Drag=5;
            if(Shop.Drag==4){Brush.Width=4+121*FMath::Clamp((MX-28)/352,0.f,1.f);Change=true;}
            if(Shop.Drag==5){Brush.Angle=360*FMath::Clamp((MX-28)/352,0.f,1.f)-180;Change=true;}
            if(OnModel&&Wheel&&!PC->IsInputKeyDown(EKeys::LeftShift)){
                Brush.Width=FMath::Clamp(Brush.Width-Wheel*2.f,4.f,125.f);Change=true;
            }
            if(Edge(EKeys::Delete)||(Click&&Hit(208,496,172,42))){
                if(VinylLayers.IsValidIndex(Sel)){VinylLayers.RemoveAt(Sel);Sel=-1;Workshop->PrintLayers();}
                else if(VinylLayers.Num()){VinylLayers.Pop();Workshop->PrintLayers();}
            }
            if(Click&&Hit(28,496,172,42))Sel=-1;
            if(Change&&VinylLayers.IsValidIndex(Sel)){auto& Dest=VinylLayers[Sel];Dest.Angle=Brush.Angle;Dest.Art=Brush.Art;Dest.Width=Brush.Width;Dest.Ink=Brush.Ink;Brush=Dest;Workshop->PrintLayers();}
            if(OnModel&&!Shop.Drag&&(Click||Sel<0)){
                if(Shop.Aiming&&!Click&&!Change&&MX==PointerX&&MY==PointerY&&
                    !PC->IsInputKeyDown(EKeys::A)&&!PC->IsInputKeyDown(EKeys::D))return true;
                PointerX=MX;PointerY=MY;
                FVector Eye,Direction;
                if(PC->DeprojectMousePositionToWorld(Eye,Direction)){
                    const auto Right=FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
                    if(Workshop->AimVinyl(Eye,Direction,Right)&&Click){
                        if(VinylLayers.IsValidIndex(Sel))VinylLayers[Sel]=Brush;
                        else if(VinylLayers.Num()<24)Sel=VinylLayers.Add(Brush);
                        Workshop->PrintLayers();
                    }
                }
            }else if(Shop.Aiming)Workshop->DrawBrush(false);
            return true;
        }
        if(Click&&Hit(28,207,352,35)){
            Shop.Palette=Cycle(Shop.Palette,MX<204?-1:1,5);
            Workshop->PreviewPaint(-1);
        }
        int Step=UD+(MX<404?Wheel:0)+int(Edge(EKeys::E)||Edge(EKeys::Gamepad_RightShoulder))-int(Edge(EKeys::Q)||Edge(EKeys::Gamepad_LeftShoulder));
        if(Click&&Hit(28,151,352,51))Step=MX<204?-1:1;
        if(Step){Workshop->PreviewPaint(-1);Shop.Select(Shop.Part+Step,BikeId);}
        auto Rail=[&](){LookSpec.Rail=!LookSpec.Rail;RestartRide(!BikeId);Audio->PauseAudio(true);};
        if(Edge(EKeys::B)||(Click&&Hit(28,541,352,43)))Rail();
        if(Edge(EKeys::R)||(Click&&Hit(208,591,172,40))){
            LookSpec=FFinishSpec{};RestartRide(!BikeId);Audio->PauseAudio(true);Shop.Select(Shop.Part,BikeId);return true;
        }
        if(Edge(EKeys::BackSpace)||(Click&&Hit(28,591,172,40))){
            LookSpec.Paint[Shop.Part]=FColor(0,0,0,0);Shop.Select(Shop.Part,BikeId);Workshop->PaintFinish();return true;
        }
        Shop.Hover=-1;
        for(int I=0;I<32;++I)if(Hit(29+44*(I%8),246+38*(I/8),41,36))Shop.Hover=I+32*Shop.Palette;
        Workshop->PreviewPaint(Shop.Hover);
        int Pick=Click?Shop.Hover:-1;
        if(LR){Pick=Cycle(FMath::Max(Shop.Swatch,0),LR,160);Shop.Palette=Pick/32;}
        if(Confirm&&Shop.Hover>=0)Pick=Shop.Hover;
        if(Click&&Hit(28,406,352,82))Shop.Drag=1;
        if(Click&&Hit(28,495,352,30))Shop.Drag=2;
        if(Pick>=0||Shop.Drag==1||Shop.Drag==2){
            if(Shop.Part==5&&!LookSpec.Rail)Rail();
            auto& C=LookSpec.Paint[Shop.Part];
            if(Pick>=0){
                C=StudioColor(Pick);float Prior=Shop.Zoom;bool Overview=Shop.Wide;
                Shop.Select(Shop.Part,BikeId);Shop.Zoom=Prior;Shop.Wide=Overview;
            }else{
                if(Shop.Drag==1){Shop.Sat=FMath::Clamp((MX-28)/351,0.f,1.f);Shop.Light=FMath::Clamp((488-MY)/82,0.f,1.f);}
                else Shop.Hue=FMath::Clamp((MX-28)/351,0.f,1.f)*359.99f;
                C=MixPaint(Shop.Hue,Shop.Sat,Shop.Light);Shop.Swatch=-2;
            }
            Workshop->PaintFinish();
        }
        return true;
    }
    if(Page==Panel::Garage){
        GarageYaw+=Dt*(PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A)+PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX));
        GarageDistance=FMath::Clamp(GarageDistance+Dt*(PC->IsInputKeyDown(EKeys::S)-PC->IsInputKeyDown(EKeys::W)),3.6f,6.f);
    }
    if(Escape||Edge(EKeys::Gamepad_FaceButton_Right)||Edge(EKeys::RightMouseButton)){Back();return true;}
    const int N=Rows().Num();
    int Width=0,Height=0;PC->GetViewportSize(Width,Height);
    float X=0,Y=0,K=MenuScale(Width,Height);
    bool Click=Edge(EKeys::LeftMouseButton);
    int Previous=Row;
    if(PC->GetMousePosition(X,Y) && (Click||X!=PointerX||Y!=PointerY)){
        PointerX=X;PointerY=Y;X/=K;Y/=K;
        if(Click && X<215 && Y>Height/K-78){Back();return true;}
        int Hover=FMath::FloorToInt((Y-157.f)/46.f);
        if(X>=50 && X<534 && Hover>=0 && Hover<N){
            Row=Hover;
            if(Click){
                if(Page==Panel::Garage && Row!=Previous)Preview();
                if((Page!=Panel::Home&&Page!=Panel::Garage&&Page!=Panel::Quit))Adjust(X<429?-1:1);
                else Accept();
                return true;
            }
        }
    }
    if(Edge(EKeys::Up)||Edge(EKeys::Gamepad_DPad_Up)||Edge(EKeys::MouseScrollUp)) Row=Cycle(Row,-1,N);
    if(Edge(EKeys::Down)||Edge(EKeys::Gamepad_DPad_Down)||Edge(EKeys::MouseScrollDown)) Row=Cycle(Row,1,N);
    if(Row!=Previous && Page==Panel::Garage)Preview();
    if(Edge(EKeys::Left)||Edge(EKeys::Gamepad_DPad_Left))Adjust(-1);
    if(Edge(EKeys::Right)||Edge(EKeys::Gamepad_DPad_Right))Adjust(1);
    if(Edge(EKeys::Enter)||Edge(EKeys::Gamepad_FaceButton_Bottom))Accept();
    return true;
}

void ARearlineHUD::DrawHUD(){
    Super::DrawHUD();
    auto* B=PlayerOwner?Cast<ARearlinePawn>(PlayerOwner->GetPawn()):nullptr;
    if(!B||!Canvas)return;
    using P=ARearlinePawn::Panel;
    const auto& R=B->Simulation;
    const auto& S=R.s;
    const float K=MenuScale(Canvas->SizeX,Canvas->SizeY), W=Canvas->SizeX/K,H=Canvas->SizeY/K;
    const FLinearColor Ink(.006f,.011f,.021f),Snow(.97f,.985f,1),Mist(.6f,.69f,.79f),Ice(.12f,.84f,1),Hot(1,.32f,.13f);
    auto Box=[&](float X,float Y,float Width,float Height,FLinearColor C){DrawRect(C,X*K,Y*K,Width*K,Height*K);};
    auto Line=[&](float X,float Y,float X2,float Y2,FLinearColor C,float Thickness=1.f){
        DrawLine(X*K,Y*K,X2*K,Y2*K,C,Thickness*K);
    };
    auto Txt=[&](float X,float Y,float Size,const FString& Str,FLinearColor C,bool Strong=false,bool Right=false){
        UFont* Face=GEngine->GetMediumFont();
        if(!Face)return;
        FSlateFontInfo Font(Face,FMath::Max(7,FMath::RoundToInt(Size*K*.75f)),FName(Strong?TEXT("Bold"):TEXT("Regular")));
        if(B->Page!=P::Ride){
            // Resolve locally installed typefaces. Retain the UE fallback on other systems.
            static const auto Typefaces=[](){
                TArray<TStrongObjectPtr<UFont>> Result;
                const FString Root=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"))/TEXT("Fonts");
                for(auto File:{TEXT("segoeui.ttf"),TEXT("segoeuib.ttf"),TEXT("arialbi.ttf")}){
                    FString Path=Root/File;
                    if(FPaths::FileExists(Path)){
                        UFont* Typeface=NewObject<UFont>(GetTransientPackage());
                        Typeface->FontCacheType=EFontCacheType::Runtime;
                        Typeface->GetMutableInternalCompositeFont()=FCompositeFont(FName(TEXT("Studio")),Path,EFontHinting::Auto,EFontLoadingPolicy::LazyLoad);
                        Result.Emplace(Typeface);
                    }else Result.AddDefaulted();
                }
                return Result;
            }();
            auto* Family=Typefaces[Size>=26?2:Strong?1:0].Get();
            if(Family)Font=FSlateFontInfo(Family,FMath::RoundToFloat(Size*K*.76f),FName(TEXT("Studio")));
        }
        FInstrumentText Item(FVector2D(FMath::RoundToFloat(X*K),FMath::RoundToFloat(Y*K)),FText::FromString(Str),Font,C);
        if(Right)Item.Position.X-=Item.GetTextSize(1.f).X;
        if(C.R>.05f&&B->Page==P::Ride)Item.EnableShadow(FLinearColor(0,0,0,.78f),FVector2D(1,1)*K);
        Canvas->DrawItem(Item);
    };
    auto DrawTile=[&](UTexture2D* Texture,float X,float Y,float Width,float Height,FLinearColor Tint,bool Flip=false){
        FCanvasTileItem Item(FVector2D(X*K,Y*K),Texture->GetResource(),FVector2D(Width*K,Height*K),
            FVector2D(0,Flip?1:0),FVector2D(1,Flip?0:1),Tint);
        Item.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    };
    auto Fade=[&](float Y,float Depth,bool Bottom){
        if(!FadeMask)FadeMask=MakeHudRamp(true,[](float T){
            return FColor(255,255,255,FMath::RoundToInt(255*T*T));
        });
        DrawTile(FadeMask,0,Y,W,Depth,FLinearColor(.002f,.005f,.009f,.74f),!Bottom);
    };
    auto Brand=[&](float X,float Y){
        for(int I=0;I<3;++I)Line(X+I*8,Y+16,X+8+I*8,Y,FLinearColor(.06f,.42f+.22f*I,1),5);
        Txt(X+35,Y-3,17,TEXT("REARLINE"),Snow,true);
    };
    if(B->Page==P::Closet){
        const FLinearColor Mint(1.f,.51f,.18f);
        Fade(H-104,104,true);
        for(int I=0;I<128;I++){
            float X=FMath::RoundToFloat(5*I*K),Next=FMath::RoundToFloat(5*(I+1)*K);
            DrawRect(FLinearColor(.002f,.004f,.009f,.98f*FMath::SmoothStep(0.f,235.f,640.f-5*I)),X,0,Next-X,H*K);
        }
        Fade(0,148,false);
        const TCHAR* Category[]={TEXT("Райдер"),TEXT("Верх"),TEXT("Палитра"),TEXT("Джинсы"),TEXT("Обувь"),TEXT("Каски"),TEXT("Принты")};
        const int Slot=B->Row,Count=ItemsPerSlot[Slot];
        int Selected=Slot?B->Outfit[B->RiderChoice][Slot-1]:B->RiderChoice;
        const int Visible=B->TryOn>=0?B->TryOn:Selected;
        for(int I=0;I<7;I++){
            const float X=32+I*114;
            Txt(X,34,18,Category[I],Slot==I?Snow:Mist,true);
            Box(X,68,114,1,FLinearColor(.35f,.38f,.43f,.6f));
            if(Slot==I)Box(X,66,88,3,Mint);
        }
        Txt(W-32,32,17,TEXT("REARLINE     /     FITTING ROOM"),Snow,true,true);
        Txt(32,111,14,FString::Printf(TEXT("КОЛЛЕКЦИЯ     /     %02d    —    %02d"),Visible+1,Count),Mint,true);
        Txt(29,133,36,FString(ClosetItems[Slot][Visible]).ToUpper(),Snow,true);
        const uint32 Cloth[]={0x191b22,0xe5e2d9,0x293d84,0x871f39,0x54329a,0x126b6b,0xf57827,0x87907a,0xea5098,0x434855,0xb7e827,0x93c4e7};
        const uint32 Denim[]={0,0x263953,0x171820,0x47658a,0x54583b,0x2d303a,0x90705f,0xabc0cf,0x432647};
        for(int I=0;I<Count;I++){
            const float X=32+199*(I%2),Y=212+53*(I/2);
            bool Hover=I==B->TryOn,Active=I==Selected;
            Box(X,Y,190,46,Hover?Snow:Active?FLinearColor(.24f,.085f,.024f):FLinearColor(.022f,.027f,.037f,.9f));
            if(Active)Box(X,Y,3,46,Mint);
            if(Slot==2||((Slot==3||Slot==4)&&I)){
                const auto C=FLinearColor::FromSRGBColor(StudioRGB(Slot==3?Denim[I]:Cloth[Slot==2?I:I-1]));
                for(int J=0;J<19;J++)Line(X+12+J,Y+34,X+19+J,Y+12,C,2);
            }else Txt(X+12,Y+14,13,FString::Printf(TEXT("%02d"),I+1),Hover?Ink:Active?Mint:Mist,true);
            Txt(X+46,Y+13,15,ClosetItems[Slot][I],Hover?Ink:Snow,true);
        }
        if(B->TryOn>=0&&Visible!=Selected){
            Txt(32,586,14,TEXT("ПРИМЕРКА    /    Нажми, чтобы надеть"),Mint,true);
        }else Txt(32,602,16,TEXT("R     Исходный образ"),Mist,true);
        Box(30,651,350,48,Mint);Txt(49,662,19,TEXT("Сохранить образ"),Ink,true);
        Txt(360,665,15,TEXT("Esc"),Ink,true,true);
        Txt(W-36,H-53,16,TEXT("Tab    Раздел       A / D    Поворот       Колесо    Приближение"),Snow,true,true);return;
    }
    if(B->Page==P::Paint){
        const auto& Shop=B->Workshop->State();
        const auto& Style=Shop.Current[B->BikeId];
        const auto& Looks=Shop.Names[B->BikeId];
        const FLinearColor PanelInk(.006f,.009f,.016f,.9f),Tile(.035f,.044f,.058f,.8f),Muted(.46f,.55f,.65f),Blue(1.f,.51f,.18f);
        for(int I=0;I<128;I++){
            float X=FMath::RoundToFloat(5*I*K),Next=FMath::RoundToFloat(5*(I+1)*K);
            DrawRect(FLinearColor(.002f,.004f,.009f,.98f*FMath::SmoothStep(0.f,235.f,640.f-5*I)),X,0,Next-X,H*K);
        }
        Fade(0,115,false);
        Txt(28,17,13,TEXT("R E A R L I N E     /     C U S T O M S"),Blue,true);
        Txt(26,35,32,B->Label().ToUpper(),Snow,true);
        const TCHAR* Tabs[]={TEXT("Цвет"),TEXT("Графика"),TEXT("Винил"),TEXT("Пресеты")};
        Box(28,132,352,1,Tile);
        for(int I=0;I<4;++I){
            float X=28+I*88;
            bool Active=Shop.Tool==I;
            if(Active)Box(X,130,80,3,Blue);
            Txt(X+3,97,16,Tabs[I],Active?Snow:Muted,true);
        }
        Fade(H-103,103,true);
        if(Shop.Tool==1){
            const auto& Kits=Collections[B->BikeId];
            Txt(28,155,15,Shop.Sheet?TEXT("‹    STREET SERIES      02 / 02    ›"):TEXT("‹    RACE SERIES         01 / 02    ›"),Blue,true);
            Box(28,188,352,37,Shop.KitHover==0?Snow:Tile);
            Txt(42,196,16,TEXT("Снять графику"),Shop.KitHover==0?Ink:Snow,true);
            for(int N=0;N<6;N++){
                int I=1+N+6*Shop.Sheet;
                float X=28+180*(N%2),Y=236+114*(N/2);
                bool Active=Style.Kit==I;
                const auto& Kit=Kits[I];
                auto RGB=[](uint32 V){return FLinearColor::FromSRGBColor(StudioRGB(V));};
                if(Active||Shop.KitHover==I)Box(X-2,Y-2,176,108,Active?Blue:Snow);
                Box(X,Y,172,104,Tile);Box(X,Y,172,66,RGB(Kit.Body));
                for(int J=0;J<40;J++)Line(X+9+J,Y+65,X+81+J,Y+1,RGB(Kit.Trim),2);
                for(int J=0;J<3;J++)for(int L=0;L<9;L++)Line(X+55+J*16+L,Y+65,X+127+J*16+L,Y+1,RGB(J?Kit.Stripe:Kit.Accent),2);
                Box(X,Y,37,24,PanelInk);Txt(X+8,Y+3,14,FString::Printf(TEXT("%02d"),I),Snow,true);
                Box(X,Y+66,172,38,PanelInk);Txt(X+10,Y+74,16,Kit.Name,Active?Blue:Snow,true);
            }
            Txt(28,597,15,TEXT("Наведи для примерки. Нажми для выбора."),Muted);
            Txt(28,617,14,TEXT("Комплект меняет цвета кузова и дисков."),Muted);
        }else if(Shop.Tool==2){
            const auto& Brush=Shop.Brush;
            bool Picked=Style.Layers.IsValidIndex(Shop.Selected);
            auto Selector=[&](float Y,float Height,const FString& Title){
                Box(28,Y,352,Height,Tile);
                Txt(42,Y+Height/2-16,24,TEXT("‹"),Blue,true);
                Txt(365,Y+Height/2-16,24,TEXT("›"),Blue,true,true);
                Txt(73,Y+Height/2-11,17,Title,Snow,true);
            };
            Selector(153,45,Picked?FString::Printf(TEXT("Слой  %02d   /   %02d"),Shop.Selected+1,Style.Layers.Num()):FString::Printf(TEXT("Новая наклейка   •   %d / 24"),Style.Layers.Num()));
            if(Brush.Art==1||Brush.Art==2){
                Selector(211,57,TEXT(""));
                Txt(62,219,13,Brush.Art==1?TEXT("ХОРОШИЕ ДЕВОЧКИ ПОПАДАЮТ В РАЙ,"):TEXT("НЕ ПРИЖИМАЙСЯ!"),Snow,true);
                Txt(62,239,13,Brush.Art==1?TEXT("А ПЛОХИЕ В ЭТУ МАШИНУ"):TEXT("НЕ В ПОСТЕЛИ!"),Snow,true);
            }else Selector(211,57,PrintsList[Brush.Art]);
            for(int I=0;I<16;I++){
                float X=30+44*(I%8),Y=288+33*(I/8);
                if(Brush.Ink==StudioColor(I))Box(X-3,Y-3,43,32,Blue);
                Box(X,Y,37,26,FLinearColor::FromSRGBColor(StudioColor(I)));
            }
            auto Slider=[&](float Y,const FString& Label,const FString& Value,float T){
                Txt(28,Y-21,15,Label,Muted,true);
                Txt(380,Y-21,16,Value,Snow,true,true);
                Box(28,Y+13,352,4,Tile);Box(28,Y+13,352*T,4,Blue);Box(25+T*352,Y+6,7,18,Snow);
            };
            Slider(382,TEXT("Ширина"),FString::Printf(TEXT("%.0f см"),Brush.Width),(Brush.Width-4)/121);
            Slider(447,TEXT("Поворот"),FString::Printf(TEXT("%+.0f°"),Brush.Angle),(Brush.Angle+180)/360);
            Box(28,496,172,42,Tile);Box(208,496,172,42,Tile);
            Txt(45,506,16,TEXT("+  Новый слой"),Blue,true);
            Txt(224,506,15,Picked?TEXT("Удалить слой"):TEXT("Убрать последний"),Hot,true);
            Txt(335,168,12,FString::Printf(TEXT("%d/%d"),Brush.Art+1,PrintCount),Blue,true,true);
            Txt(28,557,15,Picked?TEXT("Клик по детали переместит наклейку"):TEXT("Выбери место на технике и нажми ЛКМ"),Snow,true);
            Txt(28,583,15,TEXT("Колесо   Размер     Shift + колесо   Камера"),Muted);
            Txt(28,608,15,TEXT("Зажми колесо для вращения камеры"),Muted);
        }else if(Shop.Library){
            Txt(28,151,14,TEXT("МОИ РАСЦВЕТКИ"),Muted,true);
            Box(28,183,352,55,Tile);
            bool Any=Looks.IsValidIndex(Shop.Slot);
            if(Any){Txt(42,193,25,TEXT("‹"),Ice,true);Txt(364,193,25,TEXT("›"),Ice,true,true);}
            Txt(73,199,18,Any?Looks[Shop.Slot].Mid(Looks[Shop.Slot].Find(TEXT("_"))+1):TEXT("Нет сохранений"),Snow,true);
            const TCHAR* Labels[]={TEXT("Сохранить как"),TEXT("Применить"),TEXT("Переименовать"),TEXT("Удалить пресет")};
            for(int I=0;I<(Any?4:1);++I){
                float Y=258+I*57;
                bool Active=B->Row==I+6;
                Box(28,Y,352,48,Active?Blue:Tile);
                Txt(45,Y+12,17,Shop.Editing==I+6?Shop.Draft+TEXT("_"):FString(Labels[I]),Active?Ink:I==3?Hot:Snow,true);
                Txt(361,Y+12,17,Shop.Editing==I+6?TEXT("Enter"):TEXT("›"),Active?Ink:Mist,true,true);
            }
            Txt(28,510,15,Shop.Editing?TEXT("Имя • A–Z, 0–9     Enter  Сохранить"):TEXT("Цвета и бугель сохраняются вместе."),Mist);
            Txt(28,538,15,Shop.Editing?TEXT("Esc   Отменить ввод"):TEXT("Пресеты привязаны к модели."),Mist);
        }else{
            Box(28,151,352,51,Tile);
            Txt(43,159,26,TEXT("‹"),Ice,true);Txt(365,159,26,TEXT("›"),Ice,true,true);
            Txt(77,163,19,FinishNames[Shop.Part],Snow,true);
            Txt(325,167,14,FString::Printf(TEXT("%02d / 13"),Shop.Part+1),Muted,true,true);
            const TCHAR* Palettes[]={TEXT("База"),TEXT("Закат"),TEXT("Лайм"),TEXT("Лёд"),TEXT("Неон")};
            Txt(28,214,16,FString::Printf(TEXT("‹   %s   %d/5   ›"),Palettes[Shop.Palette],Shop.Palette+1),Snow,true);
            Txt(378,215,16,Shop.Hover<0?Shop.ColorName():Shop.Hover<32?FString(Chips[Shop.Hover].Name):TEXT("Примерка"),Ice,true,true);
            for(int J=0;J<32;++J){
                int I=Shop.Palette*32+J;
                float X=31+44*(J%8),Y=249+38*(J/8);
                if(Shop.Swatch==I||Shop.Hover==I){
                    Box(X-3,Y-3,42,36,Shop.Swatch==I?Snow:Muted);
                    Box(X-1,Y-1,38,32,Ink);
                }
                const auto Chip=FLinearColor::FromSRGBColor(StudioColor(I));
                for(int L=0;L<30;L++){
                    float T=L/30.f;
                    auto Tint=Chip*(1.08f-.38f*T)+Snow*(.14f*FMath::Exp(-220.f*(T-.23f)*(T-.23f)));
                    Tint.A=1;Box(X,Y+L,36,1.3f,Tint);
                }
                if(Shop.Swatch==I){
                    Line(X+10,Y+15,X+16,Y+21,Ink,5);Line(X+16,Y+21,X+27,Y+9,Ink,5);
                    Line(X+10,Y+15,X+16,Y+21,Snow,2);Line(X+16,Y+21,X+27,Y+9,Snow,2);
                }
            }
            if(!PaintHue)PaintHue=MakeHudRamp(false,[](float T){return MixPaint(359.99f*T,1,1);});
            if(!PaintSV || CachedPaintHue!=Shop.Hue){
                UpdatePaintSquare(PaintSV,Shop.Hue);
                CachedPaintHue=Shop.Hue;
            }
            DrawTile(PaintSV,28,406,352,84,FLinearColor::White);
            DrawTile(PaintHue,28,501,352,17,FLinearColor::White);
            float X=28+Shop.Sat*351,Y=488-Shop.Light*82;
            Box(X-6,Y-6,13,13,Snow);Box(X-4,Y-4,9,9,Ink);Box(X-3,Y-3,7,7,FLinearColor::FromSRGBColor(MixPaint(Shop.Hue,Shop.Sat,Shop.Light)));
            Box(26+351*Shop.Hue/360,498,5,23,Snow);
            Box(28,541,352,43,Tile);
            Txt(42,552,16,TEXT("Бугель"),Snow,true);Txt(315,552,15,Style.Rail?TEXT("Установлен"):TEXT("Снят"),Mist,false,true);
            Box(329,554,38,17,Style.Rail?Blue:Muted);Box(Style.Rail?350:331,556,14,13,Snow);
            Box(28,591,172,40,Tile);Box(208,591,172,40,Tile);
            Txt(42,602,14,TEXT("Сбросить деталь"),Snow,true);Txt(224,602,14,TEXT("Заводской вид"),Snow,true);
        }
        Box(28,651,352,47,Blue);for(int I=0;I<24;I++)Line(380+I,652,380,697,Blue,2);
        Txt(45,663,17,TEXT("Готово"),Ink,true);Txt(361,666,14,TEXT("Сохранить   •   Esc"),Ink,true,true);
        if(!Shop.Library){
            Box(W-222,31,190,43,PanelInk);
            Txt(W-204,43,16,Shop.Wide?TEXT("Приблизить деталь"):TEXT("Общий вид   /   Пробел"),Snow,true);
        }
        Txt(450,H-54,16,Shop.Tool==2?TEXT("ЛКМ    Разместить      A / D    Обзор      Delete    Удалить"):TEXT("Мышь    Обзор      Колесо    Масштаб      Tab    Разделы"),Snow,true);
        if(Shop.Preview>=0||Shop.KitHover>=0){
            Box(445,31,149,36,PanelInk);Box(445,31,3,36,Blue);
            Txt(460,40,14,TEXT("ПРЕДПРОСМОТР"),Blue,true);
        }
        return;
    }
    if(B->Page!=P::Ride){
        Box(0,0,W,H,FLinearColor(.004f,.012f,.025f,B->Page==P::Garage?.095f:.28f));
        if(!MenuMask)MenuMask=MakeHudRamp(false,[](float T){
            return FColor(255,255,255,FMath::RoundToInt(255*(1.f-FMath::SmoothStep(340.f,800.f,T*800))));
        });
        DrawTile(MenuMask,0,0,800,H,FLinearColor(.004f,.009f,.018f,.96f));
        Fade(H-144,144,true);
        Brand(62,41);
        const TCHAR* Headings[]={TEXT(""),TEXT("Пауза"),TEXT("Гараж"),TEXT("Графика"),TEXT("Управление"),TEXT("Звук"),TEXT("Выйти из игры?"),TEXT("Клавиши"),TEXT("Параметры"),TEXT("Детали графики"),TEXT("Мастерская")};
        Txt(57,78,50,Headings[int(B->Page)],Snow,true);
        Txt(W-54,40,15,TEXT("ТРЕНИРОВОЧНАЯ ПЛОЩАДКА"),Snow,true,true);
        Txt(W-54,64,15,Assists[int(R.assist)],Ice,false,true);
        auto Items=B->Rows();
        bool Options=B->Page!=P::Home&&B->Page!=P::Garage&&B->Page!=P::Quit;
        for(int I=0;I<Items.Num();I++){
            float Y=157+I*46;bool Active=I==B->Row;
            auto Accent=B->Page==P::Quit&&I==1?Hot:Ice;
            if(Active){
                Box(54,Y,475,42,Accent);
                Line(530,Y+2,521,Y+40,Ink,5);
            }else Box(58,Y+43,456,.75f,FLinearColor(1,1,1,.12f));
            Txt(72,Y+9,18,Items[I],Active?Ink:Snow,true);
            if(B->Page==P::Home && I==6){
                const TCHAR* Names[]={TEXT("REARLINE"),TEXT("CJ"),TEXT("Street")};
                Txt(332,Y+7,21,TEXT("‹"),Active?Ink:Ice,true);
                Txt(484,Y+10,16,Names[B->RiderChoice],Active?Ink:Ice,true,true);
                Txt(498,Y+7,21,TEXT("›"),Active?Ink:Ice,true);
            }else if(Options){
                Txt(332,Y+7,21,TEXT("‹"),Active?Ink:Mist,true);
                Txt(484,Y+10,16,B->RowValue(I),Active?Ink:Ice,true,true);
                Txt(498,Y+7,21,TEXT("›"),Active?Ink:Mist,true);
            }else if(B->Page==P::Garage)Txt(493,Y+10,16,B->RowValue(I),Active?Ink:Mist,true,true);
            else if(Active)Txt(491,Y+4,25,TEXT("›"),Ink,true);
        }
        if(B->Page==P::Garage){
            Txt(62,355,19,TEXT("F    Мастерская   /   Цвет и бугель"),Ice,true);
            Txt(62,402,16,TEXT("Выбор другой техники начнёт новый заезд."),Mist);
            Txt(62,431,15,TEXT("A / D    Поворот       W / S    Расстояние"),Mist);
        }
        Txt(60,H-57,16,B->Page==P::Home?TEXT("ESC    Продолжить"):TEXT("ESC    Назад"),Snow,true);
        Txt(254,H-57,16,B->Page==P::Keys?TEXT("ENTER   Назначить"):Options?TEXT("←  →    Изменить"):TEXT("ENTER    Выбрать"),Mist);
        Txt(W-55,H-90,32,B->Label(),Snow,true,true);
        Txt(W-55,H-48,15,R.vehicle==1?TEXT("450    /    5 СТУПЕНЕЙ"):R.vehicle==2?TEXT("CP3    /    6 СТУПЕНЕЙ"):TEXT("СКУТЕР    /    ВАРИАТОР"),Ice,true,true);
        return;
    }
    if(B->bHideInstruments)return;
    Fade(0,113,false);Fade(H-172,172,true);
    Brand(36,30);
    Txt(178,27,17,B->Label(),Snow,true);
    Txt(W-36,28,16,FString::Printf(TEXT("%s     /     ESC   Меню"),Assists[int(R.assist)]),Snow,true,true);
    if(B->Tips && !B->Walker.active() && !B->View.inspect && S.speed<.35)
        Txt(36,H-182,15,FString::Printf(TEXT("%s   Слезть сидя    /    %s   Перепрыжки    /    %s   Круг на упоре"),*B->BindingLabel(EKeys::L),*B->BindingLabel(EKeys::K),*B->BindingLabel(EKeys::P)),Mist);
    if(B->View.inspect){Txt(36,H-53,17,TEXT("Мышь   Обзор     Колесо   Масштаб     F2   К заезду"),Snow,true);return;}
    if(B->Walker.active()){
        const FString MountHint=B->Walker.near(R)?B->BindingLabel(EKeys::L)+TEXT("  Сесть"):TEXT("Подойди к технике");
        Txt(36,H-82,16,FString::Printf(TEXT("%s    /    %s %s %s %s  Бег    /    %s  Шаг    /    %s  Спринт"),
            *MountHint,*B->BindingLabel(EKeys::W),*B->BindingLabel(EKeys::A),*B->BindingLabel(EKeys::S),
            *B->BindingLabel(EKeys::D),*B->BindingLabel(EKeys::LeftAlt),*B->BindingLabel(EKeys::LeftShift)),Snow,true);
        Txt(36,H-53,16,FString::Printf(TEXT("%s или %s  Присед    /    %s  %s"),
            *B->BindingLabel(EKeys::C),*B->BindingLabel(EKeys::LeftControl),*B->BindingLabel(EKeys::SpaceBar),
            B->Walker.isCrouched?TEXT("Встать"):TEXT("Прыжок")),Snow,true);
        return;
    }
    const TCHAR* Poses[]={TEXT("Сидя"),TEXT("На подножках"),TEXT("Стойка на сиденье"),TEXT("На колене"),TEXT("Два колена"),TEXT("На корточках"),TEXT("Перепрыжки"),TEXT("Круг на упоре"),TEXT("Боком"),TEXT("Стопа на бугеле"),TEXT("Сиденье и бугель"),TEXT("Голень поперёк седла")};
    const auto& Run=S.airborneFront?S.run:S.previous;
    FString Speed=FString::Printf(TEXT("%.0f"),B->SpeedKmh);
    Txt(33,H-121,58,Speed,Snow,true);
    Txt(39+Speed.Len()*34,H-86,16,TEXT("км/ч"),Mist,true);
    Txt(295,H-92,21,R.vehicle?FString::Printf(TEXT("%d   /   %d"),S.gear,R.bike().gears):TEXT("CVT"),Ice,true,true);
    for(int I=0;I<34;I++)Line(39+I*7.6f,H-46,42+I*7.6f,H-55,I<34*S.rpm()/R.bike().redline?(I>28?Hot:Ice):FLinearColor(1,1,1,.33f),4);
    if(!B->Minimal){
        Txt(36,H-36,14,FString::Printf(TEXT("%.0f об/мин     Газ %.0f%%     Тормоза %.0f / %.0f%%"),S.rpm(),S.input.throttle*100,S.input.front*100,S.input.rear*100),Snow);
        Txt(W-36,H-129,16,FString::Printf(TEXT("%s    /    Рекорд %.2f с"),Poses[int(S.input.stance)],S.record.time),Mist,true,true);
        Txt(W-36,H-36,14,FString::Printf(TEXT("Подъём %.1f°    Наклон %.1f°    Баланс %.1f°"),B->LiftDegrees,FMath::Abs(S.lean/rl::deg)<.05?0.:S.lean/rl::deg,B->BalanceDegrees),Snow,false,true);
    }
    Txt(W-36,H-101,31,FString::Printf(TEXT("%.2f с     %.1f м"),Run.time,Run.distance),Snow,true,true);
    Box(W-312,H-53,276,3,FLinearColor(1,1,1,.36f));
    auto Meter=[&](float Angle,FLinearColor Color){Box(W-312+276*FMath::Clamp(Angle/90.f,0.f,1.f),H-59,3,15,Color);};
    Meter(B->BalanceDegrees,Ice);Meter(B->LiftDegrees,Snow);
    FString Status;
    if(S.crashed)Status=FString::Printf(TEXT("Падение     /     %s   На старт"),*B->BindingLabel(EKeys::R));
    else if(S.palm.load>1. || S.elapsed-S.palm.last<.55)
        Status=FString::Printf(TEXT("КАСАНИЕ РУКОЙ    %.2f с    %.1f м"),S.palm.seconds,S.palm.distance);
    else if(S.palm.reach>.88 && B->Tips)Status=TEXT("ПЕРЧАТКА    Нет контакта");
    else if(S.smoke>.1)Status=FString::Printf(TEXT("БЕРНАУТ     %.0f км/ч   •   колесо"),S.wheel[0].spin*R.bike().rearR*3.6);
    else if(S.noseTime>0 && S.elapsed-S.noseLast<1.2)Status=FString::Printf(TEXT("СТОППИ   %.2f с    %.0f см"),S.noseTime,S.nosePeak*100);
    else if(S.bar.touching && R.rail && B->Tips)Status=FString::Printf(TEXT("БУГЕЛЬ    %s   Вернуть корпус"),*B->BindingLabel(EKeys::Up));
    else if(!R.rail && R.vehicle==1 && R.wear>0 && S.elapsed-S.bar.last<2.)Status=FString::Printf(TEXT("ИЗНОС КРЫЛА   %.1f%%"),100*R.wear);
    else if(S.bar.touches && S.elapsed-S.bar.last<1.6)Status=FString::Printf(TEXT("БУГЕЛЬ   %.2f с    %.1f м"),S.bar.seconds,S.bar.distance);
    else if(S.airborneFront && FMath::Abs(S.circle)>.42)
        Status=FString::Printf(TEXT("%s   %.0f°   %s"),S.circle<0?TEXT("КРУГ ВЛЕВО"):TEXT("КРУГ ВПРАВО"),FMath::Abs(S.arc)/rl::deg,S.footLoad>1.?TEXT("ОПОРА"):TEXT(""));
    else if(B->Tips && S.airborneFront)Status=FString::Printf(TEXT("ВИЛЛИ      %s   Вперёд     %s   Тормоз"),*B->BindingLabel(EKeys::Up),*B->BindingLabel(EKeys::S));
    else if(B->Tips && S.elapsed<9 && S.speed<.35)Status=FString::Printf(TEXT("%s + %s    Подъём      %s    Камера      %s    Техника"),*B->BindingLabel(EKeys::W),*B->BindingLabel(EKeys::Down),*B->BindingLabel(EKeys::C),*B->BindingLabel(EKeys::Tab));
    if(!Status.IsEmpty())Txt(W*.5f-Status.Len()*4.1f,H-59,16,Status,S.crashed?Hot:Snow,true);
}
