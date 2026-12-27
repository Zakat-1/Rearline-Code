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
          if(u.stance==Stance::HighKneel)assert((b.shoe[j]*X).z<-.91);
          else assert((b.shoe[j]*X).x>0);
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
             const double rise=s.frame().dir(bones.chest-bones.hip).z;
             assert(rise>.092 && rise<.30);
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
 for(int fps:{30,60,144})for(int body:{0,1}){
   constexpr double pace=.8;
   r.reset(id);r.s.pos.x+=32;Input u;
   u.throttle=1;
   double minBank=1.,minYaw=5.,minBody=1.,minBar=1.,maxBank=0,maxPitch=0,minPitch=5;
   int count=0;
   auto& s=r.s;
   for(int tick=0;tick<fps*10;tick++){
      double t=double(tick)/fps;
      int segment=int((t-2.)/pace);
      double dir=t<2. || segment>=6?0:segment%2?-1:1;
      auto side=cross(Z,cross(s.frame().y,Z).unit());
      double pitch=s.pitch-.24*dot(s.omega,side);
      u.forward=pitch<(id==0?.58:id==1?.68:.78)?-1:0;
      u.side=body?dir:0;
      u.steer=body?0:dir;
      r.advance(1./fps,u);
      if(s.crashed||t>3.1+pace*6)break;
      if(t>=2.&&segment<6){
        maxBank=std::max(maxBank,std::abs(s.lean));
        maxPitch=std::max(maxPitch,s.pitch);
        minPitch=std::min(minPitch,s.pitch);
        if((t-2.)>(segment+1)*pace-.04){
          ++count;
          minBank=std::min(minBank,dir*s.lean);
          minYaw=std::min(minYaw,dir*s.omega.z);
          minBody=std::min(minBody,dir*s.rider.y);
          minBar=std::min(minBar,dir*s.steer);
        }
      }
   }
   assert(!s.crashed && s.airborneFront && count>=6 && minBank>.18 && maxBank<.39);
   assert(minBody>.08 && minBar>.16 && minYaw>-.04 && minPitch>.43 && maxPitch<.89);
   assert(std::abs(s.lean)<.055);
 }
 for(int fps:{30,60,144}){
    for(int dir:{-1,1}){
        r.reset(id);r.s.pos.x+=32;Input control;auto& state=r.s;
        int contacts=0;
        for(int tick=0;tick<fps*3;++tick){
            double p=state.pitch-.24*dot(state.omega,state.frame().y);
            control.forward=p<.85?-1:p>.93?1:0;
            control.throttle=p<.91;control.rear=p>.95?.6:0;
            control.reach=6*tick>=13*fps;
            control.releaseLeft=control.reach&&dir<0;
            control.releaseRight=control.reach&&dir>0;
            r.advance(1./fps,control);
            if(state.palm.load>1){
                assert(control.reach && state.airborneFront && !state.crashed);
                assert(state.palm.side==dir && state.palm.distance>0);
                g.pose(r,true);
                int j=dir<0?0:1;
                auto point=state.frame().at(g.bones.wrist[j]);
                assert(std::abs(point.z-.079-road(point.x,point.y))<.021);
                assert((g.bones.wrist[j]-g.bones.shoulder[j]).len()<.683);
                ++contacts;
            }
        }
        assert(contacts>0);
        r.advance(.43,{});assert(state.palm.load==0 && state.palm.reach==0);
    }
    r.reset(id);
    Input kneel;kneel.stance=Stance::HighKneel;r.advance(1.7,kneel);
    g.pose(r,true);
    for(int j:{0,1}){
        const auto& b=g.bones;
        assert(r.s.posture.released[j]<.01 && b.hip.z>b.knee[j].z+.19);
        assert(b.ankle[j].x<b.knee[j].x-.30 && b.ankle[j].z>b.knee[j].z+.18);
        assert((b.ankle[j]-b.knee[j]).len()<.42 && (b.thigh[j]-b.knee[j]).len()<.42);
    }
    const auto planted=g.bones;
    kneel.throttle=1;kneel.forward=-1;
    for(int tick=0;tick<2*fps && r.s.pitch<.59;tick++){
        r.advance(1./fps,kneel);g.pose(r,true);
        for(int j:{0,1}){
            assert((g.bones.knee[j]-planted.knee[j]).len()<.002);
            assert(r.s.frame().dir(g.bones.shoe[j]*X).z<-.76);
            assert((g.bones.wrist[j]-g.bones.shoulder[j]).len()<.65);
            assert(r.s.posture.released[j]<.01);
        }
    }
    assert(r.s.airborneFront && !r.s.crashed && r.s.pitch>.5);
    r.reset(id);
    Input idle;idle.releaseLeft=true;idle.reach=true;
    r.advance(1.,idle);assert(!r.s.palm.load && !r.s.palm.distance);
    printf("weave + glove + high kneel passed %d at %d Hz\n",id,fps);
 }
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
