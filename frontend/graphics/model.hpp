#pragma once
#include "canvas.hpp"
#include "../geography.hpp"
#include <cstdint>
#include <utility>

namespace gui { namespace gfx {
using uint=std::uint32_t;
constexpr float pi=3.14159265f;
struct V3 {float x,y,z;};
struct V4 {float x,y,z,w;};
inline V3 operator+(V3 a,V3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V3 operator-(V3 a,V3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V3 operator*(V3 a,float k) {return {a.x*k,a.y*k,a.z*k};}
inline float dot(V3 a,V3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V3 normalize(V3 a) {return a*(1/std::sqrt(std::max(.00001f,dot(a,a))));}
inline V3 cross(V3 a,V3 b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}

// Fixed layout shared by D3D12 IA, Metal and inline ray queries. Colour is
// sRGB. The high byte identifies the procedural surface finish.
enum Material : uint {Paint,Stone,Concrete,Steel,Glass,Grass,Leaves,Wood,Asphalt,
                      Water,Bulb,Brick,Slate,Fabric,Paper,Screen,Tile,Marble,Trim,OceanChart,LandChart,TradeRoute,
                      Enamel,TintedGlass,Dial};
struct Vertex {V3 p,n;uint colour,object;};
static_assert(sizeof(Vertex)==32,"scene vertex layout");
// A contiguous range of triangles translated together by the animation.
// first/count refer to indices, never bytes, on both graphics APIs.
struct MovingRange {uint first,count,tag;};
struct Fixture {V4 position,power;};
constexpr int maxFixtures=12;
V3 motionOffset(uint tag,float time);
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint> indices;
    std::vector<MovingRange> moving;
    std::vector<Fixture> fixtures;
    std::size_t bytes() const {
        return vertices.capacity()*sizeof(Vertex)+indices.capacity()*sizeof(uint)+moving.capacity()*sizeof(MovingRange);
    }
    uint staticIndices=0,objects=0;
    std::uint64_t key=0;
};
struct Palette {
    uint paint;
    Material finish;
    Palette(uint c,Material m=Paint):paint(c),finish(m){}
};
struct Pose {
    V3 o={0,0,0};
    float c=1,s=0,scale=1;
    V3 turn(V3 p) const {return {p.x*c-p.y*s,p.x*s+p.y*c,p.z};}
    V3 map(V3 p) const {return o+turn(p)*scale;}
};
struct Group {
    Pose& output;
    Pose saved;
    Group(Pose& to,V3 offset,float angle=0,float scale=1):output(to),saved(to) {
        const auto x=saved.turn({std::cos(angle),std::sin(angle),0});
        output={saved.map(offset),x.x,x.y,saved.scale*scale};
    }
    ~Group() {output=saved;}
    Group(const Group&)=delete;
};

struct Builder {
    Mesh& mesh;
    MapView map;
    int season,detail,activity;
    int vegetation=3,lod=3;
    uint seed=101,tag=0;
    Pose pose;
    float random() {seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;}
    float vary(float lo,float hi) {return lo+random()*(hi-lo);}
    uint choose(std::initializer_list<uint> values) {return *(values.begin()+int(random()*values.size()));}
    void face(V3 a,V3 b,V3 c,V3 d,Palette p);
    // Centre in x and y. z denotes the bottom, dimensions are full extents.
    void box(float x,float y,float z,float w,float d,float h,Palette p);
    void tube(V3 a,V3 b,float r,Palette p,int n=8,float taper=1);
    void oval(float x,float y,float z,float w,float d,float h,Palette p,int rings=4,int slices=7,float irregular=0);
    void tree(float x,float y,float z,float h,bool shrub=false);
    void houseplant(float x,float y,float z,float scale);
    void fixture(V3 centre,float radius,V4 energy) {
        const auto p=pose.map(centre);
        mesh.fixtures.push_back({{p.x,p.y,p.z,radius*pose.scale},energy});
    }
    void lamp(float x,float y,float z,float h);
    void bench(float x,float y,float z);
    void person(float x,float y,float z,float scale=1);
    void car(float x,float y,float z,float angle,bool van);
    void streetlife();
    void road(float x,float y,float z,float length,float angle);
    void tower(float x,float y,float z,float w,float d,int floors,int style,bool hero);
    void factory(float x,float y,float z);
    void crossings(float x,float y,float z,bool signals);
    void terrace(float x,float y,float z,int theme);
    void park(float x,float y,float z,int theme);
    void campusEdge(int side);
    void cityBlock(int i,int j);
    void citySite(int index);
    void arcades();
    void millYard();
    void lakePier();
    void lakeside(int lot);
    void courtyard(Site site);
    void stoneBridge();
    void campus();
    void city();
    void interior();
    void room(Room id,int n);
    void furnishing(Room id,int station);
    void monitor(float x,float y,float z,float size);
    void chair(float x,float y,float z,float angle);
    void stack(float x,float y,float z,int count,float scale=1);
    void readingLamp(V3 anchor,float angle,float scale);
    void lounge();
    void desktop();
    void atlas();
};
struct Processor {
    unsigned logical=1,physical=1,performance=0,largestL3=0,workers=1;
};
const Processor& processor();
std::uint64_t sceneKey(const View&,const Preferences&);
Mesh buildMesh(const View&,const Preferences&,unsigned workers=0);

}} // namespace gui::gfx
