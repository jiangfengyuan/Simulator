#include "chronicle.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace world { namespace chronicle {
void shocks(Conditions&,int,int,int,bool);
namespace {
struct Reading {
    int id,year,persons,counted,transport,internet,school,mobile;
    const char *scope,*source;
};
struct Mark {
    int id,from,kinds;
    const char *precision,*axis,*description,*sources;
};
struct Benchmark {int id,days,foreignDays,steps,db,iab;};
struct Municipal {int id,since,days;const char* source;};
#include "metrics.inc"
struct OldScales { Amount values[sizeof(Years)/sizeof(Years[0])]; };
#include "money.inc"

const Reading& reference(int id,int year) {
    const auto* past=std::upper_bound(std::begin(readings),std::end(readings),std::max(1920,year),
        [id](int y,const Reading& r){return id<r.id || (id==r.id && y<r.year);});
    return *(past-1); // each id has a row in 1920, even without observations
}
const Mark* firstMark(int id) {
    return std::lower_bound(std::begin(marks),std::end(marks),id,
        [](const Mark& a,int n){return a.id<n;});
}
const Benchmark* survey(int id) {
    const auto* r=std::lower_bound(std::begin(samples),std::end(samples),id,
        [](const Benchmark& a,int n){return a.id<n;});
    return r!=std::end(samples) && r->id==id?r:nullptr;
}
int localRegistration(int id,int date,int kind,const char*& source) {
    if(kind!=Retail && kind!=Wholesale && kind!=Factory) return 0;
    // Use a municipal case only for twelve months following the observed
    // month. A historic case remains visible after its operational window.
    for(const auto& a:localSamples) if(a.id==id && a.since<=date && date<a.since+10000) {
        source=a.source;
        return a.days;
    }
    const auto* r=survey(id);
    if(!r || !r->days || date<20090601 || date>=20100601) return 0;
    source="DB10";
    return r->days;
}
std::string eventText(const Change& c,int d,bool verbose) {
    const bool later=c.from>d;
    const std::string tag=later?"已公布 · 待生效 ":std::strlen(c.observed)<10?"期间记录 ":"生效 ";
    std::string text=tag+c.observed+"　"+c.fact;
    if(verbose) {
        if(c.published && c.published<c.from) text+="　公布 "+civil(c.published);
        if(std::strlen(c.observed)<10) text+="　模型起算 "+civil(c.from);
        text+="　"+std::string(c.effect);
        if(!later && (c.reach || c.credit || c.delay || c.talent)) {
            text+=c.until<=d?"（冲击已结束）":"（冲击生效中）";
        }
    }
    return text+" ["+c.sources+"]";
}
}

Amount v1Scale(int id,int year) {
    city(id);
    const auto* k=std::find(std::begin(Years),std::end(Years),year);
    return k==std::end(Years)?0:oldScales[id-1].values[k-std::begin(Years)];
}

const UnitPeriod& accountingUnit(int id,Tick t) {
    city(id);
    const auto* after=std::upper_bound(std::begin(unitPeriods),std::end(unitPeriods),
        std::max(19000101,dayKey(t)),[id](int d,const UnitPeriod& a) {
            return id<a.id || (id==a.id && d<a.since);
        });
    return *(after-1);
}

Conditions conditions(int id,Tick t,int kind,bool explain) {
    const auto& place=city(id); // validate before reading compact tables
    const int key=dayKey(t);
    const auto& r=reference(place.id,key/10000);
    Conditions m;
    if(auto* e=era(id,t)) {
        if(e->category!=1) {
            m.scaleCap=0;
            if(explain) m.drivers=e->detail;
            return m;
        }
        m.scaleCap=1;
    }
    m.people=r.persons; m.counted=r.counted;
    m.populationScope=r.scope; m.populationSource=r.source;
    m.transport=r.transport; m.internet=r.internet;
    // Prior-year regional education and connectivity influence capability;
    // missing means no adjustment. They never count as a local licence.
    if(r.school>=0) m.talent+=bounded((r.school-55)/10,-4,5);
    if(kind==Software || kind==Telecom || kind==Research) {
        if(r.internet>=0) m.reach+=bounded((r.internet-15)/5,-3,10);
        if(r.mobile>=0 && kind==Telecom) m.talent+=bounded(r.mobile/25,0,5);
    }
    for(auto* e=firstMark(id);e!=std::end(marks) && e->id==id && e->from<=key;++e) {
        // Industry learning fades. A dated fact never implies an industry
        // was in the city before the reference period.
        if(kind<0 || kind>=RouteCount || !(e->kinds&(1<<kind))) continue;
        const int age=key/10000-e->from/10000;
        if(age>=25) continue;
        m.cluster=std::min(18,m.cluster+(age<10?9:4));
        if(explain) m.drivers+=std::string(e->description)+" ["+e->sources+"]  ";
    }
    m.openDays=localRegistration(id,key,kind,m.openSource);
    shocks(m,id,key,kind,explain);
    return m;
}

std::vector<std::string> history(int id,Tick t,int kind,bool verbose) {
    const auto d=dayKey(t);
    std::vector<std::pair<int,std::string>> entries;
    for(auto* e=firstMark(id);e!=std::end(marks) && e->id==id && e->from<=d;++e) {
        auto label=std::string(e->precision)+"　"+e->axis+" · "+e->description+" ["+e->sources+"]";
        if(verbose && std::strlen(e->precision)<10) label+="　模型起算 "+civil(e->from);
        entries.emplace_back(e->from,std::move(label));
    }
    for(auto* c:timeline(id,t,kind))
        entries.emplace_back(c->from>d?c->published:c->from,eventText(*c,d,verbose));
    std::stable_sort(entries.begin(),entries.end(),
        [](const std::pair<int,std::string>& a,const std::pair<int,std::string>& b) {
            return a.first>b.first;
        });
    std::vector<std::string> lines;
    if(d>20241231) lines.push_back("2024 年之后为模型演进，资料截点后的制度沿用为假设。");
    for(const auto& e:entries) lines.push_back(e.second);
    if(lines.empty()) lines.push_back("尚无可列出的当期或更早事件。");
    return lines;
}
int processingDays(int id,Tick t,int kind,bool foreign) {
    const int d=dayKey(t);
    const char* source="";
    if(!foreign) return localRegistration(id,d,kind,source);
    const auto* b=survey(id);
    // IAB uses metropolitan Manila, not a City of Manila filing time.
    if(!b || d<20090601 || d>=20100601 || id==69) return 0;
    return kind==Factory?b->foreignDays:0;
}
} } // namespace world::chronicle
