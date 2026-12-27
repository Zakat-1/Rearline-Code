#include "Renderer.h"
#include "Imported.h"
#include <Xinput.h>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <cwctype>
#include <algorithm>
#include <shellapi.h>
#include <windowsx.h>
using namespace rl;
namespace {
constexpr int presets=6;
struct App {
    Ride ride;
    Scene scene;
    View view;
    Overlay ui;
    bool keys[256]{},running=true,drag=false,dirty=true,active=true;
    int mouseX=0,mouseY=0;
    WORD buttons=0;
    Stance stance=Stance::Seat;
    Attempt records[2][3]{};
    HWND window=nullptr;
    std::wstring ini;

    void storeRecord() {records[ride.vehicle][int(ride.assist)]=ride.s.record;}
    void start(int id,Assist assist){
        storeRecord();stance=Stance::Seat;ride.assist=assist;
        ride.reset(id);ride.s.record=records[id][int(assist)];
        scene.buildBike(id);
        if(id==0){
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(nullptr,path,MAX_PATH);
            loadS01(scene,std::filesystem::path(path).parent_path()/L"Art/Scooter/Export/S01.rmesh");
        }
        scene.pose(ride,id==0);
        view.snap=true;view.intro=1;view.mode=0;view.lookX=view.lookY=0;dirty=true;
    }
    void load(){
        wchar_t buf[MAX_PATH];GetModuleFileNameW(nullptr,buf,MAX_PATH);
        ini=(std::filesystem::path(buf).parent_path()/L"Rearline.ini").wstring();
        std::ifstream in{std::filesystem::path(ini)};
        int id=0,assist=0;
        if(in){
            in>>id>>assist>>view.fov>>view.horizon>>view.distance>>view.height>>view.smoothing
              >>ride.sensitivity>>ui.deadzone>>ui.curve>>ui.vibration>>ui.help;
            for(auto& row:records) for(auto& e:row) in>>e.time>>e.distance;
        }
        view.fov=clamp(view.fov,45,95);view.horizon=sat(view.horizon);
        view.distance=clamp(view.distance,1.8,5);view.height=clamp(view.height,.4,2);
        view.smoothing=clamp(view.smoothing,3,22);ride.sensitivity=clamp(ride.sensitivity,.4,2);
        ui.deadzone=clamp(ui.deadzone,.01,.36);ui.curve=clamp(ui.curve,.7,2.4);ui.vibration=sat(ui.vibration);
        start(id==1,Assist(std::clamp(assist,0,2)));
    }
    void save(){
        storeRecord();
        std::ofstream out{std::filesystem::path(ini)};
        out<<ride.vehicle<<' '<<int(ride.assist)<<' '<<view.fov<<' '<<view.horizon<<' '<<view.distance<<' '<<view.height<<' '<<view.smoothing<<' '
           <<ride.sensitivity<<' '<<ui.deadzone<<' '<<ui.curve<<' '<<ui.vibration<<' '<<ui.help<<'\n';
        for(auto& row:records) for(auto& e:row) out<<e.time<<' '<<e.distance<<'\n';
    }
    void menuText(){
        auto n=[](double v){return std::to_wstring(std::lround(v));};
        auto percent=[&](double v){return n(v*100)+L"%";};
        auto* t=ui.settings;
        t[0]=L"Продолжить";
        t[1]=L"Техника    ‹  "+std::wstring(ride.vehicle?L"MX 450":L"S–01")+L"  ›";
        const wchar_t* levels[]={L"Новичок",L"Продвинутый",L"Симулятор"};
        t[2]=L"Помощь    ‹  "+std::wstring(levels[int(ride.assist)])+L"  ›";
        t[3]=L"Поле зрения    "+n(view.fov)+L"°";
        t[4]=L"Стабилизация POV    "+percent(view.horizon);
        t[5]=L"Дистанция камеры    "+n(view.distance*100)+L" см";
        t[6]=L"Высота камеры    "+n(view.height*100)+L" см";
        t[7]=L"Скорость слежения    "+n(view.smoothing);
        t[8]=L"Отклик управления    "+percent(ride.sensitivity);
        t[9]=L"Мёртвая зона    "+percent(ui.deadzone);
        t[10]=L"Кривая стиков    "+percent(ui.curve);
        t[11]=L"Вибрация    "+percent(ui.vibration);
        t[12]=std::wstring(L"Подсказки    ")+(ui.help?L"Вкл":L"Выкл");
        t[13]=L"Вернуться на старт";
        t[14]=L"Выйти из игры";
    }
    void menu(int d,bool confirm){
        switch(ui.selected){
        case 0: if(confirm)ui.paused=false;break;
        case 1: start(1-ride.vehicle,ride.assist);break;
        case 2: start(ride.vehicle,Assist((int(ride.assist)+3+d)%3));break;
        case 3: view.fov=clamp(view.fov+5*d,45,95);break;
        case 4: view.horizon=sat(view.horizon+.05*d);break;
        case 5: view.distance=clamp(view.distance+.1*d,1.8,5);break;
        case 6: view.height=clamp(view.height+.1*d,.4,2);break;
        case 7: view.smoothing=clamp(view.smoothing+d,3,22);break;
        case 8: ride.sensitivity=clamp(ride.sensitivity+.1*d,.4,2);break;
        case 9: ui.deadzone=clamp(ui.deadzone+.01*d,.01,.36);break;
        case 10: ui.curve=clamp(ui.curve+.05*d,.7,2.4);break;
        case 11: ui.vibration=sat(ui.vibration+.1*d);break;
        case 12: ui.help=!ui.help;break;
        case 13: if(confirm){ start(ride.vehicle,ride.assist);ui.paused=false; }break;
        case 14: if(confirm)running=false;break;
        }
    }
    void press(int key){
        if(key==VK_ESCAPE){ui.paused=!ui.paused;ui.selected=0;return;}
        if(ui.paused){
            if(key==VK_DOWN)ui.selected=(ui.selected+1)%15;
            if(key==VK_UP)ui.selected=(ui.selected+14)%15;
            if(key==VK_LEFT||key==VK_RIGHT||key==VK_RETURN)menu(key==VK_LEFT?-1:1,key==VK_RETURN);
            return;
        }
        if(key=='H')ui.hidden=!ui.hidden;
        if(key==VK_TAB)start(1-ride.vehicle,ride.assist);
        if(key=='M')start(ride.vehicle,Assist((int(ride.assist)+1)%3));
        if(key=='R')start(ride.vehicle,ride.assist);
        if(key==VK_F2){view.inspect=!view.inspect;view.snap=true;}
        if(view.inspect)return;
        if(key=='C')view.cycle();
        if(key=='K')stance=Stance::Hop;
        if(key=='P')stance=Stance::Outrigger;
        if(key>='1'&&key<='6')stance=Stance(key-'1');
        if(key=='7')stance=Stance::Side;
        if(key=='Q'||key=='E')ride.shift(key=='Q'?-1:1);
        if(key=='T')ui.slow=!ui.slow;
    }
    Input input(double dt){
        Input in;
        in.stance=stance;
        in.releaseLeft=keys['Z'];in.releaseRight=keys['X'];
        in.throttle=keys['W'];in.rear=keys['S'];in.front=keys[VK_SPACE];
        in.steer=keys['D']-keys['A'];in.side=keys[VK_RIGHT]-keys[VK_LEFT];
        in.forward=keys[VK_UP]-keys[VK_DOWN];in.clutch=keys[VK_SHIFT];
        XINPUT_STATE pad{};
        if(XInputGetState(0,&pad)==ERROR_SUCCESS){
            auto& g=pad.Gamepad;
            WORD fresh=WORD(g.wButtons&~buttons);buttons=g.wButtons;
            auto hit=[&](int btn,int key){if(fresh&btn)press(key);};
            hit(XINPUT_GAMEPAD_START,VK_ESCAPE);
            if(ui.paused){
                hit(XINPUT_GAMEPAD_DPAD_DOWN,VK_DOWN);hit(XINPUT_GAMEPAD_DPAD_UP,VK_UP);
                hit(XINPUT_GAMEPAD_DPAD_LEFT,VK_LEFT);hit(XINPUT_GAMEPAD_DPAD_RIGHT,VK_RIGHT);
                hit(XINPUT_GAMEPAD_A,VK_RETURN);hit(XINPUT_GAMEPAD_B,VK_ESCAPE);
            }else{
                hit(XINPUT_GAMEPAD_Y,'C');hit(XINPUT_GAMEPAD_X,'R');hit(XINPUT_GAMEPAD_BACK,VK_TAB);
                hit(XINPUT_GAMEPAD_B,'Q');hit(XINPUT_GAMEPAD_A,'E');hit(XINPUT_GAMEPAD_DPAD_UP,VK_F2);
                hit(XINPUT_GAMEPAD_DPAD_DOWN,'T');
                if(fresh&XINPUT_GAMEPAD_DPAD_LEFT)stance=Stance((unsigned(stance)+8)%9);
                if(fresh&XINPUT_GAMEPAD_DPAD_RIGHT)stance=Stance((unsigned(stance)+1)%9);
                in.stance=stance;
                in.releaseLeft|=(buttons&XINPUT_GAMEPAD_LEFT_THUMB)!=0;
                in.releaseRight|=(buttons&XINPUT_GAMEPAD_RIGHT_THUMB)!=0;
            }
            auto axis=[&](double v){return std::copysign(std::pow(sat((std::abs(v)-ui.deadzone)/(1-ui.deadzone)),ui.curve),v);};
            double x=axis(g.sThumbRX/32767.),y=axis(g.sThumbRY/32767.);
            if(view.inspect&&!ui.paused)view.orbit(x*dt*2,y*dt);
            in.throttle+=axis(g.bRightTrigger/255.);in.rear+=axis(g.bLeftTrigger/255.);
            in.front+=double((buttons&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0);
            in.clutch|=(buttons&XINPUT_GAMEPAD_RIGHT_SHOULDER)!=0;
            in.steer+=axis(g.sThumbLX/32767.);in.side+=x;in.forward+=y;
            double power=ui.paused||view.inspect?0:ui.vibration;
            XINPUT_VIBRATION rumble{WORD(57000*power*sat(ride.s.bump*.61)),WORD(15000*power*ride.s.input.throttle)};
            XInputSetState(0,&rumble);
        } else buttons=0;
        return in;
    }
    void tick(Renderer& graphics,double dt){
        Input in=input(dt);
        if(!ui.paused&&!view.inspect){
            ride.advance(dt*(ui.slow?.25:1.),in);
            scene.pose(ride,ride.vehicle==0);
            if(!drag && !keys['V'] && view.mode!=4){
                view.lookX=chase(view.lookX,0,7,dt);view.lookY=chase(view.lookY,0,7,dt);
            }
        }
        if(ui.paused)menuText();
        graphics.upload(scene,dirty);dirty=false;
        view.cockpit=view.mode==1&&!view.inspect&&!ride.s.crashed;
        Camera camera=view.update(ride,scene,ui.paused?0:dt);
        graphics.render(scene,camera,view,ride,ui);
    }
};
App app;
LRESULT CALLBACK wndProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    switch(message){
    case WM_CLOSE:app.running=false;return 0;
    case WM_ACTIVATEAPP:
        app.active=wp!=0;
        if(!app.active){
            app.ui.paused=true;std::fill_n(app.keys,256,false);app.drag=false;
            XINPUT_VIBRATION off{};XInputSetState(0,&off);
        }
        return 0;
    case WM_KEYDOWN:
        if(wp<256 && !app.keys[wp]){app.keys[wp]=true;app.press(int(wp));}
        return 0;
    case WM_KEYUP: if(wp<256)app.keys[wp]=false;return 0;
    case WM_LBUTTONDOWN:app.drag=true;SetCapture(hwnd);return 0;
    case WM_LBUTTONUP:app.drag=false;ReleaseCapture();return 0;
    case WM_MOUSEMOVE:{
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
        if(!app.ui.paused&&(app.drag||app.keys['V']))app.view.orbit((x-app.mouseX)*.006,(app.mouseY-y)*.005);
        app.mouseX=x;app.mouseY=y;return 0;}
    case WM_MOUSEWHEEL:
        app.view.distance=clamp(app.view.distance-GET_WHEEL_DELTA_WPARAM(wp)/1200.,1.35,6);return 0;
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}
void captures(){
    Renderer graphics(nullptr,1440,810);
    app.scene.buildLot();
    app.start(0,Assist::Training);
    auto& view=app.view;
    view.inspect=true;
    auto shot=[&](const wchar_t* file,double az,double el,double zoom,bool hide=true){
        view.azimuth=az;view.elevation=el;view.distance=zoom;view.snap=true;
        app.scene.pose(app.ride,app.ride.vehicle==0);graphics.upload(app.scene,true);
        app.ui.hidden=hide;
        view.cockpit=view.mode==1&&!view.inspect;
        auto camera=view.update(app.ride,app.scene,.016);
        graphics.render(app.scene,camera,view,app.ride,app.ui);
        graphics.save(file);
    };
    shot(L"BuildLocal/front.png",.84,.305,2.54);
    shot(L"BuildLocal/side.png",1.56,.124,2.42);
    shot(L"BuildLocal/rear.png",2.4,.28,2.44);
    shot(L"BuildLocal/left.png",-.67,.38,2.43);
    shot(L"BuildLocal/inspect.png",.81,.26,2.63,false);
    view.inspect=false;
    shot(L"BuildLocal/start.png",0,0,3,false);
    view.mode=1;
    shot(L"BuildLocal/pov.png",0,0,3,false);
    app.start(0,Assist::Sport);
    Input u;u.throttle=1;u.forward=-1;
    app.ride.advance(1.23,u);
    view.mode=5;view.intro=0;
    shot(L"BuildLocal/lift.png",0,0,3,false);
    app.start(0,Assist::Training);
    view.mode=5;view.intro=0;
    std::ofstream report("BuildLocal/stances.csv");
    report<<"id,hipHeight,comX,comY,comZ,angle,frontN,rearN,fallen\n";
    for(unsigned j=0;j<unsigned(Stance::Count);++j){
        Input pose{};pose.stance=Stance(j);
        app.ride.advance(1.0,pose);
        auto &st=app.ride.s;
        if(!std::isfinite(st.pos.len())||st.crashed)throw std::runtime_error("Unstable posture at rest");
        report<<j<<','<<st.posture.hip.z<<','<<st.cg.x<<','<<st.cg.y<<','<<st.cg.z<<','<<st.balance/deg<<','<<st.wheel[1].load<<','<<st.wheel[0].load<<','<<st.crashed<<'\n';
        if(j==0 || j==1 || j==3 || j==5 || j==2)shot((L"BuildLocal/stance"+std::to_wstring(j)+L".png").c_str(),0,0,3,false);
    }
    app.start(1,Assist::Training);
    shot(L"BuildLocal/moto.png",0,0,3,false);
    app.ui.paused=true;app.menuText();
    shot(L"BuildLocal/menu.png",0,0,3,false);
}
void run(HINSTANCE instance) {
    SetProcessDPIAware();
    WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=wndProc;cls.lpszClassName=L"RearlineApp";
    cls.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClass(&cls))throw std::runtime_error("Cannot register game window");
    RECT desktop{};SystemParametersInfoW(SPI_GETWORKAREA,0,&desktop,0);
    int w=std::min({(desktop.right-desktop.left)-48L,(desktop.bottom-desktop.top-78L)*16L/9L,1920L});
    int h=w*9/16;
    RECT rect{0,0,w,h};DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    AdjustWindowRect(&rect,style,FALSE);
    auto hwnd=CreateWindowW(cls.lpszClassName,L"REARLINE   /   Полигон",style,
        (desktop.right-w)/2,(desktop.bottom-h)/2-18,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!hwnd)throw std::runtime_error("Cannot create game window");
    app.window=hwnd;
    Renderer graphics(hwnd,w,h);
    app.scene.buildLot();app.load();
    ShowWindow(hwnd,SW_SHOW);
    using Timer=std::chrono::steady_clock;
    auto last=Timer::now();
    while(app.running){
        MSG message;
        while(PeekMessage(&message,nullptr,0,0,PM_REMOVE)){
            TranslateMessage(&message);DispatchMessage(&message);
        }
        auto now=Timer::now();
        double dt=std::chrono::duration<double>(now-last).count();last=now;
        if(!app.active || IsIconic(hwnd)){Sleep(40);continue;}
        app.tick(graphics,std::min(dt,.25));
    }
    XINPUT_VIBRATION stop{};XInputSetState(0,&stop);
    app.save();
    DestroyWindow(hwnd);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int) {
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    bool smoke=wcsstr(args,L"--capture")!=nullptr;
    try {
        if(smoke)captures();else run(instance);
    }catch(const std::exception& e){
        if(smoke)std::ofstream("BuildLocal/capture.log")<<e.what();
        else MessageBoxA(nullptr,e.what(),"Rearline",MB_OK|MB_ICONERROR);
        return 1;
    }
    CoUninitialize();return 0;
}
