#include "engine.hpp"

namespace world {
using namespace engine;
namespace engine {
bool starting(const Unit& u) {return highBarrier(u.kind) && !u.licensed && !u.mandated;}
bool needsStock(const Unit& u) {return stockBased(u.kind) && !starting(u);}
int partnerId(const Unit& u) {return u.partner ? u.partner:u.city;}
bool customerIsFirm(const Unit& u) {
    if(starting(u)) return true;
    switch(u.kind) {
        case Retail: case Food: case Hotel: case Repair: case School: case Care:
        case Sports: case Fund: case Broker: return false;
        default:return true;
    }
}
int orderSize(const Unit& u) {return starting(u)?1:route(u.kind).lot;}
int capacity(const Unit& u) {
    const int n=u.staff+u.shift;
    if(starting(u)) return n;
    switch(u.kind) {
        case Mine: case Power: case Build: case Rental: case Freight: case Factory:
            return std::min(n,u.equipment);
        case Farm: return u.equipment;
        case Hotel: case Property: case Sports: return std::min(n+1,u.equipment);
        case Software: case Research: case Media: return n;
        case Care: case School: return u.staff;
        default: return n+u.equipment-1;
    }
}
int clientCapacity(const Unit& u) {
    if(starting(u)) return 0;
    // A crew can finish another installation before its existing customers
    // churn. Keep support obligations distinct from simultaneous new work.
    switch(u.kind) {
        case Property: return orderSize(u)*u.equipment;
        case Telecom: return 4*orderSize(u)*u.equipment;
        case School: return orderSize(u)*u.staff*(3+u.skill/3)+6*(u.equipment-1);
        case Software: return orderSize(u)*(u.staff*(4+u.skill)+2*(u.equipment-1));
        case Bank: return u.staff*(110+u.skill*10)+u.equipment*10;
        // Annual policies need less routine support than new applications.
        // A renewal desk also increases the number of policies it can follow.
        case Broker: return u.staff*(260+u.skill*12)+40*(u.equipment-1);
        case Fund: return u.staff*(12+u.skill*4);
        default: return 0;
    }
}
int clientsInService(const World& w,int id) {
    int count=0;
    for(const auto& j:w.jobs) if(j.site==id && !j.starter && j.stage!=Stage::Completed &&
                                 j.stage!=Stage::Inbound) count+=j.units;
    return count;
}
int staffing(const World& w,int id) {
    int used=0;
    for(const auto& j:w.jobs) if(j.site==id && (j.stage==Stage::Working ||
       j.stage==Stage::Review || j.stage==Stage::Ready)) used+=j.staff;
    return used;
}
}
std::string productName(const Unit& u) {
    return starting(u)?route(u.kind).starter:route(u.kind).product;
}
namespace {
Amount supplierPrice(const World& w,const Unit* u,bool alternate=false) {
    const auto m=localMarket(w,*u);
    Amount cost=m.input;
    const bool import=u->kind==Retail && u->partner && !alternate;
    if(import) {
        const auto b=border(u->city,u->partner,w.now,u->kind,pathAt(w,u->city));
        const auto local=market(u->partner,w.now,u->kind,pathAt(w,u->partner));
        cost=baseAmount(w,u->partner,local.input);
        cost=ratio(cost,10000+b.fee+b.duty+std::min(4000,b.transitHours*3),10000);
    }
    const auto* vendor=firm(w,firmId(import?u->partner:u->city,0));
    const int quoteIndex=alternate ? 123:vendor && vendor->contracts ? vendor->price:100;
    const int grade=u->quality==2 ? 112 : u->quality==0 ? 93:100;
    return std::max<Amount>(1,ratio(cost,quoteIndex*grade,10000));
}
// Reserve the oldest compatible lots for signed work in contract order.
// Only unallocated goods can be promised to a new buyer. A paid shipment
// covers an existing order only if the crew could still finish on time.
struct Materials {
    Unit free;
    Amount cash=0,delegated=0,linked=0;
};
bool awaitingMaterials(const Job& j) {
    return j.stage==Stage::Accepted && !j.starter && stockBased(j.kind);
}
Materials allocate(const World& w,const Unit& u,bool alternate=false) {
    Materials plan;
    plan.free.lots=u.lots;plan.free.stock=u.stock;plan.free.stockCost=u.stockCost;
    struct Delivery {int grade,left;Tick due;};
    std::vector<Delivery> arriving;
    for(const auto& j:w.jobs) if(j.site==u.id && j.stage==Stage::Inbound && j.due>w.now)
        arriving.push_back({j.quality,j.units,j.due});
    Unit order;
    order.city=u.city;order.id=u.id;order.kind=u.kind;order.partner=u.partner;
    std::array<Amount,3> prices{};
    for(const auto& j:w.jobs) if(j.site==u.id && awaitingMaterials(j)) {
        const int grade=j.legacy?0:j.quality;
        const int reserved=std::min(j.units,usableStock(plan.free,grade));
        if(reserved) takeStock(plan.free,grade,reserved);
        int left=j.units-reserved;
        for(auto& d:arriving) {
            if(!left) break;
            if(!d.left || d.grade<grade || (j.deadline && finishAt(d.due,j.duration,j.kind,false,j.shift)>j.deadline)) continue;
            const auto use=std::min(d.left,left);
            left-=use;d.left-=use;
        }
        Amount cost=0;
        if(left) {
            order.quality=std::max(grade,u.quality);
            auto& price=prices[order.quality];
            if(!price) price=supplierPrice(w,&order,alternate);
            cost=price*left;
            if(u.quality>=grade) plan.linked=std::min(MaxAmount,plan.linked+std::min(j.advance,cost));
        }
        plan.cash=std::min(MaxAmount,plan.cash+std::max<Amount>(0,cost+j.fee-j.advance));
        if(j.delegated) plan.delegated=std::min(MaxAmount,plan.delegated+cost+j.fee);
    }
    return plan;
}
int season(int k,const City& c,int month) {
    const int m=c.lat<0?(month+5)%12+1:month;
    if(k==Hotel || k==Sports) return m==7 || m==8 || m==12 ? 28:m==2 || m==3 ? -22:0;
    if(k==Power) return m==1 || m==7 || m==8 || m==12?30:-10;
    if(k==School) return m==2 || m==9 ? 35:-5;
    if(k==Food) return m==1 || m==12?20:0;
    if(k==Farm) return m>=8 && m<=10?-15:8;
    return 0;
}
// Maximum cumulative outflow before the new batch gets paid. A small
// invoice tomorrow cannot fund an entire month of salaries. Do not count
// renewals, uncertain performance fees, or the principal of partner loans.
Amount liquidityNeed(const World& w,Tick until,CashForecast* forecast=nullptr) {
    const auto close=nextClose(w.now),month=nextMonth(w.now);
    if(until<=close && until<=month && !forecast && (!w.rescue || w.rescueDue>=until)) return 0;
    const Amount daily=dailyCost(w);
    const auto tax=month<until?ratio(std::max<Amount>(0,w.book.profit()-w.monthProfit),
                                  localMarket(w,mainSite(w)).tax,10000):0;
    auto regular=[&](Tick t) {return daily*(t>close?1+(t-close-1)/Day:0);};
    // The quote path has already deducted all existing payables from
    // available capital. The calendar starts from cash and dates each bill.
    std::vector<std::pair<Tick,Amount>> obligations;
    if(forecast) {
        for(const auto& b:w.bills) if(b.due<until) obligations.emplace_back(b.due,b.amount);
        std::sort(obligations.begin(),obligations.end());
    }
    std::size_t bill=0;
    Amount paid=0;
    auto dueBefore=[&](Tick t) {
        while(bill<obligations.size() && obligations[bill].first<t) paid+=obligations[bill++].second;
        return regular(t)+paid+(t>month?tax:0)+(w.rescue && w.rescueDue<t?w.rescue:0);
    };
    std::vector<std::pair<Tick,Amount>> receipts;
    for(const auto& j:w.jobs) {
        if(j.due<=w.now || j.due>=until || (j.client && firm(w,j.client)->insolvent)) continue;
        Amount receipt=0;
        if(j.stage==Stage::Invoiced)
            receipt=j.mandated?j.service:j.gross-j.advance;
        if(j.stage==Stage::Active && j.kind==Bank && !j.mandated)
            receipt=j.exposure+j.gross-j.loss;
        if(j.stage==Stage::Active && j.kind==Fund)
            receipt=interest(j.exposure,j.rate,30)/(j.mandated?2:1)-j.fee;
        if(receipt>0) receipts.emplace_back(j.due,ratio(receipt,90,100));
    }
    std::sort(receipts.begin(),receipts.end());
    // Follow events in chronological order. At the same instant a receipt
    // arrives before payroll and bills. A late receipt cannot fund a morning
    // shortfall, even when the end-of-day balance is positive.
    Amount incoming=0,spent=0,peak=0;
    std::size_t index=0;
    auto through=[&](Tick exclusive,CashDay* row) {
        Amount draw=spent-incoming;
        const auto oldIncome=incoming,oldSpend=spent;
        while(index<receipts.size() && receipts[index].first<exclusive) {
            const auto& r=receipts[index++];
            draw=std::max(draw,dueBefore(r.first)-incoming);
            incoming=std::min(MaxAmount,incoming+r.second);
        }
        spent=dueBefore(exclusive);
        draw=std::max(draw,spent-incoming);
        peak=std::max(peak,draw);
        if(row) {
            row->until=exclusive-1;
            row->receipts=incoming-oldIncome;
            row->operations=regular(exclusive)-regular(exclusive-Day);
            row->obligations=spent-oldSpend-row->operations;
            row->balance=forecast->opening+incoming-spent;
            row->lowest=forecast->opening-draw;
        }
    };
    if(forecast) {
        Tick tick=w.now+1;
        for(auto& row:forecast->days) {tick+=Day;through(tick,&row);}
    } else through(until,nullptr);
    return peak;
}
int demand(const World& w,const Unit& u,Quote& q,const Market& m) {
    const auto& r=route(u.kind);
    const auto* rival=firm(w,firmId(u.city,1));
    const bool competing=rival && !rival->insolvent && rival->employees && rival->equityShare<100;
    const int competitorPrice=competing?rival->price:115;
    q.rivals=competing ? m.competition+2*rival->employees:m.competition/2;
    const int segment=u.segment==1 ? 30:u.segment==2 ? -30:0;
    const int quality=(u.quality-1)*(u.segment==2?29:13);
    const int priceEffect=(u.price-100)*(r.elasticity+segment)/100;
    const auto ads=activeAds(u,w.now,u.segment);
    const int reach=ads?int(ratio(ads,100,ads+4*m.wage)):0;
    const int brand=(u.loyalty-50)/3;
    const auto marketKey=unsigned((u.city*RouteCount+u.kind)*3+u.segment);
    const auto jitter=mix(w.spec.seed,unsigned(w.now/Day),marketKey);
    const int noise=int(jitter%15)-7;
    const auto d=date(w.now);
    const bool realistic=w.spec.difficulty==Difficulty::Realistic;
    const auto week=mix(w.spec.seed^0x4f8bu,unsigned(w.now/(7*Day)),marketKey);
    const int seasonalOrders=int(week%41)-20;
    int factor=95+(m.reach-100)+season(u.kind,city(u.city),d.month)+noise+
        (competitorPrice-100)/2+(50-q.rivals)/3+brand+quality-priceEffect+
        (u.segment==1?12:u.segment==2?-14:0)+u.skill*2+(realistic?seasonalOrders:seasonalOrders/2);
    if(u.price>competitorPrice+15 && !financial(u.kind))
        factor-=std::max(0,u.price-competitorPrice-(u.quality==2?18:12))*2;
    if(u.kind==Bank && !starting(u)) factor-=(u.rate-m.econ.lending-150)/12;
    if(u.kind==Broker && !starting(u)) factor+=u.risk==2?12:u.risk==0?-5:0;
    if(u.kind==Fund && !starting(u)) factor-=(u.price-100)/2;
    // The tutorial is a repeatable experiment. Price, quality, segment and
    // advertising still alter the result on the first day.
    const bool firstMarket=w.spec.difficulty==Difficulty::Standard &&
        w.spec.city==3 && w.spec.year==2010 && w.spec.kind==Retail &&
        u.id==1 && !u.partner && !w.failures && w.now<nextClose(w.foundedAt);
    if(firstMarket)
        factor=100+quality-priceEffect+(u.segment==1?12:u.segment==2?-14:0);
    // Hiring improves throughput. It does not create a second local market.
    const bool lending=u.kind==Bank && !starting(u);
    const int leads=starting(u)?2:lending?(u.mandated?12:8):financial(u.kind)?8:
                    u.kind==Food || u.kind==Repair || u.kind==Care?4:2;
    const int addressable=orderSize(u)*leads;
    q.audience=std::max(1,addressable*(100+reach+u.channel*28)/100);
    if(realistic) {
        factor-=bounded((q.rivals-25)/4,0,22);
        if(u.kind==Bank && !starting(u)) factor-=std::max(0,(u.rate-m.econ.lending-200)/15);
    }
    q.conversion=bounded(factor*50,0,9750);
    q.repeat=bounded(u.loyalty*50+u.skill*70,0,6500);
    const auto& cohort=u.customers[u.segment];
    int taken=cohort.served;
    for(const auto& outlet:w.sites)
        if(outlet.id!=u.id && outlet.city==u.city && outlet.kind==u.kind && starting(outlet)==starting(u))
            taken+=outlet.customers[u.segment].served;
    // Replay the same market without this campaign. Both paths include
    // loyal customers, the same fractional leads and underwriting policy.
    const int baseAudience=std::max(1,addressable*(100+u.channel*28)/100);
    const int returning=firstMarket?0:std::min(baseAudience/3,int(ratio(cohort.regulars,q.repeat,10000)));
    auto demandAt=[&](int audience) {
        int visitors=returning+int(ratio(audience-returning,q.conversion,10000));
        if(!visitors && audience<=4 && q.conversion>0 &&
            mix(w.spec.seed^0xa575u,unsigned(w.now/Day),marketKey)%10000<unsigned(audience*q.conversion))
            visitors=1;
        return visitors;
    };
    auto eligible=[&](int customers,int audience) {
        if(!lending) return customers;
        return u.risk==0?(customers+1)/2:u.risk==2?std::min(audience,customers+(customers+2)/3):customers;
    };
    q.prospects=demandAt(q.audience);
    int visitors=eligible(q.prospects,q.audience);
    q.shared=taken-cohort.served;
    q.returning=std::max(0,returning-cohort.served);
    if(q.shared>0) q.feedback="同城网点已服务同一客群 "+to_string(q.shared)+r.unit;
    else if(lending && u.risk==0) q.feedback="审慎筛选减少可办申请，审核成本较高，逾期风险较低";
    else if(lending && u.risk==2) q.feedback="放宽筛选增加申请，需核对逾期损失与合作方底线";
    else if(priceEffect>12) q.feedback="报价偏高，部分客户转向竞品。可降价或转向品质客群";
    else if(u.segment==2 && u.quality<2) q.feedback="品质客群更在意交付标准，考虑升级品质";
    else if(u.loyalty<45) q.feedback="履约表现影响复购，请优先处理逾期和返工";
    else if(returning) q.feedback="有回头客，保持品质和交期有利于复购";
    else q.feedback="本地竞争报价约为参考价的 "+to_string(competitorPrice)+"%，调整定位可改变成交率";
    visitors-=taken;
    if(!starting(u)) {
        q.clientLimit=clientCapacity(u);
        if(u.kind==Care) visitors=std::min(visitors,u.staff*orderSize(u));
        if(u.kind==Hotel || u.kind==Sports || u.kind==Power)
            visitors=std::min(visitors,orderSize(u)*u.equipment-u.demandUsed);
        if(datedBooking(u.kind)) {
            int slots=capacity(u);
            for(const auto& j:w.jobs) if(j.site==u.id && beforeDelivery(j.stage)) --slots;
            if(slots<=0) {visitors=0;q.feedback="当前档期已订满，先履约、退订或扩充产能";}
        }
    }
    if(q.clientLimit) {
        q.clients=clientsInService(w,u.id);
        visitors=std::min(visitors,q.clientLimit-q.clients);
    }
    if(reach) {
        const int organic=std::max(0,eligible(demandAt(baseAudience),baseAudience)-taken);
        q.promoted=std::max(0,visitors-organic);
    }
    return std::max(0,visitors);
}
}
CashForecast forecast(const World& w) {
    CashForecast result;
    if(w.bankrupt) return result;
    result.reserved=outstandingCommitments(w)-w.book.get(Deposits)/5-w.book.get(Advances);
    result.opening=w.book.cash()-result.reserved;
    const auto peak=liquidityNeed(w,w.now+7*Day+1,&result);
    result.gap=std::max<Amount>(0,peak-result.opening);
    return result;
}
Amount sevenDayGap(const World& w) {return forecast(w).gap;}
Amount stockPrice(const World& w,int siteId,bool alternate) {
    const auto* u=site(w,siteId);
    return u?supplierPrice(w,u,alternate):0;
}
namespace engine {
Amount linkedPurchase(const World& w,const Unit& u,bool alternate) {
    return allocate(w,u,alternate).linked;
}
Amount outstandingCommitments(const World& w,int id) {
    Amount amount=0;
    std::vector<int> stores;
    for(const auto& j:w.jobs) if((beforeDelivery(j.stage) || (!id && j.stage==Stage::Transit)) &&
        (!id || (j.site==id && j.delegated))) {
        if(awaitingMaterials(j)) {
            if(std::find(stores.begin(),stores.end(),j.site)==stores.end()) stores.push_back(j.site);
        } else {
            // The cash forecast has already isolated refundable advances.
            // Employee limits still apply to the full authorized cost.
            const auto hold=!id && j.stage==Stage::Accepted?std::max<Amount>(0,j.hold-j.advance):j.hold;
            amount=std::min(MaxAmount,amount+hold);
        }
    }
    for(int store:stores) {
        const auto plan=allocate(w,*site(w,store));
        amount=std::min(MaxAmount,amount+(id?plan.delegated:plan.cash));
    }
    return amount;
}
Amount cashPlan(const World& w,Tick until) {return liquidityNeed(w,until);}
}
Quote quote(const World& w,int id,int count) {
    auto* selected=site(w,id);
    if(!selected) {Quote q;q.reason="未知网点";return q;}
    return offerFor(w,*selected,count);
}
Quote engine::offerFor(const World& w,const Unit& u,int count) {
    Quote q;
    const int id=u.id;
    const auto& r=route(u.kind);
    const auto m=localMarket(w,u);
    q.starter=starting(u);
    q.mandated=u.mandated;
    q.product=productName(u);
    q.unit=q.starter?"次":r.unit;
    q.work=q.starter?"收集资料与完成服务":r.work;
    q.handover=q.starter?"提交服务记录并收款":r.handover;
    if(u.mandated) {
        q.work=u.kind==Bank?"核对授信材料":u.kind==Broker?"收集投保资料":"核对受托资料";
        q.handover=u.kind==Bank?"递交银行复核":u.kind==Broker?"递交持牌经纪机构":"交由管理人建仓";
    }
    q.term=q.starter ? 0:u.kind==Bank ? u.term:r.term;
    if(!q.starter && !financial(u.kind) && q.term) {
        if(u.segment==1) q.term+=std::min(7,q.term+1);
        if(u.segment==2) q.term/=2;
    }
    const int buyerCity=(u.kind==Retail && !q.starter)?u.city:partnerId(u);
    q.client=customerIsFirm(u)?firmId(buyerCity,2):0;
    q.buyer=q.starter?"本地企业":audienceName(u.kind,u.segment);
    const Firm* buyer=firm(w,q.client);
    if(buyer) q.buyer=firmName(*buyer)+" · "+q.buyer;
    if(buyerCity!=u.city) q.buyer=std::string(cityName(buyerCity,w.now))+" · "+q.buyer;
    q.capacity=capacity(u); q.used=staffing(w,id);
    q.available=demand(w,u,q,m);
    if(buyer && !q.starter && u.kind==Bank)
        q.buyer+=" · 今日申请 #"+to_string(u.customers[u.segment].served+q.shared+1);
    int maximum=orderSize(u);
    if(u.kind==Retail) maximum=100+25*(u.equipment-1);
    if(u.kind==Food) maximum=maximum*(100+25*(u.equipment-1))/100;
    if(u.kind==Wholesale) maximum=orderSize(u)*2;
    if(!q.starter && u.segment==2 && maximum>1 && u.kind!=Freight)
        maximum=std::max(1,maximum*3/4);
    if(u.kind==Mine && u.licensed) {
        int free=u.resource;
        for(const auto& j:w.jobs)
            if(j.site==id && !j.starter && j.stage==Stage::Accepted) free-=j.units;
        maximum=std::max(0,std::min(maximum,free));
    }
    q.units=count>0?count:std::min(maximum,q.available);
    auto gate=operationBlock(w,u);
    if(w.bankrupt) q.reason="企业已清算，请重新创业";
    else if(!gate.empty()) q.reason=gate;
    else if(pendingDecision(w)) q.reason=decisionMessage(w);
    else if(w.now<u.stopUntil) q.reason="网点准备中，预计 "+stamp(u.stopUntil)+" 开业";
    else if(w.now%Day<32 || w.now%Day>=80) q.reason="洽谈时间为 08:00 至 20:00，下一营业日可继续接待";
    else if(w.book.get(Payables)<0 && w.book.cash()==0) q.reason="有到期欠款，请先安排资金";
    else if(buyer && (buyer->insolvent || buyer->employees==0)) q.reason="客户停业，等待替代客户或切换交易市场";
    else if(u.kind==Mine && u.licensed && !maximum) q.reason="剩余矿藏已用尽或预订，请在员工授权页安排勘探";
    else if(q.clientLimit && q.clients>=q.clientLimit)
        q.reason=u.kind==School?"在读班额已满，招聘教师、投入教研或等待结业。":
                 u.kind==Software?"在用席位已达支持上限，扩充团队或升级可靠性测试。":
                 financial(u.kind)?"在服务的客户已满。可招聘、培训，或等合同到期。":"剩余容量不足，请扩容或等现有合同到期";
    else if(w.jobs.size()>=MaxOpenJobs) q.reason="在途记录过多，请处理回款或到期续约";
    else if(count<0 || count>maximum || count>q.available) q.reason="批量超出可用需求或每批容量";
    else if(!q.units) q.reason=q.feedback.find("档期")!=std::string::npos?q.feedback:
        "当前客群已满足。调价、推广、切换客群或等下一营业日";
    if(!q.reason.empty()) return q;
    q.duration=4*(q.starter || (u.mandated && u.kind==Bank) ? 4:r.hours);
    if(!q.starter && u.kind==Freight) q.duration+=u.segment==1?16:u.segment==2?-12:0;
    if(!q.starter && u.kind==Bank) q.duration+=u.risk==0?4:u.risk==2?-4:0;
    // Multi-day project estimates describe calendar days with a daytime team.
    if(!q.starter && r.hours>=24 && (u.kind==Research || u.kind==Build || u.kind==Media ||
        u.kind==Software || u.kind==Property || u.kind==School)) q.duration/=2;
    if(!q.starter && (u.kind==Factory || u.kind==Repair || u.kind==Research || u.kind==Build || u.kind==Software))
        q.duration=std::max<Tick>(4,ratio(q.duration,100,100+6*u.skill+20*u.shift));
    const Amount day=m.rent+m.wage;
    Amount cost=q.starter ? day/4:needsStock(u)?supplierPrice(w,&u):m.input;
    if(!needsStock(u)) cost=std::max<Amount>(1,ratio(cost,100+12*(u.quality-1),100));
    // Quote the same weighted cost that the work order will consume.
    // When stock only covers part of the batch, just the shortfall is bought.
    if(!q.starter && (u.kind==Power || u.kind==Water)) cost=ratio(cost,100-std::min(20,(u.equipment-1)*4),100);
    if(!q.starter && u.kind==Freight) {
        if(u.segment==1) cost=ratio(cost,89,100);
        if(u.segment==2) cost=ratio(cost,110,100);
        cost+=m.input*std::max(0,orderSize(u)-q.units)/(q.units*(u.segment==1?6:3));
    }
    if(!q.starter && u.kind==Research) cost+=m.input*u.skill/20;
    if(needsStock(u)) {
        auto estimate=[&](const Unit& free) {
            q.stockNeeded=std::max(0,q.units-usableStock(free,u.quality));
            q.cost=existingCost(free,u.quality,q.units)+cost*q.stockNeeded;
        };
        if(std::any_of(w.jobs.begin(),w.jobs.end(),[&](const Job& j){return j.site==id && awaitingMaterials(j);}))
            estimate(allocate(w,u).free);
        else estimate(u);
    }
    else q.cost=cost*q.units;
    q.price=std::max<Amount>(1,ratio(q.starter?day*3:m.price,u.price,100));
    if(!q.starter && (u.kind==Farm || u.kind==Mine)) {
        const int month=date(w.now).month;
        const int cycle=int(mix(w.spec.seed,month,u.city)%31)-15;
        q.price=ratio(q.price,100+cycle+bounded(m.econ.growth/100,-10,10),100);
    }
    if(!q.starter && u.kind==Wholesale && q.units>r.lot) q.price=ratio(q.price,93,100);
    q.total=q.price*q.units;
    if(!q.starter && financial(u.kind)) {
        q.principal=m.price;
        if(u.kind==Bank) {
            // An applicant requests a working-capital amount. A price slider
            // cannot enlarge it. Size is constrained by the buyer's equity.
            const int amounts[]={100,110,90,105,85,65,115,100};
            const auto& pool=u.customers[u.segment];
            const int offset=w.now/Day>u.stopUntil/Day+1?
                int(mix(w.spec.seed,unsigned(w.now/Day),u.city)%8):0;
            const int ticket=amounts[(offset+pool.served+q.shared)%8]+(u.segment==1?-10:u.segment==2?15:0);
            const Amount clientCapacity=buyer?std::max<Amount>(0,buyer->book.equity()):m.price;
            q.principal=std::min(clientCapacity,ratio(m.price,ticket,100));
            if(!q.principal) q.reason="申请企业已无承贷能力，等待新的客户";
            q.cost=ratio(q.cost,u.risk==0?110: u.risk==2?92:100,100);
            q.total=interest(q.principal,u.rate,u.term);
            const int stress=bounded(-m.econ.growth/100,0,75)+pathAt(w,u.city).defaultIndex/10+
                int(ratio(u.failures,1000,500+u.delivered))+std::max(0,u.rate-m.econ.lending-250)/25;
            const int screening=u.quality==0?18:u.quality==2?-6:0;
            const int base=(u.risk==0?12:u.risk==2?66:30)+stress+std::max(0,ticket-100)/2+
                screening+(u.segment==1?-3:u.segment==2?8:0)-2*std::max(0,u.skill-2)+
                (w.spec.difficulty==Difficulty::Realistic?8:0);
            q.defaultBps=bounded(int(ratio(base,u.term,30)),1,6500);
            q.lgd=bounded(3000+(u.risk-1)*500+stress*3,1000,8500);
            q.riskLoss=ratio(q.principal,Amount(q.defaultBps)*q.lgd,100000000);
            q.funding=interest(q.principal,bounded(m.econ.lending-216,50,3500),u.term);
            // The partner pays more for a documented, lower-risk file. The
            // interest margin still has to support that fee after expected loss.
            q.service=u.mandated?ratio(q.principal,18+(u.risk==0?3:0)+(u.quality-1)*2,10000):0;
            const Book& lender=u.mandated?u.institution:w.book;
            // Each accepted application already has a claim on the
            // issuer's liquidity, even before credit review is complete.
            Amount promised=0,cashDue=0;
            for(const auto& j:w.jobs) if(j.kind==Bank && !j.starter && beforeDelivery(j.stage) &&
                j.mandated==u.mandated && (!u.mandated || j.site==u.id)) {
                promised=std::min(MaxAmount,promised+j.principal);
                cashDue=std::min(MaxAmount,cashDue+j.principal+j.service);
            }
            const auto liquid=u.mandated?lender.cash():availableCapital(w);
            const auto need=u.mandated?q.service:q.cost;
            if(liquid<cashDue+q.principal+need)
                q.reason="扣除已签申请后放款资金不足，请等待回款或查看下一份";
            if(lender.equity()*5<lender.get(LoanBook)+promised+q.principal)
                q.reason="未收回与已签贷款超过内部资本限额";
            if(u.mandated && q.total<q.funding+q.riskLoss+q.service)
                q.reason="合作银行预计无法覆盖风险和资金成本，请调整报价或客户风险";
        } else if(u.kind==Broker) {
            q.principal=ratio(q.principal,u.price,100);
            q.total=ratio(q.principal,10+u.risk*2,100);
            if(u.mandated) q.service=q.total*2/3;
            q.lapseBps=bounded(500+400*u.risk-100*u.skill+(1-u.quality)*180+
                std::max(0,u.price-110)*15,100,3000);
            q.riskLoss=ratio(q.mandated?q.service:q.total,q.lapseBps,10000);
        } else {
            q.total=interest(q.principal,120*u.price/100,30);
            q.fee=ratio(q.principal,1,10000);
            if(u.mandated) q.service=q.total/2;
        }
        q.price=q.total;
    }
    if(!q.starter && !financial(u.kind)) {
        q.fee+=ratio(q.total,variableRate(u.kind),100);
        if(q.term && buyer) {
            const int stress=20*std::min(45,buyer->defaults)+
                bounded(-m.econ.growth/12,0,200)+pathAt(w,u.city).defaultIndex/30;
            const bool realistic=w.spec.difficulty==Difficulty::Realistic;
            q.defaultBps=!realistic && !u.delivered?0:bounded((realistic?28:7)+stress+
                q.term*(realistic?5:2)+(u.segment==1?48:0)-u.skill*3,1,2500);
            q.lgd=2500;
            q.riskLoss=ratio(q.total-(u.kind==Build?q.total/2:0),Amount(q.defaultBps)*q.lgd,100000000);
        }
    }
    // Charge the channel against our own fee, never the partner's interest,
    // loan principal, insurance premium or client assets.
    if(u.channel) q.fee+=ratio(q.mandated?q.service:q.total,5,100);
    if(buyerCity!=u.city) {
        auto b=border(u.city,buyerCity,w.now,u.kind,pathAt(w,u.city));
        q.fee+=ratio(q.total,b.fee+b.duty+std::min(3000,b.transitHours*2),10000);
    }
    q.contribution=(u.mandated?q.service:q.total-q.funding)-q.cost-q.fee-
        (u.mandated && u.kind==Bank?0:q.riskLoss);
    if(buyer && (u.kind!=Bank || q.starter) && buyer->book.cash()-buyer->contracted<q.total)
        q.reason="客户流动资金有限，请减小批量或改选市场";
    // Estimate the peak draw for this batch and what must stay liquid until
    // a payment can arrive. Prepayments are not sales. Existing confirmed
    // invoices can shorten the wait, unsigned future work cannot.
    q.upfront=needsStock(u)?supplierPrice(w,&u)*q.stockNeeded:q.cost;
    q.commitment=q.upfront+q.fee;
    if(!q.starter && (u.kind==Build || u.kind==School || u.kind==Sports || u.kind==Hotel))
        q.upfront=std::max<Amount>(0,q.upfront-q.total/(u.kind==Build?5:2));
    const bool loan=!q.starter && u.kind==Bank;
    if(loan && !u.mandated) {q.upfront+=q.principal;q.commitment+=q.principal;}
    const int term=loan && u.mandated?0:q.term;
    q.ready=finishAt(w.now,q.duration,u.kind,q.starter,u.shift);
    q.deadline=q.ready+(datedBooking(u.kind)?Day:(u.segment==2?2:4)*Day);
    q.receipt=q.ready+Tick(term)*Day;
    if(u.partner && !financial(u.kind))
        q.receipt+=4*border(u.city,u.partner,w.now,u.kind,pathAt(w,u.city)).transitHours;
    if(term && u.kind!=Fund) q.upfront+=q.fee;
    q.bridge=liquidityNeed(w,q.receipt);
    q.returning=std::min(q.units,q.returning);
    q.promoted=std::min(q.units-q.returning,std::max(0,q.promoted-std::max(0,q.available-q.units)));
    return q;
}

Permit permit(const World& w,int siteId) {
    Permit result;
    const auto* u=site(w,siteId);
    if(!u || u->licensed) {result.gap=result.mandateGap="无需重复申请";return result;}
    const auto m=localMarket(w,*u);
    const Amount daily=m.wage+m.rent;
    result.staff=financial(u->kind)?3:2;
    result.skill=financial(u->kind)?2:1;
    result.credit=financial(u->kind)?65:62;
    result.completed=financial(u->kind)?5:3;
    result.capital=daily*route(u->kind).capitalDays;
    result.cost=daily*(financial(u->kind)?8:4);
    if(u->kind==Bank) result.capital=std::max(result.capital,m.price/3);
    const int year=date(w.now).year;
    if(financial(u->kind) && std::string(city(u->city).iso)=="CN" &&
       ((u->kind==Bank && year>=1996) || (u->kind==Fund && year>=2004) ||
        (u->kind==Broker && w.now>=at(2009,10,1)))) {
        // City commercial bank, public fund manager or nationwide insurance broker.
        result.historical=true;
        const Amount yuan=u->kind==Broker ? (w.now<at(2013,4,27)?10000000:50000000):100000000;
        result.capital=baseAmount(w,u->city,yuan*100);
    }
    result.gap=operationBlock(w,*u);
    if(!result.gap.empty()) {result.mandateGap=result.gap;return result;}
    if(w.restrictedUntil>w.now) result.gap="重组限制尚未解除";
    else if(u->paidBatches<result.completed) result.gap="再完成 "+to_string(result.completed-u->paidBatches)+" 次前期服务并收款";
    else if(u->staff<result.staff) result.gap="再招聘 "+to_string(result.staff-u->staff)+" 人，组成 "+to_string(result.staff)+" 人团队";
    else if(u->skill<result.skill) result.gap="培训到 "+to_string(result.skill)+" 级";
    else if(w.credit<result.credit) result.gap="企业信用须达到 "+to_string(result.credit);
    else if(availableCapital(w)<result.cost) result.gap="现金不足以支付审核成本";
    result.mandateGap=(!financial(u->kind) || u->mandated)?"不适用持牌机构合作":result.gap;
    auto permission=[&](chronicle::Action action) {
        return chronicle::denial(chronicle::evaluate(w.spec.city,u->city,w.now,u->kind,action));
    };
    const auto licence=permission(chronicle::Action::Licence);
    const auto mandate=permission(chronicle::Action::Mandate);
    if(!licence.empty()) result.gap=licence;
    if(!mandate.empty()) result.mandateGap=mandate;
    if(result.gap.empty()) {
        Amount allocated=0;
        for(const auto& other:w.sites) if(other.id!=siteId && financial(other.kind) && other.licensed)
            allocated+=other.allocatedCapital;
        const Amount net=std::min(w.book.equity(),availableCapital(w))-allocated-result.cost;
        if(net<result.capital) result.gap="自营资本尚缺 "+cash(w,result.capital-net);
    }
    return result;
}
} // namespace world
