static std::wstring num(double value,int digits=0){
    wchar_t text[64];swprintf_s(text,L"%.*f",digits,value);return text;
}
void Renderer::Impl::hud(const View& view,const Ride& ride,const Overlay& ui){
    auto& s=ride.s;
    bool cvt=ride.bike().cvt;
    canvas->BeginDraw();
    float scale=std::min(width/1440.f,height/810.f),w=width/scale,h=height/scale;
    canvas->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale));
    constexpr uint32_t paper=0xffffff,muted=0xb9c5cd, orange=0xff6335, dark=0x10161b,accent=0x69e2c1;
    auto rect=[&](float x,float y,float a,float b,uint32_t color,float alpha=1){
        brush->SetColor(D2D1::ColorF(color,alpha));
        canvas->FillRectangle({x,y,x+a,y+b},brush.Get());
    };
    auto text=[&](float x,float y,const std::wstring& str,int size=17,uint32_t col=0xffffff,int style=1,float widthText=540){
        auto& f=font[style*1000+size];
        if(!f){
            check(write->CreateTextFormat(style==3?L"Consolas":L"Segoe UI",nullptr,
                style==2?DWRITE_FONT_WEIGHT_BLACK:style==0?DWRITE_FONT_WEIGHT_NORMAL:DWRITE_FONT_WEIGHT_SEMI_BOLD,
                style==2?DWRITE_FONT_STYLE_ITALIC:DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"ru-ru",&f));
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        brush->SetColor(D2D1::ColorF(col));
        canvas->DrawText(str.c_str(),UINT(str.size()),f.Get(),{x,y,x+widthText,y+size*1.6f},brush.Get());
    };
    auto key=[&](float x,float y,const std::wstring& k,const std::wstring& label){
        float len=std::max(28.f,float(k.size())*9+13.f);
        rect(x,y,len,24,0xe3e9ec,.95f);text(x+7,y+2,k,15,dark,3);
        text(x+len+9,y,label,16);
    };
    for(int i=0;i<140;i++){
        rect(0,float(i),w,1,0x030a0c,.48f*(1-i/140.f));
        rect(0,h-i-1,w,1,0x03070b,.58f*(1-i/140.f));
    }
    for(int i=0;i<2;++i){
        brush->SetColor(D2D1::ColorF(orange));
        canvas->DrawLine({42.f+i*10,57},{51.f+i*10,32},brush.Get(),6);
    }
    text(70,23,L"REARLINE",29,paper,2);
    text(42,69,L"ПОЛИГОН   /   01",14);
    const wchar_t* levels[]={L"НОВИЧОК",L"ПРОДВИНУТЫЙ",L"СИМУЛЯТОР"};
    text(w-298,30,view.inspect?L"ОСМОТР  /  360°":std::wstring(L"РЕЖИМ   /   ")+levels[int(ride.assist)],17);
    text(w-298,57,cvt?L"S–01     •     2T   /   CVT":L"MX 450     •     4T   /   6MT",16);
    if(ui.slow)text(w*.5f-38,32,L"× 0.25",24,accent,2);
    if(view.inspect){
        text(42,h-153,cvt?L"S–01":L"MX 450",54,paper,2);
        text(45,h-91,cvt?L"Скутер    /    Вариатор":L"Мотоцикл    /    6 передач",20);
        key(46,h-46,L"TAB",L"Сменить");
        key(206,h-46,L"ЛКМ",L"Вращение");
        key(382,h-46,L"КОЛЕСО",L"Масштаб");
        key(583,h-46,L"F2",L"К заезду");
    }else{
        float x=w-334,y=h-182;
        rect(x,y,295,149,dark,.84f);
        rect(x,y,3,149,orange);
        text(x+22,y+1,num(s.speed*3.6),60,paper,2);
        text(x+142,y+42,L"КМ/Ч",15,muted);
        text(x+215,y+20,cvt?L"CVT":L"М "+std::to_wstring(s.gear),26,accent,2);
        for(int i=0;i<35;++i)rect(x+23+i*7.2f,y+84,5.1f,9,s.rpm()/ride.bike().redline>(i+.5)/35?(i>=30?orange:paper):0x434c55);
        text(x+23,y+106,num(s.rpm())+L" об/мин",16);
        text(x+168,y+106,L"Крен "+num(s.lean/deg,1)+L"°",16,muted);
        rect(40,h-182,301,149,dark,.84f);
        text(59,h-166,L"ПОДЪЁМ",14,muted);text(195,h-166,L"БАЛАНС",14,muted);
        text(57,h-152,num(s.pitch/deg,1)+L"°",33,paper,2);
        text(192,h-152,num(s.balance/deg,1)+L"°",33,accent,2);
        rect(60,h-102,260,5,0x53616b);
        rect(60,h-102,float(sat(s.pitch/(pi/2))*260),5,orange);
        rect(60+float(sat(s.balance/(pi/2))*260),h-105,3,11,accent);
        text(60,h-84,L"Газ  "+num(s.input.throttle*100)+L"%",16);
        text(166,h-84,L"Тормоз  "+num(100*std::max(s.input.rear,s.input.front))+L"%",16);
        static constexpr const wchar_t* stances[]={
            L"Сидя",L"На подножках",L"На сиденье",L"Одно колено",L"Два колена",L"На корточках",
            L"Перепрыжки",L"Круг на упоре",L"Боком",L"Стопа на бугеле",L"Сиденье и бугель",L"Колено поперёк седла"
        };
        static_assert(std::size(stances)==unsigned(rl::Stance::Count));
        const auto index=std::min(unsigned(s.input.stance),unsigned(std::size(stances)-1));
        text(42,91,std::wstring(L"Поза    ")+stances[index],16);
        if(s.posture.released[0]>.5 || s.posture.released[1]>.5)
            text(42,114,s.posture.released[0]>.5?(s.posture.released[1]>.5?L"Без рук":L"Без левой руки"):L"Без правой руки",16,accent);
        if(s.airborneFront || s.previous.time>.01){
            auto run=s.airborneFront?s.run:s.previous;
            rect(w*.5f-171,28,342,80,dark,.83f);
            text(w*.5f-149,35,s.airborneFront?L"НА ЗАДНЕМ КОЛЕСЕ":L"ПОСЛЕДНЯЯ ПОПЫТКА",14,s.airborneFront?accent:muted);
            text(w*.5f-149,51,num(run.time,2)+L" c     /     "+num(run.distance,1)+L" м",32,paper,2);
        }
        if(ui.help && s.speed<.6 && !s.crashed){
            rect(w*.5f-310,h-122,620,85,dark,.82f);
            key(w*.5f-288,h-108,L"W",L"Газ");
            key(w*.5f-185,h-108,L"S",L"Задний тормоз");
            key(w*.5f+7,h-108,L"↓",L"Вес назад");
            key(w*.5f+158,h-108,L"C",L"Камера");
            key(w*.5f-288,h-74,L"TAB",L"Сменить");
            key(w*.5f-139,h-74,L"F2",L"Осмотр");
            key(w*.5f-7,h-74,L"R",L"На старт");
            key(w*.5f+138,h-74,L"ESC",L"Меню");
        }
        if(s.crashed){
            rect(w*.5f-222,h*.5f-56,444,112,dark,.92f);
            text(w*.5f-192,h*.5f-48,s.outside?L"Граница полигона":L"Падение",35,paper,2);
            key(w*.5f-188,h*.5f+13,L"R",L"Вернуться на старт");
        }
    }
    if(ui.paused){
        rect(0,0,w,h,0x061018,.67f);
        float px=w*.5f-465,py=h*.5f-333;
        rect(px,py,930,666,dark,.96f);rect(px,py,930,4,orange);
        text(px+34,py+23,L"Пауза",38,paper,2);text(px+472,py+37,L"УПРАВЛЕНИЕ",17,muted);
        for(int i=0;i<16;++i){
            if(ui.settings[i].empty())continue;
            if(ui.selected==i)rect(px+26,py+91+i*32,405,31,orange);
            text(px+36,py+94+i*32,ui.settings[i],17);
        }
        const wchar_t* help[]={L"W   Газ       S   Задний тормоз",L"Пробел   Передний тормоз",L"A / D   Руль       Стрелки   Положение тела",
            L"Shift   Сцепление       Q / E   Передачи",L"C   Камера       ЛКМ   Обзор",L"Tab   Сменить технику       R   На старт",
            L"F2   Осмотр       H   Скрыть интерфейс",L"T   Замедление       M   Режим помощи",L"ГЕЙМПАД",L"RT / LT   Газ / задний тормоз",
            L"LB   Передний тормоз       RB   Сцепление",L"Стики   Руль / положение тела",L"A / B   Передачи       Y   Камера",
            L"X   На старт       View   Сменить технику",L"1–7, K, P или ← / → на крестовине    Поза",L"Z / X или нажатия стиков    Руки"};
        for(int i=0;i<16;++i)text(px+472,py+86+28*i,help[i],16,i==8?accent:paper,i==8?1:0);
        text(px+472,py+551,L"Рекорд   "+num(s.record.time,2)+L" с    /    "+num(s.record.distance,1)+L" м",18,accent);
        text(px+35,py+612,L"↑ ↓   Выбор         ← →   Настроить         Enter   Подтвердить         Esc   Продолжить",16,muted);
    }
    check(canvas->EndDraw());
}
