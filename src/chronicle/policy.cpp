#include "chronicle.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>

namespace world { namespace chronicle {
namespace {
constexpr int Actions=int(Action::Count);
struct Scope {std::uint64_t bits[7]; int eu;};
struct Rule {
    int origin,target,from,until,kinds,actions;
    const char *id,*status,*form,*condition,*sources;
};
struct Identity {
    int id,start,end;
    const char *name,*market,*key,*sources;
};
struct Release {int stage; const char* selection;};
#include "policy.inc"
static_assert(sizeof(releases)/sizeof(Release)==CityCount,"Edition must cover all stable city IDs");
static_assert(CityCount==426 && RouteCount==24 && Actions==13,"Rebuild the policy catalogue");
constexpr const char* tags[]={"local","goods","services","branch","joint","stake","acquire",
                              "fx","remit","exit","licence","mandate","funding"};
constexpr const char* names[]={"本地开业","货物出口","跨境服务","新设网点","新设合资","少数参股","收购控制",
                                "贸易结算","利润汇回","退出转让","专营许可","持牌合作","投资换汇"};
bool valid(int id) {return id>0 && id<=CityCount;}
bool euAt(int id,int key) {
    const int start=unionDates[id-1];
    return start && key>=start && !(key>=20210101 && std::strcmp(city(id).iso,"GB")==0);
}
bool includes(int group,int i,int key) {
    auto& scope=scopes[group];
    const int slot=i-1;
    return (scope.bits[slot/64]&(1ULL<<(slot%64))) || (scope.eu && euAt(i,key));
}
const Era* atEra(int id,int d) {
    const auto e=std::lower_bound(std::begin(eras),std::end(eras),id,
        [](const Era& a,int n){return a.id<n;});
    for(auto a=e;a!=std::end(eras) && a->id==id;++a)
        if(a->start<=d && d<a->end) return a;
    return nullptr;
}
const Identity* firstIdentity(int id) {
    return std::lower_bound(std::begin(identities),std::end(identities),id,
        [](const Identity& a,int n){return a.id<n;});
}
const char* identity(int id,int day,const char* Identity::*field,const char* fallback) {
    for(auto* a=firstIdentity(id);a!=std::end(identities) && a->id==id;++a)
        if(a->start<=day && day<a->end && *(a->*field)) return a->*field;
    return fallback;
}
struct Lookup {
    std::array<std::array<std::vector<const Rule*>,Actions>,CityCount> rulesFor;
    std::array<std::vector<const Change*>,CityCount> changesFor;
    std::vector<int> boundaries;
    Lookup() {
        auto add=[&](int d) {if(d>=19200101 && d<=20250101) boundaries.push_back(d);};
        for(const auto& r:rules) {add(r.from);add(r.until);}
        for(const auto& c:changes) {add(c.from);add(c.published);add(c.until);}
        for(const auto& e:eras) {add(e.start);add(e.end);}
        for(const auto& i:identities) {add(i.start);add(i.end);}
        for(auto d:unionDates) add(d);
        std::sort(boundaries.begin(),boundaries.end());
        boundaries.erase(std::unique(boundaries.begin(),boundaries.end()),boundaries.end());
        for(int i=1;i<=CityCount;++i) {
            for(const auto& r:rules) {
                if(!includes(r.target,i,20200101) && !scopes[r.target].eu) continue;
                for(int a=0;a<Actions;++a) if(r.actions&(1<<a)) rulesFor[i-1][a].push_back(&r);
            }
            for(const auto& c:changes)
                if(includes(c.scope,i,c.from)) changesFor[i-1].push_back(&c);
        }
    }
};
const Lookup& index() {
    static const Lookup tables;
    return tables;
}
Decision missing(Action action) {
    static const char* gaps[]={
        "缺少该地当期允许此种经营形式的直接依据，暂不提供开业。",
        "尚无覆盖出口地、进口地和该商品的贸易依据。",
        "未核实该服务的跨境交付资格，货物通道不能替代。",
        "缺少该来源资本在目的地新设此类企业的依据。",
        "缺少该来源资本与当地合营的项目依据。",
        "未核实该股比和现有企业股权受让条件。",
        "未核实收购控制权、行业与审批条件。",
        "无法核实此方向的结算凭证或外汇路径。",
        "未核实合法收益汇回来源市场的条件。",
        "未核实该投资的股权转让或跨境清算路径。",
        "辅助服务无法证明具备专营许可，暂不开放独立专营。",
        "未核实此类持牌合作的准入条件。",
        "尚未核实投资款的汇出和入账通道。货款结算不提供资本项下许可。"};
    return {Status::Unverified,"gap","资料待核",gaps[int(action)],""};
}
Decision na(const char* text) {
    return {Status::Inapplicable,"scope","范围不适用",text,""};
}
Decision forRule(const Rule& r) {
    const auto s=*r.status=='X'?Status::Restricted:*r.status=='U'?Status::Unverified:
                 *r.status=='C'?Status::Conditional:Status::Open;
    return {s,r.id,r.form,r.condition,r.sources,r.from,r.until};
}
bool tradeAction(Action a) {return a==Action::Goods || a==Action::Services;}
Decision match(int from,int to,int key,int k,Action a) {
    const Rule *candidate=nullptr;
    for(auto* rule:index().rulesFor[to-1][int(a)]) {
        if(key<rule->from || key>=rule->until || !(rule->kinds&(1<<k)) ||
           !includes(rule->origin,from,key) || !includes(rule->target,to,key)) continue;
        if(*rule->status=='X') return forRule(*rule);
        if(!candidate) candidate=rule;
    }
    return candidate?forRule(*candidate):missing(a);
}
bool relevant(const Change& c,int kind) {
    return kind<0 || (kind<RouteCount && (c.kinds&(1<<kind)));
}
} // namespace

int dayKey(Tick t) {
    const auto d=date(t);
    return d.year*10000+d.month*100+d.day;
}
bool boundary(Tick midnight) {
    const auto& days=index().boundaries;
    return std::binary_search(days.begin(),days.end(),dayKey(midnight));
}
Tick moment(int key) {return at(key/10000,key/100%100,key%100);}
std::string civil(int key) {
    if(!key || key>=25010101) return {};
    const std::string value=std::to_string(key);
    return value.substr(0,4)+"-"+value.substr(4,2)+"-"+value.substr(6,2);
}
const char* actionName(Action action) {
    return int(action)<0 || int(action)>=Actions?"未知操作":names[int(action)];
}
const char* statusName(Status status) {
    switch(status) {
        case Status::Open:return "可办理";
        case Status::Conditional:return "有条件";
        case Status::Restricted:return "历史受限";
        case Status::Unverified:return "资料待核";
        case Status::Unsettled:return "尚未形成";
        case Status::Reserved:return "版本预留";
        default:return "范围不符";
    }
}
Action actionKey(const std::string& name) {
    for(int i=0;i<Actions;++i) if(name==tags[i] || name==names[i]) return Action(i);
    return Action::Count;
}
std::string Decision::reason() const {
    const std::string label=statusName(status);
    return label+(label==form?"":" · "+std::string(form))+"　"+condition+
           (*sources?std::string(" [")+sources+"]":"");
}
std::string denial(const Decision& decision) {return decision.allowed()?std::string():decision.reason();}
bool member(int id,Tick t) {return valid(id) && euAt(id,dayKey(t));}
const Era* era(int id,Tick t) {return atEra(id,dayKey(t));}
const char* marketKey(int id,Tick t) {
    return identity(id,dayKey(t),&Identity::key,city(id).iso);
}
const char* historicalName(int id,Tick t) {
    const int key=dayKey(t);
    if(auto* e=atEra(id,key)) return e->name;
    return identity(id,key,&Identity::name,city(id).name);
}
const char* historicalMarket(int id,Tick t) {
    return identity(id,dayKey(t),&Identity::market,city(id).region);
}
bool alias(int id,const std::string& name,bool exact) {
    if(name.empty()) return false;
    auto matches=[&](const char* s) {
        return *s && (exact?name==s:std::strstr(s,name.c_str())!=nullptr);
    };
    for(auto* a=firstIdentity(id);a!=std::end(identities) && a->id==id;++a)
        if(matches(a->name) || (!exact && matches(a->market))) return true;
    for(const auto& e:eras) if(e.id==id && matches(e.name)) return true;
    return false;
}
bool settled(int id,Tick t) {
    if(!valid(id)) return false;
    auto* e=era(id,t);
    return !e || e->category==1;
}
bool reserved(int id) {return valid(id) && releases[id-1].stage!=0;}
const char* selection(int id) {return valid(id)?releases[id-1].selection:"";}
Decision evaluate(int origin,int target,Tick t,int k,Action action) {
    if(valid(origin) && valid(target) && (reserved(origin) || reserved(target))) {
        const int id=reserved(target)?target:origin;
        return {Status::Reserved,"edition",selection(id),"本期仅开放档案查询，暂不提供新经营。",""};
    }
    return historicalDecision(origin,target,t,k,action);
}
Decision historicalDecision(int origin,int target,Tick t,int k,Action action) {
    if(!valid(origin) || !valid(target)) return na("请指定名录中的有效地点。");
    if(k<0 || k>=RouteCount || int(action)<0 || int(action)>=Actions) return na("请选择经营路线与动作。");
    const int key=dayKey(t);
    for(int id:{target,origin}) {
        auto* e=atEra(id,key);
        if(e && e->category!=1)
            return {Status::Unsettled,"place",e->name,e->detail,e->sources,e->start,e->end};
    }
    if(action==Action::Local && origin!=target) return na("本地开业以该地经营者为主体，外来资本请查设点或投资。");
    if((tradeAction(action) || action==Action::Fx || action==Action::Remit || action==Action::Funding) &&
        sameMarket(origin,target,t))
        return na("同一经营市场无需选择跨境通道。");
    if(action==Action::Goods && !shipment(k)) return na("该路线的交付属于服务，不能套用货物贸易规则。");
    if(action==Action::Services && shipment(k)) return na("该路线按货物核验，服务资格不能代替报关。");
    if((action==Action::Licence || action==Action::Mandate) && !highBarrier(k))
        return na("该路线没有独立的专营升级。");
    auto result=match(origin,target,key,k,action);
    if(result.status==Status::Restricted) return result;
    if((action==Action::Local || action==Action::Branch || action==Action::Services) &&
       key/10000<route(k).start)
        return {Status::Inapplicable,"technology","技术窗口","所选业务当时尚无可用的技术与经营形式。",""};
    return result;
}
Decision trade(int home,int partner,Tick t,int kind) {
    if(reserved(home) || reserved(partner)) return evaluate(home,partner,t,kind,Action::Goods);
    return historicalTrade(home,partner,t,kind);
}
Decision historicalTrade(int home,int partner,Tick t,int kind) {
    if(kind<0 || kind>=RouteCount) return na("请选择有效路线。");
    // Retail imports stock; other routes sell from the selected unit.
    const auto op=shipment(kind)?Action::Goods:Action::Services;
    const int from=kind==Retail?partner:home;
    const int to=kind==Retail?home:partner;
    auto routeGate=historicalDecision(from,to,t,kind,op);
    if(!routeGate.allowed()) return routeGate;
    auto exchange=historicalDecision(from,to,t,kind,Action::Fx);
    return exchange.allowed()?routeGate:exchange;
}
std::string restriction(int id,Tick t,int k) {
    auto d=evaluate(id,id,t,k,Action::Local);
    return d.status==Status::Restricted || d.status==Status::Unsettled?d.reason():"";
}
std::string formName(int id,Tick t,int k) {return evaluate(id,id,t,k,Action::Local).form;}

std::vector<const Change*> timeline(int id,Tick t,int kind,bool announced) {
    const int today=dayKey(t);
    std::vector<const Change*> result;
    if(!valid(id)) return result;
    for(auto* c:index().changesFor[id-1]) {
        if(c->from>today && !(announced && c->published && c->published<=today)) continue;
        if(relevant(*c,kind)) result.push_back(c);
    }
    return result;
}
std::vector<const Change*> changesOn(int id,Tick t,int kind,bool announced) {
    const int today=dayKey(t);
    std::vector<const Change*> result;
    if(!valid(id)) return result;
    for(auto* c:index().changesFor[id-1])
        if((c->from==today || (announced && c->published==today)) && relevant(*c,kind))
            result.push_back(c);
    return result;
}
void shocks(Conditions& m,int id,int when,int kind,bool explain) {
    for(auto* c:index().changesFor[id-1]) {
        if(c->from>when) break;
        if(c->until<=when || !relevant(*c,kind)) continue;
        m.reach+=c->reach; m.credit+=c->credit; m.delay+=c->delay; m.talent+=c->talent;
        if(explain && (c->reach || c->credit || c->delay || c->talent))
            m.drivers+=std::string(c->fact)+" ["+c->sources+"]  ";
    }
    m.reach=bounded(m.reach,-25,25);
    m.credit=bounded(m.credit,-300,350);
    m.delay=bounded(m.delay,-12,72);
}
} } // namespace world::chronicle
