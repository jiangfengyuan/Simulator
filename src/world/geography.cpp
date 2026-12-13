#include "catalog.hpp"
#include "../chronicle/chronicle.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace world {
namespace {
const City gazetteer[] = {
#include "cities.inc"
};
static_assert(sizeof(gazetteer)/sizeof(City)==CityCount,"Check the directory and its supplement");
std::string normalize(std::string v) {
    for(auto& c:v) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    return v;
}
bool regionalAlias(int id,const std::string& name) {
    return (id==28 && name=="中国香港") || (id==29 && name=="中国澳门") ||
           (id==30 && name=="中国台北");
}
}
const City& city(int id) {
    if(id<1 || id>CityCount) throw std::out_of_range("未收录的城市");
    return gazetteer[id-1];
}
const char* continent(int id) {
    static const char* names[]={"亚洲","欧洲","北美洲","南美洲","非洲","大洋洲"};
    return id>=0 && id<6 ? names[id] : "全球";
}
std::vector<int> search(const std::string& text,int area,const std::string& iso) {
    std::vector<int> found;
    const auto value=normalize(text);
    for(const auto& c:gazetteer) {
        if((area>=0 && c.continent!=area) || (!iso.empty() && iso!=c.iso)) continue;
        const auto all=std::string(c.region)+c.name+" "+c.english+" "+c.iso;
        if(value.empty() || value=="全部" || normalize(all).find(value)!=std::string::npos ||
           ((value=="首期" || value=="首发") && !chronicle::reserved(c.id)) ||
           ((value=="预留" || value=="dlc") && chronicle::reserved(c.id)) ||
           (value.size()>=6 && normalize(chronicle::selection(c.id)).find(value)!=std::string::npos) ||
           std::to_string(c.id)==value || regionalAlias(c.id,value) || chronicle::alias(c.id,value,false)) found.push_back(c.id);
    }
    return found;
}
int findCity(const std::string& text) {
    if(text.empty()) return 0;
    int id=0;
    const auto value=normalize(text);
    for(const auto& c:gazetteer) {
        if(value==std::to_string(c.id) || value==c.name || value==normalize(c.english) ||
           value==normalize(std::string(c.iso)+"/"+c.name) || value==std::string(c.region)+c.name ||
           regionalAlias(c.id,value) || chronicle::alias(c.id,value,true)) {
            if(id) return 0; // ambiguous name: never silently pick the wrong market
            id=c.id;
        }
    }
    return id;
}
int distanceKm(int from,int to) {
    if(from==to) return 0;
    // Integer equirectangular approximation, including the antimeridian.
    const auto &a=city(from),&b=city(to);
    const int lat=std::abs(a.lat-b.lat);
    const int lon=std::abs(a.lon-b.lon);
    const int mid=std::abs(a.lat+b.lat)/2;
    const int cosine=1000-int(ratio(mid,mid*5LL,32400000LL+Amount(mid)*mid/1000));
    const int dx=int(ratio(std::min(lon,360000-lon),cosine,1000));
    const auto square=Amount(dx)*dx+Amount(lat)*lat;
    int lo=0,hi=255000;
    while(lo+1<hi) {
        int m=(lo+hi)/2;
        if(Amount(m)*m<=square) lo=m; else hi=m;
    }
    return bounded(int(ratio(lo,111,1000)),1,20015);
}
const char* cityName(int id,Tick t) {return chronicle::historicalName(id,t);}
const char* marketName(int id,Tick t) {return chronicle::historicalMarket(id,t);}
bool sameMarket(int a,int b,Tick t) {
    return std::strcmp(chronicle::marketKey(a,t),chronicle::marketKey(b,t))==0;
}

std::string cityStatus(int id,Tick now) {
    if(id<1 || id>CityCount) return "请指定名录中的城市编号";
    if(chronicle::reserved(id)) return chronicle::selection(id);
    // A settlement continues to exist during a restriction. A date with
    // missing evidence is not a legal closure of an existing business.
    const auto reason=chronicle::restriction(id,now,Retail);
    if(!reason.empty() && chronicle::settled(id,now)) {
        for(int k=0;k<RouteCount;++k)
            if(chronicle::restriction(id,now,k).empty()) return {};
    }
    return reason;
}
std::string eligibility(int id,Tick now,int k,const Path&) {
    return chronicle::denial(chronicle::evaluate(id,id,now,k,chronicle::Action::Local));
}
const char* form(int id,Tick t,int kind,bool licensed) {
    if(highBarrier(kind) && licensed) return "获准专营企业";
    return chronicle::evaluate(id,id,t,kind,chronicle::Action::Local).form;
}
std::string tradeStatus(int home,int target,Tick t,int k) {
    return chronicle::denial(chronicle::trade(home,target,t,k));
}
static std::string opening(const ScenarioSpec& spec,bool recorded) {
    if(spec.version!=DataVersion) return "数据版本不符";
    if(spec.difficulty!=Difficulty::Standard && spec.difficulty!=Difficulty::Realistic) return "经营难度无效";
    if(std::find(std::begin(Years),std::end(Years),spec.year)==std::end(Years)) return "无效起始年";
    if(!readable(spec.name,96)) return "企业名称过长或含无效字符";
    const Tick start=at(spec.year,1,1,8);
    auto error=recorded?chronicle::denial(chronicle::historicalDecision(
        spec.city,spec.city,start,spec.kind,chronicle::Action::Local)):eligibility(spec.city,start,spec.kind);
    if(!error.empty()) return error;
    if(spec.mode==Mode::Mainland && std::strcmp("CN",city(spec.city).iso)!=0) return "内地模式请选择中国内地城市";
    if(spec.mode==Mode::CrossBorder) return recorded?chronicle::denial(chronicle::historicalTrade(
        spec.city,spec.partner,start,spec.kind)):tradeStatus(spec.city,spec.partner,start,spec.kind);
    if(spec.mode!=Mode::Local && spec.mode!=Mode::Mainland) return "未知经营环境";
    return spec.partner ? "跨境伙伴需要跨国创业模式" : "";
}
std::string validateScenario(const ScenarioSpec& spec) {return opening(spec,false);}
std::string validateRecordedScenario(const ScenarioSpec& spec) {return opening(spec,true);}
} // namespace world
