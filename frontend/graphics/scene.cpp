#include "scene.hpp"
#include <algorithm>

namespace gui { namespace gfx {
namespace {
iso::Viewport cameraFor(Place place) {
    switch(place) {
        case Place::Campus:return {};
        case Place::City:return iso::cityCamera;
        case Place::Building:return iso::floorCamera;
        case Place::Department:return iso::roomCamera;
        case Place::World:return {640,310,1};
        case Place::Desk:return iso::deskCamera;
    }
    return {};
}
float radiusFor(Place place) {
    const float values[]={781,928,467,369,175,260};return values[int(place)];
}
float halton(unsigned n,unsigned base) {
    float p=1,sum=0;
    while(n) {p/=base;sum+=p*(n%base);n/=base;}
    return sum;
}
}
bool Technique::operator!=(const Technique& b) const {
    return width!=b.width || height!=b.height || outW!=b.outW || outH!=b.outH ||
           shadow!=b.shadow || light!=b.light || filter!=b.filter || guided!=b.guided;
}

void Scene::plan(const Frame& f,Telemetry& t) {
    const auto& v=f.view;
    const auto& p=f.options;
    auto& c=t.caps;
    if(!c.logical) {
        const auto& cpu=processor();
        c.logical=cpu.logical;c.physical=cpu.physical;c.largestL3=cpu.largestL3;c.workers=cpu.workers;
    }
    t.warming=false;
    active=v.clip.w>0 && v.clip.h>0;
    const float k=f.zoom;
    u.layout={2*k/f.outW,-2*k/f.outH,2*f.x/f.outW-1,1-2*f.y/f.outH};
    t.outputW=f.outW;t.outputH=f.outH;
    t.draws=0;t.instances=0;
    if(!active) {
        valid=false;t.internalW=t.internalH=0;t.lighting="二维界面";t.scaler="原生";
        t.notes.clear();
        return;
    }
    viewport=f.physical({int(v.clip.x),int(v.clip.y),int(std::ceil(v.clip.w)),int(std::ceil(v.clip.h))});
    active=viewport.w>=2 && viewport.h>=2;
    if(!active) {valid=false;return;}
    t.notes.clear();
    mode.outW=viewport.w;mode.outH=viewport.h;
    const bool speed=p.priority==int(Priority::Speed),lighting=p.priority==int(Priority::Lighting);
    // Hysteresis keeps transient GPU work (upload, resize or capture) from
    // continually rebuilding the render targets. UI resolution never changes.
    const int config=p.light+4*(p.filter+6*(p.cap+6*p.neural));
    if(profile!=p.priority || config!=options) {
        profile=p.priority;options=config;scaleLevel=0;gpuMean=0;samples=0;
    } else if(t.gpuTime>.05f && t.gpuTime<150 && valid) {
        gpuMean=gpuMean==0?t.gpuTime:gpuMean*.94f+t.gpuTime*.06f;
        ++samples;
        const float target=1000.f/p.target();
        if(samples>85 && gpuMean>target*1.12f && scaleLevel<3) {++scaleLevel;samples=0;}
        if(samples>220 && gpuMean<target*.58f && scaleLevel>0) {--scaleLevel;samples=0;}
    }
    int requested=p.light;
    if(!requested) {
        if(!c.ray || speed) requested=1;
        else if(lighting) requested=scaleLevel<2?3:2;
        else requested=c.memoryMiB>=7500 && !scaleLevel?2:1;
    }
    mode.light=c.ray?requested:1;
    if(p.light>1 && !c.ray) t.notes="当前设备未提供所选光线追踪路径，已使用阴影贴图。";
    mode.shadow=1024<<std::max(0,p.shadow-(speed?1:0)-(scaleLevel>=2?1:0));
    mode.filter=p.filter;
    if(!mode.filter) {
        mode.filter=1;
        if(p.neural) {
            if(c.preferredFilter!=1 && c.filters[c.preferredFilter]) mode.filter=c.preferredFilter;
            else for(int i:{2,5,3,4}) if(c.filters[i]) {mode.filter=i;break;}
        }
    }
    if(!c.filters[mode.filter]) {mode.filter=1;t.notes+="重建器不可用，已切换为本地时域抗锯齿。";}
    mode.guided=c.reconstruction && mode.light>1 && mode.filter==2 && p.neural;
    const float factors[]={1,.857f,.75f,.667f,.586f,.5f};
    int level=speed?2:lighting?1:0;
    if(speed || lighting) level+=scaleLevel;
    if(p.filter==1 || (!speed && !lighting)) level=0;
    mode.width=std::max(2,int(std::round(viewport.w*factors[level])));
    mode.height=std::max(2,int(std::round(viewport.h*factors[level])));
}
void Scene::prepare(const Frame& f,Telemetry& t) {
    if(!active) return;
    const auto& v=f.view;
    const auto& p=f.options;
    const auto map=v.map;
    changed=mesh.key!=sceneKey(v,p);
    if(changed) mesh=buildMesh(v,p);
    reallocate=previous!=mode;
    previous=mode;
    const auto cam=cameraFor(map.where);
    const float kx=v.area.w/1280,ky=v.area.h/620;
    const float t0=v.time;
    float hour=solarHour(p.clock,t0);
    int season=seasonOf(v.week),weather=skyFor(p.weather,v.week);
    const float sunrise=6+(season==1?-.75f:season==3?1.f:0);
    const float angle=(hour-sunrise)*pi/(24-2*sunrise);
    const float altitude=std::sin(angle);
    const float daylight=std::max(0.f,std::min(1.f,(altitude+.10f)*4.1f));
    const float clear=weather==1?1.f:weather==3?.37f:.64f;
    const V3 light=normalize({-.82f-std::cos(angle)*.37f,.5f+std::cos(angle)*1.26f,
                    std::max(.26f,altitude)*(season==3?.76f:1.36f)});
    const V4 camera={(v.area.x+cam.x*kx-v.clip.x)/v.clip.w,(v.area.y+cam.y*ky-v.clip.y)/v.clip.h,
                     cam.k*kx/v.clip.w,cam.k*ky/v.clip.h};
    reset=!valid || changed || reallocate || std::abs(t0-lastTime)>1.f ||
          std::abs(u.camera.z-camera.z)>.000001f || std::abs(camera.x-u.camera.x)>.16f ||
          std::abs(camera.y-u.camera.y)>.16f || u.world.w!=float(weather) ||
          u.quality.y!=p.reflections || std::abs(u.sky.w-daylight)>.08f;
    if(reset) counter=0;
    const int index=(counter%32)+1;
    const float jx=halton(index,2)-.5f,jy=halton(index,3)-.5f;
    u.oldCamera=reset?camera:u.camera;u.camera=camera;
    u.temporal={jx,jy,reset?jx:u.temporal.x,reset?jy:u.temporal.y};
    u.sun={light.x,light.y,light.z,daylight*clear};
    u.sky={.074f+daylight*.44f,.119f+daylight*.53f,.22f+daylight*.64f,daylight};
    u.world={t0,reset?t0:lastTime,float(season),float(weather)};
    u.quality={float(p.detail),float(p.reflections),float(mode.light),float(counter%1024)};
    u.size={float(mode.width),float(mode.height),float(mode.outW),float(mode.outH)};
    u.player={float(map.highlight+1),float(map.where),radiusFor(map.where),float(mode.shadow)};
    u.passInfo={reset?1.f:0.f,float(mode.filter),t.hdr?1.f:0.f,float(p.activity)};
    t.instances=int(mesh.objects);
    valid=true;lastTime=t0;
    t.warming=counter<(mode.light>2?28:12);
    counter=counter==1048575?1024:counter+1;
    report(f,t);
}
void Scene::report(const Frame&,Telemetry& t) {
    t.internalW=mode.width;t.internalH=mode.height;
    const char* names[]={"自动","时域抗锯齿","DLSS","FSR","XeSS","MetalFX"};
    const char* lights[]={"自动","常规光照","光线追踪","路径追踪"};
    t.scaler=mode.filter==1 && mode.width!=mode.outW?"时域缩放":names[mode.filter];
    t.lighting=lights[mode.light];
    if(mode.guided) t.scaler="DLSS + RR";
}
}} // namespace gui::gfx
