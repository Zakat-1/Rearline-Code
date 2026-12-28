#pragma once
#include "Ride.h"
#include <vector>

namespace rl {
using Color=uint32_t;
enum Material { Matte, Paint, Steel, Rubber, Cloth, Road, Line, Glass, Lamp, Wall, Leaves, Plastic, Visor, SkyMetal, Mirror };
struct Vertex {
    float x,y,z,nx,ny,nz;
    uint32_t color, material;
};
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    void clear() { vertices.clear(); indices.clear(); }
};
enum Part { Lot, Chassis, Steering, Fork, RearWheel, FrontWheel, Moving, Rider, Helmet, PartCount };
struct Scene {
    // Chassis-space IK anchors shared by the procedural and authored rider meshes.
    struct Skeleton {
        Vec hip, chest, shoulder[2], elbow[2], wrist[2], thigh[2], knee[2], ankle[2];
        Rot wristRotation, gripRotation[2], shoe[2], headRotation;
        Vec helmet;
    } bones,priorRide;
    double poseTime=-1;
    bool authoredRider=false;
    Mesh parts[PartCount];
    Basis frame[PartCount];
    Vec head, eyes;
    bool rail=true;
    bool fixedDrive=false;
    int model=0;
    void buildLot();
    void buildBike(int index);
    void detailScooter();
    void pose(const Ride& ride,bool detailed=false,bool hideRider=false);
};
struct Camera {
    Vec eye, target, up=Z;
    double fov=63;
};
struct View {
    int mode=0;
    bool inspect=false, cockpit=false;
    double azimuth=.87, elevation=.16, distance=3.0, intro=1, fov=66, horizon=.82;
    double lookX=0, lookY=0, height=1.0, smoothing=9;
    Vec smoothed;
    bool snap=true;
    Camera update(const Ride& ride,const Scene& scene,double dt);
    void cycle();
    void orbit(double x,double y);
};
}
