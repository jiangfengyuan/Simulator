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
           shadow!=b.shadow || light!=b.light || upscale!=b.upscale || filter!=b.filter || guided!=b.guided;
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
    t.outputW=f.outW;t.outputH=f.outH;t.viewportW=t.viewportH=0;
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
    t.viewportW=mode.outW=viewport.w;t.viewportH=mode.outH=viewport.h;
    resolved=resolveGraphics(p,t,p.inspection?0:controller.update(p,t,valid));
    const auto& q=resolved;
    mode.light=q.light;mode.filter=q.filter;mode.guided=q.guided;mode.upscale=q.upscale;
    constexpr int shadows[]={768,1536,2048,3072,4096};
    mode.shadow=shadows[q.shadow];
    const float factors[]={1,1.f/3,.5f,.58f,2.f/3,1};
    mode.width=std::max(2,int(std::round(viewport.w*factors[q.upscale])));
    mode.height=std::max(2,int(std::round(viewport.h*factors[q.upscale])));
}
void Scene::loadMesh(const View& view,const Preferences& p,const GraphicsCapabilities& caps) {
    const auto wanted=sceneKey(view,p);
    auto hit=std::find_if(recent.begin(),recent.end(),[&](const Mesh& m){return m.key==wanted;});
    Mesh next;
    if(hit!=recent.end()) {next=std::move(*hit);recent.erase(hit);}
    else next=buildMesh(view,p);
    if(mesh.key) recent.push_front(std::move(mesh));
    mesh=std::move(next);
    const bool limited=caps.memoryMiB>0 && (caps.memoryMiB<5000 || caps.usedMiB>.8f*caps.memoryMiB);
    const std::size_t budget=(limitedCache(caps)?24u:limited?48u:128u)*1024*1024;
    std::size_t total=0;
    for(const auto& entry:recent) total+=entry.bytes();
    while(total>budget || recent.size()>7) {total-=recent.back().bytes();recent.pop_back();}
}
void Scene::prepare(const Frame& f,Telemetry& t) {
    if(!active) return;
    const auto& v=f.view;
    const auto& p=resolved;
    const auto map=v.map;
    changed=mesh.key!=sceneKey(v,p);
    if(changed) loadMesh(v,p,t.caps);
    reallocate=previous!=mode;
    previous=mode;
    const auto cam=cameraFor(map.where);
    const float kx=v.area.w/1280,ky=v.area.h/620;
    const float t0=v.time;
    const float hour=!f.options.clock && map.localHour>=0?map.localHour:solarHour(f.options.clock,t0);
    // Hand directions follow the displayed solar clock. Updating a shader
    // constant leaves all mesh and acceleration-structure caches valid.
    if(map.where==Place::Department && map.room==Room::Director)
        u.dial={-std::sin(hour*pi/6),std::cos(hour*pi/6),-std::sin(hour*2*pi),std::cos(hour*2*pi)};
    int season=seasonOf(v.week),weather=skyFor(f.options.weather,v.week);
    const float sunrise=6+(season==1?-.75f:season==3?1.f:0);
    const float angle=(hour-sunrise)*pi/(24-2*sunrise);
    const float altitude=std::sin(angle);
    const float daylight=std::max(0.f,std::min(1.f,(altitude+.10f)*4.1f));
    const float clear=weather==1?1.f:weather==3?.37f:weather==5?.82f:.64f;
    const V3 light=normalize({-.82f-std::cos(angle)*.37f,.5f+std::cos(angle)*1.26f,
                    std::max(.26f,altitude)*(season==3?.76f:1.36f)});
    const V4 camera={(v.area.x+cam.x*kx-v.clip.x)/v.clip.w,(v.area.y+cam.y*ky-v.clip.y)/v.clip.h,
                     cam.k*kx/v.clip.w,cam.k*ky/v.clip.h};
    const float zoomDelta=std::abs(u.camera.z-camera.z)/std::max(.000001f,camera.z);
    const float pan=std::max(std::abs(camera.x-u.camera.x),std::abs(camera.y-u.camera.y));
    const bool moving=zoomDelta>.00001f || pan>.00001f;
    reset=f.options.restart || !valid || changed || reallocate || std::abs(t0-lastTime)>1.f ||
          zoomDelta>.29f || pan>.24f || u.world.w!=float(weather) ||
          u.trace.x!=p.rt || u.trace.y!=p.pt || u.samples.w!=p.fullPath || u.samples.y!=p.bounces ||
          u.lighting.w!=p.local || u.surface.x!=p.materials || u.samples.x!=p.sampling ||
          u.lighting.x!=p.soft || u.lighting.y!=p.ao || u.lighting.z!=p.contact ||
          u.trace.z!=p.reflectQuality || u.trace.w!=p.rayRange || u.surface.y!=p.texture ||
          std::abs(u.sun.y-light.y)>.12f ||
          u.quality.y!=p.reflections || std::abs(u.sky.w-daylight)>.08f;
    if(reset) counter=0;
    still=reset || moving?0:std::min(still+1,1024);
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
    const int limits[]={16,1,16,64,256};
    const int frames=limits[p.accumulation];
    u.trace={float(p.rt),float(p.pt),float(p.reflectQuality),float(p.rayRange)};
    u.samples={float(p.sampling),float(p.bounces),float(frames),float(p.fullPath)};
    u.lighting={float(p.soft),float(p.ao),float(p.contact),float(p.local)};
    u.surface={float(p.materials),float(p.texture),float(p.lod),float(p.vegetation)};
    u.grade={std::exp2((p.exposure-2)*.5f),float(p.tone),float(p.bloom-1),float(p.sharpen)*.095f};
    u.lens={float(p.vignette),float(p.focus),float(p.blur),float(moving)};
    int lights=0;
    if(p.local>1) for(const auto& fixture:mesh.fixtures) {
        auto power=fixture.power;
        const int kind=int(power.w);
        const float gain=kind==0?1-daylight:kind==1?1-.84f*daylight:
                         kind==2?.94f-.56f*daylight:daylight*(.62f+clear*.38f)
                         +(kind==4?.095f*(1-daylight):0.f);
        if(gain<.002f) continue;
        u.sources[lights]=fixture.position;
        u.power[lights++]={power.x*gain,power.y*gain,power.z*gain,power.w};
    }
    u.historyInfo={float(still),float(mode.guided),float(p.grade),float(lights)};
    t.instances=int(mesh.objects);
    valid=true;lastTime=t0;
    t.warming=counter<(mode.light>2?std::max(28,frames):12);
    counter=counter==1048575?1024:counter+1;
    report(f,t);
}
bool Scene::updateShadow() {
    // A light-space depth pass is independent of camera jitter, pan, zoom,
    // exposure and the book width. Only reuse the exact same projection.
    if(!active || resolved.fullPath || u.sun.w<=.001f || (mode.light>=2 && u.lighting.x>=1.5f)) {
        shadowKey=0;
        return false;
    }
    const float motion=mesh.moving.empty()?0:u.world.x;
    if(shadowKey==mesh.key && shadowSize==mode.shadow && actorTime==motion &&
       shadowSun.x==u.sun.x && shadowSun.y==u.sun.y && shadowSun.z==u.sun.z) return false;
    shadowKey=mesh.key;shadowSize=mode.shadow;actorTime=motion;shadowSun=u.sun;
    return true;
}
void Scene::report(const Frame&,Telemetry& t) {
    t.internalW=mode.width;t.internalH=mode.height;
    const char* names[]={"自动","时域抗锯齿","DLSS","FSR","XeSS","MetalFX"};
    const char* lights[]={"自动","常规光照","光线追踪","路径追踪"};
    t.scaler=mode.filter==1 && mode.width!=mode.outW?"时域缩放":names[mode.filter];
    t.lighting=resolved.fullPath?"全路径追踪 · 实验":lights[mode.light];
    t.upscale=mode.upscale;
    if(mode.filter==2 && mode.upscale==5) t.scaler="DLSS · DLAA";
    else if(mode.filter>1) t.scaler+=std::string(" · ")+upscaleName(mode.upscale);
    if(mode.guided) t.scaler+=" + RR";
}
}} // namespace gui::gfx
