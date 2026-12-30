#include "Scene.h"
#include "RideContacts.h"
#include <cstdio>
#include <cassert>
using namespace rl;
int main(){
    puts("rider,bike,from,to,frames,maxGrip_mm,maxElbowStep_mm,maxKneeStep_mm,maxShoulderTravel_mm");
    for(int id=0;id<3;++id)for(int avatar=0;avatar<3;++avatar){
        Ride r;r.avatar=avatar;
        Scene g;g.authoredRider=true;g.model=id;
        for(unsigned start=0;start<unsigned(Stance::Count);++start){
            r.reset(id);Input u;u.stance=Stance(start);r.advance(1.7,u);
            Ride ready=r;
            for(unsigned end=0;end<unsigned(Stance::Count);++end){
                if(start==end)continue;
                r=ready;u.stance=Stance(end);g.pose(r,true);
                double grip=0,elbow=0,knee=0,travel=0;
                for(int tick=0;tick<90;tick++){
                    auto prior=g.bones;
                    r.advance(1./60,u);
                    g.pose(r,true);
                    const auto& b=g.bones;
                    const auto& shape=anatomy(avatar);
                    assert(std::abs((b.chest-b.hip).len()-shape.back)<.001);
                    for(int j:{0,1}){
                        assert(std::abs((b.knee[j]-b.thigh[j]).len()-shape.thigh)<.001);
                        assert(std::abs((b.ankle[j]-b.knee[j]).len()-shape.shin)<.001);
                        assert(std::abs((b.elbow[j]-b.shoulder[j]).len()-shape.upper)<.001);
                        assert(std::abs((b.wrist[j]-b.elbow[j]).len()-shape.fore-shape.palm)<.001);
                        assert(std::isfinite(b.wrist[j].len()+b.ankle[j].len()+b.knee[j].len()+b.elbow[j].len()+b.helmet.len()));
                        assert((b.knee[j]-prior.knee[j]).len()<.20 && (b.elbow[j]-prior.elbow[j]).len()<.14);
                        grip=std::max(grip,(b.wrist[j]-Contacts(r).grip(j?1.:-1.)).len());
                        elbow=std::max(elbow,(b.elbow[j]-prior.elbow[j]).len());
                        knee=std::max(knee,(b.knee[j]-prior.knee[j]).len());
                        travel=std::max(travel,std::abs((b.shoulder[j]-b.chest).len()-anatomy(avatar).shoulder));
                    }
                }
                assert(grip<.002);
                printf("%d,%s,%u,%u,90,%.3f,%.3f,%.3f,%.3f\n",avatar,r.bike().name,start,end,grip*1000,elbow*1000,knee*1000,travel*1000);
            }
        }
    }
}
