#include "Ride.h"
#include "RideContacts.h"

namespace rl {
namespace {
#include "Posture.inl"
constexpr double gravity=9.81, riderMass=75, rpmToRad=pi/30;
namespace tune {
constexpr double bodyTravel=.215, brakeShift=.075; // metres

constexpr double pushLever=.48; // N m s/rad, metres
constexpr double cornering=16., lateralGrip=1.14, slideLoss=.12;
constexpr double endoAngle=24*deg, endoLookahead=.18;
constexpr double yawDamping=17., slipCorrection=32., rearBrakeShare=.42;
}
constexpr Spec machines[]={
    // Prototype tuning values in SI. No powertrain measurements from the photographs.
    {"S-01",true,84,1.255,.238,.243,.465,.445,
     25,8100,10900,.018,8.5,1.29,.53,32,
     {26000,23500},{1600,1300},{.098,.088},{340,442},{.32,.265},
     {16.8,5.9},1,
     {.245,0,.892},{.619,0,.429},{.972,.302,1.141},{-.402,.121,.761},{.41,0,.927},
     .137,.812,{.185,0,.887},{.185,0,.887},{.503,0,1.187},{.163,0,.373},
     {.086,.069,.895},{.129,0,1.581},{.415,0,.018},{.128,-.062,.868},
     1.252,.105,0,{10,23,21},
     1700,5550,1770,.095,.115,.846,.06,.27,tune::bodyTravel,.725,.426,false,false,false},
    // Whole drivetrain ratios. Torque curves, tyre coefficients and damping are estimates.
    {"YZ450F",false,110.2,1.476,.326,.334,.671,.567,
     49,7100,11400,.038,12,1.22,.57,43,
     {30300,24900},{2050,1740},{.295,.31},{460,655},{.72,.59},
     {18.2,14.4,11.8,9.95,8.4},5,
     {.524,0,1.007},{.602,0,.489},{1.08,.336,1.268},{-.343,.103,1.008},{.665,0,1.065},
     .172,.986,{.475,0,.994},{.475,0,.994},{.53,0,1.247},{.204,0,.361},
     {.304,.066,1.027},{.349,0,1.712},{.415,0,.026},{.355,-.05,1.006},
     1.544,.31,.085,{14,38,36},
     1650,3220,1770,.095,.203,1.06,.06,.25,tune::bodyTravel,1.19,.445,false,true,true},
    {"MT-09 SP",false,194,1.43,.326,.334,.72,.539,
     93,7000,10800,.076,8.9,1.32,.49,62,
     {45200,37300},{3010,2650},{.117,.13},{535,1060},{1.07,.75},
     {12.72,9.47,7.79,6.65,5.92,5.27},6,
     {.489,0,.891},{.544,0,.432},{1.008,.323,1.08},{-.343,.103,1.008},{.63,0,.949},
     .196,.868,{.44,0,.878},{.475,0,.929},{.454,0,1.199},{.273,0,.313},
     {.291,.073,.943},{.269,0,1.636},{.415,0,-.028},{.354,-.053,.898},
     1.477,.33,.032,{22,57,53},
     1250,2650,1310,.066,.119,1.24,.20,.20,.34,.98,.415,true,false,false}
};
Vec center(const Spec& b,Vec rider) {
    return (Vec{b.cgX,0,b.cgZ}*b.mass+rider*riderMass)/(b.mass+riderMass);
}
Vec inertia(const Spec& b,Vec r) {
    Vec dr=r-Vec{b.cgX,0,b.cgZ};
    double m=riderMass*b.mass/(b.mass+riderMass);
    return b.chassisInertia
        +Vec{dr.y*dr.y+dr.z*dr.z,dr.x*dr.x+dr.z*dr.z,dr.y*dr.y+dr.x*dr.x}*m;
}
// Rider spread around its own centroid. Lump both legs
// and arms at segment midpoints, retaining the first moment in center().
Vec spread(const Posture& p,const Spec& b,const Anatomy& body){
    Vec mean{},second{};
    auto add=[&](Vec q,double mass){
        mean+=q*mass;
        second+=Vec{q.y*q.y+q.z*q.z,q.x*q.x+q.z*q.z,q.x*q.x+q.y*q.y}*mass;
    };
    add((p.hip+p.shoulder)*.5,.60);
    for(int i:{0,1}){
        const double side=i?1.:-1.;
        Vec hip=p.hip+Y*(body.pelvis*side);
        Vec foot=p.foot[i];
        Vec knee=hinge(hip,foot,body.thigh,body.shin,{1,side*body.pelvis/body.thigh,0},4*deg,156*deg);
        knee=lerp(knee,p.knee[i],p.fixedKnee[i]);
        add((hip+knee)*.5,.10);
        add((knee+foot)*.5,.05);
        add((p.shoulder+handleGrip(b,i?1.:-1.))*.5,.05);
    }
    const auto& q=mean;
    return (second-Vec{q.y*q.y+q.z*q.z,q.x*q.x+q.z*q.z,q.x*q.x+q.y*q.y})*riderMass;
}
Vec wheelMomentum(const State& state,const Spec& b){
    return Y*(b.inertia[0]*state.wheel[0].spin)+(Rot::axis(Z,state.steer)*Y)*(b.inertia[1]*state.wheel[1].spin);
}
// Detached torso and constrained limb endpoints, integrated at the vehicle tick.
void integrateFall(const Ride& ride,RiderFall& a,double dt){
    a.age+=dt;
    Vec force=-Z*(riderMass*gravity), moment{};
    auto ground=[&](Vec offset,double radius){
        Vec arm=a.rotation*offset-Z*radius, p=a.pos+arm;
        const Surface groundHit=ride.surfaceAt(p.x,p.y,p.z);
        const Vec up=groundHit.normal;
        double depth=(groundHit.z-p.z)*up.z;
        if(depth<=0)return;
        Vec v=a.velocity+cross(a.omega,arm), slide=v-up*dot(v,up);
        double n=std::max(0.,depth*55000.-dot(v,up)*1450.);
        Vec reaction=up*n-slide*(.59*n/std::max(.32,slide.len()));
        force+=reaction;
        moment+=cross(arm,reaction)-a.omega*(n*.018);
    };
    const auto& body=anatomy(ride.avatar);
    const Vec pelvis=-Z*.08;
    const Vec chest=pelvis+Z*body.back;
    ground(chest+Z*.22,.16);
    ground(pelvis,.16);
    // World-space constrained particles. Effective distal masses are already
    // included in riderMass. Transfer impact, not gravity, to the torso.
    auto advanceLimb=[&](RiderFall::Limb& limb,Vec local,double shortSpan,double longSpan,double radius,double mass){
        Vec origin=a.pos+a.rotation*local;
        Vec prior=limb.end;
        Vec baseVelocity=a.velocity+cross(a.omega,origin-a.pos);
        limb.velocity+=(baseVelocity-limb.velocity)*(1.-std::exp(-2.*dt))-Z*(gravity*dt);
        limb.end+=limb.velocity*dt;
        for(int pass=0;pass<4;pass++){
            Vec arm=limb.end-origin;
            limb.end=origin+arm.unit()*clamp(arm.len(),shortSpan,longSpan);
            const Surface hit=ride.surfaceAt(limb.end.x,limb.end.y,limb.end.z);
            double depth=(hit.z-limb.end.z)*hit.normal.z+radius;
            if(depth<=0)break;
            limb.end+=hit.normal*depth;
            Vec slide=limb.end-prior;
            slide-=hit.normal*dot(slide,hit.normal);
            limb.end-=slide.unit()*std::min(slide.len(),.59*depth);
        }
        Vec corrected=(limb.end-prior)/dt;
        Vec impulse=(corrected-limb.velocity)*mass;
        Vec axis=(limb.end-origin).unit();
        if((limb.end-origin).len()>=longSpan-.001){
            Vec reaction=-axis*(dot(axis,impulse)/dt);
            force+=reaction;
            moment+=cross(origin-a.pos,reaction);
        }
        limb.velocity=corrected;
    };
    for(int j:{0,1}){
        double side=j?1.:-1.;
        Vec shoulder=chest+Y*(body.shoulder*side);
        ground(shoulder,.12);
        advanceLimb(a.arms[j],shoulder,span(body.upper,body.fore+body.palm,145*deg),
            span(body.upper,body.fore+body.palm,15*deg),.065,riderMass*.022);
        advanceLimb(a.legs[j],pelvis+Y*(body.pelvis*side),span(body.thigh,body.shin,140*deg),
            span(body.thigh,body.shin,8*deg),body.sole,riderMass*.06);
    }
    a.velocity+=force*(dt/riderMass);
    a.pos+=a.velocity*dt;
    a.omega+=moment*(dt/12.);
    a.rotation=(Rot::axis(a.omega.unit(),a.omega.len()*dt)*a.rotation).unit();
}
}
const Bodywork& bodywork(int id){
    static constexpr Bodywork surfaces[]={
#include "SurfaceSamples.inl"
    };
    return surfaces[std::clamp(id,0,2)];
}
const Spec& spec(int index) { return machines[index>=0 && index<3 ? index:0]; }
Vec hub(const Spec& b,int i,double c) {
    return i==0 ? Vec{.075*c,0,b.rearR+c} : Vec{b.base-.29*c,0,b.frontR+c};
}
Surface Ride::surfaceAt(double x,double y,double hintZ) const {
    if(!surface)return {road(x,y),Z};
    Surface hit=surface(surfaceContext,x,y,hintZ);
    hit.normal=hit.normal.unit();
    if(!(hit.normal.z>0))hit.normal=Z;
    return hit;
}
void Ride::reset(int id) {
    auto keep=(vehicle==id?s.record:Attempt{});
    vehicle=id>=0 && id<3?id:0;
    wear=0;
    s=State{};
    s.record=keep;
    const auto& b=bike();
    s.poseDriver=s.posture=postureFor(b,{});
    s.rider=b.seatedMass;
    s.principal=inertia(b,s.rider);
    s.cg=center(b,s.rider);
    double drop[2]{};
    for(int i=0;i<2;++i){
        double f=gravity*(b.mass+riderMass)*(i?s.cg.x/b.base:1-s.cg.x/b.base);
        s.wheel[i].compression=f/b.spring[i];
        drop[i]=s.wheel[i].compression+f/178000;
    }
    const Surface start=surfaceAt(startX,0,0);
    s.pitch=(drop[0]-drop[1])/b.base-std::atan2(start.normal.x,start.normal.z);
    s.rotation=Rot::axis(Y,-s.pitch);
    s.pos=Vec{startX,0,start.z-drop[0]}+s.rotation*s.cg;
    s.balance=std::atan2(s.cg.x-.075*s.wheel[0].compression,s.cg.z-b.rearR-s.wheel[0].compression);
    s.engine=b.startRPM*rpmToRad;
    s.ratio=b.ratio[0];
    remainder=0;
    ticks=0;
}
void Ride::shift(int d) {
    if(bike().cvt || s.crashed || s.shiftTime>0) return;
    int g=std::clamp(s.gear+d,1,bike().gears);
    if(g!=s.gear){ s.gear=g; s.shiftTime=bike().shiftSeconds; }
}
void Ride::advance(double seconds, const Input& target) {
    if(!std::isfinite(seconds) || seconds<0) return;
    remainder+=seconds;
    while(remainder>=dt-1e-12){ step(target); remainder-=dt; ++ticks; }
}
void Ride::powertrain(double& torque) {
    const auto& b=bike();
    double rpm=s.rpm();
    double gas=s.input.throttle;
    if(s.crashed || s.shiftTime>0) gas=0;
    if(assist==Assist::Training) {
        double forecast=s.pitch-dot(s.omega,s.rotation*Y)*.21;
        double pull=sat(-s.input.forward);
        gas*=mix(.72,1,pull)*(1-smooth(b.cvt?(forecast-.43)/.33:(forecast-.39)/.42));
    }
    double v=s.wheel[0].spin;
    if(b.cvt) {
        double ratio=clamp((5900+gas*2300)*rpmToRad/std::max(1.,v),b.ratio[1],b.ratio[0]);
        s.ratio=chase(s.ratio,ratio,9,dt);
    } else s.ratio=b.ratio[s.gear-1];
    double launch=b.launchRPM;
    double engage=smooth((rpm-launch+1150)/2000);
    if(!b.cvt && (s.input.clutch || s.shiftTime>0)) engage=0;
    if(s.crashed) engage=0;
    s.clutch=chase(s.clutch,engage,38,dt);
    s.shiftTime=std::max(0.,s.shiftTime-dt);

    // Nonlinear torque curve and a friction clutch. Use the reflected wheel
    // inertia in the slip correction to avoid alternating clutch impulses.
    double x=rpm/b.peakRPM;
    double curve=b.cvt ? .48+.52*std::exp(-std::pow((x-1)*2.65,2.0)) : b.highRevCurve?1.-.33*(x-1)*(x-1)-.087*smooth((rpm-8300)/1900):1.-.55*(x-1)*(x-1);
    double limiter=1-smooth((rpm-b.redline+520)/520);
    double drive=gas*curve*limiter*b.torque*(1-smooth((s.speed-b.maxSpeed+2.5)/2.5));
    double loss=(b.cvt?b.engineLoss:b.engineLoss*(1.-.8*gas))*b.torque*x;
    double idle=clamp((b.idleRPM-rpm)*.047,0,b.torque*.6);
    double diff=s.engine-v*s.ratio;
    double k=1/(1/b.engineI+s.ratio*s.ratio/b.inertia[0]);
    double cap=b.torque*s.clutch*1.65;
    double coupling=clamp(diff*k/dt,-cap,cap);
    if(!s.burnout && assist==Assist::Training && coupling>0){
        double forecast=s.pitch-dot(s.omega,s.rotation*Y)*(b.cvt?.21:.18);
        double launchLimit=(b.mass+riderMass)*gravity*b.rearR*
            mix(b.cvt?.55:.72,b.cvt?1.08:1.1,sat(-s.input.forward));
        coupling=std::min(coupling,launchLimit*(1-smooth((forecast-.34)/.48))/(s.ratio*.935));
    }
    if(!s.burnout && assist==Assist::Sport && coupling>0 && (s.input.forward<-.001 || s.airborneFront || s.pitch>.06)){
        // Sport filters the initial pitch rate but has no target angle or hold timer.
        const double pull=smooth(-s.input.forward);
        const double rise=std::max(0.,-dot(s.omega,s.rotation*Y));
        const double winding=std::abs(s.circle);
        const double normal=mix(b.cvt?.545:.66,b.pullLoad,pull);
        const double load=mix(normal,.07+.22*pull,smooth((s.pitch-b.liftPitch)/.67));
        const double budget=std::max(0.,load+(b.cvt?.06:.15)*winding*pull*(1.-s.posture.circlePose*smooth((s.pitch+rise*.18-b.liftPitch)/.67))-b.riseLoss*rise-.48*sat(s.input.forward));
        const double capNm=(b.mass+riderMass)*gravity*b.rearR*budget*s.input.throttle/(s.ratio*.935);
        coupling=std::min(coupling,capNm);
        if(coupling==capNm && rpm>(b.cvt?5750.:4100.))drive=std::min(drive,coupling+loss);
    }else if(!s.burnout && assist==Assist::Sport && coupling>0 && s.input.forward>=-.001 && !s.airborneFront && s.input.rear<.001){
        // Preserve the straight-line clutch response and braking entry speed.
        const double normal=b.cvt?.545:.67;
        coupling=std::min(coupling,(b.mass+riderMass)*gravity*b.rearR*normal/(s.ratio*.935));

    }
    s.engine=std::max(0.,s.engine+dt*(drive+idle-loss-coupling)/b.engineI);
    torque=coupling*s.ratio*.935;
}
Vec State::angularMomentum(const Spec& b)const{
    const Vec w=rotation.inverse()*omega;
    return rotation*(Vec{principal.x*w.x,principal.y*w.y,principal.z*w.z}+wheelMomentum(*this,b));
}
void Ride::step(const Input& target) {
    const Vec initialMomentum=s.angularMomentum(bike());
    const auto& b=bike();
    const double m=b.mass+(s.detached()?0:riderMass);
    auto& in=s.input;
    s.elapsed+=dt;
    Input u=s.crashed?Input{}:target;
    if(!rail && (u.stance==Stance::SplitRack || u.stance==Stance::SeatRack || (u.stance==Stance::Outrigger&&!b.cvt)))u.stance=Stance::Seat;
    if(u.stance==Stance::Hop)s.phase=std::fmod(s.phase+dt/.94,2.);
    else s.phase=0;
    // +Y turns right. Store the anatomical side of the loaded boot, not the peg.
    const double direction=std::abs(u.steer)>.35?u.steer:u.side;
    if(std::abs(direction)>.35)s.support=direction<0?1.:-1.;
    // Keep the crossing boots and the pelvis in phase, including full reversals.
    const double loaded=u.stance==Stance::Outrigger?s.support:0.;
    double poseRate=u.stance==Stance::Hop && (s.posture.hip-b.top).z>.60?36.:4.8;
    if(u.stance==Stance::Outrigger || std::abs(s.hang)>.001)
        poseRate=std::min(poseRate,2.45/std::max(.01,std::abs(loaded-s.hang)));
    // Two identical first-order stages form a critically damped response.
    const double response=1-std::exp(-2*poseRate*dt);
    s.supportDriver=mix(s.supportDriver,loaded,response);
    s.hang=mix(s.hang,s.supportDriver,response);
    in.stance=u.stance;
    auto& palm=s.palm;
    const bool single=u.releaseLeft!=u.releaseRight;
    const double hand=u.releaseLeft?-1.:1.;
    const bool safe=u.reach && single && u.stance==Stance::Seat && s.airborneFront &&
        s.wheel[0].contact() && !s.crashed && !s.burnout && !s.bar.touching &&
        s.speed>1.8 && std::abs(s.circle)<.25 && std::abs(s.lean)<.40 &&
        s.pitch>(palm.reach>0?.58:.735) && s.pitch<1.32 &&
        (palm.reach>0 || std::abs(dot(s.omega,s.frame().y))<1.35);
    if(palm.reach==0 && palm.prepare==0 && palm.side!=hand){palm.side=hand;palm.ready=0;}
    // A throttle hand comes off progressively to preserve drive through the lift.
    const bool preselect=u.reach && single && palm.side==hand && u.stance==Stance::Seat &&
        s.airborneFront && s.wheel[0].contact() && s.speed>1.8 && !s.crashed &&
        !s.bar.touching && std::abs(s.lean)<.40 && s.pitch>.30 && s.pitch<1.32;
    palm.prepare=approach(palm.prepare,preselect?1.:0.,dt*(preselect?(palm.side>0&&!b.cvt?1.:3.5):4.));
    const bool returning=palm.reach>0 && palm.ready==0;
    palm.ready=safe && !returning && palm.side==hand?std::min(.09,palm.ready+dt):0.;
    const bool reach=palm.ready>=.085;
    palm.reach=approach(palm.reach,reach?1.:0.,dt*(reach?2.25:2.4));
    const double stretch=smooth(palm.reach);
    const double release=std::max(smooth(palm.prepare),palm.side>0&&!b.cvt?smooth((palm.reach-.415)/.585):stretch);
    palm.recovery=chase(palm.recovery,release,release>palm.recovery?22.:3.,dt);
    if(u.reach || release>0){
        u.releaseLeft=reach && palm.side<0;
        u.releaseRight=reach && palm.side>0;
    }
    in.releaseLeft=u.releaseLeft;
    in.releaseRight=u.releaseRight;
    blendPosture(s.poseDriver,postureFor(b,u,s.phase,s.support,s.lean),response);
    blendPosture(s.posture,s.poseDriver,response);
    if(release>0 || u.reach){
        s.posture.released[0]=palm.side<0?release:0.;
        s.posture.released[1]=palm.side>0?release:0.;
    }
    u.throttle*=1-s.posture.released[1];
    u.front*=1-s.posture.released[1];
    u.steer*=1-.5*(s.posture.released[0]+s.posture.released[1]);
    if(b.cvt)u.rear*=1-s.posture.released[0];
    else if(s.posture.released[0]>.5)u.clutch=false;
    double k=sensitivity*(assist==Assist::Training?.7:1.);
    in.throttle=chase(in.throttle,sat(u.throttle),k*(u.throttle>in.throttle?b.response:17),dt);
    in.rear=chase(in.rear,sat(u.rear),k*17,dt);
    in.front=chase(in.front,sat(u.front),k*15,dt);
    in.forward=chase(in.forward,clamp(u.forward,-1,1),k*6,dt);
    in.side=chase(in.side,clamp(u.side,-1,1),k*7,dt);
    in.steer=chase(in.steer,clamp(u.steer,-1,1),k*8,dt);
    in.clutch=u.clutch;


    // One lateral control moves the rider and the unloaded bars together.
    // Keep the contact frame through a reversal while the signed input crosses zero.
    const bool weaving=s.airborneFront && s.wheel[0].contact() && !s.crashed &&
        !s.burnout && u.steer*u.side<=0 && std::abs(u.steer+u.side)>.015;
    const bool settling=s.airborneFront && s.weaveBlend>.01 && std::abs(s.circle)<.04 &&
        (std::abs(s.lean)>.012 || std::abs(s.weave)>.02 || std::abs(s.omega.z)>.035);
    s.weaveBlend=chase(s.weaveBlend,weaving||settling?1.:0.,weaving?26.:15.,dt);
    const double weave=s.weaveBlend*smooth((s.wheel[1].gap-.015)/.24)*(1.-smooth(std::abs(s.circle)*3.));
    s.weave=chase(s.weave,weaving?clamp(in.side+in.steer,-1.,1.):0.,14.,dt);
    const double bodySide=mix(in.side,1.03*s.weave,weave);
    // At a standstill the outside foot is loaded while the rider selects a side.
    const double balanceSide=in.stance==Stance::Outrigger?bodySide*mix(.18,1.,std::max(smooth(s.speed/2.5),smooth(std::abs(in.steer)*4.))):bodySide;

    Vec lastCG=s.cg;
    const double dive=smooth((in.front-.42)/.55)*sat(-s.accel/10);
    const double burnLean=(s.speed<2. && in.throttle>.05)?smooth(in.front)*smooth(in.forward):0.;
    Vec rider=b.seatedMass+s.posture.massShift+Vec{in.forward*(in.forward<0?b.pullTravel:tune::bodyTravel)-(b.cvt?0.:.115)*std::abs(s.circle)*sat(-in.forward)+(b.cvt?.32:.19)*burnLean-clamp(s.accel*.003,-.04,.04)+tune::brakeShift*dive,balanceSide*(.185-.13*std::abs(s.circle)),-.045*std::abs(in.forward)+.015*dive};
    rider+=Vec{b.cvt?-.104:-.246,.062*palm.side,b.cvt?-.035:.135}*stretch;
    if(!s.detached()){
        s.rider=lerp(s.rider,rider,1-std::exp(-(12.-7.*std::abs(s.circle))*dt));
        s.cg=center(b,s.rider);
    }
    Vec localRate=(s.cg-lastCG)/dt;
    Basis f=s.frame();
    const bool rearTip=(((s.bar.touches||!rail) && f.x.z>.55) || (s.noseTime && f.x.z<-.55)) && std::abs(f.y.z)<.65;
    // Pair steering with weight on the same side. Retain the turn through
    // short pitch corrections, release by centring either lateral input.
    const double paired=(u.steer*u.side>0 && in.steer*in.side>0 && palm.reach==0)?std::copysign(std::min(std::abs(in.steer),std::abs(in.side)),in.side):0.;
    const bool entry=in.forward<-.18 || s.airborneFront;
    const double intent=entry && !s.crashed && !s.burnout && in.front<.2?paired:0.;
    s.circle=chase(s.circle,intent,6.,dt);
    const double circle=smooth(std::abs(s.circle))*smooth((s.pitch-.22)/.38);
    Vec flat=rearTip?cross(f.y,Z).unit():Vec{f.x.x,f.x.y,0}.unit();
    const double recovery=assist==Assist::Simulation?0.:smooth(palm.recovery*4.)*smooth(s.wheel[1].gap/.15);
    const double steeringPair=std::max({smooth(std::abs(s.circle)*1.5),weave,recovery});
    flat=lerp(flat,cross(f.y,Z).unit(),steeringPair).unit();
    double speed=dot(s.velocity,flat);
    s.speed=std::hypot(s.velocity.x,s.velocity.y);
    s.pitch=std::atan2(f.x.z/std::max(.6,1.-steeringPair*(1.-cross(f.y,Z).len())),dot(f.x,flat));
    s.lean=mix(std::atan2(-f.y.z,rearTip?std::abs(f.z.z):f.z.z),std::asin(clamp(-f.y.z,-1,1)),steeringPair);
    s.heading=std::atan2(flat.y,flat.x);
    if(!s.airborneFront)s.arc=0;
    else if(circle>.05)s.arc+=std::remainder(s.heading-s.previousYaw,2*pi);
    s.previousYaw=s.heading;
    s.balance=std::atan2(s.cg.x-.075*s.wheel[0].compression,s.cg.z-b.rearR-s.wheel[0].compression);
    double steerMax=.53/(1+.049*speed*speed);
    if(assist!=Assist::Simulation)
        steerMax*=1.-.45*smooth(in.front+in.rear)*smooth(speed/5.);
    const double roadSteer=in.steer*steerMax*(1.-.98*smooth(std::abs(s.circle)*2.)*(1.-circle));
    const double freeSteer=clamp(.54*in.steer+.48*in.side,-.56,.56);
    const double handSteer=-palm.side*b.handSteer;
    const double unload=s.airborneFront?smooth((s.wheel[1].gap-.23)/.33)*stretch:0.;
    s.steer=chase(s.steer,mix(mix(roadSteer,freeSteer,weave),handSteer,unload),17+unload*16,dt);
    // Require a loaded front brake and a forward rider at walking speed.
    // The throttle and clutch still have to overcome the rear tyre's traction.
    s.burnout=!s.crashed && s.gear==1 && (b.cvt || !in.clutch) && in.rear<.1 &&
        in.front>.72 && in.forward>.48 && in.throttle>.42 && s.speed<(s.burnout?4.:1.65) &&
        s.wheel[0].contact() && s.wheel[1].contact();
    double motor=0;
    powertrain(motor);
    Vec force=-Z*(m*gravity)-s.velocity*(.612*b.area*s.velocity.len());
    Vec moment{};
    auto apply=[&](Vec p,Vec F) { force+=F; moment+=cross(p-s.pos,F); };
    auto velocity=[&](Vec p) { return s.velocity+cross(s.omega,p-s.pos)-f.dir(localRate); };
    const Vec J=s.principal=s.detached()?b.chassisInertia:
        inertia(b,s.rider)+spread(s.posture,b,anatomy(avatar))-spread(postureFor(b,{}),b,anatomy(avatar));
    Vec internalReaction{};
    // The upper hand is anchored to the rotating bar. The lower palm can
    // slide, but neither an input nor the pose itself guarantees a contact.
    palm.load=palm.slip=0;
    // Regrip from the last reachable body-space pose even if the fork drops quickly.
    if(reach && palm.reach>0&&!s.detached()){
        const double sign=palm.side;
        const Contacts contacts(*this);
        const auto& body=contacts.body;
        const double half=body.extendedShoulder();
        const double reachLimit=span(body.upper,body.fore+body.palm,8*deg);
        const Vec gripLocal=contacts.grip(-sign);
        const Vec up=s.rotation.inverse()*Z;
        const Vec across=s.rotation.inverse()*cross(Z,cross(f.y,Z).unit());
        const Vec ahead=s.rotation.inverse()*cross(f.y,Z).unit();
        // Recline along the road, not across the saddle. The lower
        // shoulder trails the grip, leaving room beside the rear tyre.
        const Vec low=(-up*.96+ahead*(b.cvt?-.16:.07)+across*((b.cvt?.46:.215)*sign)).unit();
        palm.across=low*sign;
        const Vec tilt=-ahead+across*(.225*sign);
        palm.spine=(tilt-low*dot(tilt,low)).unit();
        Vec pad=seatHip(s,b);
        pad.x=b.palmX;
        pad.y=sign*.085;
        pad.z-=b.palmDrop;
        const Vec desired=pad+palm.spine*body.back-low*half;
        Vec span=desired-gripLocal;
        const Vec upper=gripLocal+span.unit()*std::min({.669,reachLimit,span.len()});
        palm.chest=upper+low*half;
        const Vec shoulder=palm.chest+low*half;
        Vec glove=shoulder+(across*(.005*sign)-up*.99-ahead*(b.cvt?.115:.055)).unit()*std::min(reachLimit,b.cvt?.664:.673);
        Vec patch=f.at(glove)-Z*.079;
        const Surface handHit=surfaceAt(patch.x,patch.y,patch.z);
        const double depth=handHit.z-patch.z;
        if(depth>0){
            patch.z+=depth;
            glove+=up*depth;
            if(palm.reach>.956 && s.wheel[0].contact()){
                const Vec v=velocity(patch);
                const Vec tangent=v-handHit.normal*dot(v,handHit.normal);
                palm.slip=tangent.len();
                palm.load=smooth((palm.reach-.956)/.044)*clamp(620.*depth*handHit.normal.z-8.*dot(v,handHit.normal),0.,65.);
                if(palm.load>1.){
                    if(s.elapsed-palm.last>.18)palm.seconds=palm.distance=0.;
                    palm.seconds+=dt;palm.distance+=palm.slip*dt;palm.last=s.elapsed;
                    apply(patch,handHit.normal*palm.load-tangent*(.43*palm.load/std::max(.23,palm.slip)));
                }
            }
        }
        palm.patch=patch;
        palm.glove=glove;
    }
    // A sliding boot can support part of the load, never pin the chassis.
    const double extend=(s.airborneFront && !s.crashed && in.stance==Stance::Seat)?
        smooth((std::abs(s.circle)-.5)/.42)*smooth((9.-s.speed)/2.)*smooth((s.pitch-.22)/.26):0.;
    s.dab=chase(s.dab,std::copysign(extend,s.circle),10.,dt);
    s.footLoad=0;
    if(std::abs(s.dab)>.001 && !s.detached()){
        const double sign=std::copysign(1.,s.dab);
        const auto hip=f.at(seatHip(s,b)+Y*(.112*sign));
        auto targetBoot=hip+cross(Z,flat)*(.155*sign)-flat*.072;
        const Surface footHit=surfaceAt(targetBoot.x,targetBoot.y,targetBoot.z);
        targetBoot.z=footHit.z+.087;
        const double range=(targetBoot-hip).len();
        s.boot=hip+(targetBoot-hip).unit()*std::min(.814,range);
        if(range<.814 && extend>.88 && s.dab*s.circle>.9 && s.wheel[0].contact()){
            const Vec contact=s.boot-Z*.087;
            const Vec footV=velocity(contact);
            const Vec slide=footV-footHit.normal*dot(footV,footHit.normal);
            s.footLoad=std::min(145.,(.814-range)*1450.)*smooth((std::abs(s.dab)-.90)/.095);
            apply(contact,(footHit.normal-slide*(.29/std::max(.4,slide.len())))*s.footLoad);
        }
    }
    Vec frontPatch;
    int contacts=0;
    double bump=0;
    for(int i=0;i<2;++i){
        Wheel& w=s.wheel[i];
        double R=i?b.frontR:b.rearR;
        Vec axle=i ? f.dir(Rot::axis(Z,s.steer)*Y) : f.y;
        const Vec centerWorld=f.at(hub(b,i,0));
        // Query at the original footprint, then project onto the local tangent plane.
        const Vec sample=centerWorld+((axle*axle.z-Z).unit()*(R-.05)-Z*.05);
        const Surface hit=surfaceAt(sample.x,sample.y,sample.z);
        const Vec normal=hit.normal;
        const double camber=dot(axle,normal);
        Vec forward=cross(axle,normal).unit(), lateral=cross(normal,forward);
        Vec down=(axle*camber-normal).unit()*(R-.05)-normal*.05;
        Vec top=centerWorld+down;
        Vec travel=f.dir(hub(b,i,1)-hub(b,i,0));
        const double travelNormal=dot(travel,normal);
        double depth=dot(Vec{sample.x,sample.y,hit.z}-top,normal);
        // A radial tyre spring in series with the suspension. Solve the
        // massless hub's spring/damper equilibrium implicitly, including droop.
        double kt=178000, c=b.damping[i]/dt;
        double freeC=c*w.compression/(c+b.spring[i]);
        double newC=(kt*depth*travelNormal+c*w.compression)/(kt*travelNormal*travelNormal+c+b.spring[i]);
        if(depth<=freeC*travelNormal) newC=freeC;
        newC=clamp(newC,0,b.travel[i]);
        double rate=(newC-w.compression)/dt;
        bump+=std::abs(rate);
        w.compression=newC;
        Vec p=top+travel*newC;
        if(i)frontPatch=p;
        w.gap=newC*travelNormal-depth;
        const bool wasLoaded=w.contact();
        w.load=std::max(0.,-w.gap*kt);
        w.strikeSpeed=!wasLoaded&&w.contact()?std::max(0.,-dot(velocity(p),normal)):0.;
        w.bottomed=w.contact()&&newC>=b.travel[i];
        Vec v=velocity(p)+travel*rate;
        double vx=dot(v,forward), vy=dot(v,lateral);
        double brake=i?in.front:in.rear;
        if(i && assist!=Assist::Simulation && in.front>0){
            const double forecast=-s.pitch+dot(s.omega,f.y)*tune::endoLookahead;
            const double correction=smooth(-u.forward)*smooth((forecast-.025)/.16);
            const double feather=smooth(in.forward)*smooth((forecast-tune::endoAngle+.12)/.24);
            brake*=1.-std::max(.93*correction,.83*feather);
            // Reserve front grip for steering when braking into a bend.
            brake*=1.-.50*smooth(std::max(std::abs(in.steer),std::abs(s.steer)/steerMax)*5)*smooth(vx/2.);
        }
        if(!i && assist==Assist::Training){
            // Anticipate a fast lift with rear-brake torque. No pitch constraint.
            const double forecast=s.pitch-dot(s.omega,f.y)*(b.cvt?.21:.17);
            if(b.cvt) brake=std::max(brake,.78*smooth((forecast-.757)/.183));
            else if(s.pitch>.65) brake=std::max(brake,.72*smooth((forecast-.84)/.24));
        }
        double oldSpin=w.spin;
        if(!i && assist!=Assist::Simulation && vx>1.){
            const double reserve=mix(.92,tune::rearBrakeShare,smooth(std::abs(in.steer)*3));
            brake=std::min(brake,reserve*b.mu*w.load*R/b.brake[i]);
        }
        double drive=i?0:motor;
        double I=b.inertia[i];
        double drag=(.014*w.load*R+.18)*std::tanh(w.spin*1.8);
        double freeSpin=w.spin+(drive-drag)*dt/I;
        double braking=brake*b.brake[i]*dt/I;
        freeSpin=approach(freeSpin,0,braking);
        w.slip=freeSpin*R-vx;
        if(w.contact()){
            ++contacts;
            double grip=b.mu*w.load;
            if(!i && s.burnout)grip*=1.-.26*smooth(w.slip/5.);
            double normSpeed=std::sqrt(1.7+vx*vx);
            double Kx=grip*13/normSpeed, Ky=grip*tune::cornering/normSpeed;
            double fx=Kx*w.slip/(1+Kx*dt*(R*R/I+1/m));
            // Static brake reaction while the rotor is held, limited by brake torque and tyre grip.
            const bool held=i && (!b.cvt || s.burnout) && brake>.65 && std::abs(vx)<1.5 && freeSpin==0;
            if(held)fx=clamp(-vx*m/(dt*2.8),-brake*b.brake[i]/R,brake*b.brake[i]/R);
            // On a single contact the COM swings across the tyre while banking.
            // Assist resists tail slip without turning that swing into a skid.
            const double gripAssist=!i&&assist!=Assist::Simulation?std::max(weave,recovery):0.;
            const double sideSpeed=mix(vy,dot(s.velocity,lateral),gripAssist*.65);
            const double lateralK=Ky*(1.+gripAssist);
            double fy=-lateralK*(sideSpeed-.043*vx*camber)/(1+lateralK*dt*(1/m+.014));
            // Friction ellipse in the wheel plane. Round the knee, then
            // progressively lose grip at large combined slip.
            const double demand=std::hypot(fx,fy/tune::lateralGrip)/grip;
            const double sliding=smooth((demand-1.)/2.);
            double scale=(1.+.5*((demand-1.)+std::hypot(demand-1.,.08)))/(1.-tune::slideLoss*sliding);
            fx/=scale;
            fy/=scale;
            // A locked tyre slides opposite patch velocity, independent of steer.
            const double patchSpeed=std::hypot(vx,vy);
            const double locked=smooth(brake*5)*smooth((std::abs(vx)-std::abs(freeSpin*R))/std::max(.4,std::abs(vx)))*smooth(patchSpeed/2.);
            const double dragForce=grip*(1.-tune::slideLoss)/std::max(.1,patchSpeed);
            fx=mix(fx,-vx*dragForce,locked);
            fy=mix(fy,-vy*dragForce,locked);
            apply(p,forward*fx+lateral*fy+normal*w.load);
            if(!held)freeSpin-=dt*fx*R/I;
        }
        w.spin=freeSpin;
        w.angle=std::remainder(w.angle+w.spin*dt,2*pi);
        // Subtract the wheel's changing angular momentum from the chassis.
        internalReaction-=axle*(I*(w.spin-oldSpin)/dt)+cross(s.omega,axle)*(I*w.spin);
    }
    const auto& tyre=s.wheel[0];
    moment+=internalReaction;
    const double heat=s.burnout?smooth((tyre.spin*b.rearR-speed-2.)/13.)*sat(tyre.load/(m*gravity*.31)):0.;
    s.smoke=chase(s.smoke,heat,heat>s.smoke?5.:9.,dt);
    s.bump=chase(s.bump,bump,20,dt);
    // Rear contact steers by camber and rider torque when the fork is unloaded.
    // No position, yaw or pitch is assigned. Lateral force still comes from the tyre ellipse.
    if(weave>.001 && tyre.contact() && s.airborneFront)
        moment+=Z*(weave*s.weave*std::min(.056*tyre.load,J.z*3.6)*smooth(speed/3.));
    if(circle>.001 && s.airborneFront && tyre.contact() && !s.crashed){
        const double bank=std::asin(clamp(-f.y.z,-1,1));
        const double v=std::max(0.,speed);
        const double turnRate=gravity*std::tan(clamp(bank,-.8,.8))*v/(v*v+3.);
        const double sideSlip=std::atan2(dot(s.velocity,cross(Z,flat)),std::max(v,1.));
        const double torque=J.z*(15.*(turnRate-s.omega.z)+5.*sideSlip);
        moment+=Z*(circle*clamp(torque,-.18*tyre.load,.18*tyre.load));
    }
    if(contacts && !s.crashed && assist!=Assist::Simulation) {
        // A raised wheel has no ground steering authority.
        const double contactSteer=s.airborneFront && (weave>.001||unload>.001||recovery>.001)?roadSteer:s.steer;
        double turn=std::atan(speed*speed*std::tan(contactSteer)/(gravity*b.base));
        double targetRoll=mix((turn*.77+balanceSide*.19)*(1.-std::abs(s.circle)),.51*s.circle*smooth(speed/3.),circle);
        double error=targetRoll-mix(s.lean,std::asin(clamp(-f.y.z,-1,1)),circle);
        double support=(assist==Assist::Training?1.35:1.);
        const double vertical=smooth((std::abs(s.pitch)-.5)/.5);
        const Vec rollAxis=lerp(f.x,flat,std::max(vertical,circle)).unit();
        moment-=rollAxis*(support*(error*(4100+2600*circle)+dot(s.omega,rollAxis)*(480+430*circle))+m*gravity*s.cg.z*std::sin(std::atan2(-f.y.z,rearTip?std::abs(f.z.z):f.z.z)));
        const double braking=smooth((in.rear+in.front)*3);
        const double sideSpeed=dot(s.velocity,cross(Z,flat));
        const double desiredYaw=speed*std::tan(contactSteer)/b.base;
        const double slipAngle=std::atan2(sideSpeed,std::max(1.,speed));
        const double yawAccel=tune::yawDamping*(desiredYaw-s.omega.z)+tune::slipCorrection*slipAngle;
        moment+=Z*(J.z*clamp(yawAccel,-34.,34.)*std::max(vertical,braking)*(1.-circle));
    }
    // Both ends of the stunt bar support the chassis. They can drag independently.
    auto& bar=s.bar;
    bar.load=bar.slip=0;
    Vec weighted{};
    for(double side:{-1.,1.}){
        if(!rail && !b.wearsFender)continue;
        Vec p=rail?f.at(barEnd(b,side))-Z*barRadius:f.at({-.253+.054*wear+.018*s.flex,.044*side,1.068+.042*s.flex});
        const Surface groundHit=surfaceAt(p.x,p.y,p.z);
        const Vec up=groundHit.normal;
        double depth=(groundHit.z-p.z)*up.z;
        if(depth<=0)continue;
        Vec v=velocity(p);
        const double vn=dot(v,up);
        const double load=std::max(0.,rail?depth*193000.-vn*2200.:depth*54000.-vn*1040.);
        if(load<=0)continue;
        const Vec tang=v-up*dot(v,up);
        const double slip=tang.len();
        apply(p,up*load-tang*(.32*load/std::max(.23,slip)));
        weighted+=p*load;
        bar.load+=load;
        bar.slip+=slip*load;
        bar.impact=std::max(bar.impact,-vn);
    }
    bar.touching=bar.load>1;
    s.flex=chase(s.flex,rail?0.:sat(bar.load/1350.),bar.touching?46.:13.,dt);
    // Rider bracing against the rear support. Only resist further rotation
    // while grounded, never set the chassis orientation or wheel positions.
    if(!s.crashed && s.pitch>.45 && (bar.touching || s.wheel[0].contact())){
        const double rise=-dot(s.omega,f.y);
        const double past=smooth((s.pitch-s.balance+.04)/.28);
        const double brace=smooth(-in.forward);
        moment+=f.y*(past*((b.cvt?175.:125.)*std::max(0.,rise)*brace+
            m*gravity*tune::pushLever*sat(in.forward)));
    }
    if(bar.touching){
        bar.slip/=bar.load;
        bar.point=weighted/bar.load;
        bar.point.z=surfaceAt(bar.point.x,bar.point.y,bar.point.z).z;
        if(!s.crashed){
            if(s.elapsed-bar.last>.085)++bar.touches;
            bar.last=s.elapsed;
            bar.seconds+=dt;
            bar.distance+=dt*bar.slip;
            // Friction work controls emission, including very short sub-frame hits.
            if(!rail && b.wearsFender)wear=sat(wear+bar.load*bar.slip*dt/48000.);
            if(rail && bar.slip>1.){
                bar.heat+=.32*bar.load*bar.slip*dt;
                for(int burst=0;burst<6 && bar.heat>=4;burst++){
                    bar.heat-=4;
                    const unsigned seq=bar.emitted++;
                    auto& spark=bar.sparks[seq%bar.sparks.size()];
                    spark.start=bar.point;
                    spark.born=s.elapsed;
                    spark.velocity=s.velocity*.22-flat*(.9+1.6*std::sin(seq*4.18))
                        +f.y*(1.55*std::cos(seq*2.35));
                    spark.velocity.z=.93+.68*std::sin(1.33*seq);
                }
            }
        }
    }
    // Collision probes form the frame, tail, pegs, bar ends and rider.
    // Crash detection depends on physical contact, never on a pitch limit.
    auto probe=[&](Vec local,double radius) {
        Vec p=f.at(local)-Z*radius;
        const Surface hit=surfaceAt(p.x,p.y,p.z);
        const Vec up=hit.normal;
        double d=(hit.z-p.z)*up.z;
        if(d<=0) return;
        s.crashed=true;
        Vec v=velocity(p);
        double n=std::max(0.,d*88000-dot(v,up)*1900);
        Vec tang=v-up*dot(v,up);
        apply(p,up*n-tang*(.58*n/std::max(.45,tang.len())));
    };
    if(!rail && b.wearsFender)probe({-.109,0,.968},.028);
    else probe({b.cvt?-.216:-.214,0,b.cvt?.687:.958},.028);
    probe({b.cgX,0,.26},.075);
    if(!s.detached())probe(s.rider+Z*.38,.148);
    for(double side:{-1.,1.}){
        probe({b.base-.22,side*.353,b.cvt?1.09:1.19},.045);
        probe({b.cgX,side*.195,.29},.05);
        if(!s.detached())probe(s.rider+Vec{.05,side*.185,.15},.105);
    }
    // Keep both wheel hubs clear of the service bay and its equipment.
    for(int axle=0;axle<2;++axle){
        const Vec p=f.at(hub(b,axle,s.wheel[axle].compression));
        Vec d=p-Vec{clamp(p.x,startX-13.,startX+5.),clamp(p.y,-7.2,-5.64),p.z};
        const double dist=d.len();
        if(dist>=.24 || dist<1e-8)continue;
        s.crashed=true;
        Vec n=d/dist;
        apply(p,n*std::max(0.,(.24-dist)*120000.-dot(velocity(p),n)*5500.));
    }
    if(s.pos.x>endX-1 || s.pos.x<-endX+1 || std::abs(s.pos.y)>halfWidth-1) {
        s.outside=true;
        s.crashed=true;
        double dx=clamp(s.pos.x,1-endX,endX-1)-s.pos.x;
        double dy=clamp(s.pos.y,1-halfWidth,halfWidth-1)-s.pos.y;
        if(dx) force.x+=dx*68000-s.velocity.x*4700;
        if(dy) force.y+=dy*68000-s.velocity.y*4700;
    }
    Vec acc=force/m;
    s.accel=chase(s.accel,dot(acc,flat),9,dt);
    s.velocity+=acc*dt;
    s.pos+=s.velocity*dt;
    Vec om=s.rotation.inverse()*s.omega;
    Vec L{J.x*om.x,J.y*om.y,J.z*om.z};
    Vec net=s.rotation.inverse()*moment-cross(om,L);
    Vec alpha=f.dir({net.x/J.x,net.y/J.y,net.z/J.z});
    if(assist!=Assist::Simulation && steeringPair>.001 && tyre.contact() && !s.crashed){
        const Vec ahead=cross(f.y,Z).unit(),side=cross(Z,ahead);
        // Sport and Training: resolve bank and yaw in the contact frame.
        // Leave pitch acceleration to the solver, including gravity and brake torque.
        const double bank=std::asin(clamp(-f.y.z,-1,1));
        const double v=std::max(0.,dot(s.velocity,ahead));
        const double weaveBank=b.weaveBank*1.11*s.weave*weave;
        // Preserve roll authority for corrections during fast reversals.
        const double reserve=1.-.10*smooth((v-12.)/12.);
        const double targetBank=(.58*s.circle*circle+weaveBank*reserve)*smooth(v/3.);
        const double turn=gravity*std::tan(clamp(bank,-.8,.8))*v/(v*v+3.);
        const double bankRate=-dot(s.omega,ahead);
        const double rise=-dot(s.omega,side)/std::max(.5,std::cos(bank));
        const double yawRate=s.omega.z-rise*std::sin(bank);
        const double slip=std::atan2(dot(s.velocity,side),std::max(3.,v));
        const double yawAcc=clamp(10.*(turn-yawRate)+std::max(weave,recovery)*clamp(9.*slip,-1.2,1.2),-5.,5.);
        const double rollAcc=clamp((65.+42.*weave)*(targetBank-bank)-(14.+5.*weave)*bankRate-s.dab*s.footLoad*.012,-14.-6.*weave,14.+6.*weave);
        const double liftAcc=-dot(alpha,f.y)-yawAcc*std::sin(bank)-bankRate*yawRate*std::cos(bank);
        Vec command=Z*yawAcc-ahead*rollAcc-f.y*liftAcc-side*(bankRate*yawRate)
             +(ahead*(yawRate*std::cos(bank))+side*(bankRate*std::sin(bank))+Z*(bankRate*std::cos(bank)))*rise;
        alpha=lerp(alpha,command,steeringPair);
    }
    s.omega+=alpha*dt;
    double omega=s.omega.len();
    s.rotation=(Rot::axis(s.omega.unit(),omega*dt)*s.rotation).unit();
    if(!s.detached() && !s.crashed && !s.wheel[0].load && !s.wheel[1].load){
        // Only external angular impulse changes total momentum in free flight.
        const Vec total=initialMomentum+(moment-internalReaction)*dt;
        const Vec chassis=s.rotation.inverse()*total-wheelMomentum(s,b);
        s.omega=s.rotation*Vec{chassis.x/J.x,chassis.y/J.y,chassis.z/J.z};
    }
    auto& a=s.fall;
    s.stoppie=!s.crashed && s.wheel[1].contact() && s.wheel[0].gap>(s.stoppie?.012:.045) && f.x.z<-.055;
    if(s.stoppie){
        if(s.elapsed-s.noseLast>.18)s.noseTime=s.nosePeak=0;
        s.noseLast=s.elapsed;
        s.noseTime+=dt;
        s.nosePeak=std::max(s.nosePeak,s.wheel[0].gap);
    }
    const bool tipping=s.noseTime>0 && s.wheel[0].gap>.15 && f.x.z<0 &&
        dot(s.pos-frontPatch,flat)>0 && dot(s.omega,f.y)>0;
    const bool sideways=s.crashed && !s.outside && std::abs(f.y.z)>.65;
    if(s.detached())integrateFall(*this,a,dt);
    else if(sideways || (!s.crashed && (tipping || (s.elapsed-bar.last<.65 && (assist!=Assist::Training || in.forward>-.55) && in.forward<.35)))){
        // Estimate rearward sliding under the load along the saddle. The
        // contact force and available grip matter, not a prescribed angle.
        const Vec specific=acc+Z*gravity;
        const double hands=2-s.posture.released[0]-s.posture.released[1];
        const double grip=(3.6+1.55*in.forward)*hands+.54*std::max(0.,dot(specific,f.z))
            -2.2*smooth((s.pitch-s.balance)/.4)*smooth(bar.load/250.);
        a.rate=std::max(-.65,a.rate+(dot(specific,f.x)-grip-4*a.rate)*dt);
        a.slip=std::max(0.,a.slip+a.rate*dt);
        if(a.slip==0)a.rate=0;
        if(sideways || tipping || a.slip>.29){
            Basis frame=s.frame();
            a.pos=frame.at(s.rider);
            a.rotation=s.rotation;
            a.heading=s.heading;
            a.omega=s.omega;
            Vec separation=tipping?frame.z*std::max(0.,dot(s.omega,f.y)*.24):-frame.x*a.rate+frame.z*(a.rate*.65);
            if(sideways)separation=frame.z*std::max(0.,-dot(s.velocity,frame.z));
            a.velocity=s.velocity+cross(s.omega,a.pos-s.pos)+separation;
            for(int j:{0,1}){
                const double dir=j?1.:-1.;
                auto start=[&](RiderFall::Limb& limb,Vec point){
                    limb.end=frame.at(point);
                    limb.velocity=a.velocity+cross(a.omega,limb.end-a.pos);
                };
                start(a.arms[j],palm.side==dir&&palm.reach>.9?palm.glove:Contacts(*this).grip(dir));
                start(a.legs[j],s.posture.foot[j]);
            }
            s.cg={b.cgX,0,b.cgZ};
            Vec bikePos=frame.at(s.cg);
            s.velocity+=cross(s.omega,bikePos-s.pos)-separation*(riderMass/b.mass);
            s.pos=bikePos;
            s.overBars=tipping;
            s.sideways=sideways;
            s.backwards=!tipping&&!sideways;
            s.stoppie=false;
            s.crashed=true;
        }
    }else if(!s.crashed) a.rate=a.slip=0;
    updateStats();
}
void Ride::updateStats() {
    bool active=!s.crashed && s.wheel[0].contact() && s.wheel[1].gap>(s.airborneFront?.007:.035) && s.pitch>.02;
    if(active) {
        s.run.time+=dt;
        s.run.distance+=s.speed*dt;
        s.run.maxPitch=std::max(s.run.maxPitch,s.pitch);
        s.record.time=std::max(s.record.time,s.run.time);
        s.record.distance=std::max(s.record.distance,s.run.distance);
    } else if(s.airborneFront){
        s.previous=s.run;
        s.run={};
    }
    s.airborneFront=active;
}
}
