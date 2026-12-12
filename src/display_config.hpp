#pragma once
#include <string>

// A single allow-list for local .cfg files. Values are settings, not game
// commands. A malformed or unrelated file must not be overwritten.
namespace storage {
struct DisplayConfig {
    int priority=0,light=0,filter=0,frameGen=0,clock=0,weather=0,detail=5;
    int book=30,panels=1,shadow=5,reflections=2,vsync=1,cap=0,hdr=0,transition=1;
    // Preserve the old 0-based manual values. Auto is the last value for
    // these legacy fields, and zero for newly introduced quality fields.
    int neural=1,activity=3,multiplier=2;
    int preset=0,custom=0,rt=0,pt=0,dlss=0,scale=0,rr=0,fullPath=0;
    int sampling=0,bounces=0,accumulation=0,rayRange=0,soft=0,contact=0,local=0;
    int materials=0,vegetation=0,lod=0,texture=0,ao=0,reflectQuality=0;
    int sharpen=0,bloom=0,exposure=2,tone=0,focus=0,vignette=0,blur=0;
    int latency=0,measured=0,device=0;
    int screen=0,windowMode=0,resolution=0,refresh=0;
    template<typename F> void fields(F f) {
        f("priority",priority,0,2); f("light",light,0,3); f("filter",filter,0,5);
        f("frames",frameGen,0,2); f("solar",clock,0,4); f("weather",weather,0,5);
        f("detail",detail,0,5); f("book",book,26,42); f("panels",panels,0,1);
        f("shadow",shadow,0,5); f("reflections",reflections,0,2); f("vsync",vsync,0,1);
        f("limit",cap,0,7); f("hdr",hdr,0,1); f("transition",transition,0,1);
        f("multiplier",multiplier,2,6); f("neural",neural,0,1); f("activity",activity,0,3);
        f("preset",preset,0,5); f("custom",custom,0,1); f("rt",rt,0,3); f("pt",pt,0,2);
        f("dlss",dlss,0,5); f("scale",scale,0,4); f("rr",rr,0,2); f("fullPath",fullPath,0,1);
        f("sampling",sampling,0,3); f("bounces",bounces,0,6); f("accumulation",accumulation,0,4);
        f("rayRange",rayRange,0,3); f("soft",soft,0,3); f("contact",contact,0,3); f("local",local,0,3);
        f("materials",materials,0,3); f("vegetation",vegetation,0,3); f("lod",lod,0,3);
        f("texture",texture,0,3); f("ao",ao,0,3); f("reflectQuality",reflectQuality,0,3);
        f("sharpen",sharpen,0,4); f("bloom",bloom,0,3); f("exposure",exposure,0,4);
        f("tone",tone,0,2); f("focus",focus,0,2); f("vignette",vignette,0,2); f("blur",blur,0,2);
        f("latency",latency,0,2); f("measured",measured,0,5); f("device",device,0,999999999);
        f("screen",screen,0,16); f("windowMode",windowMode,0,2);
        f("resolution",resolution,0,8); f("refresh",refresh,0,9);
    }
    static bool valid(const std::string& key,const std::string& value) {
        if(value.empty() || value.size()>(key=="device"?9u:2u) || value.find_first_not_of("0123456789")!=std::string::npos)
            return false;
        int n=0;
        for(char digit:value) n=n*10+(digit-'0');
        bool match=false;
        DisplayConfig().fields([&](const char* k,int,int lo,int hi) {
            if(key==k && n>=lo && n<=hi) match=true;
        });
        return match;
    }
};
} // namespace storage
