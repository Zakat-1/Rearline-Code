#include "Scene.h"
#include "Shapes.h"

namespace rl {
using namespace geo;
#include "Scooter.inl"
#include "Lot.inl"

static void makeWheel(Draw& d,const Spec& b,int front) {
    double r=front?b.frontR:b.rearR;
    double rubber=b.cvt?.075:.088, rim=r-rubber;
    double width=front?.056:.064;
    Color paint=b.cvt?blue:ink;
    d.use(tire,Rubber).ring({},r-rubber*.57,rubber*.57,width,96,24);
    for(double side:{-1.,1.}){
        d.use(0x28292b,Rubber).ring(Y*(side*width*.983),rim+.026,.002,.0016,64,5);
        d.use(0x181818,Rubber).ring(Y*(side*width*.83),rim+.012,.004,.002,64,6);
        for(int i=0;i<36;++i){
            double a=2*pi*i/36;
            d.use(tread,Rubber).grid(8,1,[&](double u,double t){
                double k=(.06+u*1.16);
                return radial(a+.023*t+side*(.131*u-.028*u*u))*(r+.00073-rubber*.57*(1-std::cos(k)))+Y*(width*std::sin(k)*side);
            },side<0);
        }
        d.use(paint,Paint).ring(Y*(side*width*.762),rim,.008,.009,64,10);
    }
    d.use(paint,Paint).ring({},rim-.008,.01,width*.89,64,12);
    d.tube(-Y*.057,Y*.057,.036,.036,24);
    for(int j=0;j<(b.cvt?5:30);++j){
        double a=2*pi*j/(b.cvt?5:30);
        if(b.cvt){
            d.use(blue,Paint).grid(10,12,[&](double u,double t){
                double theta=a+.19*u;
                return radial(theta)*mix(.018,rim-.005,u)+radial(theta+pi/2)*(std::cos(t*2*pi)*(.014+.013*std::pow(2*u-1,2.0)))+Y*(.021*std::sin(t*2*pi));
            });
        }else d.use(steel,Steel).tube(radial(a-.24)*.039+Y*(j%2?.035:-.035),radial(a)*rim,.0025,-1,5);
    }
    double side=front?-1.:1.;
    Vec disk=Y*(side*.054);
    double outer=front?rim*.68:rim*.53;
    d.use(steel,Steel).ring(disk,outer-.011,.016,.0024,64,8);
    for(int i=0;i<8;++i){
        double a=pi*.25*i;
        d.use(steel,Steel).tube(disk+radial(a)*.026,disk+radial(a+.245)*(outer-.019),.007,.009,6);
        for(int j=0;j<4;++j){
            Vec p=disk+radial(a+j*.19)*(outer-.017+(j%2)*.012);
            d.use(black,Matte).tube(p-Y*.00255,p+Y*.00255,.003,-1,7);
        }
        d.screw(disk+radial(a)*.035,Y*side,.005);
    }
    d.use(steel,Mirror).tube(-Y*.091,Y*.091,.012);
}
static Vec grip(const Spec& b,double side) { return {b.base-.283,side*.302,b.cvt?1.141:1.215}; }
static void controls(Draw& d,Draw& fork,const Spec& b) {
    Vec base=pivot(b),bar=base+Vec{-.021,0,.108};
    Vec h=hub(b,1,0);
    Color color=b.cvt?blue:warm;
    d.use(black,Steel).tube(base-Z*.112,bar,.024);
    d.tube(bar-Y*.103,bar+Y*.103,.014);
    d.use(0x241d1c,Cloth).tube(bar-Y*.099+Z*.038,bar+Y*.099+Z*.038,.026,.026,24);
    const unsigned lettering[7][7]={{30,17,17,30,20,18,17},{31,16,16,30,16,16,31},
        {17,25,25,21,19,19,17},{31,4,4,4,4,4,4},{17,17,17,31,17,17,17},
        {14,17,17,31,17,17,17},{16,16,16,16,16,16,31}};
    for(double face:{-1.,1.})for(int g=0;g<7;++g)for(int row=0;row<7;++row)
        for(int col=0;col<5;col++)if(lettering[g][row]&(16>>col))
            d.use(0xf0c27b,Paint).box(bar+Vec{face*.026,face*((3-g)*.024+(2-col)*.0039+(row-3)*.00057),.038+(3-row)*.0036},
                {.002,.0042,.0038});
    for(double side:{-1.,1.}){
        Vec y=Y*side,hand=grip(b,side);
        d.use(black,Steel).path({bar+y*.088,bar+y*.165+Z*.054,hand},.014);
        d.tube(bar+y*.094,bar+y*.094+Z*.04,.008);
        d.use(color,Rubber).tube(hand-y*.063,hand+y*.065,.017,.018,20);
        for(int i=0;i<13;++i)d.use(shade(color,1.14),Rubber).tube(hand+y*(i*.01-.06),hand+y*(i*.01-.057),.0185);
        d.use(black,Steel).tube(hand-y*.069,hand-y*.106,.025);
        d.box(hand-y*.104+Z*.017,{.046,.044,.047});
        d.use(0x2496c8,Paint).path({hand-y*.093,hand-y*.075+X*.063,hand+y*.064+X*.052},.006);
        d.use(steel,Steel).ball(hand+y*.064+X*.052,{.009,.009,.009}, {},8);
        d.use(tire,Rubber).path({hand-y*.09,bar+y*.155+X*.059,base+y*.144+X*.015,base-Z*.063},.005);
        d.path({hand-y*.074,bar+y*.16-X*.02-Z*.026,base+y*.056,base-Z*.075},.003);
        Vec foot=h+y*.082;
        Vec dir=(base-h).unit();
        d.use(silver,Mirror).tube(foot+dir*.17,foot+dir*.515,.019,.019,20);
        d.use(black,Steel).tube(foot+dir*.378,foot+dir*.43,.028);
        d.tube(foot+dir*.398,foot+dir*.398-y*.083,.028);
        fork.use(silver,Steel).tube(foot-dir*.027,foot+dir*.224,.019,.026,20);
        fork.tube(foot+dir*.209,foot+dir*.236,.029);
        fork.use(black,Rubber).tube(foot+dir*.235,foot+dir*.246,.026);
        fork.screw(foot+y*.018,y,.012);
        fork.use(dull,Steel).tube(foot+dir*.103,foot+dir*.161-X*.048,.013);
        fork.screw(foot+dir*.161-X*.048+y*.013,y);
    }
    Vec middle=h+(base-h).unit()*.403;
    d.use(black,Steel).tube(middle,base,.035);
    fork.use(gold,Steel).ball(h+Vec{-.089,-.061,.042},{.024,.018,.048},Rot::axis(Y,.55));
    fork.use(b.cvt?0x3e4148:warm,Plastic).ring(h,b.frontR+.027,.012,.077,36,14,.62,2.96);
    fork.use(ink,Plastic).tube(h+Vec{-.107,-.048,.227},h+Vec{-.053,-.073,.121},.011);
}
static void motorcycle(Draw& d) {
    const auto& mx=spec(1);
    d.use(ink,Steel).tube(barEnd(mx,-1),barEnd(mx,1),barRadius);
    for(double side:{-1.,1.}){
        d.use(ink,Steel).path({{.06,side*.078,.85},{-.232,side*.103,.891},barEnd(mx,side)},barRadius);
        d.use(steel,Steel).tube({-.175,side*.098,.938},barEnd(mx,side),.0085);
        Vec y=Y*side;
        d.use(ink,Steel).path({{-.15,side*.077,.948},{.551,side*.113,.741},{.52,side*.122,.359},
             {.907,side*.106,.327},{1.17,side*.087,.86},{1.22,side*.071,1.041}},.023);
        d.use(warm,Paint).path({{1.201,side*.064,1.025},{.573,side*.119,.651},{.552,side*.129,.423}},.037);
        d.use(dull,Steel).tube({.631,0,.404},{.631,side*.224,.404},.022);
        d.use(tire,Rubber).tube({.631,side*.164,.404},{.631,side*.225,.404},.026);
        d.use(ink,Steel).tube({.751,0,.517},{.751,side*.161,.517},.122,.089,20);
        d.use(steel,Steel).tube({.751,side*.162,.517},{.751,side*.165,.517},.074,.074,24);
        for(int i=0;i<6;++i)d.screw(Vec{.751,side*.166,.517}+radial(i*pi/3)*.06,y);
        d.use(black,Plastic).box({1,side*.135,.716},{.142,.047,.236},Rot::axis(Y,.33));
        for(int i=0;i<8;++i)d.use(dull,Steel).box({.969+.009*i,side*.161,.642+i*.021},{.081,.002,.005});
    }
    d.use(steel,Steel).tube({.777,0,.49},{.88,0,.806},.104);
    for(int i=0;i<9;++i)d.use(dull,Steel).tube({.803+i*.007,0,.56+i*.022},{.806+i*.007,0,.568+i*.022},.124);
    d.use(warm,Paint).loft({{-.232,.986,.01,.002},{.03,.944,.119,.047},{.343,.856,.129,.072},
       {.591,.846,.097,.063},{.897,.899,.171,.112},{1.14,.91,.139,.108},{1.204,.961,.012,.02}},false,.55);
    d.use(black,Cloth).loft({{-.062,.986,.022,.004},{.21,.953,.118,.039},{.584,.907,.116,.043},
        {.783,.935,.105,.04},{.979,1.006,.095,.013},{1.03,1.011,.005,.006}},false,.62);
    d.use(white,Paint).loft({{.007,.892,.079,.011},{.279,.839,.147,.079},{.473,.827,.125,.032},{.643,.822,.055,.006}},false,.5);
    d.use(steel,Mirror).path({{.914,0,.719},{1.064,.127,.586},{.975,.132,.376},{.67,.152,.338},{.345,.145,.695},{.246,.155,.765}},.021);
    d.use(ink,Steel).tube({.318,.153,.727},{-.086,.155,.878},.047,.063,20);
    d.use(steel,Steel).tube({-.085,.155,.877},{-.108,.155,.886},.062,.044);
    d.use(black,Rubber).tube({-.108,.155,.886},{-.117,.155,.89},.032);
    d.use(0xe02913,Lamp).box({-.199,0,.97},{.024,.122,.021});
    d.use(black,Plastic).box({1.259,0,1.013},{.108,.228,.234},Rot::axis(Y,-.23));
    d.use(white,Lamp).box({1.312,0,1.056},{.035,.176,.052},Rot::axis(Y,-.23));
}
void Scene::detailScooter(){
    for(int id=Chassis;id<=Moving;++id)parts[id].clear();
    Draw trim{parts[Chassis]},forkTrim{parts[Fork]};
    for(double side:{-1.,1.}){
        const Vec a=Vec{1,.21*side,.185}.unit(), p{1.218,side*.071,.794};
        Vec u=cross(Z,a).unit(), v=cross(a,u);
        // Recessed projector glass and black anodised retaining rings.
        for(int i=0;i<3;i++){
            double radius=.030+i*.006, depth=.043+.004*i;
            trim.use(i==1?0x343b44:0x171b22,Steel).grid(48,6,[&](double t,double h){
                Vec dir=u*std::cos(t*2*pi)+v*std::sin(t*2*pi);
                return p+dir*(radius+.0013*std::cos(h*2*pi))-a*(depth+.0013*std::sin(h*2*pi));
            },true);
        }
        trim.use(0x121921,Glass).grid(12,48,[&](double t,double h){
            double r=.0295*t;
            return p+(u*std::cos(h*2*pi)+v*std::sin(h*2*pi))*r-a*(.030+.014*t*t);
        });
        if(rail){Vec edge=barEnd(spec(0),side);
        trim.use(0x535862,Steel).tube(edge-Y*(.032*side),edge-Y*(.004*side),.0128,-1,22);
        trim.use(0x16181a,Steel).tube(edge,edge+Y*(.001*side),.0095,-1,18);
        }
        Vec peg={-.115,.303*side,.602};
        trim.use(0x101419,Rubber).tube(peg,peg+Y*(.001*side),.012,-1,18);
        trim.screw(peg+Y*(.001*side),Y*side,.005);
    }
    for(int id:{RearWheel,FrontWheel}){
        Draw w{parts[id]};
        Vec axis=radial(.65);
        w.use(tire,Rubber).tube(axis*.161,axis*.142,.006,.0035,10);
        w.use(steel,Steel).tube(axis*.144,axis*.139,.004,-1,10);
        w.use(black,Plastic).tube(axis*.139,axis*.131,.0044,-1,8);
        for(double side:{-1.,1.}){
            w.use(0x18191b,Rubber).ring(Y*(side*.057),.188,.00095,.0011,88,5);
            w.use(0x1e2025,Steel).ring(Y*(side*.056),.022,.0019,.0021,48,7);
        }
    }
    const Vec joint{1.139,-.075,.311};
    forkTrim.use(black,Rubber).path({{1.131,-.081,.345},joint,{1.151,-.071,.298}},.004);
    forkTrim.use(gold,Steel).tube(joint,joint-Z*.012,.006,-1,6);
    forkTrim.screw({1.15,-.077,.299},-Y,.004);
}
void Scene::buildBike(int id) {
    for(int i=1;i<PartCount;++i) parts[i].clear();
    const auto& b=spec(id);
    Draw body{parts[Chassis]},fork{parts[Fork]},bars{parts[Steering]};
    if(b.cvt)scooterBody(body);
    else if(model){if(rail){
        // Keep the wear rail and both support tubes on the same transform as the contact probes.
        const double H=model==2?.868:.986;
        for(double Side:{-1.,1.}){
            const auto End=barEnd(b,Side);
            body.use(ink,Steel).tube({.27,Side*.082,H},End,barRadius);
            body.use(ink,Steel).tube({.21,Side*.081,H-.084},End,barRadius*.84);
            body.use(steel,Steel).tube(End,End+X*.043,.014);
        }
        body.use(steel,Steel).tube(barEnd(b,-1),barEnd(b,1),barRadius);
    }}else motorcycle(body);
    controls(bars,fork,b);
    for(int i=0;i<2;++i){
        Draw wheel{parts[i?FrontWheel:RearWheel]};
        makeWheel(wheel,b,i);
    }
    Draw helm{parts[Helmet]};
    helm.use(0xdedfdc,Paint).ball({0,0,.026},{.145,.128,.15},{},28);
    helm.use(0x202126,Rubber).ball({.036,0,-.038},{.151,.12,.099},Rot::axis(Y,.22),24);
    helm.use(0x25394d,Visor).ball({.075,0,.032},{.103,.132,.086},Rot::axis(Y,.15),32);
    helm.use(0xdedfdc,Paint).ball({.074,0,-.066},{.121,.122,.058},Rot::axis(Y,.05),24);
    helm.use(black,Plastic).box({.192,0,-.062},{.017,.088,.028},Rot::axis(Y,.1));
    for(double side:{-1.,1.}){
        helm.use(ink,Steel).tube({.025,.116*side,.032},{.025,.134*side,.032},.031);
        helm.screw({.025,.134*side,.032},Y*side,.014);
        helm.use(ink,Plastic).ball({-.119,side*.041,.091},{.01,.026,.012},Rot::axis(Y,.44));
    }
}
static Vec joint(Vec a, Vec b, double l1, double l2, Vec pole){
    Vec u=(b-a).unit();
    double length=std::max(.0001,(b-a).len());
    double x=clamp((l1*l1-l2*l2+length*length)/(2*length),0,l1);
    return a+u*x+(pole-u*dot(pole,u)).unit()*std::sqrt(std::max(0.,l1*l1-x*x));
}
void Scene::pose(const Ride& ride,bool detailed,bool hideRider){
    const State& s=ride.s;
    const auto& b=ride.bike();
    Basis root=s.frame();
    Vec rear=hub(b,0,s.wheel[0].compression),front=hub(b,1,s.wheel[1].compression);
    Rot turn=handleRot(b,s);
    Vec offset=pivot(b)-turn*pivot(b);
    frame[Chassis]=root;
    frame[Steering]=root.child(offset,turn);
    frame[Fork]=frame[Steering].child(front-hub(b,1,0));
    frame[FrontWheel]=frame[Steering].child(front,Rot::axis(Y,s.wheel[1].angle));
    frame[RearWheel]=root.child(rear,Rot::axis(Y,s.wheel[0].angle));
    frame[Moving]=frame[Rider]=root;
    parts[Rider].clear();
    fixedDrive=detailed && b.cvt;
    if(fixedDrive){
        // The rear wheel follows the power unit around the engine pivot.
        const Vec pivotPoint{.326,0,.232};
        const Vec arm=hub(b,0,0)-pivotPoint;
        const double angle=std::atan2(cross(arm,rear-pivotPoint).y,dot(arm,rear-pivotPoint));
        Rot swing=Rot::axis(Y,angle);
        frame[Moving]=root.child(pivotPoint-swing*pivotPoint,swing);
        frame[RearWheel]=root.child(pivotPoint+swing*arm,Rot::axis(Y,s.wheel[0].angle));
    }else if(!detailed){
    parts[Moving].clear();
    Draw d{parts[Moving]};
    if(b.cvt)scooterDrive(d,rear);
    for(double side:{-1.,1.}){
        Vec y=Y*side;
        Vec lower=rear+y*.091, upper=b.cvt?Vec{.009,side*.096,.561}:Vec{.472,side*.058,.771};
        if(!b.cvt || side<0){
            d.use(steel,Steel).tube(lower,upper,.015);
            Vec dir=(upper-lower).unit(), normal=cross(dir,Y);
            Vec last=lower;
            for(int i=0;i<=72;++i){
                Vec next=lerp(lower,upper,.1+.85*i/72.)+(normal*std::cos(pi*i/4)+Y*std::sin(pi*i/4))*.026;
                d.use(b.cvt?tire:warm,Steel).tube(last,next,.005,-1,6);last=next;
            }
        }
        if(!b.cvt)d.use(dull,Steel).tube(lower,{.58,side*.106,.445},.024,.05,8);
        d.screw(lower+y*.007,y,.016);
    }
    if(!b.cvt){
        d.use(steel,Steel).tube(rear-Y*.072,rear-Y*.08,.102,.102,24);
        for(double sign:{-1.,1.}){
            Vec a=rear+Vec{0,-.086,sign*.096},z={.647,-.121,.485+sign*.046};
            d.use(charcoal,Steel).tube(a,z,.009,-1,6);
            for(int i=0;i<28;++i){
                double t=(i+std::fmod(10+s.wheel[0].angle*sign*4,1.))/28;
                d.use(gold,Steel).tube(lerp(a,z,t),lerp(a,z,t+.014),.01,-1,5);
            }
        }
    }
    }
    if(hideRider)return;
    const double loose=smooth(s.fall.age/.24);
    if(s.detached()){
        const auto& q=s.fall.rotation;
        root=frame[Rider]={s.fall.pos-q*s.rider,q*X,q*Y,q*Z};
    }
    Draw r{parts[Rider]};
    Posture pose=s.posture;
    if(model==2){
        const Vec adjust={-.035,0,-.116};
        pose.hip+=adjust;pose.shoulder+=adjust;
        for(int i=0;i<2;++i){pose.foot[i].z-=.065;pose.knee[i].z-=.116;}
    }
    auto targetGrip=[&](double Side){return handleGrip(b,Side);};
    Vec delta=s.rider-pose.massShift-(model==2?Vec{.63,0,.949}:Vec{b.cvt?.41:.665,0,b.cvt?.927:1.065});
    Vec hip=seatHip(s,b);
    Vec chest=pose.shoulder+delta*1.17;
    // Both feet stay fixed. Flex the knees and hinge forward when pulling,
    // without sliding the pelvis farther back than the arms can reach.
    if(pose.seatStand>.001){
        const double pull=sat(-delta.x/.21);
        Vec crouch=pose.hip+Vec{clamp(delta.x*.18,-.034,.044),delta.y*.38,-.045*pull};
        hip=lerp(hip,crouch,pose.seatStand);
        chest=lerp(chest,crouch+(pose.shoulder-pose.hip)+Vec{0,delta.y*.26,-.041*pull},pose.seatStand);
    }
    if(pose.crossKnee>.001){
        Vec planted=pose.hip+Vec{delta.x*.11,delta.y*.42,-.017*std::abs(delta.x)};
        const Vec rightLeg=planted+Y*.112-pose.foot[1];
        if(rightLeg.len()>.809)planted-=rightLeg.unit()*(rightLeg.len()-.809);
        hip=lerp(hip,planted,pose.crossKnee);
        chest=lerp(chest,planted+pose.shoulder-pose.hip+delta*.32,pose.crossKnee);
    }
    // Separate mounting the rack from changing sides on it. The signed
    // loading passes through zero in a reversal, the pose weight stays at one.
    const double circle=pose.circlePose;
    const double lift=4*circle*(1-pose.rack)*(1-loose);
    const double transfer=4*circle*(pose.rack-circle)*(1-loose);
    const double swap=sat(circle*circle-s.hang*s.hang)*(1-loose);
    const double rise=(b.cvt?.235:.166)*lift+.085*swap;
    hip.z+=rise;
    chest.z+=rise;
    chest.z-=std::min(.081,s.bump*.026);
    // Keep the spine length while the shoulders pivot towards the reachable grips.
    chest=hip+(chest-hip).unit()*.417;
    for(int pass=0;pass<2;++pass)for(int j=0;j<2;++j){
        const double side=j?1.:-1.;
        Vec goal=turn*targetGrip(side)+offset-Y*(side*.17);
        Vec v=goal-chest;
        chest+=v.unit()*(std::max(0.,v.len()-.622)*(1-pose.released[j]));
    }
    const auto& palm=s.palm;
    const double drag=smooth(palm.reach)*(1-loose);
    Vec shoulderAxis=Y;
    if(drag>0){
        // Rotate a rigid shoulder girdle. Keep its axis perpendicular to
        // the spine even while the rider is halfway off the seat.
        shoulderAxis=lerp(Y,palm.across,drag).unit();
        const double backLength=(chest-hip).len();
        Vec upright=(chest-hip).unit();
        Vec trunk=lerp(upright,palm.spine,drag);
        trunk=(trunk-shoulderAxis*dot(trunk,shoulderAxis)).unit();
        Vec back=trunk*mix(backLength,.417,drag);
        chest=lerp(hip,palm.chest-palm.spine*.417,drag)+back;
        Vec anchor=turn*targetGrip(-palm.side)+offset;
        Vec span=anchor-chest+shoulderAxis*(palm.side*mix(.17,.181,drag));
        chest+=span.unit()*std::max(0.,span.len()-mix(.63,.67,drag));
        hip=chest-back;
    }
    hip=lerp(hip,s.rider-Z*.08,loose);
    chest=lerp(chest,s.rider+Z*.333+X*.05,loose);
    Vec spine=(chest-hip).unit();
    Vec neck=chest+spine*.105;
    Rot headRot=Rot::axis(Y,s.pitch*.61*(1-loose)+.1)*Rot::axis(X,s.lean*.52*(1-loose));
    Vec helmet=neck+headRot*Vec{.035,0,.135};
    bones.helmet=helmet;
    bones.headRotation=headRot;
    frame[Helmet]=root.child(helmet,headRot);
    head=root.at(helmet);
    eyes=frame[Helmet].at({.106,0,.036});
    auto cloth=[&](Vec start,Vec end,double lo,double hi,double ratio,Color color,double folds){
        Vec axis=(end-start).unit();
        Vec a=cross(Y,axis).unit(),broad=cross(axis,a);
        r.use(color,Cloth).grid(21,24,[&](double t,double u){
            double angle=2*pi*u;
            double radius=mix(lo,hi,t)+.008*std::sin(pi*t);
            double wave=std::sin(35*t+std::sin(angle*3+t*4)*1.12)+.52*std::sin(62*t+std::cos(angle*2.));
            radius+=folds*wave*(.51+.49*std::cos(6.28*t));
            return lerp(start,end,t)+(a*std::cos(angle)+broad*(std::sin(angle)*ratio))*radius;
        },true);
    };
    bones.hip=hip;
    bones.chest=chest;
    bones.wristRotation=turn;
    if(!authoredRider){
    r.use(0x282a31,Cloth).ball(hip,{.122,.164,.108});
    cloth(hip, chest,.129,.15,1.19,0x151820,.0058);
    r.use(0x1c1f24,Cloth).ball(chest,{.15,.202,.107},Rot::axis(Y,.27));
    r.use(0x171b22,Rubber).tube(chest,neck,.087,.072);
    cloth(hip+spine*.029,hip+spine*.066,.137,.138,1.19,0x101115,.001);
    r.use(0x171921,Cloth).ball(chest-spine*.066-X*.071,{.118,.184,.131},Rot::axis(Y,-.46));
    r.use(0x12141a,Cloth).ball(chest+spine*.025-X*.082,{.106,.155,.088},Rot::axis(Y,-.34));
    }
    for(double sign:{-1.,1.}){
        Vec y=Y*sign;
        int j=sign>0?1:0;
        Vec shoulder=chest+shoulderAxis*(sign*mix(.17,.181,drag));
        Vec onBar=turn*targetGrip(sign)+offset;
        Vec free=shoulder+y*.559+Vec{-.13,0,-.139};
        const double release=pose.released[j];
        Vec hand=lerp(onBar,free,release)+Z*(.73*release*(1-release));
        if(sign==palm.side && drag>0){
            // Pass the elbow outside the fairing without the normal arms-out gesture.
            const double swing=drag;
            hand=lerp(onBar,palm.glove,swing)+(y*.32+Z*.115-X*.04)*(4*swing*(1-swing));
            Vec arm=hand-shoulder;
            double limit=mix(.63,.674,drag);
            if(arm.len()>limit)hand=shoulder+arm.unit()*limit;
        }
        hand=lerp(hand,shoulder+Vec{.23,.25*sign,-.41},loose);
        Vec elbowPole={-.32,sign*.65,-1};
        if(sign==palm.side)elbowPole=lerp(elbowPole,Vec{-.25,sign*.15,-1.},smooth(drag*3));
        Vec elbow=joint(shoulder,hand,.323,.31+.042*drag,elbowPole);
        bones.shoulder[j]=shoulder;
        bones.elbow[j]=elbow;
        bones.wrist[j]=hand;
        if(!authoredRider){
        r.use(0x222730,Cloth).ball(shoulder,{.095,.094,.097});
        cloth(shoulder,elbow,.089,.06,1,0x181b23,.004);
        r.ball(elbow,{.07,.067,.067});
        cloth(elbow,hand,.066,.038,1,0x1b1f26,.004);
        cloth(lerp(shoulder,elbow,.23),lerp(shoulder,elbow,.36),.089,.086,1,b.cvt?0x263957:warm,.002);
        r.use(0xcbcdd1,Cloth).tube(lerp(shoulder,elbow,.52),lerp(shoulder,elbow,.58),.08);
        r.use(tire,Rubber).tube(lerp(elbow,hand,.72),hand,.053,.044);
        r.ball(hand+Z*.012,{.058,.056,.042});
        for(int i=0;i<4;++i)r.use(ink,Rubber).ball(hand+turn*Vec{.03,.022*i-.033,.003},{.019,.011,.029}, {},8);
        }
        Vec thigh=hip+y*.112;
        Vec ankle=lerp(pose.foot[j],s.rider+Vec{.31,.16*sign,-.66},loose);
        const double hanging=sat(-sign*s.hang)*(1.-loose);
        const double planted=sat(sign*s.hang)*(1.-loose);
        if(circle>.001){
            // Lift the crossing foot above the saddle. On direction changes the
            // rack stays loaded, so stagger the two paths fore and aft instead.
            const double crossing=sat(sign*s.hang/circle);
            const double swing=mix(.16,.36-.61*circle,crossing);
            ankle+=Vec{-.086,swing*sign,mix(.226,b.cvt?.54:.414,crossing)}*lift;
            ankle+=Vec{-.038,.75*swing*sign,b.cvt?.285:.184}*transfer;
            const double height=b.cvt?.5+.72*s.hang*s.hang:.23*(1+s.hang*s.hang);
            ankle+=Vec{-.14*sign*s.hang,.05*sign,height}*swap;
        }else if(j==1 || s.input.stance==Stance::Hop || pose.seatStand>.001){
            // Swing the boot outside the saddle before placing it on the crossbar.
            const double arc=4*pose.rack*(1-pose.rack)*(1-loose);
            ankle+=Vec{0,.241*sign,.235}*arc;
        }
        if(j==0){
            double t=pose.crossKnee;
            ankle+=Vec{-.24,-.31,.45}*(4*t*(1-t)*(1-loose));
        }
        const double dab=s.detached()?0.:sat(s.dab*sign);
        if(dab>.001){
            const auto v=s.boot-root.p;
            ankle=lerp(ankle,{dot(v,root.x),dot(v,root.y),dot(v,root.z)},dab);
            ankle+=y*(.105*4*dab*(1-dab));
            if((ankle-thigh).len()>.817)ankle=thigh+(ankle-thigh).unit()*.817;
        }
        Vec pole={1,sign*(.36+.5*pose.rack),.02};
        pole.y=mix(pole.y,sign*.085,pose.seatStand);
        pole=lerp(pole,{1,-sign*(b.cvt?.62:.18),.02},planted);
        pole=lerp(pole,{.62,sign*.91,.06},hanging);
        pole.y+=sign*.55*swap;
        Vec knee=lerp(joint(thigh,ankle,.41,.408,pole),pose.knee[j],pose.fixedKnee[j]*(1-loose));
        bones.thigh[j]=thigh;
        bones.knee[j]=knee;
        bones.ankle[j]=ankle;
        bones.shoe[j]=Rot::axis(Z,sign*.074-(j?0.:.84*pose.crossKnee))*Rot::axis(Y,hanging*.63+pose.fixedKnee[j]*.32+(j?0.:1.26*pose.crossKnee));
        if(dab>.001){
            auto level=(s.rotation.inverse()*Rot::axis(Z,s.heading)).unit();
            if(level.w<0)level={-level.w,-level.v};
            bones.shoe[j]=Rot::axis(level.v.unit(),2.*std::acos(clamp(level.w,0.,1.))*dab);
        }
        if(authoredRider)continue;
        cloth(thigh,knee,.104,.074,.96,0x35373b,.005);
        r.use(0x36373a,Cloth);
        r.ball(knee,{.086,.081,.087});
        cloth(knee,ankle,.076,.045,1,0x34363c,.005);
        r.use(0x191c23,Plastic).ball(knee+X*.045,{.057,.069,.074});
        r.use(0x1d2126,Cloth).tube(ankle,lerp(ankle,knee,.41),.066,.07);
        Rot shoe=bones.shoe[j];
        r.use(tire,Rubber).ball(ankle+shoe*Vec{.054,0,-.027},{.136,.064,.057},shoe);
        r.use(0xcfd0ca,Rubber).box(ankle+shoe*Vec{.051,0,-.071},{.23,.113,.018},shoe);
        for(int k=0;k<4;++k){
            Vec lace=ankle+shoe*Vec{.035+k*.019,0,.029-k*.002};
            r.use(0x64666a,Cloth).tube(lace-Y*.034,lace+Y*.034,.003,-1,6);
        }
    }
}
void View::cycle(){ mode=(mode+1)%6; intro=0; snap=true; lookX=lookY=0; }
void View::orbit(double x,double y){
    if(inspect || mode==4) {azimuth+=x; elevation=clamp(elevation+y,-.08,1.32);}
    else {lookX+=x;lookY=clamp(lookY+y,-1.23,1.32);}
}
Camera View::update(const Ride& ride,const Scene& scene,double dt) {
    const auto& s=ride.s;
    auto b=s.frame();
    double yaw=s.detached()?s.fall.heading:s.heading;
    Vec forward=Vec{std::cos(yaw),std::sin(yaw),0},right=cross(Z,forward);
    Vec center=b.at({ride.bike().base*.46,0,.632});
    if(inspect || mode==4){
        Vec orbit=Vec{std::cos(azimuth)*std::cos(elevation),std::sin(azimuth)*std::cos(elevation),std::sin(elevation)};
        if(inspect) center-=b.x*.069+Z*(.036+elevation*.11);
        return {center+orbit*distance,center,Z,inspect?23.5:46.};
    }
    if(mode==1 && !s.crashed){
        Vec dir=Rot::axis(Z,lookX)*(forward*std::cos(lookY-.364+s.pitch*.26)+Z*std::sin(lookY-.364+s.pitch*.26));
        Vec eye=scene.eyes+Z*(std::sin(s.elapsed*s.rpm()*pi/30)*.001);
        return {eye,eye+dir,lerp(b.z,Z,horizon).unit(),fov+14};
    }
    if(s.speed>.55 || s.input.throttle>.01) intro=chase(intro,0,4,dt);
    double dist=(mode==2?2.36:(mode==3?6.6:3.85))*distance/3;
    Vec arm=-forward*dist+Z*(height*(mode==2?.79:1.27));
    if(mode==0){
        const auto swing=.16*smooth((std::abs(s.pitch)-.11)/.66)*(1.-s.weaveBlend);
        arm=Rot::axis(Z,-swing)*arm;
    }
    if(mode==5) arm=right*3.36+forward*.42+Z*.32;
    double rise=std::max(0.,s.posture.hip.z-(ride.bike().cvt?.892:1.007));
    Vec aim=center+forward*(mode==5?0:1.13)+Z*(.21+rise*.42);
    if(mode==5) aim+=Z*(.05*sat(s.pitch)) -forward*(.20*sat(s.pitch));
    if(mode==0)aim-=forward*(1.16*smooth((std::abs(s.pitch)-.11)/.66));
    if(s.detached()){
        double t=smooth(s.fall.age/.32);
        Vec between=s.fall.pos-center;
        center+=between*(.53*t);
        arm=lerp(arm,right*(3.25+between.len()*.48)-forward*1.12+Z*.94,t);
        aim=lerp(aim,center+Z*.1,t);
    }
    if(intro>.001){
        arm=lerp(arm,-forward*1.98+right*2.81+Z*.56,intro);
        aim=lerp(aim,center+Z*(.161+rise*.42),intro);
    }
    Vec eye=center+Rot::axis(Z,lookX)*arm+Z*(lookY*2.3);
    if(snap)smoothed=eye;
    smoothed=lerp(smoothed+s.velocity*dt,eye,1-std::exp(-smoothing*dt));
    smoothed.z=std::max(.16,smoothed.z);
    snap=false;
    return {smoothed,aim,Z,mix(mode==5?45.:fov,39.,intro)};
}
}
