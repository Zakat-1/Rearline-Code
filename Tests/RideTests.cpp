#include "Ride.h"
#include <cstdio>
#include <cstdlib>
using namespace rl;
void check(bool pass,const char* why) {
    if(!pass) { std::fprintf(stderr,"FAIL: %s\n",why); std::exit(1); }
}
static void checkSurfaces(){
    for(int id:{0,1,2}){
        Ride original, custom;
        custom.wear=.75;
        custom.surface=[](void*,double x,double y,double){return Surface{road(x,y),Z};};
        custom.reset(id);
        original.reset(id);
        check(custom.wear==0,"reset clears fender wear");
        Input drive; drive.throttle=.6;
        original.advance(2,drive);
        custom.advance(2,drive);
        check((original.s.pos-custom.s.pos).norm2()==0 &&
              (original.s.velocity-custom.s.velocity).norm2()==0,"fallback matches road callback");

        double grade=.10;
        custom.surfaceContext=&grade;
        custom.surface=[](void* context,double x,double,double hint){
            check(std::isfinite(hint),"finite surface hint");
            double slope=*static_cast<double*>(context);
            double run=x-startX-2;
            return Surface{2+std::max(0.,run)*slope,run>0?Vec{-slope,0,1}.unit():Z};
        };
        custom.reset(id);
        check(custom.s.pos.z>2,"spawn on elevated surface");
        custom.advance(4,drive);
        const State& s=custom.s;
        printf("ramp %d x %.3f z %.3f pitch %.3f loads %.1f %.1f crash %d\n",id,s.pos.x-startX,s.pos.z,s.pitch,s.wheel[0].load,s.wheel[1].load,s.crashed);
        check(!s.crashed && s.pos.x>startX+4 && s.pos.z>3,"ride onto ramp");
        check(s.wheel[0].contact() && s.wheel[1].contact() &&
              std::abs(s.pitch-std::atan(grade))<.05,"both wheels follow ramp");

        custom.assist=Assist::Simulation;
        custom.surface=[](void*,double x,double,double){
            return Surface{.1*(x-startX),Vec{-.1,0,1}.unit()};
        };
        custom.reset(id);
        Input coast; coast.clutch=true;
        custom.advance(Ride::dt,coast);
        check(custom.s.velocity.x<0,"normal reaction points downhill");
    }
}
int main(int argc,char**) {
    checkSurfaces();
    for(int id:{0,1,2})for(int fps:{30,60,144}){
        Ride r;r.reset(id);
        Input u;u.front=u.throttle=u.forward=1;
        for(int i=0;i<fps*3;i++)r.advance(1./fps,u);
        auto &s=r.s;
        std::printf("burn %d %d rpm%.0f speed%.3f slip%.2f smoke%.3f crash%d\n",id,fps,s.rpm(),s.speed,s.wheel[0].slip,s.smoke,s.crashed);
        check(s.smoke>.8 && s.speed<.15 && !s.crashed && s.wheel[0].slip>10,"burnout");
        u.front=0; r.advance(.9,u);
        check(s.smoke<.01,"smoke fade");
        for(int i=0;i<8;i++){r.shift(1);r.advance(.12,{});}
        check(s.gear==(id==0?1:id==1?5:6),"gear limit");
        if(id){
            r.reset(id);u={};u.throttle=1;
            r.advance(2,u);
            std::printf("launch %d speed %.2f\n",id,s.speed);
            check(!s.crashed && s.speed>8 && !s.smoke,"no uncommanded burnout");
            r.reset(id);u.forward=-1;r.advance(1.35,u);
            std::printf("lift %d angle %.2f rear %.2f\n",id,s.pitch/deg,s.run.time);
            check(!s.crashed && s.airborneFront && !s.smoke,"Yamaha wheelie");
        }
    }
    for(int id:{0,1,2})for(int fps:{30,60,90,144,240}){
        Ride sim;sim.reset(id);auto& s=sim.s;
        Input pull;pull.throttle=1;pull.forward=-1;
        const double tick=1./fps;
        while(!s.bar.touches && s.elapsed<3)sim.advance(tick,pull);
        std::printf("touch %d %d %.3f angle %.1f\n",id,fps,s.elapsed,s.pitch/deg);
        check(s.bar.touches && s.elapsed<2.55 && !s.crashed,"short pull to scrape");
        auto saved=sim;
        sim.advance(1.,pull);
        check(s.bar.emitted && s.backwards && s.crashed,"holding down must lose balance");
        sim=saved;
        Input recover;recover.forward=1;recover.rear=.25;
        sim.advance(2.,recover);
        check(!s.crashed && s.wheel[1].contact(),"arrest a scrape");
        sim.reset(id);
        // Feedback belongs only to the test driver. Alternate between Down and neutral.
        const double target=id==0?.58:id==1?.68:.78;
        for(int i=0;i<5*fps;++i){
            pull.forward=s.pitch-.24*s.omega.y<target?-1:0;
            sim.advance(tick,pull);
        }
        check(s.run.time>3.5 && !s.crashed && !s.bar.touches,"active keyboard balance");
    }
    for(int id:{0,1,2})for(int sign:{-1,1})for(int fps:{30,60,144}){
        Ride sim;sim.reset(id);auto& s=sim.s;
        s.pos.x+=32; // Use the open pad clear of the pit wall.
        Input u;u.throttle=1;u.side=u.steer=sign;
        const double target=id==0?.77:id==1?.99:1.098;
        auto fixedInput=sim;
        u.forward=-1;fixedInput.advance(5.,u);
        check(fixedInput.s.crashed,"holding a circle must not auto-balance");
        double sweep=0,pressure=0;
        for(int i=0;i<fps*14;++i){
            auto axle=s.frame().y;
            auto side=cross(Z,cross(axle,Z).unit());
            u.forward=s.pitch-.24*dot(s.omega,side)<target?-1:0;
            sim.advance(1./fps,u);
            sweep=std::max(sweep,sign*s.arc);
            pressure=std::max(pressure,s.footLoad);
            if(s.footLoad>0){
                check(s.dab*sign>0,"inside boot");
                check(std::abs(s.boot.z-road(s.boot.x,s.boot.y)-.087)<.001,"boot on asphalt");
            }
            if(sweep>2*pi && pressure>15)break;
        }
        std::printf("circle %d dir%d fps%d arc%.0f load%.0f crash%d\n",id,sign,fps,sweep/deg,pressure,s.crashed);
        check(!s.crashed && sweep>2*pi && pressure>15,"complete circle with inside support");
        u.steer=u.side=0;u.throttle=0;u.forward=1;
        sim.advance(.8,u);check(!s.footLoad && std::abs(s.dab)<.025,"foot retracts");
    }
    for(int id:{0,1}){
        Ride sim;
        check(sim.assist==Assist::Sport,"initial mode");
        for(int rate:{30,60,144,240}){
            for(double targetSpeed:{0.,5.55,11.1}){
                sim.reset(id);
                Input controls;
                controls.throttle=1;
                for(int n=0;n<rate*5 && sim.s.speed<targetSpeed;n++)sim.advance(1./rate,controls);
                check(!sim.s.crashed && sim.s.speed>=targetSpeed,"ordinary Sport start");
                controls={};
                controls.front=1.;
                sim.advance(2.9,controls);
                if(targetSpeed==0)check(!sim.s.noseTime && !sim.s.crashed,"stationary front brake");
                else if(targetSpeed<6)check(sim.s.nosePeak>.1 && sim.s.wheel[0].contact() && !sim.s.crashed,"stoppie then landing");
                else check(sim.s.overBars && sim.s.crashed && !sim.s.backwards,"over bars");
            }
        }
        sim.reset(id);
        for(auto pose:{Stance::SplitRack,Stance::SeatRack}){
            Input controls;
            controls.stance=pose;
            sim.advance(1.7,controls);
            check(std::abs(sim.s.posture.foot[1].z-barEnd(sim.bike(),1).z-.095)<.002,"rear foot anchor");
            check(sim.s.posture.released[1]<.01 && !sim.s.crashed,"new pose and right grip");
        }
        sim.reset(id);
        sim.advance(2,{});
        auto& s=sim.s;
        std::printf("%s static loads %.0f %.0f drift %.4f\n",sim.bike().name,s.wheel[0].load,s.wheel[1].load,s.speed);
        check(s.wheel[0].contact() && s.wheel[1].contact() && s.speed<.04,"stationary");
        Input input;
        input.throttle=1;
        input.forward=-1;
        for(int fps:{30,60,90,144,240}){
            const auto tick=1./fps;
            if(!id)for(double roll:{1.5,2.5}){
                sim.reset();
                Input gas;gas.throttle=1;
                sim.advance(roll,gas);
                while(s.pitch<.38 && s.elapsed<roll+2.)sim.advance(tick,input);
                check(s.airborneFront && !s.bar.touches && !s.crashed,"rolling lift before bar");
                gas.forward=1;gas.throttle=0;
                sim.advance(2,gas);
                check(!s.crashed && s.wheel[1].contact(),"push forward to land");
            }
            for(int action:{0,1,2,3}){
                sim.reset(id);
                Input gas;gas.throttle=1;
                while(s.speed<11.1 && s.elapsed<5)sim.advance(tick,gas);
                Input brake; brake.front=1; brake.forward=1;
                if(action>=2){brake.steer=action==2?.4:-1.;brake.rear=.6;brake.forward=0;}
                double slip=0;
                for(int n=0;n<fps*4;n++){
                    if(action==1 && s.pitch<-.23)brake.forward=-1;
                    sim.advance(tick,brake);
                    if(s.speed>2)slip=std::max(slip,std::abs(dot(s.velocity,s.frame().y))/s.speed);
                }
                if(fps==60)std::printf("brake %s case%d slip %.3f speed %.2f nose %.2f crash%d\n",sim.bike().name,action,slip,s.speed,s.nosePeak,s.crashed);
                if(action>=2)check(!s.crashed && slip<.25 && s.speed<1.,"turn braking");
                else check(!s.crashed && s.nosePeak>.12 && s.wheel[0].contact() && (action?s.nosePeak<.4:s.nosePeak>.4),"endo and correction");
            }
        }
        sim.reset(id);
        sim.advance(1.25,input);
        Input braking;
        braking.rear=1;
        sim.advance(3,braking);
        check(!s.crashed && !s.bar.touches && s.wheel[1].contact() && s.speed<.5,"rear brake from Sport wheelie");
        sim.assist=Assist::Simulation;
        Vec crashLocation, riderLocation;
        for(int fps:{30,60,90,144,240}){
            sim.reset(id);
            for(int frame=0;frame<fps*5;++frame)sim.advance(1./fps,frame<fps*2?input:Input{});
            std::printf("simulation %d bar%u backwards%d crash%d\n",fps,s.bar.touches,s.backwards,s.crashed);
            check(s.bar.touches && s.backwards && s.crashed,"unassisted rearward fall");
            if(fps==30){crashLocation=s.pos;riderLocation=s.fall.pos;}
            check((s.pos-crashLocation).len()<1e-6 && (s.fall.pos-riderLocation).len()<1e-6,"consistent fall at fixed step");
        }
        sim.reset(id);
        input={};
        input.throttle=1;
        input.forward=-1;
        for(int i=0;i<720 && s.pitch<15*deg;++i) sim.advance(Ride::dt,input);
        check(s.wheel[1].gap>.18 && s.airborneFront,"front leaves ground");
        input={};
        input.rear=.75;
        double peak=0;
        for(int i=0;i<360;++i){
            sim.advance(Ride::dt,input);
            peak=std::max(peak,s.wheel[1].compression);
        }
        std::printf("landing: peak %.1f mm, rest %.1f, crashed %d\n",peak*1e3,s.wheel[1].compression*1e3,s.crashed);
        check(!s.crashed && s.wheel[1].contact() && peak>s.wheel[1].compression+.008,"landing");
        sim.reset(id);
        sim.s.omega.x=.18;
        sim.advance(2,{});
        check(s.crashed,"free roll");
        for(auto level:{Assist::Training,Assist::Sport,Assist::Simulation}){
            sim.assist=level;
            sim.reset(id);
            input={};
            input.throttle=1;
            sim.advance(5,input);
            std::printf("full power assist %d speed %.2f km/h crash %d pitch %.2f\n",int(level),s.speed*3.6,s.crashed,s.pitch/deg);
            if(level==Assist::Training){
                check(!s.crashed&&s.speed>10,"beginner launch");
                s.record={};
                sim.reset(id);
                input.forward=-1;
                for(int frame=0;frame<100&&!s.crashed;frame++){
                    sim.advance(.1,input);
                    if(argc>1)std::printf("assist %.1f speed %.1f rpm %.0f pitch %.1f deg rate %.1f\n",s.elapsed,s.speed*3.6,s.rpm(),s.pitch/deg,-s.omega.y/deg);
                }
                std::printf("assisted lift %.2f s %.2f m crash %d\n",s.record.time,s.record.distance,s.crashed);
                check(!s.crashed && s.record.time>4 && s.record.distance>20,"sustained novice wheelie");
            }
        }
        sim.assist=Assist::Sport;
        Vec reference;
        for(int fps: {30,60,90,144,240}){
            sim.reset(id);
            input={};
            input.throttle=.6;
            for(int i=0;i<fps*5;++i){
                if(i==fps*2) input.steer=.38;
                sim.advance(1./fps,input);
            }
            if(fps==30) reference=s.pos;
            std::printf("%d Hz: position %.3f %.3f %.3f, speed %.2f, bank %.2f\n",fps,s.pos.x,s.pos.y,s.pos.z,s.speed,s.lean/deg);
            check(sim.ticks==1800 && (s.pos-reference).len()<1.e-7,"fixed step");
            check(!s.crashed && s.pos.y>1.,"steering");
        }
        double before=s.speed;
        input={};
        input.rear=input.front=.75;
        sim.advance(2,input);
        check(s.speed<before*.5,"braking");
        sim.reset(id);
        sim.shift(1);
        check(s.gear==(id?2:1),"manual and CVT shift");
        sim.assist=Assist::Training;
        sim.reset(id);
        input={};
        input.throttle=1;
        input.releaseRight=true;
        sim.advance(1.5,input);
        check(s.input.throttle<.01 && s.speed<.25,"released throttle hand");
        for(unsigned n=0;n<unsigned(Stance::Count);++n){
            sim.reset(id);
            input={};
            input.stance=Stance(n);
            sim.advance(1.5,input);
            check(std::isfinite(s.balance)&&!s.crashed,"stable stance transition at rest");
            if(input.stance==Stance::SeatStand)
                check(s.posture.released[0]<.01 && s.posture.released[1]<.01,"seat stand retains both grips");
        }
    }
}
