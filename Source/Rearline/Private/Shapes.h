#pragma once
#include "Scene.h"
#include <initializer_list>
namespace rl::geo {
constexpr Color tire=0x181a1d, tread=0x0d1013, charcoal=0x23262b, black=0x101217,
    steel=0xa9b2b9, silver=0xd2d8de, dull=0x60656c, gold=0xb0985a, warm=0xff5523,
    blue=0x1435ca, cobalt=0x173bbf, shell=0x92979e, ink=0x373a40, white=0xe6e5df;
inline Color shade(Color c,double a) {
    auto f=[&](int n){ return unsigned(clamp(((c>>n)&255)*a,0,255))<<n; };
    return f(0)|f(8)|f(16);
}
inline Vec radial(double a) { return X*std::cos(a)+Z*std::sin(a); }
inline double spow(double t,double p) { return std::copysign(std::pow(std::abs(t),p),t); }
struct Section { double axis, center, width, height; };
struct Draw {
    Mesh& mesh;
    Color col=white;
    int mat=Matte;
    Draw& use(Color c,int m=Matte){col=c;mat=m;return *this;}
    unsigned count() const { return (unsigned)mesh.vertices.size(); }
    unsigned vertex(Vec p, Vec n){
        mesh.vertices.push_back({float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),col,(uint32_t)mat});
        return count()-1;
    }
    void tri(unsigned a,unsigned b,unsigned c){ mesh.indices.insert(mesh.indices.end(),{a,b,c}); }
    void face(unsigned a,unsigned b,unsigned c,unsigned d){tri(a,b,c);tri(a,c,d);}
    void quad(Vec a, Vec b, Vec c, Vec d, Vec normal={}) {
        if(normal.norm2()<.01) normal=cross(b-a,d-a).unit();
        unsigned i=count();
        vertex(a,normal);vertex(b,normal);vertex(c,normal);vertex(d,normal);
        face(i,i+1,i+2,i+3);
    }
    void box(Vec p, Vec size, Rot q={}){
        Vec a=(q*X)*(size.x*.5), b=(q*Y)*(size.y*.5), c=(q*Z)*(size.z*.5);
        for(double e:{-1.,1.}){
            Vec t=p+a*e;
            quad(t-b-c,t+b-c,t+b+c,t-b+c,(q*X)*e);
            t=p+b*e;
            quad(t-a-c,t+a-c,t+a+c,t-a+c,(q*Y)*e);
            t=p+c*e;
            quad(t-a-b,t+a-b,t+a+b,t-a+b,(q*Z)*e);
        }
    }
    void tube(Vec a, Vec b, double r, double r2=-1, int n=12){
        if(r2<0) r2=r;
        double len=(b-a).len();
        if(len<.000001) return;
        Vec d=(b-a)/len,u=cross(d,std::abs(d.z)<.94?Z:Y).unit(),v=cross(d,u);
        unsigned base=count();
        for(int i=0;i<n;++i){
            double t=i*2*pi/n;
            Vec dir=u*std::cos(t)+v*std::sin(t);
            Vec norm=(dir+d*((r-r2)/len)).unit();
            vertex(a+dir*r,norm); vertex(b+dir*r2,norm);
            vertex(a+dir*r,-d); vertex(b+dir*r2,d);
        }
        for(int i=0;i<n;++i){
            unsigned j=base+4*i,k=base+4*((i+1)%n);
            face(j,k,k+1,j+1);
            if(i>0&&i<n-1){ tri(base+2,k+2,j+2);tri(base+3,j+3,k+3); }
        }
    }
    void path(std::initializer_list<Vec> points,double r,int n=9){
        auto it=points.begin(); Vec p=*it++;
        for(;it!=points.end();++it){tube(p,*it,r,r,n);p=*it;}
    }
    template<typename Func>
    void grid(int m,int n, Func fn, bool flip=false) {
        for(int i=0;i<=m;++i) for(int j=0;j<=n;++j){
            double s=double(i)/m,t=double(j)/n;
            Vec a=fn(s,t);
            Vec du=fn(std::min(1.,s+.0001),t)-fn(std::max(0.,s-.0001),t);
            Vec dv=fn(s,t+.0001)-fn(s,t-.0001);
            Vec normal=cross(du,dv);
            double size=normal.len();
            normal=(size>1e-18 ? normal/size:Z)*(flip?-1.:1.);
            unsigned k=vertex(a,normal);
            if(i && j)face(k-n-2,k-1,k,k-n-1);
        }
    }
    void ball(Vec p, Vec r, Rot q={},int n=16){
        grid(n/2,n,[=](double s,double t){
            double a=pi*(s-.5)*.9998,b=2*pi*t,c=std::cos(a);
            return p+q*Vec{r.x*c*std::cos(b),r.y*c*std::sin(b),r.z*std::sin(a)};
        },true);
    }
    void ring(Vec center, double R, double radialR,double width,int m=48,int n=10,double start=0,double end=pi*2){
        grid(m,n,[=](double s,double t){
            return center+radial(mix(start,end,s))*(R+radialR*std::cos(2*pi*t))+Y*(width*std::sin(2*pi*t));
        },true);
    }
    // C1 body panels. Sections run along X or Z, with a rounded rectangular profile.
    void loft(std::initializer_list<Section> sections,bool upright=false,double power=.74,double y=0,int n=24){
        int last=int(sections.size())-1;
        grid(last*4,n,[&](double s,double v){
            double h=s*last; int i=std::min(int(h),last-1); h-=i;
            auto at=[&](int index){return sections.begin()[std::clamp(index,0,last)];};
            Section a=at(i-1),b=at(i),c=at(i+1),d=at(i+2);
            auto hermite=[&](double Section::*field) {
                double m0=(c.*field-a.*field)*.5,m1=(d.*field-b.*field)*.5;
                return mix(b.*field,c.*field,smooth(h))+h*(1-h)*(m0*(1-h)-m1*h);
            };
            double axis=hermite(&Section::axis);
            double width=y+std::max(.0001,hermite(&Section::width))*spow(std::cos(2*pi*v),power);
            double center=hermite(&Section::center)+std::max(.0001,hermite(&Section::height))*spow(std::sin(2*pi*v),power);
            return upright?Vec{center,width,axis}:Vec{axis,width,center};
        },!upright);
    }
    void screw(Vec p, Vec dir, double r=.006) {
        use(steel,Steel).tube(p,p+dir*r*.65,r,r,6);
        use(charcoal,Steel).tube(p+dir*r*.65,p+dir*r*.73,r*.48,r*.48,6);
    }
};
}
