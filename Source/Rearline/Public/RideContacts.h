#pragma once
#include "Ride.h"

namespace rl {
// Bind landmarks from PackRiders.py and the authored REARLINE gear segment axes.
// Lengths in metres. Forearm ends at wrist crease, palm at grip centre.
struct Anatomy {
    double back, shoulder, pelvis, upper, fore, palm, thigh, shin, sole;
    double arm()const{return upper+fore+palm;}
    // When reaching overhead the clavicle may elevate, but cannot provide
    // more lateral translation than a quarter of its resting half-span.
    double extendedShoulder()const{
        return shoulder+clamp(.011+anatomyReferenceArm()-arm(),.011,shoulder*.25);
    }
    static constexpr double anatomyReferenceArm(){return .323+.274+.086;}
    double leg()const{return thigh+shin;}
};
inline const Anatomy& anatomy(int rider){
    // Sole depth is the lowest local Z of RUV2 foot sections (6 and 11).
    static const Anatomy profiles[]={
        {.417,.17,.112,.323,.274,.086,.410,.408,.080},
        {Vec{-.038,0,.524}.len(),.20,.096,Vec{-.007,.149,-.230}.len(),Vec{.014,.141,-.217}.len(),.076,
         Vec{-.017,.031,-.405}.len(),Vec{-.035,.032,-.411}.len(),.0936},
        {Vec{-.05,0,.50}.len(),.20,.10,Vec{-.05,.23,-.15}.len(),Vec{.06,.22,-.11}.len(),.076,
         Vec{-.06,.02,-.45}.len(),Vec{-.04,.03,-.42}.len(),.090}
    };
    return profiles[std::clamp(rider,0,2)];
}
struct Bodywork {
    Vec rear,mid,front,stand,squat,tank;
    unsigned short width[24][20];
    double halfWidth(Vec p)const{
        const double x=p.x*20-.5,z=(p.z-.30)*20-.5;
        if(x<0||x>=23||z<0||z>=19)return 0;
        int i=int(x),j=int(z);
        auto row=[&](int k){return mix(width[k][j],width[k][j+1],z-j);};
        return .001*mix(row(i),row(i+1),x-i);
    }
};
const Bodywork& bodywork(int id);
struct Contacts {
    const Spec& b;
    const Bodywork& shape;
    const Anatomy& body;
    Rot steering;
    Vec axis;
    Contacts(const Ride& r):b(r.bike()),shape(bodywork(r.vehicle)),body(anatomy(r.avatar)),
        steering(handleRot(b,r.s)),axis((pivot(b)-hub(b,1,0)).unit()){}
    Vec grip(double side)const{return pivot(b)+steering*(handleGrip(b,side)-pivot(b));}
    Vec peg(double side)const{return b.deck+Y*(side*b.footWidth)-Z*anatomy(0).sole;}
    Vec standing(double side)const{return {shape.stand.x,side*shape.stand.y,shape.stand.z+body.sole};}
    double rake()const{return std::atan2(-axis.x,axis.z);}
};
inline Vec rearSupport(const Spec& b,double side){
    // Pivot of the existing scooter stunt peg or the welded rail tube.
    return b.cvt?Vec{-.115,.244*side,.702}:barEnd(b,side)+Vec{.072,-.046*side,.095};
}
inline double span(double a,double b,double bend){
    return std::sqrt(a*a+b*b+2*a*b*std::cos(bend));
}
// Project the distal joint onto its admissible shell, then resolve the
// hinge in its pole plane. Never normalise an undefined hinge axis.
inline Vec hinge(Vec origin,Vec& end,double a,double b,Vec pole,double minBend,double maxBend){
    Vec u=(end-origin).unit();
    if(u.norm2()<.5)u=-Z;
    const double d=clamp((end-origin).len(),span(a,b,maxBend),span(a,b,minBend));
    end=origin+u*d;
    const double x=(a*a-b*b+d*d)/(2*d);
    Vec normal=pole-u*dot(u,pole);
    if(normal.norm2()<1.e-10)normal=cross(u,std::abs(u.z)<.9?Z:Y);
    return origin+u*x+normal.unit()*std::sqrt(std::max(0.,a*a-x*x));
}
}
