#ifdef NDEBUG
#undef NDEBUG
#endif
#include "graphics/scene.hpp"

#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>

using namespace gui;
using namespace gui::gfx;
int main() {
    for(int week=1;week<=209;++week) {
        assert(seasonOf(week)==(week-1)%52/13);
        assert(skyFor(0,week)>=1 && skyFor(0,week)<=4);
    }
    assert(solarHour(0,0)==solarHour(0,1200));
    for(int i=1;i<=4;++i) assert(solarHour(i,0)==solarHour(i,147));
    Frame f;
    f.w=1280;f.h=720;f.outW=2560;f.outH=1440;f.zoom=2;
    f.view.area={0,75,895,520};f.view.clip=f.view.area;f.view.week=1;
    Telemetry t;
    Scene s;
    auto check=[&](int count) {
        s.plan(f,t);s.prepare(f,t);
        assert(s.active && s.mesh.objects>10 && s.mesh.indices.size()%3==0);
        assert(s.mesh.staticIndices && s.mesh.staticIndices<=s.mesh.indices.size());
        unsigned selectable=0;
        for(auto i:s.mesh.indices) assert(i<s.mesh.vertices.size());
        for(const auto& v:s.mesh.vertices) {
            assert(std::isfinite(v.p.x+v.p.y+v.p.z) && std::isfinite(v.n.x+v.n.y+v.n.z));
            assert((v.colour>>24)<=TradeRoute);
            if((v.object&255u)>0) selectable|=1u<<((v.object&255u)-1);
        }
        assert((selectable&((1u<<count)-1))==((1u<<count)-1));
        auto key=s.mesh.key;
        ++f.view.map.highlight;
        s.plan(f,t);s.prepare(f,t);
        assert(!s.changed && key==s.mesh.key && !s.reset);
    };
    check(4);
    auto another=buildMesh(f.view,f.options,1);
    assert(s.mesh.indices==another.indices && s.mesh.vertices.size()==another.vertices.size());
    assert(!std::memcmp(s.mesh.vertices.data(),another.vertices.data(),another.vertices.size()*sizeof(Vertex)));
    auto& map=f.view.map;
    map.where=Place::City;
    for(int j=0;j<8;++j) {map.region=j;check(6);}
    const auto& cpu=processor();
    assert(cpu.workers>=1 && cpu.workers<=cpu.physical);
    auto city=buildMesh(f.view,f.options,1);
    assert(s.mesh.indices==city.indices && s.mesh.vertices.size()==city.vertices.size());
    assert(!std::memcmp(s.mesh.vertices.data(),city.vertices.data(),city.vertices.size()*sizeof(Vertex)));
    std::cout<<"workers="<<cpu.workers<<" L3="<<cpu.largestL3<<"MiB city="<<city.vertices.size()
             <<" campus="<<another.vertices.size()<<" vertices\n";
    map.where=Place::World;check(8);
    map.where=Place::Building;
    for(int j=0;j<4;++j) {map.building=Facility(j);check(3);}
    map.where=Place::Department;
    for(int j=0;j<12;++j) for(int type=0;type<3;++type) {
        map.room=Room(j);map.workshop=Workshop(type);check(2);
    }
    map.where=Place::Desk;check(0);
    f.options.light=3;
    s.plan(f,t);assert(s.mode.light==1);
    t.caps.ray=true;
    s.plan(f,t);assert(s.mode.light==3 && s.mode.width==1790);
    f.options.priority=2;
    s.plan(f,t);assert(s.mode.width<1790);
    f.options.filter=1;
    s.plan(f,t);assert(s.mode.width==1790);
    f.options.priority=1;f.options.light=0;
    s.plan(f,t);assert(s.mode.light>=2);
    // A single expensive upload must not downscale the next week or the UI.
    f.options.filter=0;
    f.options.priority=int(Priority::Lighting);
    f.options.cap=2; // target 60 rendered frames per second
    t.caps.ray=true;
    t.caps.preferredFilter=int(Filter::DLSS);
    t.caps.reconstruction=true;
    t.caps.filters[int(Filter::DLSS)]=true;
    t.gpuTime=0;
    s.plan(f,t);s.prepare(f,t);
    const int start=s.mode.width;
    assert(start<1790 && s.mode.outW==1790 && t.outputW==2560);
    assert(s.mode.guided && s.mode.light==3 && s.mode.filter==int(Filter::DLSS));
    t.gpuTime=30;
    for(int i=0;i<85;++i) s.plan(f,t);
    assert(s.mode.width==start);
    s.plan(f,t);s.prepare(f,t);
    assert(s.mode.width<start && s.mode.outW==1790 && t.outputW==2560 && s.reset);
    int reduced=s.mode.width;
    t.gpuTime=3;
    for(int i=0;i<220;++i) s.plan(f,t);
    assert(s.mode.width==reduced);
    s.plan(f,t);
    assert(s.mode.width==start);
    f.options.neural=0;
    s.plan(f,t);assert(!s.mode.guided && s.mode.filter==1);
    f.options.filter=int(Filter::MetalFX);
    s.plan(f,t);assert(s.mode.filter==1 && !t.notes.empty());
    f.options.priority=int(Priority::Resolution);
    f.options.filter=0;
    t.caps.memoryMiB=12288;
    t.gpuTime=50;
    for(int i=0;i<310;++i) s.plan(f,t);
    assert(s.mode.width==1790 && s.mode.height==1040 && s.mode.light==1);
    f.view.clip={};
    s.plan(f,t);
    assert(!s.active && !t.internalW && !t.internalH && t.outputW==2560);
    f.view.clip=f.view.area;
    s.plan(f,t);s.prepare(f,t);
    assert(s.active && s.reset && s.u.passInfo.x==1);
    s.prepare(f,t);assert(!s.reset);
    f.options.weather=4;
    s.prepare(f,t);assert(s.reset && s.u.world.w==4);
    std::cout<<"MimiEnterprise scene invariants OK\n";
}
