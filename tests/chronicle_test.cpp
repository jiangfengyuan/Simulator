#include "world/client.hpp"
#include "world/codec.hpp"
#include "world/engine.hpp"
#include "chronicle/chronicle.hpp"

#include <sqlite3.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace world;
using namespace world::chronicle;
namespace {
struct TargetSet {std::uint64_t word[7];};
struct StartPair {unsigned short mask[RouteCount];};
#include "chronicle_expected.inc"

void expect(bool ok,const std::string& task) {
    if(!ok) throw std::runtime_error(task);
}
void verify(const World& w) {
    std::string why;
    if(!check(w,why)) throw std::runtime_error("invalid "+stamp(w.now)+" "+why);
}
Command command(Op op,int target=0,int option=0,Amount value=0,int site=1) {
    Command c;c.op=op;c.site=site;c.target=target;c.option=option;c.value=value;return c;
}
void act(World& w,const Command& c) {
    execute(w,c);
    verify(w);
}
void forbidden(const World& w,const Command& c) {
    auto temp=w;
    try { execute(temp,c); }
    catch(const std::invalid_argument&) {return;}
    throw std::runtime_error("unexpected authorization "+std::to_string(int(c.op))+" "+stamp(w.now));
}
World start(int id,int year,int k=Retail,int partner=0) {
    ScenarioSpec s;s.city=id;s.year=year;s.kind=k;s.mode=partner?Mode::CrossBorder:Mode::Local;s.partner=partner;
    auto w=create(s);verify(w);return w;
}
void grant(World& w,Amount value=10000000000LL) {
    engine::pay(w,0,0,Cash,Capital,value,"test capital");
}
bool contains(const std::vector<std::string>& lines,const std::string& part) {
    for(const auto& s:lines) if(s.find(part)!=std::string::npos) return true;
    return false;
}
void budgets() {
    auto shop=start(3,2010);
    expect(shop.initial==450000 && shop.book.cash()==450000,"teaching basket");
    auto bank=start(3,2010,Bank);
    const auto costs=market(3,bank.now,Bank);
    expect(costs.wage+costs.rent==9790 && bank.initial==(costs.wage+costs.rent)*45 &&
           bank.initial==bank.book.cash(),"finance budget follows local costs");
}
void coverage() {
    std::int64_t locals=0,mainland=0,pairs=0,checked=0;
    std::array<int,6> eligible{};
    int row=0;
    for(int i=1;i<=CityCount;++i) {
        for(int y=0;y<6;++y,++row) {
            const auto now=at(Years[y],1,1,8);
            const auto& page=snapshot(i,now);
            expect(page.year==Years[y] && *page.sources,"snapshot identity");
            for(auto f:page.facts) expect(f && *f,"empty research status");
            for(int k=0;k<RouteCount;++k) {
                ScenarioSpec s;s.city=i;s.year=Years[y];s.mode=Mode::Local;s.kind=k;
                const bool ok=(page.mask&(1<<k))!=0;
                const auto local=evaluate(i,i,now,k,Action::Local);
                expect(local.allowed()==ok && validateScenario(s).empty()==ok,"local grid mismatch");
                expect(!ok || (*local.sources && *local.form && *local.condition),"undocumented route");
                ++locals;
                s.mode=Mode::Mainland;
                if(!std::strcmp(city(i).iso,"CN")) {
                    ++mainland;
                    expect(validateScenario(s).empty()==ok,"mainland mismatch");
                    if(s.year==1970)
                        expect(!ok && historicalDecision(i,i,now,k,Action::Local).status==
                               (i==419?Status::Unverified:Status::Restricted),
                               "1970 mainland independent entry correctly withheld");
                } else expect(!validateScenario(s).empty(),"non-mainland mode bypass");
            }
            for(int j=1;j<=CityCount;++j) {
                if(j==i) continue;
                ++pairs;
                bool any=false;
                for(int k=0;k<RouteCount;++k) {
                    const auto index=startPairs[row].mask[k];
                    expect(index<sizeof(targetSets)/sizeof(*targetSets),"matrix key");
                    const bool expected=targetSets[index].word[(j-1)/64]&(1ULL<<((j-1)%64));
                    ++checked;
                    const bool actual=(page.mask&(1<<k)) && trade(i,j,now,k).allowed();
                    if(actual!=expected) throw std::runtime_error("trade mismatch "+std::to_string(i)+"->"+
                        std::to_string(j)+" "+std::to_string(Years[y])+" "+route(k).key);
                    if(expected) {
                        ScenarioSpec s;s.city=i;s.year=Years[y];s.kind=k;s.partner=j;s.mode=Mode::CrossBorder;
                        expect(validateScenario(s).empty(),"pair validator");
                        expect(!sameMarket(i,j,now),"domestic partner in cross-border matrix");
                        any=true;
                    }
                }
                eligible[y]+=int(any);
            }
        }
    }
    expect(row==2556 && locals==61344 && mainland==5760 && pairs==1086300 && checked==26071200,"coverage totals");
    std::cout<<"Native comparison with independent bitset evaluator "<<locals<<" local "<<mainland
             <<" mainland "<<pairs<<" pairs "<<checked<<" route directions. Enabled pairs";
    for(int n:eligible) {std::cout<<" "<<n;expect(n>0,"no documented corridor for this start");}
    std::cout<<"\n";
}
void edition() {
    expect(search("首期").size()==378 && search("预留").size()==48 &&
           search("中国市场DLC").size()==3 && search("珠三角").size()==4 &&
           search("长三角").size()==7,"edition filters");
    for(int id:{5,8,15,24,28,29,30,31,32,33,424,425}) expect(!reserved(id),"retained place");
    auto w=start(3,2010);grant(w);
    for(int id=1;id<=CityCount;++id) if(reserved(id)) {
        expect(!firm(w,firmId(id,0))->generation && !firm(w,firmId(id,1))->employees,
               "no operator in reserved place");
        for(int y:Years) {
            for(int k=0;k<RouteCount;++k) {
                expect(evaluate(id,id,at(y),k,Action::Local).status==Status::Reserved,"edition over dates");
                expect(!trade(id,3,at(y),k).allowed() && !trade(3,id,at(y),k).allowed(),"no hidden trade");
            }
            for(auto action:{Action::Branch,Action::Joint,Action::Stake,Action::Acquire,Action::Funding})
                expect(evaluate(3,id,at(y),Retail,action).status==Status::Reserved,"no investment");
        }
    }
    for(int id:{10,13,18}) {
        expect(reserved(id) && contains(dossier(id,w.now,Retail),"中国市场DLC"),"China reserve");
        forbidden(w,command(Op::Branch,id,Retail));
        forbidden(w,command(Op::Joint,id,Retail));
        forbidden(w,command(Op::Acquire,firmId(id,1)));
    }
    expect(historicalDecision(13,13,at(2010),Retail,Action::Local).allowed(),"archive retains original evidence");
    ScenarioSpec archived;archived.city=13;archived.year=2010;archived.kind=Retail;
    expect(validateRecordedScenario(archived).empty() && !validateScenario(archived).empty(),
           "previously valid save is distinct from new opening");
}
void currencies() {
    for(int id=1;id<=CityCount;++id) for(int year:Years) {
        const auto t=at(year);
        const auto& m=accountingUnit(id,t);
        expect(m.id==id && *m.book && *m.cash && m.scale>0 && !m.gap &&
               !citations(m.sources,false).empty() && v1Scale(id,year)>0,"period currency");
    }
    auto switches=[](int id,Tick t,const char* before,const char* after) {
        expect(currency(id,t-1).book==before && currency(id,t).book==after,
               "wrong accounting unit #"+std::to_string(id)+" "+stamp(t));
    };
    switches(1,at(1949,2,2),"金圆券","第一套人民币");
    switches(2,at(1949,5,28),"金圆券","第一套人民币");
    switches(3,at(1949,11,3),"地方货币过渡","第一套人民币");
    switches(18,at(1950,6,16),"关东币","东北币");
    switches(20,at(1951,4,1),"东北币","第一套人民币");
    switches(423,at(1951,10,1),"新疆银圆票","第一套人民币");
    switches(3,at(1955,3,1),"第一套人民币","CNY");
    switches(28,at(1943,7,1),"港币与军票并行","军票");
    switches(28,at(1945,8,15),"军票","HKD");
    switches(30,at(1946,5,22),"台湾银行券","旧台币");
    switches(30,at(1949,6,15),"旧台币","TWD");
    switches(127,at(1950,7,1),"巴勒斯坦镑","JOD");
    switches(417,at(1950,6,9),"银元与外币等","第一套人民币");
    switches(365,at(1967,2,17),"旧塞地","GHC");
    switches(343,at(1975,7,1),"旧乌拉圭比索","UYP");
    expect(currency(196,at(1920)).book=="纸马克" &&
           currency(193,at(1920)).book=="波兰马克等","period jurisdiction over current border");
    expect(currency(60,at(1970)).book!=currency(61,at(1970)).book &&
           currency(60,at(1978,5,3)).book==currency(61,at(1978,5,3)).book,
           "distinct southern and northern ledgers");
    const auto exchange=[](int i,Tick t,Amount x) {
        return ratio(x,currency(i,t).scale,currency(i,t-1).scale);
    };
    expect(exchange(1,at(1949,2,2),1000)==100 && exchange(10,at(1949,1,17),600)==100 &&
           exchange(2,at(1949,5,28),10000000)==100 && exchange(18,at(1950,6,16),100)==27000 &&
           exchange(19,at(1951,4,1),950)==100 && exchange(423,at(1951,10,1),100)==35000 &&
           exchange(3,at(1955,3,1),1000000)==100,"historical redenominations");
}
void places() {
    expect(findCity("中国香港")==28 && findCity("中国澳门")==29 && findCity("中国台北")==30,"switch aliases");
    expect(findCity("深圳墟")==4 && findCity("列宁格勒")==241,"period search");
    expect(std::string(cityName(4,at(1949,10,19)-1))=="深圳墟" &&
           std::string(cityName(4,at(1949,10,19)))=="深圳镇" &&
           market(4,at(1950),Retail).scale<=1,"town government does not imply modern city");
    expect(std::string(historicalDecision(13,13,at(1920,8,31),Retail,Action::Local).id)=="qdao-market" &&
           std::string(historicalDecision(13,13,at(1920,9,1),Retail,Action::Local).id)=="qdao-register",
           "month-only ordinance is not retroactive");
    expect(eligibility(14,at(1956,1,18),Retail).empty() &&
           !eligibility(14,at(1956,1,19),Retail).empty(),"petition is not approval");
    expect(eligibility(422,at(1956,1,24)-1,Retail).empty() &&
           !eligibility(422,at(1956,1,24),Retail).empty(),"Yinchuan cooperative decision");
    expect(eligibility(419,at(1957),Retail).empty() &&
           evaluate(419,419,at(1970,2,5)-1,Retail,Action::Local).status==Status::Unverified &&
           evaluate(419,419,at(1970,2,5),Retail,Action::Local).status==Status::Restricted,
           "Lhasa has its own sequence");
    expect(processingDays(75,at(2010),Retail,false)==85 &&
           processingDays(350,at(2010),Retail,false)==7 &&
           processingDays(352,at(2010),Factory,false)==12 &&
           !processingDays(69,at(2010),Factory,true),"business city boundaries");
    for(int id:{28,29,30}) expect(eligibility(id,at(1970),Retail).empty(),"regional alternative");
    auto town=market(4,at(1920),Retail);
    expect(std::string(cityName(4,at(1920)))=="深圳墟" && town.scale<=1 && town.cluster==9 &&
           market(4,at(1920),Factory).cluster==0 &&
           eligibility(4,at(1920),Retail).empty() && !eligibility(4,at(1920),Software).empty(),"predecessor");
    expect(conditions(425,at(1920),Retail).scaleCap==1 && !settled(323,at(1960,4,20)) &&
           settled(323,at(1960,4,21)),"construction phase");
    expect(!settled(74,at(2001)) && evaluate(323,323,at(1950),Retail,Action::Local).status==Status::Unsettled,
           "no town borrowing");
    expect(evaluate(36,36,at(1970),Bank,Action::Local).status==Status::Unverified,"gap not a ban");
    expect(!sameMarket(28,3,at(2001)) && !sameMarket(29,3,at(2010)) &&
           !sameMarket(180,176,at(1990)) && sameMarket(180,176,at(1990,10,3)),"customs market");
    expect(currency(180,at(1990,6,30)).book!="DEM" && currency(180,at(1990,7,1)).book=="DEM","money date");
    expect(!contains(history(3,at(2001),-1,true),"中国成为世界贸易组织成员"),"future membership leak");
    const auto pre=at(2001,12,11)-1;
    const auto post=pre+1;
    expect(contains(history(3,post,-1,true),"中国成为世界贸易组织成员") &&
           conditions(3,post,Wholesale).delay<conditions(3,pre,Wholesale).delay &&
           border(3,28,pre,Retail).duty==border(3,28,post,Retail).duty,"WTO timing, no tariff shortcut");
    expect(border(3,28,at(2010),Retail).duty>0 && border(3,28,at(2010),Wholesale).duty==0,"import direction");
    expect(border(152,160,at(1968,7,1)-1,Wholesale).duty &&
           !border(152,160,at(1968,7,1),Wholesale).duty,"customs union");
    expect(!member(142,at(2021)) && member(142,at(2021)-1),"transition end");
    expect(source("CN04") && !source("not-a-source"),"provenance");
    for(auto t:{at(1920),at(1970),at(1990),at(2001),at(2010)}) {
        for(int id=1;id<=CityCount;++id) {
            auto context=conditions(id,t,Retail);
            expect(!context.counted || context.counted<date(t).year,"future population");
        }
    }
}
void localEvidence() {
    auto checkChange=[](int a,int b,int k,Action op,Tick t,const char* before,const char* after) {
        const auto l=evaluate(a,b,t-1,k,op),r=evaluate(a,b,t,k,op);
        expect(std::string(l.id)==before && std::string(r.id)==after,
               stamp(t)+" rule transition "+l.id+" -> "+r.id);
    };
    checkChange(257,298,Retail,Action::Fx,at(1951,12,14),"ca-permit","ca-ordinary");
    checkChange(298,257,Retail,Action::Fx,at(1951,12,14),"ca-surrender","ca-ordinary");
    checkChange(298,257,Retail,Action::Fx,at(1952,3,25),"ca-ordinary","ca-current");
    checkChange(257,298,Factory,Action::Goods,at(1989),"gatt-usca","cusfta");
    checkChange(30,32,Retail,Action::Branch,at(1989,10,25),"tw-registration-office","tw-trade-office");
    checkChange(30,32,Retail,Action::Branch,at(2008,1,18),"tw-trade-office","tw-current-office");
    expect(!evaluate(30,32,at(1989,10,25)-1,Software,Action::Branch).allowed() &&
              evaluate(30,32,at(1989,10,25),Software,Action::Branch).allowed() &&
             !evaluate(30,32,at(1990),Bank,Action::Branch).allowed(),"business registration is sector-specific");
    expect(std::string(cityName(31,at(1920,9,1)-1))=="打狗" &&
           std::string(cityName(31,at(1920,9,1)))=="高雄","period name in Taiwan");
    expect(processingDays(69,at(2008),Retail,false)==52 && !processingDays(69,at(2010),Retail,false) &&
           processingDays(70,at(2008),Wholesale,false)==32 && processingDays(71,at(2008),Factory,false)==42 &&
           processingDays(66,at(2010),Factory,false)==43 && processingDays(65,at(2010),Retail,false)==50 &&
           processingDays(68,at(2010),Retail,false)==58 && !processingDays(67,at(2010),Retail,false) &&
           !processingDays(66,at(2010,9,1),Factory,false) &&
           contains(dossier(65,at(2010),Retail),"IDDB"),"dated municipal business studies");
    expect(eligibility(50,at(1920),Retail).empty() &&
           evaluate(50,50,at(2010),Retail,Action::Local).status==Status::Restricted,"Pyongyang market history");
    expect(!eligibility(316,at(2010),Food).empty() && !eligibility(316,at(2010,10,25)-1,Food).empty() &&
           eligibility(316,at(2010,10,25),Food).empty(),"Havana household licences");
    expect(processingDays(91,at(2010),Retail,false)==16 && processingDays(90,at(2010),Retail,false)==21 &&
           !processingDays(91,at(2010)-1,Retail,false),"Pakistan December sample");
    auto stall=start(377,2010);grant(stall);
    forbidden(stall,command(Op::Hire));forbidden(stall,command(Op::Equipment));
    forbidden(stall,command(Op::Delegate,0,0,ManageAll));
    forbidden(stall,command(Op::Investor,0,0,10));
    expect(operatingLimits(stall,mainSite(stall)).ownerOnly() && !investmentQuote(stall,1,10),
           "personal licence cannot raise equity");
    auto branch=mainSite(stall);
    branch.entry=Establishment::Branch;branch.id=2;
    expect(!canIssueShares(stall,branch),"choosing a branch cannot bypass the owner's licence");
    for(int i=0;i<120 && !stall.completed;++i) {
        auto c=recommended(stall,1);
        if(c.op==Op::Acknowledge) advance(stall,nextDecision(stall,1));
        else act(stall,c);
    }
    expect(stall.completed && milestone(stall).find("亲自经营")!=std::string::npos,
           "owner-run outlet should complete a sale without recruiting");
    for(const auto& e:stall.events)
        expect(e.note.find("招聘")==std::string::npos && e.note.find("授权员工")==std::string::npos,
               "owner-run outlet cannot follow recruiting advice");
    auto todo=priorities(stall,1);
    expect(!todo.empty() && std::none_of(todo.begin(),todo.end(),[](const Priority& p) {
        return p.destination==Priority::Team;
    }),"owner-only priorities");
    auto family=start(3,1990);
    expect(operatingLimits(family,mainSite(family)).maxStaff==3 && !investmentQuote(family,1,10),
           "family shop hiring and funding limits");
    act(family,command(Op::Hire));act(family,command(Op::Hire));
    forbidden(family,command(Op::Hire));
    auto normal=start(3,2010);
    expect(operatingLimits(normal,mainSite(normal)).maxStaff==40 && investmentQuote(normal,1,10)>0,
           "ordinary company keeps access to hiring and investment");
    expect(eligibility(72,at(1964,3,19)-1,Retail).empty() && !eligibility(72,at(1964,3,19),Retail).empty() &&
           eligibility(73,at(1964,3,19),Retail).empty() && !eligibility(73,at(1964,4,11),Retail).empty() &&
           !eligibility(74,at(2006,5,4)-1,Retail).empty() && eligibility(74,at(2006,5,4),Retail).empty(),
           "local retail dates in Myanmar");
    expect(eligibility(425,at(1920),Farm).empty() && !eligibility(425,at(1920),Factory).empty() &&
           eligibility(424,at(1920),Factory).empty() && !eligibility(424,at(1956),Research).empty() &&
           eligibility(424,at(1957),Research).empty(),"agriculture before computing");
    expect(!eligibility(425,at(1970)-1,Software).empty() && eligibility(425,at(1970),Software).empty() &&
           !eligibility(424,at(1982),Software).empty() && eligibility(424,at(1983),Software).empty(),
           "city-specific computing transitions");
}
void corridors() {
    const auto strike=at(1925,6,19),resume=at(1926,10,10);
    expect(trade(2,28,at(1920),Retail).allowed() && trade(2,28,at(1920),Wholesale).allowed() &&
           trade(3,28,at(1920),Retail).allowed(),"documented trading houses");
    expect(evaluate(28,3,at(1920),Retail,Action::Branch).allowed() &&
           evaluate(28,3,at(1920),Retail,Action::Funding).allowed() &&
           !evaluate(28,3,at(1920),Retail,Action::Remit).allowed(),"branch funding without automatic remittance");
    auto cloth=start(3,1920,Retail,28);
    cloth.now=strike-1;
    expect(!advance(cloth,strike+1) && pendingDecision(cloth) && cloth.now==strike &&
           cloth.sites.front().tradeReview,"Hong Kong and Canton suspension");
    expect(!trade(3,28,resume-1,Retail).allowed() && trade(3,28,resume,Retail).allowed() &&
           evaluate(28,3,strike,Retail,Action::Fx).allowed(),"earlier payment obligations survive route closure");
    act(cloth,command(Op::Partner));
    expect(!pendingDecision(cloth) && trading(cloth.sites.front()),"domestic trade survives suspension");
    const auto people=conditions(9,at(1920),Retail);
    expect(people.counted==1919 && people.people==1459500,"three towns of Wuhan from customs table");
    expect(trade(36,257,at(1920),Wholesale).allowed() && trade(257,36,at(1920),Retail).allowed() &&
           !trade(257,36,at(1920),Wholesale).allowed(),"silk direction");
    auto silk=start(36,1920,Wholesale,257);
    silk.now=at(1933,5,1)-1;
    expect(!advance(silk,silk.now+2) && pendingDecision(silk) && silk.now==at(1933,5,1),"FX interruption");
    expect(evaluate(36,257,silk.now,Wholesale,Action::Goods).allowed() &&
           !evaluate(36,257,silk.now,Wholesale,Action::Fx).allowed(),"money is a separate permission");
    act(silk,command(Op::Partner));
    expect(!pendingDecision(silk) && trading(silk.sites.front()),"domestic alternative");
    expect(!evaluate(28,4,at(1980,8,26)-1,Factory,Action::Branch).allowed() &&
           evaluate(28,4,at(1980,8,26),Factory,Action::Branch).allowed(),"first zone");
    auto h=start(28,1970,Factory);grant(h);
    h.now=at(1980,8,26);
    act(h,command(Op::Branch,4,Factory));
    expect(h.sites.size()==2 && h.spec.city==28 && !trade(28,4,h.now,Factory).allowed(),"branch without trade");
    forbidden(h,command(Op::Invest,firmId(4,1)));
    forbidden(h,command(Op::Branch,3,Retail,0,2));
    forbidden(h,command(Op::Partner,4));
    const auto via=at(1990),direct=at(2004,7,1),permit=at(1994,7,1);
    expect(trade(28,4,via,Retail).allowed() && trade(4,28,via,Factory).allowed() &&
           !trade(4,28,via,Retail).allowed() && border(28,4,via,Retail).duty==0 &&
           !trade(3,28,permit-1,Retail).allowed() && trade(3,28,permit,Retail).allowed(),
           "controlled export without reciprocal import");
    auto hk=start(28,1990,Retail,4);
    const auto landed=stockPrice(hk,1),cashBefore=hk.book.cash();
    const auto terms=border(28,4,hk.now,Retail,pathAt(hk,28));
    expect(terms.agency==200 && terms.transitHours>=24 && !terms.duty,"agent route at free port");
    act(hk,command(Op::Buy,0,0,1));
    expect(landed>0 && hk.jobs.size()==1 && hk.jobs.front().stage==Stage::Inbound &&
           hk.jobs.front().cost==landed && hk.book.cash()==cashBefore-landed &&
           hk.book.get(Work)==landed && !hk.book.get(Inventory) &&
           hk.jobs.front().due-hk.now==4*terms.transitHours,"agent purchase");
    const auto arrival=hk.jobs.front().due;
    advance(hk,arrival-1);
    expect(!mainSite(hk).stock && hk.book.get(Work)==landed,"shipment sold before arrival");
    advance(hk,arrival);
    expect(mainSite(hk).stock==1 && hk.book.get(Inventory)==landed && !hk.book.get(Work),
           "agent costs should enter inventory exactly once");
    verify(hk);
    const auto old=border(3,28,direct-1,Retail),updated=border(3,28,direct,Retail);
    expect(old.agency==200 && !updated.agency && old.transitHours==updated.transitHours+24 &&
           old.duty==updated.duty && old.charges()==updated.charges()+200 &&
           contains(rights(3,28,at(2001),Retail),"代办时间"),"agency ends before retail establishment");
    auto retail=start(28,2001);grant(retail);
    retail.now=at(2004,1,1);
    forbidden(retail,command(Op::Branch,4,Retail));
    retail.now=at(2004,6,1);
    forbidden(retail,command(Op::Branch,4,Retail));
    retail.now=at(2004,12,11);
    act(retail,command(Op::Branch,4,Retail));
    forbidden(retail,command(Op::Acquire,firmId(4,1)));
    retail.now=at(2006,9,8);
    act(retail,command(Op::Invest,firmId(4,1)));
    expect(!expansionBlock(retail,3,Bank,Op::Acquire).empty(),"no bank acquisition by ordinary permission");
    auto shop=start(3,2010);
    act(shop,command(Op::Partner,28));
    forbidden(shop,command(Op::Invest,firmId(28,1)));
    forbidden(shop,command(Op::Branch,28,Retail));
    auto destination=start(257,2010);
    forbidden(destination,command(Op::Branch,152,Retail));
    expect(evaluate(30,4,at(1990),Retail,Action::Branch).status==Status::Unverified,"Taipei source evidence");
    expect(!evaluate(28,4,at(2010),Retail,Action::Services).allowed(),"trade is not a service");
}
void originalContracts() {
    const auto cutoff=at(1933,5,1);
    auto exporter=start(36,1920,Wholesale,257);
    grant(exporter);
    exporter.now=at(1933,4,30,8);
    act(exporter,command(Op::Buy,0,0,4));
    act(exporter,command(Op::Accept,0,0,1));
    auto before=exporter;
    const int order=exporter.jobs.front().id;
    act(exporter,command(Op::Partner));
    // The old order retains the New York counterparty even though the
    // selected channel has already changed back to the domestic market.
    exporter.now=cutoff;
    expect(!contractBlock(exporter,exporter.jobs.front()).empty(),"original foreign channel forgotten");
    forbidden(exporter,command(Op::Start,order));
    act(exporter,command(Op::Cancel,order));
    expect(exporter.jobs.empty() && exporter.sites[0].stock==4,"unsent cancellation preserves stock");
    act(before,command(Op::Start,order));
    advance(before,before.jobs.front().due);
    expect(before.jobs.front().stage==Stage::Ready,"silk shipment packed");
    act(before,command(Op::Deliver,order));
    expect(before.jobs.front().stage==Stage::Transit,"silk shipment dispatched");
    expect(!advance(before,cutoff) && pendingDecision(before),"trade channel paused");
    act(before,command(Op::Partner));
    auto reach=[](World& w,Tick until) {
        for(int i=0;w.now<until && i<100;++i) advance(w,until);
        expect(w.now==until,"could not reach contract deadline");verify(w);
    };
    reach(before,before.jobs.front().due);
    expect(before.jobs.front().stage==Stage::Invoiced,"goods cleared separately from settlement");
    reach(before,before.jobs.front().due);
    expect(before.book.get(Receivables)>0 && !contractBlock(before,before.jobs.front()).empty(),
           "restricted payment must remain outstanding");
    forbidden(before,command(Op::Collect,order));
    auto restored=engine::unpack(dump(before));
    expect(digest(before)==digest(restored),"blocked receivable survives save");
    const auto balance=before.book.cash();
    act(before,command(Op::WriteOff,order));
    expect(!before.book.get(Receivables) && before.book.cash()==balance && before.jobs.empty(),
           "write-off without foreign cash");
    auto importer=start(257,1920,Retail,36);
    grant(importer);
    importer.now=at(1933,4,30,8);
    act(importer,command(Op::CreditBuy,0,0,4));
    const Amount payable=-importer.book.get(Payables);
    expect(payable>0 && !advance(importer,cutoff) && pendingDecision(importer),"importer pause");
    act(importer,command(Op::Partner));
    reach(importer,importer.bills.front().due);
    expect(-importer.book.get(Payables)==payable && !importer.bills.empty(),"held import bill");
    forbidden(importer,command(Op::Repay,0,0,payable));
    verify(engine::unpack(dump(importer)));
}
void interruption() {
    auto w=start(1,1950);grant(w,2000000000000LL);
    const auto stop=at(1956,1,10);
    expect(eligibility(1,stop-1,Retail).empty() && !eligibility(1,stop,Retail).empty() &&
           eligibility(3,stop,Retail).empty(),"city-specific conversion");
    w.now=at(1956,1,9,8);
    act(w,command(Op::CreditBuy,0,0,10));
    act(w,command(Op::Accept,0,0,5));
    const auto debt=w.book.get(Payables);
    w.sites[0].staff=2;
    w.completed=w.sites[0].delivered=1;
    ++w.nextJob;
    w.sites[0].authorized=ManageAll;w.sites[0].lastManaged=w.now;
    const auto before=digest(w);
    auto other=engine::unpack(dump(w));
    expect(digest(other)==before,"pre-event reload");
    expect(!advance(w,at(1956,1,30)) && w.now==stop && w.sites.front().authorized==0 &&
           pendingDecision(w) && canArrange(w,w.sites.front()),"interrupt at midnight before manager");
    expect(!advance(other,at(1956,1,12)) && digest(w)==digest(other),"reload stopped at same event");
    verify(w);
    const auto halted=digest(w);
    try {advance(w,stop+1);expect(false,"clock bypass");} catch(const std::invalid_argument&) {}
    forbidden(w,command(Op::Acknowledge));
    forbidden(w,command(Op::Buy,0,0,1));
    forbidden(w,command(Op::Delegate,0,0,ManageAll));
    forbidden(w,command(Op::Accept));
    forbidden(w,command(Op::Relocate,28));
    expect(digest(w)==halted && w.jobs.size()==1 && w.book.get(Payables)==debt,"no automatic disposal");
    // The evening manager moved five units into work before midnight.
    const auto balances=w.book.balance;
    act(w,command(Op::Arrange));
    expect(closingOnly(w) && w.book.balance==balances && w.book.get(Payables)==debt &&
           w.sites[0].stock==5 && w.book.get(Work)>0 &&
           w.jobs.size()==1 && !w.ledger.empty(),"arrangement retains obligations");
    auto inventory=arrangementStatement(w,w.sites[0]);
    expect(contains(inventory,"在制及在途 "+cash(w,w.book.get(Work))) &&
           contains(inventory,"应付货款 "+cash(w,-debt)) && !contains(inventory,"RATE56"),
           "reconcile the site before valuation instructions were issued");
    auto view=w;
    auto& store=view.sites[0];
    store.assetValue+=view.bookScale; // hypothetical asset in the report only
    view.now=at(1956,2,8);
    expect(contains(arrangementStatement(view,store),"1% 至 6%") &&
           !contains(arrangementStatement(view,store),"INT56"),"provisional interest range");
    view.now=at(1956,7,30);
    const auto original=digest(view);
    auto typical=businessHistory(view,store.city,store.kind);
    expect(contains(typical,"5%") && contains(typical,"[INT56]") &&
           digest(view)==original,"typical amount is illustrative only");
    store.city=422;store.changed=at(1956,1,24);
    expect(contains(arrangementStatement(view,store),"合作商店") &&
           !contains(arrangementStatement(view,store),"条件试算"),"different disposition of groceries");
    store.city=1;view.now=at(1966,10,1);
    expect(contains(arrangementStatement(view,store),"END66") &&
           !contains(arrangementStatement(view,store),"条件试算"),"end of fixed interest");
    forbidden(w,command(Op::Hire));
    act(w,command(Op::Cancel,w.jobs.front().id));
    act(w,command(Op::Repay,0,0,-debt));
    expect(!w.book.get(Payables) && w.jobs.empty(),"old affairs can settle");
    try {advance(w,w.now+Day);expect(false,"empty spectator mode");} catch(const std::invalid_argument&) {}
    act(other,command(Op::Withdraw));
    expect(other.sites[0].standing==Standing::WindDown &&
           arrangementStatement(other,other.sites[0]).empty(),"alternative withdrawal");
    expect(!eligibility(1,at(1981,7,7)-1,Retail).empty() && eligibility(1,at(1981,7,7),Retail).empty(),
           "individual operation effective day");
}
void ownership() {
    auto w=start(28,2010);grant(w);
    act(w,command(Op::Joint,3,Retail));
    expect(w.ventures.size()==1 && w.ventures.front().book.valid() && w.sites.size()==1 &&
           !firm(w,firmId(3,1))->equityShare && w.book.get(Investments)>0,"new joint venture");
    auto same=engine::unpack(dump(w));
    advance(w,at(2010,8));
    advance(same,at(2010,8));
    verify(w);
    expect(digest(w)==digest(same) && w.ventures[0].paid>0 &&
           w.book.get(Receivables)==w.ventures[0].paid && !w.earnings.empty(),"foreign earnings on separate books");
    auto before=w.book.cash();
    auto income=w.book.income();
    forbidden(w,command(Op::Reinvest,1));
    act(w,command(Op::Remit,1));
    expect(w.book.cash()>before && w.earnings.empty() && !w.book.get(Receivables) &&
           w.book.income()==income,"no duplicate dividend");
    act(w,command(Op::Divest,1));
    expect(!w.book.get(Investments) && w.ventures[0].ended,"exit joint");
    forbidden(w,command(Op::Divest,1));
    act(same,command(Op::Branch,3,Retail));
    advance(same,same.sites[1].stopUntil);
    const auto gear=same.sites[1].equipment;
    act(same,command(Op::Reinvest,1));
    expect(same.sites[1].equipment>gear && same.earnings.empty(),"local retention");
    auto s=start(28,2010);grant(s);
    act(s,command(Op::Branch,4,Retail));
    advance(s,s.sites[1].stopUntil);
    act(s,command(Op::Buy,0,0,10));
    s.sites[0].standing=Standing::Review;s.sites[0].ruling="fixture";s.sites[0].changed=s.now;
    act(s,command(Op::Relocate,4));
    expect(s.spec.city==28 && s.primary==2 && s.sites[0].stock==10 && !s.sites[1].stock,
           "move without transferring old assets or changing investor");
    forbidden(s,command(Op::Branch,3,Bank,0,2));
    expect(eligibility(3,s.now,Bank).empty(),"receiving city allows only local auxiliary service");
    const auto global=market(257,s.now,Retail);
    s.path.influence=800;s.path.rateShift=250;s.path.growthShift=-500;
    expect(market(257,s.now,Retail,pathAt(s,257)).econ.growth==global.econ.growth &&
           pathAt(s,4).rateShift==0,"local history only");
    verify(engine::unpack(dump(s)));
}
std::string read(const std::string& name) {
    std::ifstream f(name,std::ios::binary);
    std::ostringstream result;result<<f.rdbuf();return result.str();
}
// Use the corresponding historical byte prefix, including a subsequently unsupported start.
void legacy(const char* name,const World& input,int version=1) {
    World v=input;
    v.spec.version=version;
    if(version==1) v.bookScale=v1Scale(v.spec.city,v.spec.year);
    const auto bytes=dump(v);
    sqlite3* db=nullptr;
    expect(sqlite3_open(name,&db)==SQLITE_OK,"legacy fixture");
    const auto schema="PRAGMA application_id=0x574f5231; PRAGMA user_version="+std::to_string(version)+";"
        "CREATE TABLE clock(id INTEGER PRIMARY KEY CHECK(id=1),uuid BLOB NOT NULL,"
        "revision INTEGER NOT NULL,tick INTEGER NOT NULL) STRICT;"
        "CREATE TABLE snapshot(id INTEGER PRIMARY KEY CHECK(id=1),payload BLOB NOT NULL,"
        "fingerprint INTEGER NOT NULL) STRICT;";
    expect(sqlite3_exec(db,schema.c_str(),nullptr,nullptr,nullptr)==SQLITE_OK,"fixture schema");
    auto sql="INSERT INTO clock VALUES(1,randomblob(16),"+std::to_string(v.revision)+","+std::to_string(v.now)+")";
    expect(sqlite3_exec(db,sql.c_str(),nullptr,nullptr,nullptr)==SQLITE_OK,"fixture clock");
    sqlite3_stmt* statement=nullptr;
    expect(sqlite3_prepare_v2(db,"INSERT INTO snapshot VALUES(1,?,?)",-1,&statement,nullptr)==SQLITE_OK,"fixture insert");
    sqlite3_bind_blob(statement,1,bytes.data(),int(bytes.size()),SQLITE_STATIC);
    sqlite3_bind_int64(statement,2,sqlite3_int64(engine::checksum(bytes)&0x7fffffffffffffffULL));
    expect(sqlite3_step(statement)==SQLITE_DONE,"fixture row");
    sqlite3_finalize(statement);sqlite3_close(db);
}
void copies() {
    auto w=start(3,2010);
    act(w,command(Op::Buy,0,0,100));
    act(w,command(Op::Accept,0,0,60));
    legacy("world-original.sqlite3",w);
    const auto original=read("world-original.sqlite3");
    Session s,second;std::string error;
    if(!s.open("world-original.sqlite3",error)) throw std::runtime_error(error);
    expect(s.activePath()=="world-original-v3.sqlite3" && s.query().migrated && s.query().spec.version==DataVersion &&
           s.query().jobs.size()==1 && s.query().book.balance==w.book.balance,"upgrade contents");
    auto preview=s.preview(command(Op::Start,w.jobs.front().id));
    expect(preview.allowed && s.commit(preview,error),"upgrade works");
    expect(second.open("world-original.sqlite3",error) && second.activePath()!=s.activePath() &&
           read("world-original.sqlite3")==original,"no overwrite");
    auto prior=start(3,2010);
    prior.spec.challenge=true;
    act(prior,command(Op::Buy,0,0,100));
    act(prior,command(Op::Quality,0,0,2));
    act(prior,command(Op::Promote,0,0,1000));
    act(prior,command(Op::Accept,0,0,40));
    legacy("world-second.sqlite3",prior,2);
    const auto originalV2=read("world-second.sqlite3");
    Session migrated,again;
    if(!migrated.open("world-second.sqlite3",error)) throw std::runtime_error(error);
    const auto& copy=migrated.query();
    expect(copy.migrated && copy.legacyChallenge && copy.spec.difficulty==Difficulty::Standard &&
           copy.book.balance==prior.book.balance && copy.jobs.size()==1 && copy.jobs[0].legacy &&
           copy.sites[0].lots.size()==1 && !usableStock(copy.sites[0],2) && usableStock(copy.sites[0],1)==100 &&
           copy.sites[0].campaigns.size()==1 && copy.sites[0].marketingEnd==prior.sites[0].marketingEnd,
           "v2 balances, inventory, campaign, job and challenge terms");
    auto begin=migrated.preview(command(Op::Start,copy.jobs[0].id));
    expect(begin.allowed && migrated.commit(begin,error) && copy.sites[0].stock==60,
        "a signed v2 order can still use ungraded inventory");
    expect(again.open(migrated.activePath(),error) && digest(again.query())==digest(copy) &&
           read("world-second.sqlite3")==originalV2,"v2 read-only upgrade and resumption");
    auto locked=start(1,1950);
    locked.now=at(1956,1,9,20);grant(locked,200000000000LL);
    legacy("world-transition.sqlite3",locked);
    expect(s.open("world-transition.sqlite3",error),"conversion source");
    expect(s.advanceTo(at(1956,1,20),s.query().revision,error) && s.query().now==at(1956,1,10) &&
           pendingDecision(s.query()),"clock stopped");
    expect(!s.advanceTo(s.query().now+1,s.query().revision,error),"no clock-only bypass");
    expect(second.open(s.activePath(),error) && pendingDecision(second.query()) &&
           digest(second.query())==digest(s.query()),"pending decision survives a save");
    auto gap=start(36,1970,Retail);
    gap.spec.kind=gap.sites[0].kind=Bank;gap.sites[0].licensed=false;
    legacy("world-gap.sqlite3",gap);
    expect(s.open("world-gap.sqlite3",error) && pendingDecision(s.query()) &&
           !s.preview(command(Op::Accept)).allowed,"unverified old licence never grandfathered");
    auto local=start(19,1950,Food);
    expect(local.bookScale!=v1Scale(19,1950),"former monetary scale missing");
    legacy("world-denomination.sqlite3",local);
    const auto bytes=read("world-denomination.sqlite3");
    expect(s.open("world-denomination.sqlite3",error) && s.query().bookScale==local.bookScale &&
           s.query().book.balance==local.book.balance && read("world-denomination.sqlite3")==bytes,
           "read-only upgrade preserves both ledger and original despite currency correction");
}
} // namespace
int main() {
    try {
        budgets();coverage();edition();currencies();places();localEvidence();corridors();originalContracts();
        interruption();ownership();copies();
        std::cout<<"Chronicle tests passed\n";
    } catch(const std::exception& e) {
        std::cerr<<"Chronicle failure: "<<e.what()<<"\n";return 1;
    }
}
