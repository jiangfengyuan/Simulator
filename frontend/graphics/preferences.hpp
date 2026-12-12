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
enum class Filter { Auto, Native, DLSS, FSR, XeSS, MetalFX };
struct Preferences : storage::DisplayConfig {
    int target() const {
        constexpr int hz[]={0,30,60,90,120,144};
        return cap ? hz[cap] : priority==int(Priority::Speed)?120:60;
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
    const char* n[]={"随季节","晴朗","薄雾","小雨","降雪"};return n[sky];
}
struct GraphicsCapabilities {
    std::string gpu,cpu,driver,api,reason;
    bool native=false,ray=false,uma=false,hdr=false,reflex=false,reconstruction=false;
    std::array<bool,6> filters{{true,true,false,false,false,false}};
    std::array<bool,6> generators{};
    float memoryMiB=0,usedMiB=-1;
    int preferredFilter=1,maxMultiplier=2;
    unsigned physical=0,logical=0,workers=0,largestL3=0;
};
struct Telemetry {
    GraphicsCapabilities caps;
    std::string lighting="常规光照",scaler="原生",generation="关",notes;
    float submitTime=0; // CPU time recording, waiting and presenting (not GPU time).
    float renderFps=0,displayFps=0,cpuTime=0,gpuTime=0,p95=0,low=0;
    int outputW=0,outputH=0,internalW=0,internalH=0,draws=0,instances=0;
    // Adjacent timestamps on the direct queue, independent of SDK Present.
    using PhaseTimes=std::array<float,6>;
    PhaseTimes phases{};
    bool phaseTimesValid=false;
    std::array<float,100> graph{};
    int head=0;
    bool hdr=false;
    int presented=1;
    bool warming=false;
};
} // namespace gfx
} // namespace gui
