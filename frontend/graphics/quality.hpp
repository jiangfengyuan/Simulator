#pragma once
#include "preferences.hpp"

namespace gui { namespace gfx {

// Requested settings are never used as a working buffer. Device changes,
// budget decisions and SDK failures only affect the current frame.
// A driver refresh does not erase the local calibration. Never use a
// measurement taken on a different backend or GPU as the initial grade.
inline int deviceCode(const GraphicsCapabilities& c) {
    unsigned h=2166136261u;
    for(unsigned char b:c.api) h=(h^b)*16777619u;
    for(unsigned char b:c.gpu) h=(h^b)*16777619u;
    return 1+int(h%999999999u);
}
inline int measuredGrade(const Preferences& p,const GraphicsCapabilities& c) {
    return p.measured && p.device==deviceCode(c)?p.measured:0;
}
inline int recommendedGrade(const GraphicsCapabilities& c) {
    const auto has=[&](const char* fragment){return c.gpu.find(fragment)!=std::string::npos;};
    const float mb=c.memoryMiB;
    if(mb>0 && mb<2800) return 1;
    if(c.uma && !c.fastRay) return mb>=5500?3:2;
    if(!c.ray) return mb>=5000?3:2;
    if(has("RTX 20") || has("RX 6") || (has("RX 7") && mb<7500)) return mb>=5300?3:2;
    if(has("RTX 30") || has("Arc") || (mb>0 && mb<7500)) return 3;
    return (c.fastRay || has("RTX 40") || has("RTX 50") || has("RX 9") || mb>=9000)?4:3;
}

inline const char* gradeName(int index) {
    const char* labels[]={"设备推荐","低","中","高","极高","极致"};
    return labels[index];
}
inline const char* upscaleName(int index) {
    const char* labels[]={"自动","超级性能","性能","平衡","质量","原生"};
    return labels[index];
}

struct ResolvedGraphicsSettings : Preferences {
    int grade=0,upscale=0,step=0;
    bool guided=false;
};
struct QualityController {
    unsigned key=0;
    int samples=0,level=0;
    float gpuMean=0;
    int update(const Preferences& p,const Telemetry& t,bool valid) {
        const auto config=p.qualityKey();
        if(key!=config) {key=config;samples=level=0;gpuMean=0;}
        else if(valid && t.gpuTime>.05f && t.gpuTime<150) {
            gpuMean=gpuMean==0?t.gpuTime:gpuMean*.94f+t.gpuTime*.06f;
            ++samples;
            const bool pressure=t.caps.memoryMiB>0 && t.caps.usedMiB>t.caps.memoryMiB*.88f;
            const float target=1000.f/p.budget(t.lightingMode);
            // Do not sacrifice GPU quality because the CPU is busy or the app is capped.
            if(samples>=86 && (pressure || (gpuMean>target*1.10f && t.cpuTime<gpuMean)) && level<3)
                {++level;samples=0;}
            if(samples>=221 && gpuMean<target*.64f && !pressure && level>0)
                {--level;samples=0;}
        }
        return level;
    }
};

inline ResolvedGraphicsSettings resolveGraphics(const Preferences& p,Telemetry& t,int step) {
    ResolvedGraphicsSettings r;
    static_cast<Preferences&>(r)=p;
    auto& c=t.caps;
    if(!c.recommended) c.recommended=recommendedGrade(c);
    const int calibration=measuredGrade(p,c);
    const int grade=p.preset?p.preset:(calibration?calibration:c.recommended);
    r.grade=grade;r.step=step;
    const bool fast=p.priority==int(Priority::Speed);
    const bool lit=p.priority==int(Priority::Lighting);
    const bool protect=grade==5;
    const bool canAutoRay=c.ray && (!c.uma || c.fastRay);
    if(!r.light) {
        r.light=fast || !canAutoRay || grade<3?1:grade==5 || (lit && grade>=4)?3:2;
        if(step>=2 && !protect) r.light=lit?std::min(r.light,2):1;
        if(step>=3 && !protect && !lit) r.light=1;
    }
    if(!c.ray && r.light>1) {r.light=1;t.notes+="光线查询不可用，本次采用常规光照。";}
    if(r.light!=3 || !c.fullPath) r.fullPath=0;
    if(p.fullPath && !r.fullPath) t.notes+="当前系统不支持全路径追踪。";
    if(!r.rt) r.rt=std::max(1,grade-2-(step>=1 && !protect?1:0));
    if(!r.pt) r.pt=protect?2:1;
    if(r.detail==5) r.detail=grade-1;
    if(r.activity==3) r.activity=std::min(2,grade-1);
    if(r.shadow==5) r.shadow=std::max(0,grade-1-(fast?1:0)-(step>=2 && !protect?1:0));
    if(r.reflections==2) r.reflections=grade>1?1:0;
    if(!r.reflectQuality) r.reflectQuality=r.rt;
    if(!r.lod) r.lod=std::min(3,grade);
    if(!r.vegetation) r.vegetation=std::min(3,grade);
    if(!r.materials) r.materials=std::min(3,grade);
    if(!r.texture) r.texture=std::min(3,grade);
    if(!r.ao) r.ao=grade<=1?1:r.rt>=2?3:2;
    if(!r.soft) r.soft=grade<=1?1:r.rt>=2?3:2;
    if(!r.contact) r.contact=grade<=1?1:grade>=4?3:2;
    if(!r.local) r.local=grade<=1?1:grade>=4?3:2;
    if(!r.rayRange) r.rayRange=r.rt;
    if(!r.bounces) r.bounces=(r.pt==2 || r.fullPath)?4:2;
    if(!r.accumulation) r.accumulation=(r.pt==2 || r.fullPath)?4:2;
    if(!r.sampling) r.sampling=protect || r.fullPath || (r.light==2 && r.rt>=3) ||
        (r.light==3 && r.pt==2)?3:fast || step>=1 || grade<3?1:2;
    if(!r.bloom) r.bloom=grade>=4?2:1;
    if(!r.filter) {
        r.filter=1;
        if(p.neural) {
            if(p.dlss && c.filters[2]) r.filter=2;
            else if(c.preferredFilter!=1 && c.filters[c.preferredFilter]) r.filter=c.preferredFilter;
            else for(int i:{2,5,3,4}) if(c.filters[i]) {r.filter=i;break;}
        }
    }
    if(!c.filters[r.filter]) {r.filter=1;t.notes+="所选重建器不可用，本次采用本地时域抗锯齿。";}
    r.upscale=r.filter==2?p.dlss:r.filter>2 && p.scale?p.scale+1:0;
    if(!r.upscale) {
        r.upscale=(p.filter==1 || (!fast && !lit))?5:std::max(2,(fast?3:4)-step);
    }
    r.guided=c.reconstruction && r.light>1 && r.filter==2 &&
        (r.rr==2 || (!r.rr && p.neural && lit));
    if(p.rr==2 && !r.guided) t.notes+="光线重建需要可用的 DLSS 和光追照明。";
    t.quality=grade;t.rtLevel=r.rt;t.ptLevel=r.pt;t.upscale=r.upscale;t.autoStep=step;t.lightingMode=r.light;
    return r;
}
}} // namespace gui::gfx
