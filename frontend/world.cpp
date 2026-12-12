#include "isometric.hpp"
#include "coastlines.hpp"
#include <vector>

namespace gui {
using namespace drawing;

namespace iso {
namespace {
// Hand-set chart coordinates, intentionally schematic. Filling between each
// consecutive pair of latitude bands also handles non-convex coastlines.
void coast(Drawing& d,Coast pts,Paint land) {
    std::vector<float> levels;
    levels.reserve(pts.size());
    for(const auto p:pts) levels.push_back(p.y);
    std::sort(levels.begin(),levels.end());
    levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
    auto edges=[&](float offset,Paint color,float weight) {
        auto q=*(pts.end()-1);
        for(auto p:pts) {
            d.stroke(q.x,q.y+offset,p.x,p.y+offset,weight,color);
            q=p;
        }
    };
    edges(7,0x133845,5);edges(4,0x357069,5);
    std::vector<std::pair<float,float>> xs;xs.reserve(10);
    for(size_t j=1;j<levels.size();++j) {
        const float a=levels[j-1],b=levels[j];
        xs.clear();
        auto last=*(pts.end()-1);
        for(auto p:pts) {
            if(std::min(p.y,last.y)<=a && std::max(p.y,last.y)>=b) {
                const float t=(p.x-last.x)/(p.y-last.y);
                xs.emplace_back(last.x+(a-last.y)*t,last.x+(b-last.y)*t);
            }
            last=p;
        }
        std::sort(xs.begin(),xs.end(),[](const std::pair<float,float>& p,const std::pair<float,float>& q){
            return p.first+p.second<q.first+q.second;
        });
        auto tint=[&](float y){return mix(land,0xf8cf82,std::max(0.f,1-std::abs(307-y)/209)*.44f);};
        for(size_t k=1;k<xs.size();k+=2)
            d.quad({xs[k-1].first,a},{xs[k].first,a},{xs[k].second,b},{xs[k-1].second,b},tint(a),tint(b));
    }
    edges(0,0xedefb5,1.9f);
}
void land(Drawing& d) {
    coastlines([&](Coast points,unsigned colour){coast(d,points,colour);});
    // Mountain ranges are intentionally few so the market names stay legible.
    Pattern rng(501);
    auto ridge=[&](float x,float y,float dx,float dy,int n) {
        for(int j=0;j<n;++j) {
            float u=x+dx*j,v=y+dy*j+rng.range(-4,4),h=rng.range(8,16);
            d.shape({{u-8,v},{u,v-h},{u+11,v}},0x437f76);
            d.shape({{u-8,v},{u,v-h},{u+1,v}},0x70a784);
            d.shape({{u-3,v-h*.61f},{u,v-h},{u+4,v-h*.61f}},0xd4e6bf);
        }
    };
    ridge(183,151,6,9,9);ridge(333,336,4,11,6);ridge(362,411,1.9f,12,7);
    ridge(824,235,13,2,12);ridge(781,153,8,5,8);ridge(664,287,10,3,4);
    ridge(706,169,9,1,4);ridge(700,372,-4,9,5);
    auto woods=[&](float x,float y,float width,float height,int count) {
        for(int j=0;j<count;++j) {
            float a=rng.range(0,pi*2),k=std::sqrt(rng.next());
            float u=x+std::cos(a)*k*width,v=y+std::sin(a)*k*height;
            float h=rng.range(5,11);
            d.oval(u+2,v,5,1.8f,fade(0x295c4c,63),9);
            d.shape({{u-h*.44f,v},{u,v-h},{u+h*.52f,v}},fade(0x216057,174));
            d.shape({{u-h*.44f,v},{u,v-h},{u+.5f,v}},fade(0x78ae77,192));
        }
    };
    woods(242,149,31,18,25);woods(361,148,15,9,7);
    woods(391,348,41,21,44);woods(681,354,21,13,17);
    woods(982,150,76,19,63);woods(886,132,36,14,17);
    woods(1040,448,18,9,8);
    // Pale lakes and dune crests add detail at high zoom.
    for(auto p:{Point{264,164},Point{275,174},Point{270,177},Point{878,184}}) {
        d.oval(p.x,p.y,6,3,0x428d94,14);
        d.oval(p.x-1,p.y,4,1.8f,0x74bab1,12);
    }
    for(auto p:{Point{569,303},Point{590,278},Point{642,266},Point{682,270},Point{810,258},Point{1056,426}}) {
        for(int j=0;j<3;++j) {
            float u=p.x+j*7,v=p.y-j*4;
            d.shape({{u-8,v},{u,v-6},{u+10,v}},0xd6af65);
            d.shape({{u-8,v},{u,v-6},{u+1,v}},0xffdf96);
        }
    }
}
} // namespace

void world(Drawing& d,const MapView& m,float time) {
    d.background(0x17384c,0x1d6572);
    d.glow(618,306,586,414,fade(0x388c8f,158),fade(0x449296,0));
    const Rect view=d.extent;
    for(float x=std::floor(view.x/64)*64;x<view.x+view.w;x+=64) d.box(x,view.y,1,view.h,fade(0xb1e3d4,21));
    for(float y=std::floor(view.y/52)*52;y<view.y+view.h;y+=52) d.box(view.x,y,view.w,1,fade(0xb1e3d4,21));
    for(float x=std::floor(view.x/14)*14;x<view.x+view.w;x+=14) d.box(x,322,6,1.4f,fade(0xffedc3,66));
    Pattern swell(126);
    for(int j=0;j<106;++j) {
        const float u=swell.range(12,1268)+std::sin(j+time*.31f)*3,v=swell.range(12,608);
        for(int n=0;n<3;++n) d.arc(u+6*n,v,3,1.7f,0,pi,1,fade(0xb0ede6,58),5);
    }
    land(d);
    const auto& ports=markets();
    for(int j=1;j<int(ports.size());++j) {
        const auto& a=ports.front();const auto& b=ports[j];
        const float dx=b.x-a.x,dy=b.y-a.y;
        const float bend=std::min(162.f,std::abs(dx)*.22f+std::abs(dy)*.12f);
        auto at=[&](float t){return Point{a.x+t*dx,a.y+t*dy-4*t*(1-t)*bend};};
        const bool on=j==(m.highlight<0?m.region:m.highlight);
        int parts=std::max(20,int(std::hypot(dx,dy)*.11f));
        for(int n=0;n<parts;n+=on?1:2) {
            Point p=at(float(n)/parts),q=at(float(n+1)/parts);
            d.stroke(p.x,p.y,q.x,q.y,on?2.4f:1.55f,fade(on?0xffd576:0xfff4c9,on?246:155));
        }
        Point q=at(std::fmod(.14f*j+.032f*time,1.f));
        d.oval(q.x,q.y,4,4,0xfef2c4,12);
        d.glow(q.x,q.y,12,12,fade(0xffb243,192),fade(0xffb243,0),16);
    }
    // Compass rose.
    float x=113,y=468;
    d.arc(x,y,46,46,0,pi*2,1,fade(0xffdb9e,131),52);
    for(int j=0;j<48;++j) {
        float a=j*pi/24,u=std::cos(a),v=std::sin(a),k=j%3?49.f:53.f;
        d.stroke(x+u*46,y+v*46,x+u*k,y+v*k,1,fade(0xffdb9e,j%3?92:169));
    }
    for(int j=0;j<8;++j) {
        float a=j*pi/4,u=std::cos(a),v=std::sin(a),h=j%2?26.f:52.f;
        d.shape({{x,y},{x+u*h,y+v*h},{x+u*9-v*7,y+v*9+u*7}},j==6?0xffbc4b:0x90c8bd);
        d.shape({{x,y},{x+u*h,y+v*h},{x+u*9+v*7,y+v*9-u*7}},j==6?0xffedba:0x427f89);
    }
    d.oval(x,y,4,4,0xffd98d);
}
} // namespace iso
} // namespace gui
