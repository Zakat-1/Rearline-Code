#pragma once
#include "RideMath.h"
#include <array>
#include <cstdint>

namespace rl {
enum class Assist { Training, Sport, Simulation };
enum class Stance : unsigned { Seat, Pegs, SeatStand, Knee, BothKnees, Squat, Hop, Outrigger, Side, SplitRack, SeatRack, CrossKnee, Count };
struct Posture {
    Vec hip,shoulder,foot[2],knee[2],massShift;
    double fixedKnee[2]{},released[2]{},rack=0,seatStand=0,circlePose=0,crossKnee=0;
};
struct Surface { double z; Vec normal; };
struct Spec {
    const char* name;
    bool cvt;
    double mass, base, rearR, frontR, cgX, cgZ;
    double torque, peakRPM, redline, engineI, response, mu, area, maxSpeed;
    double spring[2], damping[2], travel[2], brake[2], inertia[2];
    double ratio[6];
    int gears;
    // Chassis coordinates in metres. Paired anchors store the positive side.
    Vec seat, deck, handleGrip, barEnd, seatedMass;
    double footWidth, railMountZ;
    Vec top, ankleTop, pegHip, pegShoulder;
    Vec standPad, standHip, standShoulder, crossKnee;
    double outriggerHeight, palmX, palmDrop;
    Vec chassisInertia;
    double startRPM, launchRPM, idleRPM, shiftSeconds, engineLoss;
    double pullLoad, liftPitch, riseLoss, pullTravel, handSteer, weaveBank;
    bool highRevCurve, delayedRelease, wearsFender;
};
const Spec& spec(int index);
struct Input {
    double throttle=0, rear=0, front=0, steer=0, forward=0, side=0;
    bool clutch=false;
    Stance stance=Stance::Seat;
    bool releaseLeft=false,releaseRight=false,reach=false;
};
struct Wheel {
    double strikeSpeed=0;
    bool bottomed=false;
    double compression=0, spin=0, angle=0, load=0, gap=0, slip=0;
    bool contact() const { return load>12; }
};
struct Attempt {
    double time=0, distance=0, maxPitch=0;
};
struct BarContact {
    struct Spark { Vec start,velocity; double born=-1; };
    std::array<Spark,64> sparks{};
    unsigned emitted=0;
    double heat=0;
    double load=0, slip=0, seconds=0, distance=0, last=-1, impact=0;
    Vec point;
    bool touching=false;
    unsigned touches=0;
};
inline Vec barEnd(const Spec& b,double side){
    return {b.barEnd.x,side*b.barEnd.y,b.barEnd.z};
}
constexpr double barRadius=.0125;
struct RiderFall {
    Vec pos, velocity, omega;
    struct Limb { Vec end,velocity; } arms[2],legs[2];
    Rot rotation;
    double slip=0, rate=0, age=0, heading=0;
};
struct State {
    Vec pos, velocity, omega, cg, rider, principal;
    Vec angularMomentum(const Spec& b)const;
    Rot rotation;
    Wheel wheel[2];
    Input input;
    Posture posture,poseDriver;
    double supportDriver=0;
    double steer=0, engine=0, ratio=0, clutch=0, shiftTime=0;
    double pitch=0, lean=0, heading=0, balance=0, speed=0, elapsed=0;
    double hang=0,phase=0, support=1, weave=0, flex=0;
    double weaveBlend=0;
    double accel=0, bump=0, circle=0, arc=0, previousYaw=0;
    int gear=1;
    bool burnout=false;
    double smoke=0;
    double dab=0, footLoad=0;
    Vec boot;
    bool crashed=false, outside=false, airborneFront=false;
    struct Palm {
        Vec chest,across,glove,patch,spine;
        double prepare=0,recovery=0,ready=0,reach=0,side=0,load=0,seconds=0,distance=0,last=-1,slip=0;
    } palm;
    BarContact bar;
    RiderFall fall;
    bool sideways=false, backwards=false, overBars=false, stoppie=false;
    bool detached() const { return sideways || backwards || overBars; }
    double noseTime=0,noseLast=-1,nosePeak=0;
    Attempt run, previous, record;
    Basis frame() const { return {pos-rotation*cg,rotation*X,rotation*Y,rotation*Z}; }
    double rpm() const { return engine*(30/pi); }
};
inline Vec seatHip(const State& s,const Spec& b){
    const Vec delta=s.rider-s.posture.massShift-b.seatedMass;
    const Vec base=s.posture.hip;
    return base+Vec{std::min(delta.x*.49,.045+(1-s.posture.rack)*.14)-.065*std::abs(s.dab),delta.y*.5+.108*s.dab,0};
}
class Ride {
    double remainder=0;
    void step(const Input& target);
    void powertrain(double& torque);
    void updateStats();
public:
    static constexpr double dt=1.0/360;
    int vehicle=0,avatar=0;
    Assist assist=Assist::Sport;
    bool rail=true;
    // World metres, upward normal. The caller owns the context.
    Surface (*surface)(void*, double x, double y, double hintZ) = nullptr;
    void* surfaceContext = nullptr;
    Surface surfaceAt(double x,double y,double hintZ) const;
    double wear=0;
    double sensitivity=1;
    State s;
    uint64_t ticks=0;
    const Spec& bike() const { return spec(vehicle); }
    Ride() { reset(); }
    void reset(int id=0);
    void shift(int direction);
    void advance(double seconds, const Input& target);
};
Vec hub(const Spec& b,int index,double compression);
inline Vec pivot(const Spec& b){return {b.base-.21,0,b.cvt?.976:1.053};}
inline Rot handleRot(const Spec& b,const State& s){
    return Rot::axis((pivot(b)-hub(b,1,0)).unit(),s.steer);
}
inline Vec handleGrip(const Spec& b,double side){
    return {b.handleGrip.x,side*b.handleGrip.y,b.handleGrip.z};
}
}
