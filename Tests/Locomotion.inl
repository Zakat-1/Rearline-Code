// Exercise the same movement, world-space contacts and chassis-space IK as the pawn.
void testLocomotion(int id){
    using Mode=Walk::State;
    Ride r; r.reset(id);
    {
        Walk w;
        Ride parked=r;
        assert(w.canDismount(parked));
        for(double speed:{-.35,.35,4.}){
            parked.s.speed=speed;
            assert(!w.canDismount(parked));
            w.toggle(parked);
            assert(!w.active());
        }
        parked.s.speed=0;
        parked.s.input.stance=Stance::Knee;
        assert(!w.canDismount(parked));
        parked.s.input.stance=Stance::Seat;
        parked.s.crashed=true;
        assert(!w.canDismount(parked));
        w.toggle(r);
        assert(w.active() && !w.canDismount(r));
    }
    Scene g; g.model=id; g.authoredRider=true;
    Camera cam;
    bool seen[int(Mode::Mount)+1]{};
    constexpr double speeds[]={0.,1.65,3.65,5.85};
    constexpr Mode gaits[]={Mode::Idle,Mode::Walk,Mode::Run,Mode::Sprint};
    double reference[4]{};
    for(int fps:{30,60,144}){
        const double dt=1./fps;
        Walk w;
        auto frame=[&](double forward=0.,int gait=0,bool jump=false,bool crouch=false){
            w.step(r,dt,forward,0,0,gait>=2,jump,gait==3,crouch);
            if(!w.active())return;
            seen[int(w.state)]=true;
            g.pose(r,true); cam=Camera{}; w.pose(r,g,cam);
            assert(std::isfinite(cam.eye.len()+cam.target.len()+g.bones.hip.len()));
            if(w.blend<1){
                // Check the crossing leg in chassis space on both sides, in both directions.
                const auto& b=g.bones;
                const int j=w.side<0?1:0;
                for(int arm:{0,1}){
                    const Vec thigh=b.knee[arm]-b.thigh[arm];
                    const double t=sat(dot(b.wrist[arm]-b.thigh[arm],thigh)/thigh.norm2());
                    // Above .88 the animation blueprint takes over the relaxed arm.
                    const double gap=(b.wrist[arm]-b.thigh[arm]-thigh*t).len();
                    assert(gap>(w.blend<=.88?.095:.085));
                }
                constexpr double tail[]={.83,1.07,.97};
                if(id==0){
                    // The scooter boot must cross through the footwell below
                    // the saddle, clear of the seat nose and front fairing.
                    if(std::abs(b.ankle[j].y)<.12 && w.blend>.32){
                        assert(b.ankle[j].z<.61);
                        for(double x:{-.07,.17}){
                            const Vec sole=b.ankle[j]+b.shoe[j]*Vec{x,0,-.085};
                            assert(sole.x>.52 && sole.x<.86 && sole.z>.345);
                        }
                    }
                    assert((b.ankle[0]-b.ankle[1]).len()>.13);
                    if(w.blend>.38 && w.blend<.84){
                        assert(std::abs(b.ankle[1-j].y)>.62);
                        assert(std::abs(r.s.frame().at(b.ankle[1-j]).z-w.foot[1-j].point.z)<.002);
                    }
                }else if(w.blend>.23 && w.blend<.87){
                    for(int i=0;i<=10;++i){
                        const Vec p=lerp(b.knee[j],b.ankle[j],i*.1);
                        if(std::abs(p.y)<.22)assert(p.z>tail[id]+.06);
                    }
                    for(double x:{-.07,.17}){
                        const Vec sole=b.ankle[j]+b.shoe[j]*Vec{x,0,-.085};
                        if(std::abs(sole.y)<.22)assert(sole.z>tail[id]);
                    }
                }
                return;
            }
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
            assert(takeoff==0 && land*dt<1.2 && (land-takeoff)*dt>.46);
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

        for(const auto& f:w.foot)assert(f.planted && Walk::flat(f.point-w.pos).len()<.16);

        dismount();
        const double standing=g.bones.hip.z,aim=cam.target.z;
        frame(0,0,false,true);
        for(int i=0;i<fps;++i)frame();
        assert(w.isCrouched && w.crouchBlend>.99);
        assert(std::abs(standing-g.bones.hip.z-.315)<.01 && aim-cam.target.z>.26);
        for(int j:{0,1}){
            const auto& b=g.bones;
            assert(b.knee[j].x>b.thigh[j].x+.2);
            assert(w.foot[j].point.z>=w.floorAt(w.foot[j].point)+Walk::sole-.001);
        }
        for(int i=0;i<fps;++i)frame(1,2);
        assert(std::abs(w.vel.len()-1.35)<.01);
        frame(0,0,true);
        assert(!w.isCrouched && !w.airborne() && !(w.events&4) && !w.jumpBuffer);
        frame(0,0,false,true);
        assert(w.isCrouched);
        frame(1,3);
        assert(!w.isCrouched && !w.airborne());
        for(int i=0;i<fps;++i)frame(1,3);
        assert(std::abs(w.vel.len()-5.85)<.01);

        // A press just before touchdown launches on the next grounded tick.
        dismount();
        frame(0,0,true);
        assert(w.height>0 && w.vertical>0 && (w.events&4));
        for(int i=0;i<fps && (w.vertical>0 || w.height>.18);++i)frame();
        frame(0,0,true);
        for(int i=0;i<fps/5 && !(w.events&4);++i)frame();
        assert((w.events&4) && w.vertical>0);

        for(bool early:{true,false}){
            dismount();
            double edge=w.pos.x+.6;
            w.context=&edge;
            w.ground=[](void* ctx,double x,double,double){return x<*static_cast<double*>(ctx)?0.:-1.;};
            for(int i=0;i<fps && !w.airborne();++i)frame(1,2);
            assert(w.airborne() && w.coyoteTime>0);
            if(!early)for(int i=0;i<fps/7;++i)frame(1,2);
            frame(1,2,true);
            assert(bool(w.events&4)==early && (w.vertical>0)==early);
        }

        // A wall that the height field cannot see. Preserve the hook across toggle().
        w=Walk{};
        double wall=startX+2.;
        w.context=&wall;
        w.sweep=[](void* ctx,Vec,Vec to,Vec& corrected){
            const double x=*static_cast<double*>(ctx);
            corrected=to;corrected.x=x;
            return to.x>x;
        };
        w.toggle(r);
        for(int i=0;i<3*fps;++i)frame(1,3);
        assert(std::abs(w.pos.x-wall)<.001 && w.vel.len()<.001);

        dismount();
        // Change cadence mid-step and stop abruptly. Both soles must settle.
        for(int i=0;i<3*fps;++i){
            const auto left=w.foot[0],right=w.foot[1];
            frame(i<2*fps?1.:0.,i<fps/2?3:i<fps?1:3);
            for(int j:{0,1}){
                const auto& prev=j?right:left;
                assert(Walk::flat(w.foot[j].point-prev.point).len()<18*dt);
                assert(w.foot[j].point.z>=w.floorAt(w.foot[j].point)+Walk::sole-.001);
            }
        }
        for(const auto& f:w.foot)assert(f.planted && Walk::flat(f.point-w.pos).len()<.16);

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
            frame(0,0,false,true);
            assert(w.isCrouched);
            w.toggle(r);
            assert(!w.isCrouched);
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
