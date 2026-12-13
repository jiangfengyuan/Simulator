#include "chronicle.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <stdexcept>

namespace world { namespace chronicle {
namespace {
#include "snapshots.inc"
constexpr int periods=sizeof(Years)/sizeof(Years[0]);
static_assert(sizeof(snapshots)/sizeof(*snapshots)==CityCount*periods,"Missing historical starting point");
const char* axes[]={"社会历史","经济金融","政治制度","文化教育","技术交通","人口口径"};
std::string amount(int n) {
    auto v=std::to_string(n);
    for(int p=int(v.size())-3;p>0;p-=3) v.insert(std::size_t(p),",");
    return v;
}
std::string codeOf(const Decision& a,int today) {
    std::string text=a.reason();
    if(a.begin && a.begin<=today) text+="　模型起算 "+civil(a.begin);
    return text;
}
}
const Dossier& snapshot(int id,Tick t) {
    city(id);
    const int y=date(t).year;
    int offset=0;
    while(offset+1<periods && Years[offset+1]<=y) ++offset;
    return snapshots[(id-1)*periods+offset];
}
const Source* source(const std::string& key) {
    auto* s=std::lower_bound(std::begin(bibliography),std::end(bibliography),key,
        [](const Source& a,const std::string& b){return a.id<b;});
    return s!=std::end(bibliography) && key==s->id?s:nullptr;
}
std::vector<std::string> citations(const std::string& codes,bool urls) {
    std::vector<std::string> lines;
    std::size_t pos=0;
    std::vector<std::string> seen;
    while(pos<codes.size()) {
        auto next=codes.find(',',pos);
        auto code=codes.substr(pos,next-pos);
        if(auto* s=source(code)) {
            if(std::find(seen.begin(),seen.end(),code)==seen.end()) {
                seen.push_back(code);
                std::string level=*s->grade=='P'?"一手或官方":*s->grade=='D'?"统计或估计":"二手资料";
                lines.push_back("["+code+"] "+level+" · "+s->title+"　"+s->locator);
                if(urls) lines.push_back(s->url);
            }
        }
        if(next==std::string::npos) break;
        pos=next+1;
    }
    return lines;
}
std::vector<std::string> dossier(int id,Tick t,int kind,bool verbose) {
    const auto& s=snapshot(id,t);
    std::vector<std::string> out;
    std::string place=cityName(id,t);
    if(place!=city(id).name) place+="（今"+std::string(city(id).name)+"）";
    out.push_back(stamp(t,false)+"　"+place+" · "+marketName(id,t)+"　#"+std::to_string(id));
    const auto gate=evaluate(id,id,t,kind,Action::Local);
    out.push_back(std::string(route(kind).business)+"　"+codeOf(gate,dayKey(t)));
    const auto record=historicalDecision(id,id,t,kind,Action::Local);
    if(reserved(id)) out.push_back("历史记录（仅供研究）　"+codeOf(record,dayKey(t)));
    if(auto* e=era(id,t)) out.push_back(std::string(e->detail)+" ["+e->sources+"]");
    if(date(t).year>2024) out.push_back("2024 年以后为模拟，沿用末期制度与基准。");
    const auto& money=accountingUnit(id,t);
    if(settled(id,t)) {
        out.push_back(std::string("当期计价　")+currencyName(id,t)+
                      (money.gap?"　币种沿革待核，仅作内部记账":money.estimate?"　汇价为推算":"")+
                      " ["+money.sources+"]");
    }
    const auto m=conditions(id,t,kind,true);
    out.push_back(m.people?std::string("规模依据　")+std::to_string(m.counted)+"年"+m.populationScope+
                  "约"+amount(m.people)+"人 ["+m.populationSource+"]":
                  "规模依据　没有近二十年内可单列的本地人口，采用保守规模假设。");
    if(m.openDays) out.push_back("调查样本　登记约 "+std::to_string(m.openDays)+" 天 ["+m.openSource+"]，开局已完成基本设立。");
    if(!m.drivers.empty()) out.push_back("经营影响　"+m.drivers);
    out.push_back("基准档案　"+std::to_string(s.year)+" 年 1 月 1 日，经济体指标仅作背景。");
    for(int i=0;i<6;++i) out.push_back(std::string(axes[i])+"　"+s.facts[i]);
    if(verbose) {
        auto references=citations(std::string(s.sources)+","+record.sources+","+money.sources,true);
        out.insert(out.end(),references.begin(),references.end());
    }
    return out;
}
std::vector<std::string> rights(int origin,int target,Tick t,int kind) {
    std::vector<std::string> result;
    result.push_back(std::string(cityName(origin,t))+" → "+cityName(target,t)+"　"+
                     route(kind).business+"　"+stamp(t,false));
    for(int i=0;i<int(Action::Count);++i) {
        auto action=Action(i);
        const auto a=evaluate(origin,action==Action::Local?origin:target,t,kind,action);
        std::string name=actionName(action);
        if(action==Action::Local) name="来源地开业";
        result.push_back(name+"　"+codeOf(a,dayKey(t)));
    }
    if(origin!=target) {
        result.push_back("反向货物　"+codeOf(evaluate(target,origin,t,kind,Action::Goods),dayKey(t)));
        result.push_back(std::string("实际伙伴线路　")+(kind==Retail?"进口采购　":"对外销售　")+
                         trade(origin,target,t,kind).reason());
        if(trade(origin,target,t,kind).allowed()) {
            const auto terms=border(origin,target,t,kind);
            result.push_back("模拟交付　"+std::to_string(terms.transitHours)+" 小时，关税 "+pct(terms.duty)+
                             "，换汇费 "+pct(terms.fee)+"，代理费 "+pct(terms.agency));
            if(terms.agency) result.push_back("外贸代理　按小商号委托经营模拟。已另计一天代办时间，费率和时长为游戏设定。[CNAG]");
            const int receiver=kind==Retail?origin:target;
            if(shipment(kind) && (receiver==28 || receiver==29))
                result.push_back(receiver==28?"香港普通货品按自由港处理，特定应课税品除外。[HKPORT,HKFREE]":
                                            "澳门普通货品按自由港处理，单项税费另核。[MOPORT,MOLAW]");
        }
    }
    return result;
}
} } // namespace world::chronicle
