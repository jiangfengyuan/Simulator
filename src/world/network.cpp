#include "engine.hpp"
#include "../chronicle/chronicle.hpp"

namespace world {
using namespace engine;
int firmId(int id,int role) {
    return id>=1 && id<=CityCount && role>=0 && role<=2 ? (id-1)*3+role+1:0;
}
std::string firmName(const Firm& f) {
    static const char* brands[]={"栎林","海桥","晨光","原野","三川","合众","新叶","白塔","星河","海岸"};
    const auto brand=brands[mix(275,f.id,f.generation)%10];
    const std::string suffix=f.role==0?"供应社":f.role==1?route(f.kind).business:"商行";
    return std::string(brand)+suffix+" #"+to_string(f.id);
}
namespace engine {
namespace {
void setup(World& w,int id,int role,const Market& m) {
    auto& f=actor(w,firmId(id,role));
    const int previous=f.generation;
    f=Firm{};
    f.id=firmId(id,role); f.city=id; f.role=role; f.generation=previous+1;
    const auto random=mix(w.spec.seed,f.id,f.generation);
    f.kind=role==0?Wholesale:role==1?Retail:Factory;
    f.supplier=role==0 ? 0:firmId(id,0);
    f.customer=role==0 ? firmId(id,1):0;
    f.employees=int(random%8)+3;
    f.price=95+int((random>>5)%11);
    f.quality=1+int((random>>11)%3);
    const Amount day=std::max<Amount>(100,baseAmount(w,id,m.rent+m.wage));
    require(day<=MaxAmount/2400,"跨币种资本估值超出范围 · "+std::string(city(id).name));
    const Amount initial=day*(role==2?2400:role==0?640:265);
    f.book.post(Cash,Capital,initial);
    if(random%3==0) f.book.post(Cash,Borrowings,initial/4);
    f.book.post(Equipment,Cash,initial/5);
    f.lots=role==0 ? 1600:200;
    f.book.post(Inventory,Cash,initial/10);
}
void expense(Book& b,int account,Amount value) {
    const Amount paid=std::min(b.cash(),value);
    b.post(account,Cash,paid);
    if(value>paid) b.post(account,Payables,value-paid);
}
// Trade between two independent balance sheets. Assets are kept in group
// functional units so that a contract has the same value on both books.
void procure(Firm& f,Firm& source,Amount unitCost,int count) {
    if(source.insolvent || !source.employees || !count || unitCost<=0) return;
    const int n=int(std::min<Amount>(f.book.cash()/unitCost,std::min(count,source.lots)));
    if(n<=0) return;
    const Amount value=unitCost*n;
    supply(source,n,value,false);
    f.book.post(Inventory,Cash,value);
    f.lots+=n;
    f.supplier=source.id;
    source.customer=f.id;
}
void absorb(World& w,Firm& f) {
    if(f.stakeCost) {
        pay(w,0,0,CreditLoss,Investments,f.stakeCost,"被投资企业退出");
        f.stakeCost=0;
        f.equityShare=0;
    }
    auto& owner=actor(w,firmId(f.city,2));
    if(f.role!=2 && !owner.insolvent && owner.book.cash()>f.book.get(Equipment)/2) {
        const Amount value=f.book.get(Equipment)/2;
        owner.book.post(Equipment,Cash,value);
        f.book.post(Cash,Equipment,value);
        owner.employees=std::min(24,owner.employees+1);
        owner.customer=f.id;
    }
    if(f.city==w.spec.city) ++w.path.failures;
    for(auto& local:w.otherPaths) if(f.city==local.city) ++local.path.failures;
    if(f.city==w.spec.city) note(w,firmName(f)+" 退出。供应、客户需求或竞争发生变化。");
}
}
void openFirms(World& w,int id) {
    if(chronicle::reserved(id) || !chronicle::settled(id,w.now)) return;
    if(actor(w,firmId(id,0)).generation!=0) return;
    const auto m=market(id,w.now,Retail);
    for(int role=0;role<3;++role) setup(w,id,role,m);
}
void seedFirms(World& w) {
    w.firms.resize(CityCount*3);
    for(int id=1;id<=CityCount;++id) {
        for(int role=0;role<3;++role) {
            auto& f=actor(w,firmId(id,role));
            f.id=firmId(id,role); f.city=id; f.role=role;
        }
        openFirms(w,id);
    }
    // Cache only invariant geography. The active suppliers and which borders
    // they can cross are re-evaluated for each world and each starting era.
    static const auto neighbors=[] {
        std::array<std::vector<std::pair<int,int>>,CityCount+1> nearby;
        for(int i=1;i<=CityCount;++i) for(int j=i+1;j<=CityCount;++j) {
            if(city(i).continent!=city(j).continent) continue;
            const int km=distanceKm(i,j);
            if(km>=5000) continue;
            nearby[i].emplace_back(km,j);nearby[j].emplace_back(km,i);
        }
        for(auto& distance:nearby) std::sort(distance.begin(),distance.end());
        return nearby;
    }();
    for(int id=1;id<=CityCount;++id) {
        auto& f=actor(w,firmId(id,0));
        if(!f.employees) continue;
        for(const auto& option:neighbors[id]) {
            const int p=option.second;
            if(actor(w,firmId(p,0)).employees &&
               (sameMarket(id,p,w.now) || tradeStatus(p,id,w.now,Wholesale).empty())) {
                f.supplier=firmId(p,0);break;
            }
        }
    }
}
void syncCity(World& w,Unit& u) {
    openFirms(w,u.city);
    if(u.partner) openFirms(w,u.partner);
    auto& competitor=actor(w,firmId(u.city,1));
    if(competitor.generation && !competitor.equityShare && !competitor.contracts) competitor.kind=u.kind;
}
void supply(Firm& f,int count,Amount value,bool invoice) {
    require(f.employees && !f.insolvent,"供应商暂停供货，改用备选渠道");
    require(count>0 && count<=f.lots,"供应商库存不足，缩小采购量或更换渠道");
    Amount cost=ratio(f.book.get(Inventory),count,f.lots);
    f.book.post(Materials,Inventory,cost);
    f.book.post(invoice?Receivables:Cash,Sales,value);
    f.lots-=count;
    ++f.contracts;
    f.lastSales+=value;
}
void receive(Firm& f,Amount value) {
    const Amount left=std::min(value,f.book.get(Receivables));
    f.book.post(Cash,Receivables,left);
}
void debtorPays(Firm& f,Amount value) {
    require(f.book.cash()>=value && -f.book.get(Payables)>=value,"客户资金不足");
    f.book.post(Payables,Cash,value);
}
Amount businessValue(const Firm& f) {
    return std::max<Amount>(1,std::max<Amount>(0,f.book.equity())+std::max<Amount>(0,f.lastResult)*6);
}
void marketCycle(World& w) {
    std::array<int,CityCount+1> activeCount{},failed{};
    std::array<int,CityCount+1> retailShare{};
    for(const auto& u:w.sites) if(trading(u) && u.kind==Retail) {
        int regulars=0;
        for(const auto& c:u.customers) regulars+=c.regulars;
        retailShare[u.city]=std::min(38,retailShare[u.city]+std::min(20,regulars/50));
    }
    // Interest on customer loans originated by the player is recognised on
    // their contract schedule, not again as generic monthly firm financing.
    std::array<Amount,CityCount*3+1> issued{},notYetDue{},prepaid{};
    for(const auto& j:w.jobs) if(j.client) {
        if(j.kind==Bank && j.exposure) issued[j.client]+=j.exposure;
        if(j.stage==Stage::Invoiced && (j.starter || !financial(j.kind)))
            notYetDue[j.client]+=j.gross-j.advance;
        if(j.stage==Stage::Accepted || j.stage==Stage::Working || j.stage==Stage::Review ||
           j.stage==Stage::Ready || j.stage==Stage::Transit) prepaid[j.client]+=j.advance;
    }
    for(int id=1;id<=CityCount;++id) {
        if(chronicle::reserved(id) || !chronicle::settled(id,w.now)) continue;
        openFirms(w,id);
        const auto m=market(id,w.now,Retail,pathAt(w,id));
        const Amount day=std::max<Amount>(1,baseAmount(w,id,m.rent+m.wage));
        const int growth=bounded(m.econ.growth/55,-45,30);
        for(int role=0;role<3;++role) {
            auto& f=actor(w,firmId(id,role));
            // A full acquisition transfers operations to a playable branch.
            // The former firm remains as a valuation record only.
            if(f.equityShare==100) continue;
            if(f.insolvent) {
                if(!f.contracted && !f.book.get(Receivables) && !f.book.get(LoanBook) &&
                   !f.equityShare && w.now>=f.insolvent+90*Day) {
                    setup(w,id,role,m);
                    if(id==w.spec.city) note(w,"新企业在当地开业，竞争格局发生变化。");
                }
                continue;
            }
            ++activeCount[id];
            const auto random=mix(w.spec.seed,f.id,unsigned(w.now/Day));
            const Amount before=f.book.profit();
            f.lastSales=0;
            const int payers=bounded(95+growth+int(random%35)-15+(100-f.price)*2+
                                      3*f.quality-(role==1?m.competition/4+retailShare[id]:0),35,175);
            // The local business customer puts accepted inputs to use. Its
            // outstanding orders and advances cannot create turnover early.
            const auto inputs=f.book.get(Work)-prepaid[f.id];
            if(inputs>0) {
                const auto proceeds=ratio(inputs,bounded(97+payers/10+growth/2,65,140),100);
                f.book.post(Materials,Work,inputs);
                f.book.post(Cash,Sales,proceeds);
                f.lastSales+=proceeds;
            }
            const int target=(role==0?1800:280)+f.employees*10;
            const int needed=std::max(0,target-f.lots);
            if(!role) {
                if(f.supplier && needed>0 &&
                   (sameMarket(f.city,actor(w,f.supplier).city,w.now) ||
                    tradeStatus(actor(w,f.supplier).city,f.city,w.now,Wholesale).empty()))
                    procure(f,actor(w,f.supplier),std::max<Amount>(1,day/6),needed/6);
                const int make=int(std::min<Amount>(target-f.lots,f.book.cash()/std::max<Amount>(1,day/9)));
                if(make>0) {
                    f.book.post(Inventory,Cash,make*std::max<Amount>(1,day/9));
                    f.lots+=make;
                }
            } else {
                auto& s=actor(w,f.supplier);
                procure(f,s,std::max<Amount>(1,day*s.price/420),needed);
            }
            const int count=std::min(f.lots,int(Amount(role==0?500:250)*payers/100));
            const Amount operating=day*(20+f.employees*5);
            if(count>0) {
                const Amount value=std::max<Amount>(1,ratio(count*day,role==0?26:58,100));
                supply(f,count,value,false);
            }
            expense(f.book,Payroll,operating*3/4);
            expense(f.book,Rent,operating/4);
            const auto externalDebt=std::max<Amount>(0,-f.book.get(Borrowings)-issued[f.id]);
            expense(f.book,Funding,interest(externalDebt,m.econ.lending,30));
            if(random%67==3 || (growth< -20 && random%14==1)) {
                ++f.defaults;
                expense(f.book,CreditLoss,day*(50+int(random%130)));
            }
            f.lastResult=f.book.profit()-before;
            if(f.lastResult>0) {
                if(f.book.cash()>=day*180 && f.employees<16 && f.lots<target/2) ++f.employees;
                const Amount distribution=std::min(f.book.cash()/3,f.lastResult/2);
                if(distribution>0) {
                    f.book.post(Capital,Cash,distribution);
                    if(f.equityShare) payDividend(w,id,f.kind,ratio(distribution,f.equityShare,100),"被投企业分红");
                }
            } else if(f.employees>2) --f.employees;
            f.price=bounded(f.price+(f.lots<target/3?2:-2)+(growth>5?1:0),80,130);
            if(role==1 && retailShare[id]>0) {
                if(f.lastResult<=0 || f.lots>target/2) f.price=std::max(80,f.price-2);
                else if(f.quality<4 && f.book.cash()>day*60 && random%3==0) {
                    expense(f.book,Operations,day*4);++f.quality;
                    f.lastResult=f.book.profit()-before;
                }
            }
            const auto overdue=-f.book.get(Payables)-notYetDue[f.id];
            if(f.book.equity()<=0 || overdue>day*25+f.book.cash()) {
                f.insolvent=w.now; f.employees=0; ++failed[id];
                absorb(w,f);
            }
        }
    }
    auto defaults=[&](int id) {
        return activeCount[id]?10000*failed[id]/activeCount[id]:0;
    };
    w.path.defaultIndex=defaults(w.spec.city);
    for(auto& local:w.otherPaths) local.path.defaultIndex=defaults(local.city);
}
} // namespace engine
} // namespace world
