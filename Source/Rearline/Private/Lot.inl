void Scene::buildLot(){
    Mesh& mesh=parts[Lot];
    mesh.clear();
    Draw d{mesh};
    uint32_t seed=2463;
    auto random=[&](){seed=1664525u*seed+1013904223;return double(seed>>8)/16777216.;};
    d.use(0x5c6065,Road).quad({-800,-600,0},{800,-600,0},{800,600,0},{-800,600,0},Z);
    auto line=[&](double x,double y,double length,double width,Color color=0xdedbc8){
        d.use(color,Line).quad({x-length/2,y-width/2,.006},{x+length/2,y-width/2,.006},
            {x+length/2,y+width/2,.006},{x-length/2,y+width/2,.006},Z);
    };
    Color yellow=0xf5b542;
    for(double side:{-1.,1.}){
        line(0,side*3.6,772,.095);
        line(0,side*3.86,772,.064,yellow);
        line(0,side*25,772,.14,yellow);
        for(int i=-19;i<=19;++i){
            line(i*20,side*12,6,.12);
            line(i*20,side*3.244,.113,.62);
            if(i%2==0){
                line(i*20,side*20,7,.14);line(i*20,side*20,.14,7);
            }
            Vec pos{i*20.+1,side*4.86,0};
            d.use(0x242729,Rubber).box(pos+Z*.025,{.345,.345,.05});
            d.use(0xe4521a,Plastic).tube(pos+Z*.047,pos+Z*.531,.14,.035);
            for(double z:{.213,.371})d.use(white,Matte).tube(pos+Z*z,pos+Z*(z+.066),.152-z*.216,.138-z*.216);
        }
        for(int i=-39;i<=38;++i){
            Vec p{i*10.+5,side*halfWidth,0};
            d.use(0x96948d,Matte).box(p+Z*.324,{9.97,.45,.65});
            for(int j=0;j<5;++j)d.use(j%2?0xa73127:0xd9d3be,Matte).box(p+Vec{j*2.-4,0,.734},{1.992,.46,.206});
            d.use(0x4b5356,Steel).tube(p,p+Z*2.7,.049,-1,6);
            d.box(p+Z*2.65,{10,.035,.036});
            d.box(p+Z*1.7,{10,.025,.025});
        }
        for(int i=0;i<30;++i){
            Vec p{side*endX,i*5.-72.5,0};
            d.use(i%2?0x9e3026:0xd9d3be).box(p+Z*.47,{.58,4.995,.94});
        }
        for(int i=-8;i<=8;++i){
            Vec p{i*45.+3,side*76,0};
            d.use(0x555c60,Steel).tube(p,p+Z*13,.162,.072,9);
            d.box(p+Z*13,{2.32,.22,.21});
            for(int j=-2;j<=2;++j){
                Vec a=p+Vec{j*.47,-side*.14,13.21};
                d.use(ink).box(a,{.456,.326,.682},Rot::axis(X,side*.44));
                d.use(0xd3cfc0,Glass).box(a-Y*(side*.162)-Z*.08,{.419,.048,.593},Rot::axis(X,side*.44));
            }
        }
        // Low workshops beyond the fenced practice area.
        for(int i=-6;i<=6;++i){
            Vec p{i*63.+6,side*(93+random()*11),0};
            double h=7.6+random()*3.2;
            d.use(i%2?0xa09d93:0x7d8587,Wall).box(p+Z*(h/2),{61,24,h});
            d.use(0x40474c,Steel).box(p+Z*h,{62,24.5,.51});
            d.use(i%3==0?0xa63526:0x414d5c).box(p+Vec{0,-12.1*side,h-.87},{61,.31,1.3});
            for(int j=0;j<7;++j){
                Vec door=p+Vec{8.62*j-26,-12.09*side,2.4};
                d.use(0x343e45,Wall).box(door,{6,.15,4.8});
                d.use(0x617680,Glass).box(door-Y*side*.084+Z*1.08,{5.8,.028,.7});
                for(int k=-2;k<=2;++k)d.use(ink).box(door+Vec{k*1.13,-side*.106,1.08},{.045,.04,.7});
            }
        }
        for(int i=0;i<105;++i){
            double x=random()*1230-615, y=side*(180+random()*246), h=7+random()*21;
            Vec p{x,y,0};
            double w=12+random()*21;
            d.use(shade(0x687078,.75+random()*.42),Wall).box(p+Z*(h/2),{w,18,h});
            d.use(0x484e52,Steel).box(p+Z*h,{w+.26,18.3,.41});
            for(double z=3;z<h-1;z+=3.4)
                d.use(0x3c474f,Glass).box(p+Vec{0,-side*9.04,z},{w-.84,.18,1.37});
            if(i%4==0)d.use(0x69757a,Steel).tube(p+Z*h,p+Z*(h+9),.29,.19,6);
        }
    }
    for(int i=0;i<18;++i) line(startX+7,i*.36-3.06,2.75,.18);
    for(int i=0;i<76;++i)line(-372+10*i,0,3.8,.09);
    line(startX-1,0,.24,7.2);
    for(int j=0;j<35;++j) {
        double x=-362+j*21;
        line(x,38,.148,13);line(x,-38,.148,13);
    }
    // Silhouettes at the two ends of the runway.
    for(double side:{-1.,1.}){
        for(int i=-16;i<=16;++i){
            double h=8+random()*17;
            Vec p{side*(428+random()*28),i*18.,0};
            d.use(0x7c888e,Wall).box(p+Z*h*.5,{28,18,h});
            d.use(0x474f52).box(p+Z*h,{29,18.3,.57});
            d.use(0x445c67,Glass).box(p+Vec{-side*14.,0,h-2.2},{.3,17.1,1.2});
        }
        for(int i=-1;i<=1;i+=2){
            Vec base{side*419.,i*62.,0};
            d.use(0xa6a5a0,Wall).tube(base,base+Z*39,2.58,1.21,18);
            for(int j=0;j<3;++j) d.use(0xaa492e,Matte).tube(base+Z*(25+j*5),base+Z*(27.5+j*5),1.76-.171*j,1.692-.171*j,18);
        }
    }
}
