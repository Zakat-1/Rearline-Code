#pragma once
#include <algorithm>
#include <cmath>

namespace rl {
constexpr double pi = 3.14159265358979323846, deg = pi/180.0;
inline double clamp(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double sat(double x) { return clamp(x,0,1); }
inline double smooth(double x) { x = sat(x); return x*x*(3-2*x); }
inline double mix(double a, double b, double t) { return a+(b-a)*t; }
inline double chase(double a, double b, double k, double dt) { return mix(a,b,1-std::exp(-k*dt)); }
inline double approach(double a, double b, double delta) { return a+clamp(b-a,-delta,delta); }
struct Vec {
    double x=0,y=0,z=0;
    Vec operator-() const { return {-x,-y,-z}; }
    Vec operator+(Vec v) const { return {x+v.x,y+v.y,z+v.z}; }
    Vec operator-(Vec v) const { return {x-v.x,y-v.y,z-v.z}; }
    Vec operator*(double k) const { return {x*k,y*k,z*k}; }
    Vec operator/(double k) const { return *this*(1/k); }
    Vec& operator+=(Vec v) { return *this=*this+v; }
    Vec& operator-=(Vec v) { return *this=*this-v; }
    double norm2() const { return x*x+y*y+z*z; }
    double len() const { return std::sqrt(norm2()); }
    Vec unit() const { double n=len(); return n<1.e-10 ? Vec{} : *this/n; }
};
constexpr Vec X{1,0,0},Y{0,1,0},Z{0,0,1};
inline Vec lerp(Vec a, Vec b, double t) { return a+(b-a)*t; }
inline double dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
struct Rot {
    double w=1;
    Vec v;
    Rot operator*(Rot q) const { return {w*q.w-dot(v,q.v),q.v*w+v*q.w+cross(v,q.v)}; }
    Rot inverse() const { return {w,-v}; }
    Rot unit() const { double s=1/std::sqrt(w*w+v.norm2()); return {w*s,v*s}; }
    Vec operator*(Vec p) const { return p+cross(v,p*w+cross(v,p))*2; }
    static Rot axis(Vec a, double angle) { return {std::cos(angle*.5),a*std::sin(angle*.5)}; }
};
struct Basis {
    Vec p, x=X, y=Y, z=Z;
    Vec dir(Vec d) const { return x*d.x+y*d.y+z*d.z; }
    Vec at(Vec d) const { return p+dir(d); }
    Basis child(Vec o, Rot q={}) const { return {at(o),dir(q*X),dir(q*Y),dir(q*Z)}; }
};
inline double road(double x,double y) {
    return .0035*std::sin(x*.48)*std::cos(y*.67)+.0018*std::sin(x*1.6+y*.29);
}
constexpr double startX=-330, endX=390, halfWidth=75;
}
