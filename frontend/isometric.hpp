#pragma once

#include "drawing.hpp"
#include "places.hpp"

namespace gui {
namespace iso {
using namespace drawing;
constexpr float slope=.482f;
constexpr unsigned ink=0x193e4c,glass=0x367486,sky=0x8fcac5,ceramic=0xfff4d5,brick=0xd7613e;
constexpr unsigned brass=0xf09746,blue=0x376782,teal=0x187d78,slate=0x385661;
constexpr unsigned grass=0x75ac66,lightGrass=0xa8ca74,treeDark=0x23655c,pine=0x357c57;
constexpr unsigned road=0x536b77,sand=0xebd9ac;
constexpr unsigned sidewalk=0xe6dfc6;
struct Lot {float u,v,w,h;};
struct XYZ {float u,v,z;};

struct Viewport {
    float x=640,y=338,k=1;
    Point p(float u,float v,float z=0) const {return {x+(u-v)*k,y+((u+v)*slope-z)*k};}
};

// Every roof, wall, tree and object shares the same axonometric projection.
// Depth is fixed by the order of the ground planes and their occupants.
class Iso {
public:
    Drawing& d;
    Viewport view;
    float time;
    Iso(Drawing& drawing,float seconds,Viewport camera={}):d(drawing),view(camera),time(seconds){}
    Point p(float u,float v,float z=0) const {return view.p(u,v,z);}
    Point p(XYZ a) const {return p(a.u,a.v,a.z);}
    void line(XYZ a,XYZ b,float size,Paint color) {
        Point aa=p(a),bb=p(b);
        d.stroke(aa.x,aa.y,bb.x,bb.y,size*view.k,color);
    }
    void tile(float u,float v,float z,float w,float h,Paint color) {
        d.shape({p(u,v,z),p(u+w,v,z),p(u+w,v+h,z),p(u,v+h,z)},color);
    }
    void front(float u,float v,float z,float w,float height,Paint color) {
        d.shape({p(u,v,z+height),p(u+w,v,z+height),p(u+w,v,z),p(u,v,z)},color);
    }
    void side(float u,float v,float z,float h,float height,Paint color) {
        d.shape({p(u,v,z+height),p(u,v+h,z+height),p(u,v+h,z),p(u,v,z)},color);
    }
    void prism(float u,float v,float z,float w,float h,float height,Paint top,Paint left,Paint right) {
        if(height>0) {
            front(u,v+h,z,w,height,left);
            side(u+w,v,z,h,height,right);
        }
        tile(u,v,z+height,w,h,top);
    }
    void block(float u,float v,float z,float w,float h,float height,Paint c) {
        prism(u,v,z,w,h,height,mix(c,0xfff3cd,.33f),c,mix(c,0x18354d,.33f));
    }
    void rim(float u,float v,float z,float w,float h,float thick,Paint c) {
        tile(u,v,z,w,thick,c);tile(u,v+h-thick,z,w,thick,c);
        tile(u,v,z,thick,h,c);tile(u+w-thick,v,z,thick,h,c);
    }
    void shade(float u,float v,float z,float w,float h,float length,int strength=58) {
        d.shape({p(u,v,z),p(u+w,v,z),p(u+w+length,v-length*.32f,z),p(u+w+length,v+h-length*.32f,z),
                 p(u+length,v+h-length*.32f,z),p(u,v+h,z)},fade(0x163948,strength));
    }
    void disc(float u,float v,float z,float r,Paint c,int n=18) {
        Point q=p(u,v,z);
        d.oval(q.x,q.y,r*view.k,r*slope*view.k,c,n);
    }
    void post(float u,float v,float z,float r,float h,Paint c) {
        Point q=p(u,v,z+h);
        const float k=view.k;
        d.oval(q.x,q.y+h*k,r*k,r*slope*k,c,14);
        d.grad(q.x-r*k,q.y,2*r*k,h*k,c,mix(c,0x173749,.48f),true);
        d.oval(q.x,q.y,r*k,r*slope*k,mix(c,0xffebb5,.44f),16);
    }
    void tree(float u,float v,float z,float size,int type=0);
    void hedge(float u,float v,float z,float w,float h);
    void light(float u,float v,float z,float height=37);
    void person(float u,float v,float z,Paint coat,float scale=1,bool seated=false);
    void car(float u,float v,float z,Paint color,bool across=false,bool van=false);
    void fountain(float u,float v,float z,float radius);
    void windows(float u,float v,float z,float w,float h,float height,int floors,int bays,bool warm=false);
    void building(float u,float v,float z,float w,float h,float height,Paint wall,int floors,int bays);
    void panels(float u,float v,float z,int count);
    void planters(float u,float v,float z,float w,float h);
    void awning(float u,float v,float z,float w,float h,Paint stripe);
    void packages(float u,float v,float z,float size,Paint color=0xd58a45);
};

constexpr Lot campusLots[]={{-158,-155,119,114},{-201,82,145,96},{63,-204,128,142},{74,78,105,104}};
constexpr Point cityCenters[]={{11,11},{11,520},{317,-295},{-448,11},{317,11},{-142,-448}};
constexpr Viewport cityCamera{640,326,.76f};
constexpr Viewport floorCamera{640,355,1.08f};
constexpr Viewport roomCamera{640,375,1.59f};
void campus(Drawing& d,const MapView& m,float time);
void city(Drawing& d,const MapView& m,float time);
void floor(Drawing& d,const MapView& m,float time);
void room(Drawing& d,const MapView& m,float time);
void world(Drawing& d,const MapView& m,float time);
} // namespace iso
} // namespace gui
