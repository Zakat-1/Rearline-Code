#pragma once
#include "Scene.h"
#include <windows.h>
#include <memory>
#include <string>

struct Overlay {
    bool hidden=false, paused=false, slow=false, help=true, focused=true;
    int selected=0;
    double deadzone=.13, vibration=.6, curve=1.35;
    std::wstring settings[16];
};
class Renderer {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    Renderer(HWND window,unsigned w,unsigned h);
    ~Renderer();
    void upload(const rl::Scene& scene,bool all);
    void render(const rl::Scene& scene,const rl::Camera& cam,const rl::View& view,const rl::Ride& ride,const Overlay& ui);
    void save(const wchar_t* path);
};
