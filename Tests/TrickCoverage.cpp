#include "Scene.h"
#include "RideContacts.h"
#include <cstdio>
#include <cassert>
using namespace rl;
int main(){
    bool passed=true;
    puts("rider,bike,case,observed,minClearance_mm");
    for(int id=0;id<3;++id)for(int avatar=0;avatar<3;++avatar){
        Ride r;r.avatar=avatar;Scene g;g.authoredRider=true;g.model=id;
        auto record=[&](const char* name,bool observed,double gap=0){
            passed&=observed;
            printf("%d,%s,%s,%d,%.3f\n",avatar,r.bike().name,name,observed,gap*1000);
        };
        for(int dir:{-1,1}){
            r.reset(id);r.s.pos.x+=32;Input u;auto& s=r.s;
            double gap=2;bool hit=false;
            for(int step=0;step<180;++step){
                double p=s.pitch-.24*dot(s.omega,s.frame().y);
                const double target=r.bike().cvt?.85:.96;
                u.forward=p<target?-1:p>target+.08?1:0;u.throttle=p<target+.06;u.rear=p>target+.10?.6:0;
                u.reach=dir<0||step>=130;u.releaseLeft=u.reach&&dir<0;u.releaseRight=u.reach&&dir>0;
                r.advance(1./60,u);g.pose(r,true);
                if(s.palm.reach==1){
                    Vec point=s.frame().at(g.bones.wrist[dir>0]);gap=std::min(gap,point.z-.079-road(point.x,point.y));
                    if(s.palm.load>1&&std::abs(point.z-.079-road(point.x,point.y))<.021)hit=true;
                }
            }
            record(dir<0?"dragLeft":"dragRight",hit,gap);
        }
        for(int hands=1;hands<=3;hands++){
            r.reset(id);Input u;u.releaseLeft=hands&1;u.releaseRight=hands&2;
            r.advance(1.6,u);g.pose(r,true);bool ok=true;
            for(int j:{0,1}){
                const auto d=(g.bones.wrist[j]-Contacts(r).grip(j?1.:-1.)).len();
                ok&=(hands&(1<<j))?d>.1:d<.002;
            }
            record(hands==1?"left":hands==2?"right":"both",ok);
        }
        Input u;u.throttle=1;r.reset(id);r.advance(2,u);record("drive",r.s.speed>0&&!r.s.crashed);
        u.front=1;u.forward=1;u.throttle=0;r.advance(2,u);record("endo",r.s.nosePeak>.1);
        r.reset(id);u.throttle=1;r.advance(3,u);record("burnout",r.s.burnout&&r.s.smoke>.8);
        r.reset(id);u.front=0;u.forward=-1;r.advance(3,u);
        record("wheelie",std::max(r.s.run.time,r.s.record.time)>.1);
        record("rail",r.s.bar.touches>0);
        r.reset(id);r.s.pos.z+=5;
        r.s.omega={.24,-.31,.16};
        const Vec initial=r.s.angularMomentum(r.bike());
        Input jump;jump.stance=Stance::SeatStand;
        double error=0;
        for(int tick=0;tick<200;tick++){
            jump.throttle=tick<100; jump.rear=tick>=100;
            r.advance(Ride::dt,jump);
            error=std::max(error,(r.s.angularMomentum(r.bike())-initial).len());
        }
        record("momentum",error<1e-8);
        r.reset(id);r.s.pos.z+=1.;r.advance(.15,{});bool air=!r.s.wheel[0].contact()&&!r.s.wheel[1].contact();
        record("air",air);r.advance(1.5,{});record("landing",air&&r.s.wheel[0].contact()&&r.s.wheel[1].contact());
    }
    return passed?0:1;
}
