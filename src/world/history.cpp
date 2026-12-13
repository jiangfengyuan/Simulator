#include "catalog.hpp"
#include "../chronicle/chronicle.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace world {
namespace {
constexpr int NA=-2147483647;
struct YearRow {
    const char* iso;
    int year;
    Amount fx;
    int lending, inflation, growth, income, mpd, population;
};
struct PolicyRow { const char* iso; int month, rate; };
#include "history.inc"
struct MonthlyFx {
    const char *iso,*unit;
    int start,end,offset;
};
#include "exchange.inc"

const YearRow* record(const char* iso,int year) {
    const auto it=std::lower_bound(std::begin(history),std::end(history),year,
        [iso](const YearRow& r,int y) {
            const int cmp=std::strcmp(r.iso,iso);
            return cmp<0 || (cmp==0 && r.year<y);
        });
    return it!=std::end(history) && it->year==year && std::strcmp(it->iso,iso)==0?it:nullptr;
}
int monthEnd(const char* iso,int reference) {
    const auto it=std::upper_bound(std::begin(rates),std::end(rates),reference,
        [iso](int m,const PolicyRow& r) {
            const int cmp=std::strcmp(iso,r.iso);
            return cmp<0 || (cmp==0 && m<r.month);
        });
    return it!=std::begin(rates) && std::strcmp((it-1)->iso,iso)==0?(it-1)->rate:NA;
}
bool in(const char* list,const std::string& iso) {
    for(const char* p=list;p[0] && p[1];p+=2)
        if(iso[0]==p[0] && iso[1]==p[1]) return true;
    return false;
}
Amount estimateFx(const std::string& money,int year) {
    if(money=="USD") return 1000000;
    if(money=="EUR") return 920000;
    if(money=="GBP") return year<1932?232000:357000;
    if(money=="JPY") return year<1946?2000000:360000000;
    if(money=="TWD") return 31000000;
    if(money=="HKD") return 5700000;
    if(money=="CNY") return 2460000;
    if(money=="第一套人民币") return 24600000000LL;
    if(money=="银元") return 2000000;
    if(money=="INR") return 4760000;
    if(money=="DEM") return 4200000;
    if(money=="旧法郎") return year<1940?15000000:350000000;
    if(money=="LKR" || money=="PKR") return 5000000;
    return 1000000;
}
bool redenominated(const std::string& money) {
    return money=="TRL" || money=="MXP" || money=="PLZ" || money=="ROL" ||
        money=="RUR" || money=="AZM" || money=="GHC" || money=="BYR" ||
        money=="ZMK" || money=="ILP" || money=="ILR";
}
Amount monthFx(const char* code,const Currency& currency,const Date& d) {
    if(currency.estimated || d.year>2024) return 0;
    const int previous=(d.year-1900)*12+d.month-2;
    const char* area=currency.book=="EUR" && d.year>=1999?"XM":code;
    const auto row=std::lower_bound(std::begin(series),std::end(series),area,
        [](const MonthlyFx& r,const char* key){return std::strcmp(r.iso,key)<0;});
    if(row==std::end(series) || std::strcmp(row->iso,area) || previous<row->start || previous>=row->end) return 0;
    const auto n=exchange[row->offset+previous-row->start];
    if(!n) return 0;
    if(currency.book==row->unit) return n;
    // BIS expresses legacy denominations in the later reporting unit.
    if((std::strcmp(row->unit,"EUR")==0 && currency.scale!=1000000) ||
       redenominated(currency.book) || currency.book=="TMM")
        return ratio(n,currency.scale,1000000);
    return 0;
}
int historicalCycle(int y) {
    if(y>=1930 && y<=1932) return -550;
    if(y==1974 || y==1982 || y==1998 || y==2009 || y==2020) return -180;
    return y>=1950 && y<1973?430:250;
}
// The union removed customs duties for the six before it removed internal
// formalities. Later entrants follow the dated membership table, not today's map.
bool dutyFree(int a,int b,Tick t) {
    if(t<at(1968,7,1)) return false;
    auto party=[t](int id) {
        if(!chronicle::member(id,t)) return false;
        if(t>=at(1993)) return true;
        if(id==173 && t<at(1990,10,3)) return false;
        return in("FRDEBENLITLU",city(id).iso);
    };
    return party(a) && party(b);
}
}

Currency currency(int id,Tick t) {
    const auto& p=chronicle::accountingUnit(id,t);
    return {p.book,p.cash,p.scale,p.estimate!=0};
}
std::string currencyName(int id,Tick now) {
    const auto cur=currency(id,now);
    if(cur.cash!=cur.book) return cur.book+" 记账 / "+cur.cash+" 现金";
    return cur.book;
}

Economy economy(int id,Tick t,const Path& path) {
    Economy e;
    const auto& c=city(id);
    const auto d=date(t);
    const int y=d.year;
    e.money=currency(id,t);
    // Calendar-year observations are never read from the year in progress.
    // This is a retrospective baseline, not a reconstruction of release dates.
    e.referenceYear=std::min(y-1,2024);
    const auto* row=record(c.iso,e.referenceYear);
    const auto* previous=record(c.iso,e.referenceYear-1);
    const bool extrapolate=y>2024;
    if(extrapolate) e.sources|=Simulated;
    if(row && row->population>0) e.populationK=row->population;
    if(row && row->income>0) {
        e.income=row->income;
        if(!extrapolate) e.sources|=IncomeRecord;
    } else if(row && row->mpd>0) {
        // Relative purchasing power only, never mixed into the exchange-rate field.
        e.income=int(ratio(row->mpd,60,100));
        if(!extrapolate) e.sources|=Maddison;
    } else e.income=y<1950?1600:y<1980?2800:5900;
    if(row && row->growth!=NA && !extrapolate) {
        e.baseGrowth=row->growth;
        e.sources|=GrowthRecord;
    } else if(row && previous && row->mpd && row->population && previous->mpd && previous->population && !extrapolate) {
        e.baseGrowth=int(ratio(Amount(row->mpd)*row->population,10000,Amount(previous->mpd)*previous->population))-10000;
    } else if(extrapolate) e.baseGrowth=int(mix(819,unsigned(y/2),c.continent)%701)-145;
    else e.baseGrowth=historicalCycle(e.referenceYear);
    e.growth=e.baseGrowth+path.growthShift;
    if(row && row->inflation!=NA && !extrapolate) {
        e.inflation=row->inflation; e.sources|=InflationRecord;
    } else e.inflation=extrapolate?int(mix(457,y,c.continent)%480):y<1950?170:350;
    // Policy observations are month-end. During January, use the previous December.
    const int month=d.month==1?(y-1)*100+12:y*100+d.month-1;
    e.policy=extrapolate ? NA : monthEnd(e.money.book=="EUR"?"XM":c.iso,month);
    if(e.policy!=NA) e.sources|=PolicyRecord;
    else e.policy=bounded(e.inflation+120,50,1800);
    if(!extrapolate && row && row->lending!=NA) {
        e.baseRate=row->lending; e.sources|=LendingRecord;
    } else e.baseRate=e.policy+275;
    e.lending=bounded(e.baseRate+path.rateShift,0,1000000);
    auto quote=monthFx(c.iso,e.money,d);
    const auto prior=currency(id,at(e.referenceYear,12,31));
    const bool newEuro=e.money.book=="EUR" && prior.book!="EUR" && !prior.estimated;
    if(row && row->fx && !e.money.estimated && (prior.book==e.money.book || newEuro ||
       redenominated(prior.book) || prior.book=="TMM")) {
        e.baseFx=newEuro?ratio(row->fx,1000000,prior.scale):row->fx;
        // Some WDI series were expressed retrospectively in post-reform units.
        // The World Bank series for pre-2009 TMM and pre-1972 ZMK
        // already uses the then-current denomination. BIS has rebased it.
        if(redenominated(e.money.book) && !(e.money.book=="ZMK" && y<1972))
            e.baseFx=ratio(e.baseFx,e.money.scale,1000000);
        if(!extrapolate) e.sources|=FxRecord;
    } else e.baseFx=quote?quote:estimateFx(e.money.book,y);
    if(e.money.book=="USD") e.baseFx=1000000;
    // Never combine unreconciled series across an extreme break in units.
    // Fall back to the annual series and show its provenance in the UI.
    if(quote && std::max(quote,e.baseFx)/std::min(quote,e.baseFx)>=15) quote=0;
    const int change=(e.money.book=="USD" || e.money.book=="HKD" || e.money.book=="AED") ?
        0:bounded(path.fxShift+(extrapolate ? int(mix(19,y,c.continent)%801)-400:0),-3000,6000);
    e.fx=std::max<Amount>(1,ratio(e.baseFx,10000+change,10000));
    if(quote) e.sources|=FxMonthly;
    e.baseSpot=quote?quote:e.baseFx;
    e.spot=std::max<Amount>(1,ratio(e.baseSpot,10000+change,10000));
    return e;
}
std::string sourceName(const Economy& e,int flag) {
    if(e.sources&Simulated) return "模拟";
    if(flag==FxRecord && (e.sources&FxMonthly)) return "BIS 月末";
    if(flag==IncomeRecord && (e.sources&Maddison)) return "MPD 推算";
    if(e.sources&flag) return flag==PolicyRecord ? "BIS 月末" : "世行年度";
    return "推算";
}
std::string provenance(const Economy& e) {
    return (e.sources&Simulated?std::string("2024 年后模拟 · "):
        "年度参照 "+std::to_string(e.referenceYear)+" · ")+"汇率 "+sourceName(e,FxRecord)+" · 贷款 "+sourceName(e,LendingRecord)+
        " · 政策 "+sourceName(e,PolicyRecord)+" · 产出 "+sourceName(e,IncomeRecord)+
        " · 增长 "+sourceName(e,GrowthRecord)+" · 物价 "+sourceName(e,InflationRecord);
}

Market market(int id,Tick t,int k,const Path& path) {
    const City& c=city(id);
    const Route& r=route(k);
    Market m;
    m.econ=economy(id,t,path);
    const auto& e=m.econ;
    const int y=date(t).year;
    const auto context=chronicle::conditions(id,t,k);
    // Absent estimates use a neutral town scale. A predecessor is never
    // promoted by a number for a later, geographically larger city.
    const int pop=context.people;
    const int size=std::min(context.scaleCap,!pop?2:pop>=10000000?6:pop>=5000000?5:
        pop>=2000000?4:pop>=800000?3:pop>=250000?2:pop>=80000?1:0);
    m.scale=size; m.cityPopulation=pop; m.populationYear=context.counted;
    m.historicalDelay=context.delay;
    m.econ.lending=bounded(e.lending+context.credit,0,1000000);
    const int income=bounded(e.income,250,150000);
    const int wealth=bounded(70+income/192,70,360);
    const int access=y<1950?57:y<1970?70:y<1990?83:y<2000?92:100;
    m.cluster=context.cluster;
    m.transport=bounded((55+size*6+context.transport)*access/100,22,115);
    m.reach=bounded(45+size*9+(wealth-100)/7+bounded(e.growth,-3000,2000)/110+
                    m.cluster/2+path.jobs/100+context.reach,35,180);
    m.competition=bounded(18+size*6+wealth/15+m.cluster+path.entrants/4,10,105);
    m.talent=bounded((45+size*4+wealth/5+m.cluster)*access/100+context.talent,20,150);
    m.rentIndex=bounded(58+size*7+(wealth-100)/2+m.cluster,35,285);
    m.wageIndex=bounded(wealth+size*3-18+m.cluster/2,35,400);
    // Model the burden of operating profits, not a statutory tax return.
    m.tax=in("HKSGAE",c.iso)?1500:in("FRDEJPUSBR",c.iso)?2900:2500;
    if(y<1950) m.tax=1200;
    if(y>=1980 && y<2008 && std::strcmp(c.iso,"CN")==0)
        m.tax=(t>=at(1980,8,26) && (id==4 || id==15))?1500:3300;
    // Upper bound keeps hyperinflation and small-denomination currencies playable.
    const int priceLevel=bounded(100+(wealth-100)/3+(access-100),20,230);
    m.unitIndex=int(std::max<Amount>(2,std::min<Amount>(2000000,ratio(priceLevel,e.fx,6770269))));
    // Fixed first-shop teaching basket. This calibration represents the
    // tutorial, not observed Guangzhou wages, rent or retail prices.
    if(id==3 && k==Retail && y==2010) m.unitIndex=m.wageIndex=m.rentIndex=100;
    m.wage=std::max<Amount>(1,ratio(55LL*m.unitIndex,m.wageIndex,100));
    m.rent=std::max<Amount>(1,ratio(45LL*m.unitIndex,m.rentIndex,100));
    m.input=std::max<Amount>(1,ratio(r.cost*Amount(m.unitIndex),100-m.cluster/3,10000));
    m.price=std::max<Amount>(1,ratio(r.price*Amount(m.unitIndex),bounded(100+(wealth-100)/8,80,145),10000));
    if(id==3 && k==Retail && y==2010) {m.input=r.cost; m.price=r.price;}
    m.capital=std::max((m.wage+m.rent)*45,m.input*r.lot*3);
    if(r.term>0 && !highBarrier(k)) {
        const Amount payroll=m.wage*2+m.rent;
        const int cycle=(r.hours+23)/24+r.term;
        // Trade and project operators need working capital for their
        // collection cycle. A shop with immediate payment needs much less.
        const int batches=k==Wholesale?cycle:std::max(2,(cycle*24+r.hours-1)/r.hours);
        m.capital=std::max(m.capital,m.input*r.lot*batches+payroll*(cycle+2));
    }
    if(highBarrier(k)) {
        // A fund service business carries a three-person payroll, onboarding
        // expenses and custody costs for a month before collecting its first fee.
        const Amount payroll=m.wage*3+m.rent;
        m.capital=(m.wage+m.rent)*45;
        if(k==Fund) m.capital=std::max(m.capital,payroll*38+m.input*30);
        if(k==Broker) m.capital=std::max(m.capital,payroll*21+m.input*14);
    }
    return m;
}

Border border(int home,int target,Tick now,int k,const Path& path) {
    if(home==target || target==0) return {};
    const auto h=market(home,now,k,path), f=market(target,now,k);
    const bool international=!sameMarket(home,target,now);
    const auto d=date(now);
    const bool customsUnion=dutyFree(home,target,now);
    const bool noInternalBorder=customsUnion && now>=at(1993);
    Border result;
    if(h.econ.money.book!=f.econ.money.book) {
        result.rate=std::max<Amount>(1,ratio(h.econ.spot,1000000,f.econ.spot));
        result.fee=d.year<1980 ? 250:75;
    }
    if(shipment(k)) {
        const int speed=d.year<1950?17:d.year<1980?28:45;
        result.transitHours=2+distanceKm(home,target)*200/(speed*(h.transport+f.transport))+
                            (international && !noInternalBorder ? 24:0);
        if(international && !customsUnion) {
            // Ordinary, non-excisable cargo. No origin certificate, no
            // preferential rate. Accession to the WTO is not a tariff cut.
            const int importer=k==Retail?home:target;
            // The free-port regimes predate the transfers of administration.
            const bool freePort=importer==28 || importer==29;
            result.duty=freePort?0:(d.year<1980?1500:700);
            // A licensed operator can be mandatory despite free-port status.
            // The 2% service cost and 24 hours are game parameters.
            const auto gate=chronicle::historicalTrade(home,target,now,k);
            if(gate.allowed() && std::strncmp(gate.id,"agent-",6)==0) {
                result.agency=200;
                result.transitHours+=24;
            }
        }
    } else result.transitHours=international ? (d.year<1990?48:8):1;
    result.transitHours=std::max(1,result.transitHours+h.historicalDelay+f.historicalDelay);
    return result;
}
} // namespace world
