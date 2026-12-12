#pragma once
#include <string>

// A single allow-list for local .cfg files. Values are settings, not game
// commands. A malformed or unrelated file must not be overwritten.
namespace storage {
struct DisplayConfig {
    int priority=0,light=0,filter=0,frameGen=0,clock=0,weather=0,detail=2;
    int book=30,panels=1,shadow=2,reflections=1,vsync=1,cap=0,hdr=0,transition=1;
    int neural=1,activity=2,multiplier=2;
    template<typename F> void fields(F f) {
        f("priority",priority,0,2); f("light",light,0,3); f("filter",filter,0,5);
        f("frames",frameGen,0,2); f("solar",clock,0,4); f("weather",weather,0,4);
        f("detail",detail,0,2); f("book",book,26,42); f("panels",panels,0,1);
        f("shadow",shadow,0,2); f("reflections",reflections,0,1); f("vsync",vsync,0,1);
        f("limit",cap,0,5); f("hdr",hdr,0,1); f("transition",transition,0,1);
        f("multiplier",multiplier,2,6); f("neural",neural,0,1); f("activity",activity,0,2);
    }
    static bool valid(const std::string& key,const std::string& value) {
        if(value.empty() || value.size()>2 || value.find_first_not_of("0123456789")!=std::string::npos)
            return false;
        const int n=value.size()==1?value[0]-'0':10*(value[0]-'0')+(value[1]-'0');
        bool match=false;
        DisplayConfig().fields([&](const char* k,int,int lo,int hi) {
            if(key==k && n>=lo && n<=hi) match=true;
        });
        return match;
    }
};
} // namespace storage
