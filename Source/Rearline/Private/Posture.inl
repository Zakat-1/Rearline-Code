// Pose targets in the chassis frame, metres. Contact anchors are estimates.
// Each pose changes the rider mass distribution independently of the visual IK.
static Posture postureFor(const Spec& b,const Input& input,double phase=0,double side=1,double bank=0) {
    const bool scooter=b.cvt;
    const Vec seat=b.seat, deck=b.deck, top=b.top;
    const double footWidth=b.footWidth;
    Posture p{};
    p.hip=seat;
    p.shoulder=seat+Vec{.166,0,.38};
    for(int i=0;i<2;++i){
        double dir=i?1.:-1.;
        p.foot[i]=deck+Y*(footWidth*dir);
        p.knee[i]=top+Vec{.113,.104*dir,.002};
    }
    switch(input.stance){
    case Stance::SplitRack:
    case Stance::SeatRack:{
        const bool high=input.stance==Stance::SeatRack;
        p.rack=1.;
        p.foot[0]=high?b.ankleTop+Vec{-.07,-.09,.006}:deck+Vec{.076,-footWidth,.002};
        p.foot[1]=barEnd(b,1)+Vec{.009,-.028,.095};
        p.hip=seat+(scooter?Vec{0,0,.224}:Vec{-.161,0,.239})+Vec{high?-.086:0,0,high?.218:0};
        p.shoulder=p.hip+(high?Vec{.402,0,.108}:Vec{.276,0,.312});
        p.massShift=(p.hip-seat)*.81+Vec{-.048,0,.014};
        break;
    }
    case Stance::Pegs:
        p.hip=b.pegHip;
        p.shoulder=p.hip+b.pegShoulder;
        p.massShift=p.hip-seat+Vec{-.041,0,-.013};
        break;
    case Stance::SeatStand:{
        // Ankle centres over the pillion pad, including the sole thickness.
        p.seatStand=p.rack=1;
        for(int i=0;i<2;++i)p.foot[i]={b.standPad.x,i?b.standPad.y:-b.standPad.y,b.standPad.z};
        p.hip=b.standHip;
        p.shoulder=p.hip+b.standShoulder;
        // The lower legs stay over the seat while the torso reaches forward.
        p.massShift=(p.hip-seat)*.75+Vec{.058,0,-.037};
        break;
    }
    case Stance::CrossKnee:{
        // Left knee on the pillion. Right boot stays on its original peg.
        const Vec pad=b.crossKnee;
        p.fixedKnee[0]=p.crossKnee=1;
        p.knee[0]=pad;
        p.foot[0]=pad+Vec{-.239,.302,.133};
        p.hip={seat.x+(scooter?.130:.126),pad.y+.032,pad.z+(scooter?.309:.262)};
        p.shoulder=p.hip+Vec{.32,.014,.265};
        p.massShift=(p.hip-seat)*.72+Vec{-.041,-.027,0};
        break;
    }
    case Stance::Knee:
    case Stance::BothKnees:
        p.hip=top+Vec{input.stance==Stance::Knee?.153:.089,0,input.stance==Stance::Knee?.298:.362};
        p.shoulder=p.hip+(scooter&&input.stance==Stance::BothKnees?Vec{.38,0,.172}:Vec{.213,0,.36});
        for(int i=0;i<(input.stance==Stance::Knee?1:2);++i){
            p.foot[i]=b.ankleTop+Vec{scooter?-.278:-.29,i?.122:-.122,scooter?.088:.068};
            p.fixedKnee[i]=1;
        }
        p.massShift=p.hip-seat+Vec{input.stance==Stance::Knee?-.031:-.067,0,.014};
        break;
    case Stance::Squat:
        p.hip=top+Vec{-.026,0,.311};
        p.shoulder=p.hip+Vec{.32,0,.267};
        for(int i=0;i<2;++i)p.foot[i]=b.ankleTop+Y*(i?.094:-.094);
        p.massShift=p.hip-seat+Vec{.089,0,.016};
        break;
    case Stance::Hop:
    case Stance::Outrigger:{
        const bool hop=input.stance==Stance::Hop;
        const double t=phase-std::floor(phase);
        // Contact, compression, push, tuck, landing on the opposite foot.
        const double air=sat((t-.28)/.46);
        double flight=hop?4.*air*(1.-air):0.;
        double sink=hop?.115*std::pow(std::cos(pi*(t+.09)),6):0.;
        const double weight=hop?std::cos(pi*(std::floor(phase)+smooth(air))):side;
        // The outside leg crosses over to the inside peg. Both boots end up
        // on the turning side, with the inside leg hanging farther out.
        const double peg=-weight;
        p.rack=1;
        p.circlePose=hop?0.:1.;
        p.hip={seat.x+(hop?(scooter?-.034:-.089):(scooter?-.099:-.311)),
            (hop?.053*weight:peg*(scooter?.178:.115))-.064*bank,
            (hop?top.z+.703:b.outriggerHeight)+flight*.135-sink};
        p.shoulder=p.hip+Vec{.404,(hop?-.043:.114)*weight,hop?.106-.14*flight:scooter?.106:-.125};
        for(int i=0;i<2;++i){
            double dir=i?1.:-1.;
            double freeLeg=.5*(1.-dir*weight);
            Vec support=hop?b.ankleTop+Vec{-.064,.092*dir,0}:
                scooter?Vec{-.115,.244*peg,.702}:barEnd(b,peg)+Vec{.072,-.046*peg,.095};
            Vec raised=hop?Vec{-.18,.151*dir,.201}:Vec{.205,peg*((scooter?.157:.291)+.06*std::abs(bank)),scooter?-.128:-.147};
            p.foot[i]=support+raised*freeLeg+Vec{-.059,dir*.037,.237}*flight;
        }
        p.massShift=hop?(p.hip-seat)*.68+Vec{.034,.046*weight,-.035}:Vec{scooter?.045:.073,peg*(scooter?.095:.052),.135};
        break;
    }
    case Stance::Side:
        p.hip+=Y*.069;
        p.shoulder+=Y*.085;
        p.foot[0]=seat+Vec{.022,.429,-.502};
        p.foot[1]=seat+Vec{.308,.415,-.498};
        p.massShift={-.056,.125,0};
        break;
    default:break;
    }
    for(int i=0;i<2;++i){
        const Vec reach=handleGrip(b,i?1.:-1.);
        const bool gripRequired=input.stance==Stance::Outrigger || input.stance==Stance::SeatStand;
        const bool released=(i?input.releaseRight:input.releaseLeft) || (!gripRequired && (p.shoulder+Y*(i?.17:-.17)-reach).len()>.68);
        p.released[i]=released?1.:0.;
        if(released)p.massShift+=Vec{-.021,i?.03:-.03,-.004};
    }
    return p;
}
static void blendPosture(Posture& p,const Posture& goal,double alpha){
    p.crossKnee=mix(p.crossKnee,goal.crossKnee,alpha);
    p.rack=mix(p.rack,goal.rack,alpha);
    p.circlePose=mix(p.circlePose,goal.circlePose,alpha);
    p.seatStand=mix(p.seatStand,goal.seatStand,alpha);
    p.hip=lerp(p.hip,goal.hip,alpha);
    p.shoulder=lerp(p.shoulder,goal.shoulder,alpha);
    p.massShift=lerp(p.massShift,goal.massShift,alpha);
    for(int j=0;j<2;++j){
        p.foot[j]=lerp(p.foot[j],goal.foot[j],alpha);
        p.knee[j]=lerp(p.knee[j],goal.knee[j],alpha);
        p.fixedKnee[j]=mix(p.fixedKnee[j],goal.fixedKnee[j],alpha);
        p.released[j]=mix(p.released[j],goal.released[j],alpha);
    }
}
