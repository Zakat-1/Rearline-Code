#include "Scene.h"
#include "RideContacts.h"
#include <cstdio>
#include <cmath>
#include <cassert>
using namespace rl;
int main(){
    const char* names[]={"Seat","Pegs","SeatStand","Knee","BothKnees","Squat","Hop","Outrigger","Side","SplitRack","SeatRack","CrossKnee"};
    static_assert(sizeof(names)/sizeof(*names)==unsigned(Stance::Count));
    puts("rider,bike,stance,direction,automatic_release,maxGripError_mm,maxArmExtension_mm,maxLegExtension_mm,maxKneeError_mm,minBend_deg,spineError_mm,maxThighError_mm,maxShinError_mm,maxShoulderShift_mm,maxFootDrift_mm");
    for(int rider=0;rider<3;rider++)for(int id=0;id<3;id++)for(unsigned k=0;k<unsigned(Stance::Count);k++){
        for(int dir:{-1,1}){
            if(dir<0&&Stance(k)!=Stance::Outrigger)continue;
            Ride r; r.avatar=rider;r.reset(id);const auto& profile=anatomy(rider);
            Scene g;g.model=id;g.authoredRider=true;
            Input u;u.stance=Stance(k);
            if(u.stance==Stance::Outrigger)u.side=dir;
            r.advance(1.6,u);
            double grip=0,arm=0,leg=0,knee=0,bend=180,back=0,femur=0,shin=0,shoulder=0,foot=0;
            int open=0;
            for(int sample=0;sample<(u.stance==Stance::Hop?120:1);sample++){
                r.advance(1./60,u);
                g.pose(r,true);
                const auto& b=g.bones;
                for(int j=0;j<2;j++){
                    auto a=b.elbow[j]-b.shoulder[j],v=b.wrist[j]-b.elbow[j];
                    if(r.s.posture.released[j]>.01)open|=1<<j;
                    else grip=std::max(grip,(r.s.frame().at(b.wrist[j])-g.frame[Steering].at(handleGrip(r.bike(),j?1.:-1.))).len());
                    femur=std::max(femur,std::abs((b.thigh[j]-b.knee[j]).len()-profile.thigh));
                    shin=std::max(shin,std::abs((b.ankle[j]-b.knee[j]).len()-profile.shin));
                    shoulder=std::max(shoulder,std::abs((b.shoulder[j]-b.chest).len()-profile.shoulder));
                    Vec target=u.stance==Stance::SeatStand?Contacts(r).standing(j?1.:-1.):r.s.posture.foot[j];
                    if(r.s.posture.fixedKnee[j]<.01&&u.stance!=Stance::Hop&&u.stance!=Stance::Side&&
                       (u.stance!=Stance::Outrigger||((j?1.:-1.)*r.s.hang>0)))
                        foot=std::max(foot,(target-b.ankle[j]).len());
                    arm=std::max(arm,a.len()+v.len()-profile.arm());
                    leg=std::max(leg,(b.knee[j]-b.thigh[j]).len()+(b.ankle[j]-b.knee[j]).len()-profile.leg());
                    bend=std::min(bend,std::acos(clamp(dot(a.unit(),v.unit()),-1,1))/deg);
                    if(r.s.posture.fixedKnee[j]>.99)knee=std::max(knee,(r.s.posture.knee[j]-b.knee[j]).len());
                }
                back=std::max(back,std::abs((b.chest-b.hip).len()-profile.back));
            }
            assert(bend>30 && !open && grip<.002 && arm<.002 && leg<.002 && knee<.002 && back<.002 && foot<.002);
            printf("%s,%s,%s,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
                rider==0?"REARLINE":rider==1?"CJ":"Street",r.bike().name,names[k],dir,open,1000*grip,1000*arm,1000*leg,1000*knee,bend,1000*back,1000*femur,1000*shin,1000*shoulder,1000*foot);
        }
    }
}
