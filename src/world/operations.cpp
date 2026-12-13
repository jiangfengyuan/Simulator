#include "engine.hpp"

namespace world {
using namespace engine;
const char* gradeName(int grade) {
    return grade==2?"精选":grade==0?"经济":"标准";
}
int usableStock(const Unit& u,int grade) {
    int units=0;
    for(const auto& lot:u.lots) if(lot.grade>=grade) units+=lot.units;
    return units;
}
Amount payroll(const World& w,const Unit& u) {
    const auto wage=localMarket(w,u).wage;
    return wage*std::max(u.staff,u.payrollStaff)+ratio(wage,u.overtime,4);
}
namespace engine {
void receiveStock(Unit& u,Tick time,int grade,int count,Amount cost) {
    require(count>0 && grade>=0 && grade<=2 && cost>=0 && u.stockCost<=MaxAmount-cost &&
            u.stock<=2000000-count,"入库数量或成本超限");
    // Older lots of the same grade may be pooled. Never merge different grades.
    if(u.lots.size()>=256) {
        for(auto a=u.lots.begin();a!=u.lots.end();++a) {
            auto b=std::find_if(a+1,u.lots.end(),[&](const StockLot& lot){return lot.grade==a->grade;});
            if(b!=u.lots.end()) {
                a->units+=b->units;a->cost+=b->cost;
                u.lots.erase(b);
                break;
            }
        }
    }
    u.lots.push_back({time,grade,count,cost});
    u.stock+=count;u.stockCost+=cost;
}
namespace {
// Use FIFO within a grade, upgrading only once that grade is exhausted.
// The preview and the actual issue walk exactly the same lots.
Amount issue(const Unit& source,Unit* write,int grade,int count) {
    Amount basis=0;
    for(int g=grade;g<=2 && count>0;++g) {
        for(std::size_t i=0;i<source.lots.size() && count>0;++i) {
            const auto& batch=source.lots[i];
            if(batch.grade!=g) continue;
            const int n=std::min(count,batch.units);
            const Amount part=ratio(batch.cost,n,batch.units);
            if(write) {
                write->lots[i].units-=n;write->lots[i].cost-=part;
                write->stock-=n;write->stockCost-=part;
            }
            basis+=part;count-=n;
        }
    }
    if(write) {
        auto& v=write->lots;
        v.erase(std::remove_if(v.begin(),v.end(),[](const StockLot& lot){return lot.units==0;}),v.end());
    }
    return basis;
}
}
Amount existingCost(const Unit& u,int grade,int count) {return issue(u,nullptr,grade,count);}
Amount takeStock(Unit& u,int grade,int count) {
    require(count>0 && usableStock(u,grade)>=count,"库存品质或数量不满足合同");
    return issue(u,&u,grade,count);
}
void addCampaign(Unit& u,Tick end,int segment,Amount cost) {
    require(cost>0 && cost<=MaxAmount-u.ads && cost<=MaxAmount-u.marketingSpend,"推广支出超限");
    // Spend at the same instant for one audience shares the same expiry.
    auto same=std::find_if(u.campaigns.begin(),u.campaigns.end(),[&](const Campaign& c){
        return c.end==end && c.segment==segment;
    });
    if(same!=u.campaigns.end()) same->cost+=cost;
    else u.campaigns.push_back({end,segment,cost});
    u.ads+=cost;u.marketingEnd=std::max(u.marketingEnd,end);u.marketingSpend+=cost;
}
void expireCampaigns(Unit& u,Tick now) {
    auto& ads=u.campaigns;
    if(ads.empty() || ads.front().end>now) return;
    for(const auto& c:ads) if(c.end<=now) u.ads-=c.cost;
    ads.erase(std::remove_if(ads.begin(),ads.end(),[&](const Campaign& c){return c.end<=now;}),ads.end());
    if(ads.empty()) u.marketingEnd=0;
}
Amount activeAds(const Unit& u,Tick now,int segment) {
    Amount impact=0;
    for(const auto& c:u.campaigns) if(c.end>now && c.segment==segment) {
        // Day one has full reach. Each elapsed day loses 10% of the original reach.
        const auto age=std::max<Tick>(0,(now+7*Day-c.end)/Day);
        impact+=ratio(c.cost,10-age,10);
    }
    return impact;
}
bool datedBooking(int kind) {return kind==Hotel || kind==Sports || kind==School || kind==Care;}
bool beforeDelivery(Stage stage) {
    return stage==Stage::Accepted || stage==Stage::Working || stage==Stage::Ready || stage==Stage::Review;
}
Tick finishAt(Tick start,Tick work,int kind,bool starter,int shift) {
    // Crops grow, rooms stay occupied and trucks travel while the office is closed.
    if(!starter) switch(kind) {
        case Farm: case Freight: case Hotel: case Rental: case Power: case Mine: case Sports:
            return start+work;
        default: break;
    }
    const Tick open=32,close=shift?88:80;
    Tick day=start/Day*Day;
    if(start-day>=close) day+=Day;
    start=std::max(start,day+open);
    if(start+work<=day+close) return start+work;
    work-=day+close-start;
    return day+Day*(1+(work-1)/(close-open))+open+1+(work-1)%(close-open);
}
} // namespace engine
} // namespace world
