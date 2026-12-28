#include "Scene.h"
#include "RideContacts.h"
#include <cstdio>
using namespace rl;
int main(){
    puts("bike,rider,mode,dir,bank_deg,slip_deg,finalBank,crash,hit");
    bool pass=true;
    for(int id:{0,1,2})for(int rider:{0,1,2})for(int mode:{0,1})for(int dir:{-1,1}){
        Ride r;r.avatar=rider;r.reset(id);r.s.pos.x+=32;Input u;
        auto& s=r.s;double bank=0,slip=0;bool hit=false,staged=false;
        Scene rig;rig.authoredRider=true;rig.model=id;
        for(int frame=0;frame<300;frame++){
            const double pitch=s.pitch-.24*dot(s.omega,s.frame().y);
            const double goal=mode?(id==0?.58:id==1?.68:.78):(id==0?.85:.96);
            u.forward=pitch<goal?-1:pitch>goal+.08?1:0;
            u.throttle=pitch<goal+.06;u.rear=pitch>goal+.1?.6:0;
            u.reach=!mode&&frame>=130&&frame<180;u.releaseLeft=u.reach&&dir<0;u.releaseRight=u.reach&&dir>0;
            if(mode&&frame>=120&&frame<246)u.steer=dir*((frame-120)/42%2?-1:1);
            else u.steer=0;
            r.advance(1./60,u);
            rig.pose(r,true);
            const auto& bones=rig.bones;
            if(std::abs((bones.chest-bones.hip).len()-anatomy(rider).back)>.002)return 6;
            if(!mode){
                const Contacts anchors(r);
                const double motion=(bones.wrist[dir>0]-anchors.grip(dir)).len();
                if(!hit && s.palm.load==0 && motion>.08)staged=true;
                if((bones.wrist[dir<0]-anchors.grip(-dir)).len()>.002)return 7;
            }
            hit|=s.palm.load>1;
            if(frame>=(mode?120:180)){
                const Vec forward=cross(s.frame().y,Z).unit();
                const Vec side=cross(Z,forward);
                bank=std::max(bank,std::abs(s.lean));
                slip=std::max(slip,std::abs(std::atan2(dot(side,s.velocity),std::max(3.,dot(forward,s.velocity)))));
            }
        }
        printf("%d,%d,%d,%d,%.2f,%.2f,%.2f,%d,%d\n",id,rider,mode,dir,bank/deg,slip/deg,s.lean/deg,s.crashed,hit);
        pass&=!s.crashed && (mode?(bank>24*deg && slip<10*deg):(staged && hit && bank<6*deg)) && std::abs(s.lean)<.09;
    }
    for(int id:{0,1,2})for(int rider:{0,1,2})for(int mode:{0,1,2,3}){
        Ride r;r.avatar=rider;r.reset(id);
        auto& s=r.s;
        r.s.pos.x+=32;
        Input u;u.forward=-1;u.throttle=1;
        if(mode==3){
            u.forward=0;
            for(int tick=0;tick<300&&s.speed<11.1;tick++)r.advance(1./60,u);
            u={};u.front=1;
        }else if(mode){
            s.rotation=Rot::axis(X,mode==1?pi/2:-pi/2);
            s.pos.z=.33;
            u={};
        }
        for(int tick=0;tick<1500&&!s.detached();tick++)r.advance(Ride::dt,u);
        if(!s.detached()||(mode==3&&!s.overBars)||((mode==1||mode==2)&&!s.sideways)||(!mode&&!s.backwards))return 2;
        Scene scene;scene.authoredRider=true;scene.model=id;
        for(int tick=0;tick<240;tick++){
            r.advance(1./60,{});scene.pose(r,true);
            if(!std::isfinite(s.fall.pos.len())||s.fall.velocity.len()>60)return 3;
            for(int j:{0,1})for(auto limb:{s.fall.arms[j],s.fall.legs[j]}){
                const Vec p=limb.end;
                if(!std::isfinite(p.len()) || (p-s.fall.pos).len()>1.6 || p.z<r.surfaceAt(p.x,p.y,p.z).z-.002)return 4;
            }
        }
        if(s.fall.velocity.len()>1.5)return 5;
    }
    return pass?0:1;
}
