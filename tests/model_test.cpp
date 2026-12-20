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
    {
        Technique a;
        a.outW=a.width=2690;a.outH=a.height=1821;
        a.light=2;a.filter=5;
        auto b=a;
        b.light=3;b.shadow=4096;
        assert(a!=b && a.sameMetalTargets(b));
        b.light=1;
        assert(!a.sameMetalTargets(b));
        b.light=2;b.filter=1;
        assert(!a.sameMetalTargets(b));
        b=a;b.width=b.outW=3840;
        assert(!a.sameSize(b) && !a.sameMetalTargets(b));
        assert(b.targetBytes()==3840ull*1821*40);
        GraphicsCapabilities mac;
        mac.memoryMiB=5200;mac.usedMiB=805;
        assert(canKeepSurfaces(mac,a,b) && geometryAllowance(mac)==(64ull<<20));
        assert(canKeepReconstruction(mac,a,b) && !a.sameReconstruction(b));
        auto next=a;
        next.light=3;next.shadow=768;
        assert(next.sameReconstruction(a) && !canKeepReconstruction(mac,a,next));
        next.filter=3;
        assert(!next.sameReconstruction(a) && !canKeepReconstruction(mac,next,b));
        next=a;next.upscale=4;
        assert(!next.sameReconstruction(a) && !canKeepReconstruction(mac,next,b));
        next=a;next.guided=true;
        assert(!next.sameReconstruction(a) && !canKeepReconstruction(mac,next,b));
        next=a;next.outH=1600;
        assert(!next.sameReconstruction(a) && !canKeepReconstruction(mac,next,b));
        mac.memoryMiB=14000;
        assert(geometryAllowance(mac)==(192ull<<20));
        b.guided=true;b.outH=b.height=2160;
        assert(!canKeepSurfaces(mac,a,b) && !canKeepSurfaces(mac,b,a));
        mac.usedMiB=11500;
        assert(!canKeepSurfaces(mac,a,a) && !geometryAllowance(mac));
        mac.usedMiB=-1;
        assert(!canKeepSurfaces(mac,a,a));
    }
    auto check=[&](int count) {
        s.plan(f,t);s.prepare(f,t);
        assert(s.active && s.mesh.objects>10 && s.mesh.indices.size()%3==0);
        assert(s.mesh.staticIndices && s.mesh.staticIndices<=s.mesh.indices.size());
        assert(s.mesh.fixtures.size()<=maxFixtures && s.u.historyInfo.w<=maxFixtures);
        for(const auto& light:s.mesh.fixtures) {
            assert(light.position.w>0 && light.power.w>=0 && light.power.w<=4);
            assert(std::isfinite(light.position.x+light.position.y+light.position.z));
        }
        uint cursor=s.mesh.staticIndices;
        for(const auto& part:s.mesh.moving) {
            assert(part.first==cursor && part.count && part.count%3==0);
            assert((part.tag&0xff00u)!=0);
            for(uint i=0;i<part.count;++i)
                assert(s.mesh.vertices[s.mesh.indices[cursor+i]].object==part.tag);
            cursor+=part.count;
        }
        assert(cursor==s.mesh.indices.size());
        unsigned selectable=0;
        for(auto i:s.mesh.indices) assert(i<s.mesh.vertices.size());
        for(const auto& v:s.mesh.vertices) {
            assert(std::isfinite(v.p.x+v.p.y+v.p.z) && std::isfinite(v.n.x+v.n.y+v.n.z));
            assert((v.colour>>24)<=Dial);
            if((v.object&255u)>0) selectable|=1u<<((v.object&255u)-1);
        }
        assert((selectable&((1u<<count)-1))==((1u<<count)-1));
        auto key=s.mesh.key;
        ++f.view.map.highlight;
        s.plan(f,t);s.prepare(f,t);
        assert(!s.changed && key==s.mesh.key && !s.reset);
    };
    check(4);
    assert(s.updateShadow() && !s.updateShadow());
    f.view.time=.1f;
    f.options.clock=2;
    s.plan(f,t);s.prepare(f,t);
    assert(s.updateShadow());
    f.view.time=.2f;
    s.plan(f,t);s.prepare(f,t);
    assert(s.updateShadow() && !s.updateShadow());
    f.view.time=0;f.options.clock=0;
    assert(!s.mesh.moving.empty() && s.mesh.moving.size()<=44);
    assert(motionOffset(1u<<8,0).x==825 && motionOffset(2u<<8,0).x==-825);
    assert(motionOffset(4u<<8,8.5f).y==-412.5f && motionOffset(6u<<8,0).x==-437.5f);
    auto campusVertices=s.mesh.vertices.data();
    f.view.map.where=Place::Desk;s.plan(f,t);s.prepare(f,t);assert(s.mesh.moving.empty());
    assert(s.updateShadow());
    f.options.clock=2;f.view.time=.25f;
    s.plan(f,t);s.prepare(f,t);assert(!s.updateShadow());
    f.options.clock=4;
    s.plan(f,t);s.prepare(f,t);assert(!s.updateShadow());
    f.options.clock=0;f.view.time=0;
    f.view.map.where=Place::Campus;s.plan(f,t);s.prepare(f,t);assert(s.updateShadow());
    assert(s.mesh.vertices.data()==campusVertices && s.changed && s.reset);
    auto another=buildMesh(f.view,s.resolved,1);
    assert(s.mesh.indices==another.indices && s.mesh.vertices.size()==another.vertices.size());
    assert(!std::memcmp(s.mesh.vertices.data(),another.vertices.data(),another.vertices.size()*sizeof(Vertex)));
    auto& map=f.view.map;
    map.where=Place::City;
    for(int j=0;j<8;++j) {map.region=j;check(6);}
    const auto& cpu=processor();
    assert(cpu.workers>=1 && cpu.workers<=cpu.physical);
    auto city=buildMesh(f.view,s.resolved,1);
    assert(s.mesh.indices==city.indices && s.mesh.vertices.size()==city.vertices.size());
    assert(!std::memcmp(s.mesh.vertices.data(),city.vertices.data(),city.vertices.size()*sizeof(Vertex)));
    std::cout<<"workers="<<cpu.workers<<" L3="<<cpu.largestL3<<"MiB city="<<city.vertices.size()
             <<" campus="<<another.vertices.size()<<" vertices\n";
    const auto modern=city.key;
    for(auto era:{MapView::Prewar,MapView::Postwar,MapView::Industrial}) {
        map.era=era;
        check(6);
        assert(s.mesh.key!=modern && s.mesh.vertices.size()!=city.vertices.size());
    }
    for(auto style:{MapView::Arcades,MapView::MillYard,MapView::LakeTown}) {
        map.era=style==MapView::Arcades?MapView::Modern:
                style==MapView::MillYard?MapView::Industrial:MapView::Prewar;
        map.cityStyle=MapView::Boulevard;
        check(6);
        const auto genericKey=s.mesh.key;
        const auto genericVertices=s.mesh.vertices.size();
        map.cityStyle=style;
        check(6);
        assert(s.mesh.key!=genericKey && s.mesh.vertices.size()!=genericVertices);
        const auto single=buildMesh(f.view,s.resolved,1);
        assert(single.indices==s.mesh.indices && single.vertices.size()==s.mesh.vertices.size());
        assert(!std::memcmp(single.vertices.data(),s.mesh.vertices.data(),single.vertices.size()*sizeof(Vertex)));
        if(style==MapView::LakeTown)
            for(const auto& part:single.moving) assert(((part.tag>>8)&255u)>=5);
    }
    map.cityStyle=MapView::Boulevard;
    map.era=MapView::Modern;
    f.options.clock=0;map.localHour=20;
    check(6);
    assert(s.mesh.key==modern && s.u.sky.w==0);
    const auto buildings=s.mesh.vertices.data();
    map.localHour=12;
    s.plan(f,t);s.prepare(f,t);
    assert(s.u.sky.w==1 && !s.changed && s.mesh.vertices.data()==buildings);
    f.options.clock=4;
    s.plan(f,t);s.prepare(f,t);
    assert(s.u.sky.w==0 && s.mesh.vertices.data()==buildings);
    map.localHour=-1;f.options.clock=2;
    map.where=Place::World;check(8);
    map.where=Place::Building;
    for(int j=0;j<4;++j) {map.building=Facility(j);check(3);}
    map.where=Place::Department;
    for(int j=0;j<12;++j) for(int type=0;type<3;++type) {
        map.room=Room(j);map.workshop=Workshop(type);check(2);
    }
    map.room=Room::Director;check(2);
    for(int detail=0;detail<=4;++detail) {
        f.options.detail=detail;
        f.options.clock=2;check(2);
        int lamps=0,monitors=0,panes=0;
        for(const auto& light:s.mesh.fixtures) {
            lamps+=light.power.w==1;
            monitors+=light.power.w==2;
            panes+=light.power.w>=3;
        }
        assert(lamps==3 && monitors==2 && panes==3);
        const auto faces=s.mesh.indices.data();
        const auto midday=s.u.dial;
        f.options.clock=4;
        s.plan(f,t);s.prepare(f,t);
        assert(!s.changed && faces==s.mesh.indices.data() && midday.x!=s.u.dial.x);
        if(s.u.lighting.w>1) assert(s.u.historyInfo.w==6); // lamps, monitors and the moonlit side window
        assert(std::abs(midday.w+1)<.001f && std::abs(s.u.dial.w-1)<.001f);
    }
    f.options.detail=5;f.options.clock=0;
    map.where=Place::Desk;check(0);
    bool lampVisible=false;
    for(const auto& emitter:s.mesh.fixtures) if(emitter.power.w==1) {
        const auto p=emitter.position;
        const auto c=iso::deskCamera;
        const float x=c.x+(p.x-p.y)*c.k,y=c.y+((p.x+p.y)*.482f-p.z)*c.k;
        lampVisible=x>950 && x<1200 && y>155 && y<480;
    }
    assert(lampVisible);
    f.options.light=3;
    s.plan(f,t);assert(s.mode.light==1);
    t.caps.ray=true;t.caps.recommended=4;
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
    f.view.area.w*=1.025f;f.view.area.h*=1.025f;
    s.plan(f,t);s.prepare(f,t);assert(!s.reset && s.u.lens.w==1);
    f.options.weather=4;
    s.prepare(f,t);assert(s.reset && s.u.world.w==4);
    f.options.weather=5;
    s.prepare(f,t);assert(s.reset && s.u.world.w==5 && !s.changed);
    assert(skyFor(5,52)==5 && storage::DisplayConfig::valid("weather","5"));
    assert(!storage::DisplayConfig::valid("weather","6"));
    s.prepare(f,t);assert(!s.reset);
    f.options.texture=1;s.plan(f,t);s.prepare(f,t);assert(s.reset);
    // The same request is resolved independently of the current card. Locked
    // values survive every performance step, a profile switch and a fallback.
    Preferences requested;
    requested.light=3;requested.pt=2;requested.dlss=5;requested.filter=2;
    requested.shadow=4;requested.detail=3;requested.rr=1;
    t.caps.ray=true;t.caps.filters[2]=true;t.caps.reconstruction=true;
    for(int profile=0;profile<3;++profile) {
        requested.priority=profile;
        for(int step=0;step<=3;++step) {
            const auto q=resolveGraphics(requested,t,step);
            assert(q.light==3 && q.pt==2 && q.upscale==5 && !q.guided);
            assert(q.filter==2 && q.shadow==4 && q.detail==3 && q.sampling==3);
        }
    }
    requested.fullPath=1;
    t.caps.ray=false;t.caps.filters[2]=false;
    const auto fallback=resolveGraphics(requested,t,2);
    assert(fallback.light==1 && fallback.filter==1 && fallback.fullPath==0);
    assert(requested.light==3 && requested.filter==2 && requested.fullPath==1);
    requested.resetQuality(5);requested.priority=0;t.caps.ray=true;t.caps.filters[2]=true;
    for(int n=1;n<=5;++n) {
        requested.dlss=n;requested.filter=2;
        const auto q=resolveGraphics(requested,t,3);
        assert(q.light==3 && q.pt==2 && q.sampling==3 && q.upscale==n && !q.fullPath);
    }
    Preferences autoQuality;
    autoQuality.priority=1;
    Telemetry other;
    other.caps.gpu="RTX 2060";other.caps.memoryMiB=6144;other.caps.ray=true;
    assert(resolveGraphics(autoQuality,other,0).light==2);
    autoQuality.device=deviceCode(other.caps);autoQuality.measured=2;
    assert(resolveGraphics(autoQuality,other,0).light==1);
    other.caps.gpu="RTX 3080";
    assert(!measuredGrade(autoQuality,other.caps));
    // Capability fixtures exercise policy only. They are not GPU benchmarks.
    struct Adapter {
        const char* name;
        int memory;
        bool ray,fast,unified;
        int scaler,grade,lighting;
        bool rr;
    };
    const Adapter devices[]={
        {"GeForce GTX 970",3450,false,false,false,1,2,1,false},
        {"Radeon RX 480 Series",7210,false,false,false,1,2,1,false},
        {"GeForce RTX 3070 Ti",6980,true,false,false,2,3,2,false},
        {"GeForce RTX 2060",5900,true,false,false,2,3,2,false},
        {"GeForce RTX 3050 Laptop",3600,true,false,false,2,2,1,false},
        {"GeForce RTX 3090",21000,true,true,false,2,3,2,false},
        {"GeForce RTX 4060",7060,true,false,false,2,3,2,false},
        {"GeForce RTX 4070 Ti SUPER",14400,true,true,false,2,4,3,true},
        {"GeForce RTX 5090",29400,true,true,false,2,4,3,true},
        {"GeForce RTX 4080",14200,true,true,false,2,4,3,true},
        {"GeForce RTX 5070 Ti Laptop",11200,true,true,false,2,4,3,true},
        {"Radeon RX 580",7100,false,false,false,3,3,1,false},
        {"Radeon RX 6800 XT",13700,true,true,false,3,3,2,false},
        {"Radeon RX 7700 XT",10100,true,true,false,3,3,2,false},
        {"Radeon RX 7900 XTX",19000,true,true,false,3,4,3,false},
        {"Radeon RX 9070 XT",14700,true,true,false,3,4,3,false},
        {"Intel Arc B580",10300,true,true,false,4,3,2,false},
        {"Intel UHD",1970,false,false,true,1,1,1,false},
        {"Apple M1",5650,false,false,true,5,2,1,false},
        {"Apple M2 Pro",14500,true,false,true,5,3,1,false},
        {"Apple M3",9500,true,true,true,5,3,2,false},
        {"Apple M4 Max",32700,true,true,true,5,4,3,false},
        {"Apple M5 Max",98000,true,true,true,5,4,3,false}
    };
    for(const auto& item:devices) {
        Telemetry machine;
        auto& c=machine.caps;
        c.gpu=item.name;c.memoryMiB=float(item.memory);c.ray=item.ray;
        c.fastRay=item.fast;c.uma=item.unified;c.reconstruction=item.scaler==2;
        c.preferredFilter=item.scaler;c.filters[item.scaler]=true;
        Preferences p;
        p.priority=1;
        const auto request=p.qualityKey();
        auto recommended=resolveGraphics(p,machine,0);
        assert(recommended.grade==item.grade && recommended.light==item.lighting);
        assert(recommended.filter==item.scaler && recommended.guided==item.rr);
        assert(!resolveGraphics(p,machine,1).guided && p.qualityKey()==request);
        if(c.reconstruction) {
            p.dlss=5;p.filter=2;p.light=3;p.pt=2;
            assert(!resolveGraphics(p,machine,0).guided);
            p.rr=2;
            for(int step=0;step<=3;++step) {
                const auto q=resolveGraphics(p,machine,step);
                assert(q.light==3 && q.pt==2 && q.upscale==5 && q.guided);
            }
        }
        p={};p.filter=2;p.dlss=1;p.priority=2;
        if(!c.filters[2]) {
            const auto unavailable=resolveGraphics(p,machine,3);
            assert(unavailable.filter==1 && unavailable.upscale==5 && p.dlss==1 && p.filter==2);
        }
    }
    {
        Telemetry plus;
        auto& cap=plus.caps;
        cap.api="Direct3D 12";cap.uma=true;cap.systemMiB=16384;cap.memoryMiB=7800;
        cap.gpu="Qualcomm(R) Adreno(TM) X1-85 GPU";
        cap.cpu="Snapdragon(R) X Plus - X1P64100";
        Preferences request;
        const auto plan=resolveGraphics(request,plus,0);
        assert(plan.grade==1 && plan.light==1 && !plan.fullPath);
        cap.cpu="Snapdragon X1P-64-100";
        assert(recommendedGrade(cap)==1);
        request.measured=2;request.device=deviceCode(cap);
        assert(resolveGraphics(request,plus,0).grade==2);
        request.preset=3;
        assert(resolveGraphics(request,plus,0).grade==3);
        cap.cpu="Snapdragon(R) X Elite - X1E80100";
        assert(recommendedGrade(cap)==3);
    }
    {
        // The same unified architecture can expose a tiny reserved carveout
        // and a much larger local budget. Don't double-count those amounts.
        Telemetry arm;
        auto& cap=arm.caps;
        cap.api="Direct3D 12";cap.gpu="NVIDIA RTX Spark";cap.cpu="NVIDIA N1X";
        cap.uma=cap.armNvidia=cap.ray=cap.fullPath=cap.fastRay=true;
        cap.memoryMiB=7296;cap.dedicatedMiB=512;cap.systemMiB=8192;cap.usedMiB=245;
        cap.filters[2]=true;cap.preferredFilter=2;
        Preferences request;
        auto armPlan=resolveGraphics(request,arm,0);
        assert(armPlan.grade==2 && armPlan.light==1 && !armPlan.guided && limitedCache(cap));
        assert(geometryAllowance(cap)==(32ull<<20) && !canKeepSurfaces(cap,{},{}));
        const int first=deviceCode(cap);
        request.measured=4;request.device=first;
        assert(resolveGraphics(request,arm,0).light==1);
        cap.systemMiB=16384;cap.recommended=0;
        assert(deviceCode(cap)!=first && !measuredGrade(request,cap));
        armPlan=resolveGraphics(request,arm,0);
        assert(armPlan.grade==3 && armPlan.light==2 && armPlan.filter==2 && !limitedCache(cap));
        cap.systemMiB=32768;cap.memoryMiB=18432;cap.recommended=0;
        armPlan=resolveGraphics(request,arm,0);
        assert(armPlan.grade==3 && armPlan.light==2 && armPlan.rt==1 && !armPlan.fullPath);
        cap.systemMiB=65536;
        assert(recommendedGrade(cap)==4);
        cap.systemMiB=32768;
        const int identity=deviceCode(cap);
        cap.memoryMiB=6400;
        assert(deviceCode(cap)==identity);
        cap.ray=false;
        request.light=3;request.pt=2;
        assert(resolveGraphics(request,arm,0).light==1 && request.light==3 && request.pt==2);
        // A manually selected ray tier still does real work on a low preset.
        cap.ray=true;request.resetQuality(1);request.light=2;
        const auto forced=resolveGraphics(request,arm,3);
        assert(forced.light==2 && forced.soft>1 && forced.reflections);
        request.soft=1;request.reflections=0;request.activity=2;request.vegetation=3;
        const auto manual=resolveGraphics(request,arm,3);
        assert(!manual.reflections && manual.soft==1 && manual.activity==2 && manual.vegetation==3);
        cap.uma=cap.armNvidia=false;
        cap.gpu="Radeon RX 6800 XT";cap.memoryMiB=14848;cap.systemMiB=7800;cap.recommended=0;
        assert(recommendedGrade(cap)==2);
        cap.systemMiB=16384;
        assert(recommendedGrade(cap)==3);
    }
    {
        Preferences p;Telemetry machine;QualityController ctl;
        machine.lightingMode=3;
        auto run=[&](float ms,int n) {
            machine.gpuTime=ms;
            for(int i=0;i<n;++i) ctl.update(p,machine,true);
            return ctl.level;
        };
        assert(run(200,87)==1 && run(1,221)==0);
        assert(run(65,86)==1 && run(1,221)==1 && run(1,221)==0);
        machine.cpuTime=110;
        assert(run(45,177)==0);
        machine.caps.memoryMiB=4096;machine.caps.usedMiB=3900;
        assert(run(5,1)==1);
        p.cap=7;
        assert(run(1,1)==0 && !ctl.backoff);
        p.pt=0;p.fullPath=1;p.light=3;
        machine.caps.ray=machine.caps.fullPath=true;
        const auto experimental=resolveGraphics(p,machine,3);
        assert(experimental.pt==2 && experimental.bounces>=4 && experimental.sampling==3);
    }
    assert(storage::DisplayConfig::valid("device","999999999"));
    assert(!storage::DisplayConfig::valid("device","1000000000"));
    assert(!storage::DisplayConfig::valid("light","003"));
    std::cout<<"MimiEnterprise scene invariants OK\n";
}
