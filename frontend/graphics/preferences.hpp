#pragma once
#include "../../src/display_config.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>

namespace gui {
namespace gfx {

// Configuration belongs to the local player. Nothing here is written to a campaign.
enum class Priority { Resolution, Lighting, Speed };
enum class Light { Auto, Raster, Rays, Path };
enum class UpscaleMode { Automatic, UltraPerformance, Performance, Balanced, Quality, Native };
enum class Filter { Auto, Native, DLSS, FSR, XeSS, MetalFX };
struct Preferences : storage::DisplayConfig {
    bool inspection=false,restart=false; // transient, never persisted
    int target() const {
        constexpr int hz[]={0,30,60,90,120,144,45,0};
        return cap ? hz[cap] : priority==int(Priority::Speed)?120:60;
    }
    int budget(int lighting) const {
        if(cap && target()) return target();
        return priority==int(Priority::Speed)?120:lighting==3?45:60;
    }
    void resetQuality(int level) {
        // Deliberately choosing a template replaces quality overrides only.
        preset=level;custom=0;
        light=filter=rt=pt=dlss=rr=scale=fullPath=0;
        detail=shadow=5;activity=3;reflections=2;
        sampling=bounces=accumulation=rayRange=soft=contact=local=0;
        materials=vegetation=lod=texture=ao=reflectQuality=0;
        sharpen=bloom=tone=focus=vignette=blur=0;exposure=2;neural=1;
    }
    unsigned qualityKey() const {
        unsigned h=2166136261u;
        auto copy=*this;
        copy.fields([&](const char*,int v,int,int){h=(h^unsigned(v))*16777619u;});
        return h;
    }
};

inline const char* profileName(int value) {
    const char* labels[]={"分辨率优先","光照优先","帧率至上"};
    return labels[value];
}
inline int seasonOf(int week) {return ((std::max(week,1)-1)/13)%4;}
inline float solarHour(int mode,float sec) {
    const float fixed[]={0,7,13.5f,17.6f,22};
    return mode?fixed[mode]:std::fmod(13.5f+sec*.02f,24.f);
}
inline int skyFor(int weather,int week) {
    if(weather) return weather;
    if(week<=1 || (week*1LL+1)%4!=0) return 1;
    return seasonOf(week)==3?4:seasonOf(week)==2?2:3;
}
inline const char* seasonName(int season) {
    const char* n[]={"春","夏","秋","冬"};return n[season];
}
inline const char* skyName(int sky) {
    const char* n[]={"随季节","晴朗","薄雾","小雨","降雪","雨后"};return n[sky];
}
struct GraphicsCapabilities {
    std::string gpu,cpu,driver,api,reason;
    bool native=false,ray=false,fastRay=false,fullPath=false,uma=false,hdr=false,reflex=false,reconstruction=false;
    std::array<bool,6> filters{{true,true,false,false,false,false}};
    std::array<bool,6> generators{};
    // System RAM, dedicated VRAM, and the driver's current local budget
    // have different meanings. On UMA these are never added together.
    int systemMiB=0;
    float dedicatedMiB=0,memoryMiB=0,usedMiB=-1;
    bool armNvidia=false;
    int preferredFilter=1,maxMultiplier=2;
    int recommended=0;
    unsigned physical=0,logical=0,workers=0,largestL3=0;
};
struct Telemetry {
    GraphicsCapabilities caps;
    std::string lighting="常规光照",scaler="原生",generation="关",notes;
    float submitTime=0; // CPU time recording, waiting and presenting (not GPU time).
    float renderFps=0,displayFps=0,cpuTime=0,gpuTime=0,p95=0,low=0;
    int outputW=0,outputH=0,viewportW=0,viewportH=0,internalW=0,internalH=0,draws=0,instances=0;
    // Adjacent timestamps on the direct queue, independent of SDK Present.
    using PhaseTimes=std::array<float,6>;
    PhaseTimes phases{};
    bool phaseTimesValid=false;
    std::array<float,100> graph{};
    int head=0;
    int quality=0,rtLevel=0,ptLevel=0,upscale=0,autoStep=0,lightingMode=0;
    bool hdr=false;
    int presented=1;
    bool warming=false;
};
} // namespace gfx
} // namespace gui
