#pragma once

#include <algorithm>
#include <cmath>

namespace gui { namespace atlas {
// Geographic degrees, before applying the atlas pan and scale.
struct Coord {double lon,lat;};

// Sample the minor great-circle arc. Split at the date line so a short
// Pacific journey never draws a second line through Europe. The route is a
// visual link between markets, not an estimate of road or shipping distance.
template<class Emit>
void connection(Coord a,Coord b,Emit emit) {
    constexpr double rad=3.141592653589793/180;
    struct Vec {double x,y,z;};
    const auto sphere=[=](Coord p) {
        const auto r=std::cos(p.lat*rad);
        return Vec{r*std::cos(p.lon*rad),r*std::sin(p.lon*rad),std::sin(p.lat*rad)};
    };
    const auto origin=sphere(a),goal=sphere(b);
    const auto dot=std::min(1.,std::max(-1.,origin.x*goal.x+origin.y*goal.y+origin.z*goal.z));
    const double theta=std::acos(dot);
    if(theta<1e-7) return;
    const double sine=std::sin(theta);
    // Antipodal destinations have no unique shortest path. Head east.
    const Vec tangent=sine<1e-7?Vec{-std::sin(a.lon*rad),std::cos(a.lon*rad),0}:
        Vec{(goal.x-dot*origin.x)/sine,(goal.y-dot*origin.y)/sine,(goal.z-dot*origin.z)/sine};
    const int n=std::max(4,int(std::ceil(theta/(3*rad))));
    Coord last=a;
    for(int i=1;i<=n;++i) {
        const double t=theta*i/n,c=std::cos(t),s=std::sin(t);
        const double x=c*origin.x+s*tangent.x,y=c*origin.y+s*tangent.y,z=c*origin.z+s*tangent.z;
        const Coord pt=i==n?b:Coord{std::atan2(y,x)/rad,std::atan2(z,std::hypot(x,y))/rad};
        const double dx=pt.lon-last.lon;
        const float phase=float(i)/n;
        if(std::abs(dx)>180) {
            const double edge=dx>0?-180:180;
            const double span=dx+edge*2;
            const double v=std::abs(span)<1e-9?0:(edge-last.lon)/span;
            const double y0=last.lat+(pt.lat-last.lat)*v;
            emit(last,Coord{edge,y0},phase);
            last={-edge,y0};
        }
        emit(last,pt,phase);
        last=pt;
    }
}
} }
