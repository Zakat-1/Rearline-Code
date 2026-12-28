#pragma once
#include "Scene.h"

namespace rl {
// Positions in metres, world axes. Only pose() converts to the parked bike's frame.
struct Walk {
    enum class State { Dismount,Idle,Start,Walk,Run,Sprint,Brake,Turn,Rise,Fall,Reach,Land,Approach,Mount };
    State state=State::Idle;
    struct Foot {
        Vec point,origin;
        double heading=0,fromHeading=0,tilt=0,roll=0,progress=0;
        bool planted=true;
        double contactTime=-1,swingHeight=0;
    } foot[2];
    Vec pos,vel,accel,smoothed;
    double yaw=0,facingYaw=0,pitch=.18,blend=0,side=-1;
    double vertical=0,height=0,camHeight=0,clock=0,phase=0,move=0,running=0;
    double timer=0,jumpBuffer=0,coyoteTime=0,crouchBlend=0,landingDip=0,tuck=0,impact=0,flightRun=0;
    double pivot=0,groundZ=0,camYaw=0,camPitch=.18,carry=0;
    int events=0,lead=0;
    bool out=false,isCrouched=false;
    // World metres at the feet. A hit returns the corrected horizontal position.
    bool (*sweep)(void*,Vec from,Vec to,Vec& outPos)=nullptr;
    double (*ground)(void*,double,double,double)=nullptr;
    void* context=nullptr;
    static constexpr double sole=.091;
    static double angle(double a){return std::remainder(a,2*pi);}
    static Vec flat(Vec v){v.z=0;return v;}
    double floorAt(Vec v)const{return ground?ground(context,v.x,v.y,v.z):road(v.x,v.y);}
    Vec rightAxis(const Ride& r)const{
        return Rot::axis(Z,angle(facingYaw-r.s.heading)*smooth(blend))*Y;
    }
    bool active()const{return out||blend>0;}
    bool airborne()const{return state==State::Rise||state==State::Fall||state==State::Reach;}
    Vec anchor(const Ride& r)const{
        const double seats[]={.34,.57,.51};
        return r.s.frame().at({seats[r.vehicle],0,0});
    }
    Vec stand(const Ride& r)const{
        const double offsets[]={.66,.72,.75};
        Vec p=anchor(r)+Rot::axis(Z,r.s.heading)*Y*(side*offsets[r.vehicle]);
        p.z=floorAt(p);
        return p;
    }
    bool near(const Ride& r)const{
        return out&&blend==1&&flat(pos-anchor(r)).len()<1.45&&!airborne();
    }
    static bool garage(Vec p){return p.x>startX-13.4 && p.x<startX+5.4 && p.y> -7.55 && p.y< -5.3;}
    void enter(State next){if(state!=next){timer=0;state=next;}}
    bool canDismount(const Ride& r)const{return !active()&&!r.s.crashed&&std::abs(r.s.speed)<.35&&r.s.input.stance==Stance::Seat;}
    void toggle(const Ride& r){
        if(canDismount(r)){
            auto walls=sweep;auto probe=ground;auto world=context;
            *this=Walk{};sweep=walls;ground=probe;context=world;
            yaw=facingYaw=camYaw=r.s.heading;
            Vec p=stand(r);
            if(garage(p)||std::abs(p.y)>halfWidth-1||std::abs(p.x)>endX-1)side=1;
            pos=smoothed=stand(r);groundZ=pos.z;out=true;
            enter(State::Dismount);
            for(int j:{0,1})plant(j,pos+Rot::axis(Z,yaw)*Y*(j?.111:-.111),false);
        }else if(near(r)){
            side=dot(pos-anchor(r),r.s.frame().y)>0?1:-1;
            if(garage(stand(r)))return;
            out=false;isCrouched=false;jumpBuffer=coyoteTime=0;enter(State::Approach);
        }
    }
    // Sample the length and width of the sole, then keep the entire support
    // transform fixed, even if the pelvis turns while the foot is loaded.
    void plant(int j,Vec p,bool sound){
        auto& f=foot[j];f.heading=facingYaw+(j?.055:-.055);
        const auto rot=Rot::axis(Z,f.heading);
        const Vec front=rot*X,right=rot*Y;
        double heel=floorAt(p-front*.076),toe=floorAt(p+front*.177);
        double inner=floorAt(p-right*.051),outer=floorAt(p+right*.051);
        f.tilt=clamp(std::atan2(heel-toe,.253),-.51,.51);
        f.roll=clamp(std::atan2(outer-inner,.102),-.39,.39);
        p.z=std::max({floorAt(p),heel-.076*std::tan(f.tilt),toe+.177*std::tan(f.tilt),
                       inner+.051*std::tan(f.roll),outer-.051*std::tan(f.roll)})+sole;
        f.point=p;f.planted=true;f.contactTime=clock;f.progress=0;
        if(sound)events|=1<<j;
    }
    void stride(double h,double speed){
        const Rot rot=Rot::axis(Z,facingYaw);
        const double cycle=mix(1.40,2.38,running)+.55*sat((speed-3.65)/2.2);
        const double duty=mix(.56,.29,running)-.076*sat((speed-3.65)/2.2);
        const double rate=std::max(speed/cycle,.96);
        bool travel=speed>.12;
        if(travel)phase=std::fmod(phase+h*rate,1.);
        for(int j:{0,1}){
            Foot& f=foot[j];
            const Vec home=pos+rot*Y*((j?1.:-1.)*(.111-.039*running));
            double t=std::fmod(phase+.5*j,1.);
            double error=flat(home-f.point).len();
            if(f.planted){
                if(clock-f.contactTime<.068 && error<.40)continue;
                bool adjust=error>.038||std::abs(angle(facingYaw-f.heading))>.25;
                if(travel ? (t<duty && error<.435) : (!adjust||!foot[1-j].planted))continue;
                f.origin=f.point;f.fromHeading=f.heading;f.planted=false;
                f.progress=0;
                f.swingHeight=travel?.078+.195*running:.04;
            }
            // Finish a swing monotonically even when the gait changes or stops.
            double duration=travel?(1.-duty)/rate:.16;
            if(travel&&t>=duty){
                const double remaining=std::max(h,(1.-t)/rate);
                f.progress=sat(f.progress+h*std::min((1.-f.progress)/remaining,1.15/duration));
            }else f.progress=sat(f.progress+h/duration);
            double u=f.progress;
            Vec prediction=vel*((1-u)*duration+.5*duty/rate);
            Vec target=home+prediction.unit()*std::min(prediction.len(),.34+.48*(1-u));
            target.z=floorAt(target)+sole;
            if(target.z>pos.z+sole+.245||floorAt(target+rot*X*.18)>pos.z+.245)target=home+Z*sole;
            Vec path=lerp(f.origin,target,smooth(u));
            const Vec travelDelta=flat(path-f.point);
            const double maxTravel=h*(3.6+1.9*speed);
            if(travelDelta.len()>maxTravel)path+=travelDelta.unit()*(maxTravel-travelDelta.len());
            if(u>=1 && travelDelta.len()<=maxTravel){
                plant(j,path,flat(path-f.origin).len()>.067);
                continue;
            }
            double arc=std::sin(pi*u);
            f.point=path;
            f.heading=f.fromHeading+angle(facingYaw-f.fromHeading)*smooth(u);
            f.tilt=arc*((.54+.81*running)*(1.-u)-.31*u);
            f.roll=chase(f.roll,0,22,h);
            // Ease down an unfinished running step instead of snapping it to idle.
            f.swingHeight=chase(f.swingHeight,travel?.078+.195*running:.04,10,h);
            double raise=arc*(f.swingHeight+.52*std::abs(target.z-f.origin.z));
            f.point.z=std::max(f.point.z+raise,floorAt(f.point)+sole+std::max(0.,.177*std::sin(f.tilt)));
        }
    }

    Vec collide(const Ride& r,Vec p)const{
        auto avoid=[&](Vec c,double radius){
            Vec offset=flat(p-c);
            if(offset.norm2()<radius*radius)p+=offset.unit()*(radius-offset.len());
        };
        Vec axis=Rot::axis(Z,r.s.heading)*X;
        Vec origin=r.s.frame().p;
        avoid(origin+axis*clamp(dot(p-origin,axis),-.19,r.bike().base+.09),.476);
        if(height<.39 && std::abs(std::abs(p.y)-4.86)<.55)
            avoid({std::round((p.x-1)/20.)*20.+1,std::copysign(4.86,p.y),0},.36);
        p.x=clamp(p.x,1.-endX,endX-1);p.y=clamp(p.y,1.-halfWidth,halfWidth-1);
        if(garage(p)){
            if(pos.x>=startX+5.4)p.x=startX+5.4;
            else if(pos.x<=startX-13.4)p.x=startX-13.4;
            else p.y=pos.y< -6.4?-7.55:-5.3;
        }
        // Resolve axes separately to allow sliding along the side of a tall step.
        double limit=pos.z+height+(airborne()?.045:.245);
        if(p.x!=pos.x && floorAt({p.x+std::copysign(.32,p.x-pos.x),pos.y,pos.z})>limit)p.x=pos.x;
        if(p.y!=pos.y && floorAt({p.x,p.y+std::copysign(.32,p.y-pos.y),pos.z})>limit)p.y=pos.y;
        if(sweep && flat(p-pos).norm2()>1e-14){
            Vec corrected;
            if(sweep(context,pos+Z*height,p+Z*height,corrected)){
                p.x=corrected.x;p.y=corrected.y;
            }
        }
        p.z=floorAt(p);
        return p;
    }

    static double transferTime(int id){return id==0?1.72:id==1?1.68:1.58;}

    void advance(const Ride& r,double h,Vec input,bool fast,bool sprint){
        clock+=h;timer+=h;
        crouchBlend=chase(crouchBlend,isCrouched?1.:0.,15,h);
        if(state==State::Dismount||state==State::Mount){
            const double before=blend;
            blend=approach(blend,out?1.:0.,h/transferTime(r.vehicle));
            const double plant=r.vehicle?.80:.38,land=r.vehicle?.94:.84;
            if((before<plant&&blend>=plant)||(!r.vehicle&&before<.99&&blend>=.99))events|=side<0?1:2;
            if(before<land&&blend>=land)events|=side<0?2:1;
            if(blend==1||blend==0)enter(State::Idle);
            return;
        }
        bool boarding=!out;
        Vec dock=stand(r);
        Vec intent=boarding?flat(dock-pos):Rot::axis(Z,yaw)*input;
        double strength=boarding?sat(intent.len()*6.):sat(intent.len());
        double speed=vel.len();
        // A wall between the rider and the saddle must not lock manual input.
        if(state==State::Approach && timer>2.5){
            out=true;enter(State::Idle);return;
        }
        if(state==State::Approach&&intent.len()<.03&&speed<.1&&foot[0].planted&&foot[1].planted&&
           std::abs(angle(facingYaw-r.s.heading))<.055){
            vel={};enter(State::Mount);return;
        }
        double desiredYaw=boarding&&intent.len()<.15?r.s.heading:
            strength>.03?std::atan2(intent.y,intent.x):facingYaw;
        double delta=angle(desiredYaw-facingYaw);
        bool turning=std::abs(delta)>1.12;
        double spin=airborne()?6.:13.;
        double rotation=clamp(delta*(1.-std::exp(-21*h)),-spin*h,spin*h);
        facingYaw+=rotation;
        pivot=chase(pivot,rotation/h,12,h);
        if(boarding)yaw+=angle(r.s.heading-yaw)*(1-std::exp(-5*h));
        if(out && jumpBuffer>0 && (!airborne() || coyoteTime>0)){
            jumpBuffer=coyoteTime=0;
            enter(State::Rise);
            flightRun=sat(speed/4.15);
            vertical=std::sqrt(19.62*(.40+.13*flightRun));
            events|=4;
            lead=dot(foot[1].point-foot[0].point,Rot::axis(Z,facingYaw)*X)>0?1:0;
            airStart=clock;
            for(auto& f:foot){f.planted=false;f.origin=f.point-pos-Z*height;}
        }
        jumpBuffer=std::max(0.,jumpBuffer-h);
        coyoteTime=std::max(0.,coyoteTime-h);
        landingDip=0;
        if(state==State::Land){
            double u=sat(timer/.16);
            landingDip=.088*impact*std::sin(pi*u);
            if(u>=1)enter(State::Idle);
        }else if(out&&!airborne()){
            if(turning)enter(State::Turn);
            else if(strength<.03)enter(speed>.04?State::Brake:State::Idle);
            else if(speed<.7)enter(State::Start);
            else enter(sprint?State::Sprint:fast&&!isCrouched?State::Run:State::Walk);
        }

        double pace=boarding?1.26:isCrouched?1.35:sprint?5.85:fast?3.65:1.65;
        Vec goal=intent.unit()*(pace*strength);
        Vec old=vel;
        Vec dv=goal-vel;
        double push=airborne()?(strength>.03?2.8:.12):boarding?9.:
            turning?31.:strength<.03?23.:sprint?19.:16.;
        if(!airborne())push=std::min(push,24.*dv.len());
        vel+=dv.unit()*std::min(dv.len(),h*push);
        Vec p=collide(r,pos+vel*h);
        vel=flat(p-pos)/h;
        Vec force=(vel-old)/h;
        accel=lerp(accel,force.unit()*std::min(13.,force.len()),1.-std::exp(-13*h));
        speed=vel.len();
        const double drop=pos.z-p.z;
        if(drop>.25&&!airborne()){
            enter(State::Fall);vertical=0;flightRun=0;
            coyoteTime=.10;
            for(auto& f:foot){f.planted=false;f.origin=f.point-pos;}
        }
        pos=p;
        if(airborne()){
            height+=drop+vertical*h-4.905*h*h;
            vertical-=9.81*h;
            if(vertical<0)enter(height<.235?State::Reach:State::Fall);
            if(height<=0){
                impact=sat(-vertical/3.2);
                height=vertical=coyoteTime=0;enter(boarding?State::Approach:State::Land);events|=8;
                phase=lead?.5:0.;
                for(int j:{0,1}){
                    Vec contact=pos+Rot::axis(Z,facingYaw)*Y*(j?.106:-.106)+vel*((j==lead?.19:-.13)/std::max(1.65,speed));
                    plant(j,contact,false);
                }
            }
        }
        groundZ=airborne()?pos.z:chase(groundZ,pos.z,23,h);
        running=chase(running,smooth((speed-1.6)/2.05),10,h);
        move=chase(move,smooth(speed/1.26),16,h);
        tuck=chase(tuck,airborne()?smooth(height/.28):0.,24,h);
        if(!airborne())stride(h,speed);
        else for(int j:{0,1}){
            auto& f=foot[j];bool front=j==lead;
            double split=front?1.:-1.;
            double stretch=.055+.13*flightRun;
            const double extend=vertical<0?smooth(1.-height/.32):0.;
            Vec v={split*(stretch+.086*tuck),j?.106:-.106,sole+tuck*(front?.17:.14+.1*flightRun)};
            Vec strike=Rot::axis(Z,facingYaw)*Y*(j?.106:-.106)+vel*((j==lead?.19:-.13)/std::max(1.65,speed))+Z*sole;
            f.point=pos+Z*height+lerp(f.origin,lerp(Rot::axis(Z,facingYaw)*v,strike,extend),smooth((clock-airStart)/.14));
            f.point.z=std::max(f.point.z,floorAt(f.point)+sole);
            f.heading=facingYaw;f.tilt=tuck*(front?.08:.72);f.roll=0;
        }
    }
    double airStart=0;
    void step(const Ride& r,double dt,double forward,double lateral,double turn,bool fast,bool jump,bool sprint=false,bool toggleCrouch=false){
        events=0;
        if(!active()||dt<=0)return;
        if(out&&blend==1){
            if(jump&&isCrouched){
                isCrouched=false;jumpBuffer=0;
            }else if(jump)jumpBuffer=.12;
            else if(toggleCrouch&&!airborne()){
                isCrouched=!isCrouched;jumpBuffer=0;
            }
            if(sprint)isCrouched=false;
        }
        carry+=dt;
        constexpr double h=1./240;
        const int steps=int((carry+1e-10)/h);
        carry-=steps*h;
        for(int i=0;i<steps&&active();i++){
            if(out&&blend==1)yaw+=turn/steps;
            if(!airborne())airStart=clock;
            advance(r,h,{forward,lateral,0},fast,sprint);
            camHeight=chase(camHeight,.51*height,9,h);
            camYaw+=angle(yaw-camYaw)*(1-std::exp(-21*h));
            camPitch=chase(camPitch,pitch,19,h);
            Vec follow=pos+vel*.084;
            follow.z=groundZ;
            smoothed=lerp(smoothed,follow,1.-std::exp(-12*h));
        }
    }

    static Vec joint(Vec a,Vec b,Vec pole,double len){
        Vec axis=(b-a).unit();
        return (a+b)*.5+(pole-axis*dot(axis,pole)).unit()*std::sqrt(std::max(.0,len*len-.25*(a-b).norm2()));
    }
    // Step through the S-01 footwell. Plant the outside foot, unload the seat,
    // pass the inside boot between the seat nose and shield, then take a short step.
    void stepThrough(const Scene::Skeleton& seat,Scene::Skeleton& b)const{
        auto phaseAt=[&](double start,double end){return smooth((blend-start)/(end-start));};
        const double standUp=phaseAt(.18,.48),finish=phaseAt(.53,.94);
        const double lean=phaseAt(.02,.31)*(1.-phaseAt(.51,.91));
        const double turn=phaseAt(.12,.49)*(1.-phaseAt(.58,.93));
        Vec pelvis=lerp(seat.hip,b.hip,finish);
        pelvis.x+=.105*lean;
        pelvis.y=side*(.342*phaseAt(.07,.43))*(1.-finish)+b.hip.y*finish;
        pelvis.z=mix(mix(seat.hip.z,.946,standUp),b.hip.z,finish)-.048*turn;
        const Vec shift=pelvis-b.hip,tilt={.09*lean,side*.038*turn,-.048*lean};
        b.hip=pelvis;b.chest+=shift+tilt;b.helmet+=shift+tilt*1.25;
        b.headRotation=Rot::axis(Z,side*.36*turn)*Rot::axis(Y,.16*lean)*b.headRotation;
        for(int j:{0,1}){
            const double sign=j?1.:-1.;
            const bool inside=sign!=side;
            b.thigh[j]+=shift+X*((inside?.043:-.043)*turn);
            b.shoulder[j]+=shift+tilt+X*((inside?.062:-.062)*turn);
            const Vec end=b.ankle[j],start=seat.ankle[j];
            Vec footPos=start;
            if(inside){
                const double lift=phaseAt(.34,.51),pass=phaseAt(.39,.73),land=phaseAt(.64,.84);
                footPos.x=mix(mix(start.x,.636,lift),end.x,land);
                footPos.y=mix(start.y,end.y,pass);
                footPos.z=mix(mix(start.z,.545,lift),end.z,land);
                b.shoe[j]=Rot::axis(Z,side*.33*lift*(1.-land))*b.shoe[j];
            }else{
                const double plant=phaseAt(.08,.38),step=phaseAt(.84,.99);
                const Vec support={.445,side*.68,end.z};
                footPos=lerp(lerp(start,support,plant),end,step);
                footPos.y=mix(mix(start.y,support.y,phaseAt(.02,.29)),end.y,step);
                footPos.z=mix(start.z,end.z,phaseAt(.14,.38))+.055*4*plant*(1-plant)+.073*4*step*(1-step);
            }
            b.ankle[j]=footPos;
            const Vec pole={1,sign*(inside?.38:.63),.03};
            const Vec knee=joint(b.thigh[j],footPos,pole,.410);
            b.knee[j]=lerp(lerp(seat.knee[j],knee,phaseAt(0,.15)),b.knee[j],phaseAt(.89,1.));
            const double release=inside?phaseAt(.14,.69):phaseAt(.49,.94);
            b.wrist[j]=lerp(seat.wrist[j],b.wrist[j],release)+Z*(.105*4*release*(1.-release));
            if(inside)b.wrist[j].z+=.185*phaseAt(.18,.47)*(1.-phaseAt(.50,.73));
            b.wrist[j].y+=sign*(inside?.158:.068)*phaseAt(inside?.52:.66,.80)*(1.-phaseAt(.86,1.));
            const Vec elbow=joint(b.shoulder[j],b.wrist[j],{-.32,sign*.67,-1},.33);
            b.elbow[j]=lerp(b.elbow[j],elbow,phaseAt(0,.15)*(1.-phaseAt(.81,1.)));
        }
    }

    // One reversible motion in chassis coordinates. The support leg stays on
    // the deck/peg until the other boot is safely above the rear bodywork.
    void transfer(int id,const Scene::Skeleton& seat,Scene::Skeleton& b)const{
        struct Clearance { double pelvis, outside, heel, behind; };
        // Metres, measured from the chassis origin (YZ450F, MT-09).
        static constexpr Clearance path[]={{1.215,.39,1.275,.70},{1.115,.435,1.192,.70}};
        const auto& c=path[id-1];
        auto phaseAt=[&](double start,double end){return smooth((blend-start)/(end-start));};
        const bool tall=id==1;
        const double rise=phaseAt(.03,tall?.34:.29), settle=phaseAt(tall?.54:.49,tall?.82:.77);
        const double balance=phaseAt(.03,.29)*(1.-phaseAt(.56,.94));
        const double travel=.32*phaseAt(.14,.55)+.68*phaseAt(.45,.94);
        Vec pelvis=lerp(seat.hip,b.hip,travel);
        pelvis.z=mix(mix(seat.hip.z,c.pelvis,rise),b.hip.z,settle)-.036*phaseAt(.72,.81)*(1.-phaseAt(.81,.98));
        const Vec shift=pelvis-b.hip;
        // Lean onto the bars before leaving the seat, then let go one hand at a time.
        const Vec lean=Vec{tall?.134:.106,-side*(tall?.046:.029),tall?-.074:-.054}*balance;
        b.hip=pelvis;
        b.chest+=shift+lean;
        b.helmet+=shift+lean*1.23;
        b.headRotation=Rot::axis(Z,side*(tall?.32:.24)*balance)*Rot::axis(Y,.12*balance)*b.headRotation;
        for(int j:{0,1}){
            const double sign=j?1.:-1.;
            const bool over=sign!=side;
            b.thigh[j]+=shift;
            b.shoulder[j]+=shift+lean;
            const Vec landing=b.ankle[j];
            Vec peg=seat.ankle[j];
            const double push=phaseAt(0,.15);
            peg.y=mix(peg.y,sign*(tall?.215:.274),push);
            peg.z+=push*(tall?.083:.064);
            Vec boot,pole;
            if(over){
                const double up=phaseAt(.15,.435),crossing=phaseAt(.31,.71),down=phaseAt(.585,.94);
                const double arc=phaseAt(.16,.49)*(1.-phaseAt(.62,.95));
                boot.x=mix(peg.x,seat.hip.x-c.behind,arc)+(landing.x-peg.x)*down;
                boot.y=sign*mix(std::abs(peg.y),c.outside,phaseAt(.055,.235));
                boot.y=mix(boot.y,landing.y,crossing);
                boot.z=mix(mix(peg.z,c.heel,up),landing.z,down);
                // Open the knee as the heel passes the tail. Limit reach before
                // solving the hinge so it can never flip through full extension.
                const Vec delta=boot-b.thigh[j];
                const double reach=phaseAt(.28,.48)*(1.-phaseAt(.60,.71));
                const double length=mix(delta.len(),.797,reach);
                boot=b.thigh[j]+delta.unit()*std::min(length,.811);
                const double bend=phaseAt(.13,.41);
                const double open=(.36+.84*phaseAt(.04,.25))*(1.-phaseAt(.36,.58));
                pole={1.-bend,sign*open,bend};
                // Rotate the bend plane around the trailing leg, never through its axis.
                pole=lerp(pole,Y*side,phaseAt(.44,.61));
                pole=lerp(pole,cross(delta,Y).unit(),phaseAt(.615,.795));
                pole=lerp(pole,X,phaseAt(.81,.955));
                b.shoe[j]=b.shoe[j]*Rot::axis(Y,.36*arc);
            }else{
                const double reach=phaseAt(tall?.435:.36,.80);
                boot=lerp(peg,landing,reach);
                boot.y=mix(peg.y,landing.y,phaseAt(.405,.765));
                boot.z=mix(peg.z,landing.z,phaseAt(tall?.55:.485,.80))+.07*4*reach*(1.-reach);
                pole={1,sign*(.36+.56*phaseAt(.54,.72)*(1.-phaseAt(.8,.96))),.02};
            }
            b.ankle[j]=boot;
            const auto knee=joint(b.thigh[j],boot,pole,.410);
            b.knee[j]=lerp(lerp(seat.knee[j],knee,phaseAt(0,.12)),b.knee[j],phaseAt(.94,1.));
            const double release=over?phaseAt(tall?.26:.21,.77):phaseAt(tall?.56:.49,.97);
            b.wrist[j]=lerp(seat.wrist[j],b.wrist[j],release);
            b.wrist[j].z=mix(seat.wrist[j].z,b.wrist[j].z,phaseAt(over?.51:.63,over?.77:.97))
                +.07*4*release*(1.-release);
            b.wrist[j].y+=sign*(over?.158:.068)*phaseAt(over?.55:.68,.80)*(1.-phaseAt(.86,1.));
            const Vec elbow=joint(b.shoulder[j],b.wrist[j],{-.32,sign*.65,-1},.33);
            b.elbow[j]=lerp(b.elbow[j],elbow,phaseAt(0,.15)*(1.-phaseAt(.80,1.)));
        }
    }

    void pose(const Ride& r,Scene& scene,Camera& cam)const{
        auto& b=scene.bones;
        const double a=smooth(blend);
        const auto seat=b;
        const Rot facing=Rot::axis(Z,facingYaw),inv=r.s.rotation.inverse();
        auto local=[&](Vec p){return inv*(p-r.s.frame().p);};
        auto blendRot=[&](Rot from,Rot to){
            Rot q=inv*to;
            if(dot(q.v,from.v)+q.w*from.w<0)q={-q.w,-q.v};
            return Rot{mix(from.w,q.w,a),lerp(from.v,q.v,a)}.unit();
        };
        Vec forward=facing*X,right=facing*Y;
        double run=running,weight=move*(1.-tuck);
        double wave=std::cos(2*pi*(phase-.11))*weight;
        double bob=-std::cos(4*pi*(phase-.09))*weight*(.018+.016*run);
        double shift=-.033*std::sin(2*pi*phase)*weight;
        double thrust=clamp(dot(accel,forward)*.009,-.092,.1);
        double lean=clamp(dot(accel,right)*.009+.009*pivot,-.12,.12);
        double drop=landingDip+.03*tuck;
        Vec hip=pos+right*shift;
        hip.z=groundZ+height+.876+bob-drop-.315*crouchBlend+.003*std::sin(clock*3);
        // Keep both leg lengths constant by lowering the pelvis before the IK solve.
        Vec offset[2],feet[2];
        for(int j:{0,1}){
            double sign=j?1.:-1.;
            offset[j]=(right*.105-forward*(.038*wave)+Z*(.18*shift))*sign;
            feet[j]=foot[j].point;
            double d2=flat(hip+offset[j]-feet[j]).norm2();
            hip.z=std::min(hip.z,feet[j].z-offset[j].z+std::sqrt(std::max(.27,.814*.814-d2)));
        }
        double chestYaw=clamp(.17*wave+pivot*.028,-.33,.33);
        Vec across=Rot::axis(Z,chestYaw)*right;
        Vec spine=(Z+forward*(.081+.22*run+2.7*thrust+1.6*drop+.32*crouchBlend)+right*(lean*2.)).unit();
        Vec chest=hip+spine*.415;
        b.hip=lerp(b.hip,local(hip),a);
        b.chest=lerp(b.chest,local(chest),a);
        b.helmet=lerp(b.helmet,local(chest+forward*.047+spine*.082+Z*.16),a);
        b.headRotation=blendRot(b.headRotation,Rot::axis(Z,facingYaw+.039*pivot)*Rot::axis(Y,.23*drop));
        b.wristRotation=blendRot(b.wristRotation,facing*Rot::axis(Y,1.14));
        for(int j:{0,1}){
            double sign=j?1.:-1.;
            double swing=-sign*wave;
            Vec thigh=hip+offset[j];
            Vec leg=feet[j]-thigh;
            if(!foot[j].planted&&leg.len()>.817)feet[j]=thigh+leg.unit()*.817;
            b.thigh[j]=lerp(b.thigh[j],local(thigh),a);
            b.ankle[j]=local(feet[j]);
            b.knee[j]=joint(local(thigh),b.ankle[j],inv*(forward+right*(sign*(.095+.15*crouchBlend))),.410);
            const auto& f=foot[j];
            b.shoe[j]=blendRot(b.shoe[j],Rot::axis(Z,f.heading)*Rot::axis(Y,f.tilt)*Rot::axis(X,f.roll));
            Vec shoulder=chest+across*(.187*sign)-Z*(.013*sign*wave);
            double pump=mix(swing,(j==lead?1.:-1.)*(.46+.47*flightRun),tuck);
            double arm=(.36+.44*run)*pump+.12+.11*run+1.8*landingDip+.18*crouchBlend-.47*tuck;
            double bend=.31+1.02*run+.58*tuck;
            Vec elbow=shoulder+facing*Vec{-.317*std::sin(arm),.049*sign,-.317*std::cos(arm)};
            Vec hand=elbow+facing*Vec{.351*std::sin(bend-arm),-.016*sign,-.351*std::cos(bend-arm)};
            b.shoulder[j]=lerp(b.shoulder[j],local(shoulder),a);
            b.wrist[j]=local(hand);
            b.elbow[j]=lerp(b.elbow[j],local(elbow),a);
        }
        if(blend<1.){
            if(r.vehicle==0)stepThrough(seat,b);
            else transfer(r.vehicle,seat,b);
        }
        Rot orbit=Rot::axis(Z,camYaw);
        Vec aim=smoothed+Z*(1.18+camHeight-.28*crouchBlend)+orbit*Y*.25;
        Vec eye=aim-orbit*X*(3.25*std::cos(camPitch))+Z*(3.25*std::sin(camPitch));
        eye.z=std::max(eye.z,floorAt(eye)+.24);
        cam.eye=lerp(cam.eye,eye,a);cam.fov=mix(cam.fov,65.+run*4.,a);
        cam.target=lerp(cam.target,aim,a);cam.up=lerp(cam.up,Z,a).unit();
    }
};
}
