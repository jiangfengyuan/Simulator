#pragma once
#include "preferences.hpp"

namespace gui { namespace gfx {

// Allow for the memory reserved by the OS and firmware. An unknown
// capacity is not a reason to reject hardware or rewrite user settings.
inline bool smallSystem(const GraphicsCapabilities& c) {
    return c.systemMiB>0 && c.systemMiB<=9216;
}
inline bool limitedCache(const GraphicsCapabilities& c) {
    return smallSystem(c) || (c.uma && c.systemMiB>0 && c.systemMiB<14336);
}

// Requested settings are never used as a working buffer. Device changes,
// budget decisions and SDK failures only affect the current frame.
// A driver refresh does not erase the local calibration. Never use a
// measurement taken on a different backend or GPU as the initial grade.
inline int deviceCode(const GraphicsCapabilities& c) {
    unsigned h=2166136261u;
    for(unsigned char b:c.api) h=(h^b)*16777619u;
    for(unsigned char b:c.gpu) h=(h^b)*16777619u;
    // Keep desktop measurements stable when only the live budget changes.
    if(limitedCache(c)) h=(h^8u)*16777619u;
    if(c.armNvidia) h=(h^64u)*16777619u;
    return 1+int(h%999999999u);
}
inline int measuredGrade(const Preferences& p,const GraphicsCapabilities& c) {
    return p.measured && p.device==deviceCode(c)?p.measured:0;
}
inline int recommendedGrade(const GraphicsCapabilities& c) {
    const auto has=[&](const char* fragment){return c.gpu.find(fragment)!=std::string::npos;};
    // The current DXGI budget or the recommended working set on Metal is
    // a stronger limit than the VRAM printed on the box. Driver support
    // always wins over the product family name.
    const float mb=c.memoryMiB;
    if(mb>0 && mb<2800) return 1;
    // X Plus and faster Snapdragon machines may report the same GPU.
    // Match the CPU as well as the integrated adapter. Keep explicit
    // preferences and a player's measured grade above this first-run hint.
    if(c.uma && has("Adreno") &&
       (c.cpu.find("X Plus")!=std::string::npos || c.cpu.find("X1P")!=std::string::npos)) return 1;
    if((mb>0 && mb<5000) || limitedCache(c)) return 2;
    // Polaris and Maxwell should not jump to High on the strength of
    // memory size alone. M1 and M2 Pro have distinct raster budgets.
    if(has("GTX 970") || has("RX 480") || has("RX 470")) return 2;
    if(c.uma && (c.gpu=="Apple M1" || c.gpu=="Apple M2")) return 2;
    // Reserve headroom for the OS and the simulation on 32 GiB Spark systems.
    if(c.armNvidia && c.uma && (c.systemMiB<=32768 || mb<10500)) return 3;
    if(!c.ray || (c.uma && !c.fastRay)) return mb>=5500?3:2;
    if(has("RTX 20") || has("RTX 30") || has("RX 6") || has("Arc") ||
       (has("RX 7") && mb<13500) || mb<7500) return 3;
    if(c.uma && has("Apple") && !has("Pro") && !has("Max") && !has("Ultra") && mb<13000) return 3;
    return (c.fastRay || has("RTX 40") || has("RTX 50") || has("RX 9") || mb>=9000)?4:3;
}
inline bool automaticReconstruction(const Preferences& p,const GraphicsCapabilities& c,
                                    int grade,int upscale,int step) {
    // Extra albedo, normal and distance buffers plus inference at native
    // resolution are expensive. Drop only automatic RR under load. Manual
    // DLAA and manual RR remain independent, even on an older RTX adapter.
    if(!p.neural || p.priority!=int(Priority::Lighting) || step || grade<4 || limitedCache(c)) return false;
    if(c.memoryMiB>0 && c.memoryMiB<8100) return false;
    if(c.gpu.find("RTX 20")!=std::string::npos || c.gpu.find("RTX 30")!=std::string::npos)
        return false;
    return upscale!=5 || (grade==5 && c.memoryMiB>=14000);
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
    int samples=0,level=0,backoff=0;
    int recovered=0;
    float gpuMean=0;
    int update(const Preferences& p,const Telemetry& t,bool valid) {
        const auto config=p.qualityKey();
        if(key!=config) {key=config;samples=level=backoff=recovered=0;gpuMean=0;}
        else if(valid && t.gpuTime>.05f && std::isfinite(t.gpuTime)) {
            // Bound a single unusually long upload, but respond to sustained
            // sub-7 FPS loads on machines without fast ray hardware.
            const float ms=std::min(160.f,t.gpuTime);
            gpuMean=gpuMean==0?ms:gpuMean*.94f+ms*.06f;
            if(recovered) --recovered;
            ++samples;
            const bool pressure=t.caps.memoryMiB>0 && t.caps.usedMiB>t.caps.memoryMiB*.88f;
            const float target=1000.f/p.budget(t.lightingMode);
            // Do not sacrifice GPU quality because the CPU is busy or the app is capped.
            if(samples>=86 && (pressure || (gpuMean>target*1.10f && t.cpuTime<gpuMean)) && level<3)
            {
                // If restoring the previous tier immediately overloaded the GPU
                // (e.g. DLAA + RR), avoid repeatedly rebuilding vendor contexts.
                if(recovered) backoff=std::min(5,backoff+1);
                ++level;samples=0;recovered=0;
            }
            if(samples>=(221<<backoff) && gpuMean<target*.64f && !pressure && level>0) {
                --level;samples=0;recovered=172;
            }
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
    const bool canAutoRay=c.ray && (!c.uma || c.fastRay) && !smallSystem(c);
    if(!r.light) {
        r.light=fast || !canAutoRay || grade<3?1:grade==5 || (lit && grade>=4)?3:2;
        if(step>=2 && !protect) r.light=lit?std::min(r.light,2):1;
        if(step>=3 && !protect && !lit) r.light=1;
    }
    if(!c.ray && r.light>1) {r.light=1;t.notes+="光线查询不可用，本次采用常规光照。";}
    if(r.light!=3 || !c.fullPath) r.fullPath=0;
    if(p.fullPath && !r.fullPath) t.notes+="当前系统不支持全路径追踪。";
    if(!r.rt) r.rt=std::max(1,grade-2-(step>=1 && !protect?1:0));
    if(!r.pt) r.pt=protect || r.fullPath?2:1;
    if(r.detail==5) r.detail=grade-1;
    const bool trim=step>=2 && !protect;
    if(r.activity==3) r.activity=std::max(0,std::min(2,grade-1)-(trim?1:0));
    if(r.shadow==5) r.shadow=std::max(0,grade-1-(fast?1:0)-(step>=2 && !protect?1:0));
    if(r.reflections==2) r.reflections=r.light>1 || (grade>1 && !(step>=3 && grade<=2))?1:0;
    if(!r.reflectQuality) r.reflectQuality=r.rt;
    if(!r.lod) r.lod=std::min(3,grade);
    if(!r.vegetation) r.vegetation=std::max(1,std::min(3,grade)-(trim?1:0));
    if(!r.materials) r.materials=std::min(3,grade);
    if(!r.texture) r.texture=std::min(3,grade);
    if(!r.ao) r.ao=grade<=1?1:r.rt>=2?3:2;
    // Manual RT on a Low template should still trace shadows and glossy
    // surfaces. Respect explicit overrides, including switching both off.
    if(!r.soft) r.soft=grade<=1 && r.light==1?1:r.rt>=2?3:2;
    if(!r.contact) r.contact=grade<=1?1:grade>=4?3:2;
    if(!r.local) r.local=grade<=1?1:(r.light==2?r.rt>=2:grade>=4)?3:2;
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
    const bool unavailable=!c.filters[r.filter];
    if(unavailable) {r.filter=1;t.notes+="所选重建器不可用，本次采用本地时域抗锯齿。";}
    r.upscale=r.filter==2?p.dlss:r.filter>2 && p.scale?p.scale+1:0;
    if(!r.upscale) {
        r.upscale=(unavailable || p.filter==1 || (!fast && !lit))?5:std::max(2,(fast?3:4)-step);
    }
    r.guided=c.reconstruction && r.light>1 && r.filter==2 &&
        (r.rr==2 || (!r.rr && automaticReconstruction(p,c,grade,r.upscale,step)));
    if(p.rr==2 && !r.guided) t.notes+="光线重建需要可用的 DLSS 和光追照明。";
    t.quality=grade;t.rtLevel=r.rt;t.ptLevel=r.pt;t.upscale=r.upscale;t.autoStep=step;t.lightingMode=r.light;
    return r;
}
}} // namespace gui::gfx
