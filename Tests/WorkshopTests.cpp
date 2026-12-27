#include "Walk.h"
#include <cstdio>
#include <cassert>
using namespace rl;
#include "Locomotion.inl"
int main(){
for(int id=0;id<3;++id){
 Ride r;Scene g;g.model=id;g.authoredRider=true;
 for(int k=0;k<int(Stance::Count);++k){
    r.reset(id);Input u;u.stance=Stance(k);
    double maxleg=0,maxarm=0,maxbody=0;
    for(int t=0;t<180;t++){
        r.advance(1./60,u);g.pose(r,true);
        auto& b=g.bones;
        assert(!r.s.crashed);
        if(t<64)continue;
        maxbody=std::max(maxbody,(b.hip-b.chest).len());
        for(int j:{0,1}){
          assert((b.shoe[j]*X).x>0);
          maxleg=std::max(maxleg,(b.thigh[j]-b.ankle[j]).len());
          maxarm=std::max(maxarm,(b.shoulder[j]-b.wrist[j]).len());
        }
    }
    assert(maxleg<=.84&&maxarm<=.67&&maxbody<=.46);
    printf("reach %d:%d leg%.2f arm%.2f torso%.2f\n",id,k,maxleg,maxarm,maxbody);
 }
 // Keep both boots on the rear pad and both gloves on the moving grips
 // through a real wheelie. Only the test rider adjusts the controls.
 for(int fps:{30,60,144}){
    r.reset(id);
    Input stand;stand.stance=Stance::SeatStand;
    r.advance(1.7,stand);
    const Vec pad=id==0?Vec{.086,.069,.895}:id==1?Vec{.304,.066,1.027}:Vec{.291,.073,.943};
    const Vec bar=id==0?Vec{.972,.302,1.141}:id==1?Vec{1.08,.336,1.268}:Vec{1.008,.323,1.08};
    int lifted=0;
    for(int tick=0;tick<3*fps;++tick){
       const auto& s=r.s;
       const double pitch=s.pitch-.23*dot(s.omega,s.frame().y);
       stand.forward=pitch<.5?-1:pitch>.59?1:0;
       stand.throttle=pitch<.58;
       stand.rear=pitch>.67?.65:0;
       r.advance(1./fps,stand);g.pose(r,true);
       assert(!s.crashed);
       const auto& bones=g.bones;
       const bool raised=s.airborneFront && s.pitch>25*deg && s.pitch<35*deg;
       if(raised)++lifted;
       for(int j:{0,1}){
          const double side=j?1.:-1.;
          Vec hand=g.frame[Steering].at({bar.x,side*bar.y,bar.z});
          assert((hand-s.frame().at(bones.wrist[j])).len()<.002 && s.posture.released[j]<.001);
          assert((bones.ankle[j]-Vec{pad.x,side*pad.y,pad.z}).len()<.002);
          assert((bones.wrist[j]-bones.shoulder[j]).len()<.635);
          if(raised){
             Vec shin=s.frame().dir(bones.knee[j]-bones.ankle[j]);
             assert(shin.z>.38 && std::abs(shin.x)<.11);
             assert(bones.knee[j].x>bones.hip.x+.16);
             assert(s.frame().dir(bones.chest-bones.hip).z<.18);
          }
       }
    }
    assert(lifted>fps);
    printf("seat stand %d at %d Hz: %.2f s near 30 deg\n",id,fps,double(lifted)/fps);
 }
 for(int sign:{-1,1}){
    r.reset(id);Input change;change.stance=Stance::Hop;
    double swingMin=0,swingMax=0;
    for(int tick=0;tick<200;tick++){
        r.advance(1./60,change);
        auto &p=r.s.posture;
        double dz=p.foot[1].z-p.foot[0].z;
        swingMin=std::min(swingMin,dz);swingMax=std::max(swingMax,dz);
    }
    assert(swingMin<-.16&&swingMax>.16);
    auto shift=[&](int direction){
       g.pose(r,true);
       change.stance=Stance::Outrigger;change.side=direction;
       for(int tick=0;tick<102;++tick){
          auto prev=g.bones;
          r.advance(1./60,change);g.pose(r,true);
          for(int j:{0,1}){
             assert((g.bones.ankle[j]-prev.ankle[j]).len()<.16);
             assert((g.bones.knee[j]-prev.knee[j]).len()<.18);
          }
          assert((g.bones.ankle[0]-g.bones.ankle[1]).len()>.16);
       }
    };
    shift(sign);
    int foot=sign==1?0:1;
    auto anchor=id==0?Vec{-.115,.244*sign,.702}:Vec{-.271,.057*sign,1.103+(id==2?.065:0.)};
    assert(!r.s.crashed && (r.s.posture.foot[foot]-anchor).len()<.002);
    if(id==2)anchor.z-=.065;
    assert((g.bones.ankle[foot]-anchor).len()<.002);
    assert(sign*g.bones.ankle[1-foot].y>.33 && g.bones.ankle[1-foot].z<anchor.z-.1);
    shift(-sign);
    anchor.y=-anchor.y;
    assert((g.bones.ankle[1-foot]-anchor).len()<.002);
 }
 testLocomotion(id);
 r.reset(id);r.rail=false;Input u;u.forward=-1;u.throttle=1;
 double flex=0;
 for(int i=0;i<1080;i++){r.advance(Ride::dt,u);flex=std::max(flex,r.s.flex);}
 printf("tail %d hits %d wear %.3f flex %.3f sparks %d\n",id,r.s.bar.touches,r.wear,flex,r.s.bar.emitted);
 assert(!r.s.bar.emitted && (id==1?(r.wear>0&&flex>.1):!r.s.bar.touches));
 for(int fps:{30,60,144})for(int dir:{-1,1}){
   r.rail=true;r.reset(id);r.s.pos.x+=32;auto& s=r.s;
   u.stance=Stance::Outrigger;u.side=u.steer=dir;
   double arc=0,clearance=10;
   for(int i=0;i<fps*16;i++){
     auto side=cross(Z,cross(s.frame().y,Z).unit());
     u.forward=s.pitch-.24*dot(s.omega,side)<(id==0?.63:id==1?.90:1.02)?-1:0;
     r.advance(1./fps,u);arc=std::max(arc,dir*s.arc);
     if(s.elapsed>1.3){
       int outer=dir<0?1:0;g.pose(r,true);
       const int freeFoot=1-outer;
       Vec peg=id==0?Vec{-.115,.244*dir,.702}:Vec{-.271,.057*dir,1.103};
       assert((g.bones.ankle[outer]-peg).len()<.002 && dir*g.bones.ankle[freeFoot].y>.33);
       for(double x:{-.064,.166})for(double y:{-.057,.057}){
          Vec sole=s.frame().at(g.bones.ankle[freeFoot]+g.bones.shoe[freeFoot]*Vec{x,y,-.08});
          clearance=std::min(clearance,sole.z-road(sole.x,sole.y));
       }
     }
     if(s.crashed||arc>2*pi)break;
   }
   printf("%d ",fps);printf("rack %d dir%d arc%.0f pitch%.2f time%.2f speed%.1f crash%d release%.2f\n",id,dir,arc/deg,s.pitch,s.elapsed,s.speed,s.crashed,s.posture.released[1]);
   std::fflush(stdout);
   printf("free sole clearance %.3f m\n",clearance);
   assert(clearance>.02 && clearance<10);
   assert(arc>2*pi&&!s.crashed);
 }
}
}
