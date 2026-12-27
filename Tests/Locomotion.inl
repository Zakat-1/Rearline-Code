// Exercise the same movement, world-space contacts and chassis-space IK as the pawn.
void testLocomotion(int id){
    using Mode=Walk::State;
    Ride r; r.reset(id);
    Scene g; g.model=id; g.authoredRider=true;
    Camera cam;
    bool seen[int(Mode::Mount)+1]{};
    constexpr double speeds[]={0.,1.65,3.65,5.85};
    constexpr Mode gaits[]={Mode::Idle,Mode::Walk,Mode::Run,Mode::Sprint};
    double reference[4]{};
    for(int fps:{30,60,144}){
        const double dt=1./fps;
        Walk w;
        auto frame=[&](double forward=0.,int gait=0,bool jump=false){
            w.step(r,dt,forward,0,0,gait>=2,jump,gait==3);
            if(!w.active())return;
            seen[int(w.state)]=true;
            g.pose(r,true); cam=Camera{}; w.pose(r,g,cam);
            assert(std::isfinite(cam.eye.len()+cam.target.len()+g.bones.hip.len()));
            if(w.blend<1)return;
            for(int j:{0,1}){
                const auto& b=g.bones;
                assert((b.thigh[j]-b.knee[j]).len()<.44 && (b.knee[j]-b.ankle[j]).len()<.44);
                if(w.foot[j].planted){
                    const Vec boot=r.s.frame().at(b.ankle[j]);
                    assert((boot-w.foot[j].point).len()<.002);
                }
            }
        };
        auto dismount=[&](){
            w=Walk{}; w.toggle(r);
            for(int i=0;i<2*fps;++i)frame();
            assert(w.state==Mode::Idle && w.near(r) && w.blend==1.);
        };
        for(int gait=0;gait<4;++gait){
            dismount();
            const double forward=gait?1.:0.;
            int strikes[2]{},locked=0;
            for(int i=0;i<2*fps;++i){
                const auto left=w.foot[0],right=w.foot[1];
                frame(forward,gait);
                for(int j:{0,1}){
                    const auto& prev=j?right:left;
                    if(w.events&(1<<j)){
                        assert(w.foot[j].planted);
                        ++strikes[j];
                    }else if(prev.planted && w.foot[j].planted){
                        assert((prev.point-w.foot[j].point).len()<.0001);
                        ++locked;
                    }
                }
            }
            assert(w.state==gaits[gait] && std::abs(w.vel.len()-speeds[gait])<.01);
            assert(locked>fps/3);
            if(gait)assert(strikes[0] && strikes[1]);
            else assert(!strikes[0] && !strikes[1]);
            double peak=0;
            int takeoff=-1,land=-1;
            for(int i=0;i<2*fps;++i){
                frame(forward,gait,i==0 || i==fps/3); // Repeated input in flight must not relaunch.
                if(w.events&4){assert(takeoff<0); takeoff=i;}
                if(w.events&8){assert(land<0 && takeoff>=0); land=i;}
                peak=std::max(peak,w.height);
            }
            assert(takeoff>0 && takeoff*dt<.25 && land*dt<1.2 && (land-takeoff)*dt>.46);
            assert(peak>.33 && peak<.62 && w.height==0 && w.state==gaits[gait]);
            if(fps==30)reference[gait]=w.pos.x;
            else assert(std::abs(w.pos.x-reference[gait])<.08);
            printf("walk id%d fps%d gait%d apex%.3f x%.3f\n",id,fps,gait,peak,w.pos.x-startX);
        }
        // Reverse from a full sprint. Brake and reorient before travelling backwards.
        for(int i=0;i<2*fps;++i){
            const double prev=w.facingYaw;
            frame(-1,2);
            assert(std::abs(std::remainder(w.facingYaw-prev,2*pi))<16*dt);
            if(!i)assert(w.vel.x>0);
        }
        assert(w.vel.x< -3 && std::cos(w.facingYaw)<-.95);
        for(int i=0;i<fps;++i)frame();
        assert(w.vel.len()<.001 && w.state==Mode::Idle);

        dismount();
        // A 20% ramp, a 23 cm step, then an impassable ledge.
        w.ground=[](void*,double x,double,double){
            double d=x-startX;
            return .2*sat(d-1.)+(d>=2.6?.23:0.)+(d>=4.?.8:0.);
        };
        bool slope=false,step=false;
        for(int i=0;i<4*fps;++i){
            frame(1,1);
            const double d=w.pos.x-startX;
            if(d>1.3 && d<1.9 && std::abs(w.pos.z-.2*(d-1))<.035)slope=true;
            if(d>3 && std::abs(w.pos.z-.43)<.025)step=true;
            assert(d<4.);
        }
        assert(slope && step && w.vel.len()<.01);

        for(int side:{-1,1}){
            r.reset(id);
            if(side>0)r.s.pos.y=-5.; // Garage blocks the usual left exit.
            dismount();
            assert(w.side==side);
            for(int i=0;i<fps/3;++i)frame(1,1);
            for(int i=0;i<fps/2;++i)frame();
            assert(w.near(r));
            w.toggle(r);
            for(int i=0;i<4*fps && w.active();++i)frame();
            assert(!w.active() && w.blend==0 && !r.s.crashed);
        }
        r.reset(id);
    }
    for(int i=0;i<=int(Mode::Mount);++i){
        if(!seen[i])printf("Missing locomotion state %d on bike %d\n",i,id);
        assert(seen[i]);
    }
}
