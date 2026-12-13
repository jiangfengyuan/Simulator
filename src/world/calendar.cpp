#include "engine.hpp"
#include <limits>

namespace world {
using namespace engine;
namespace {
Tick nextMorning(Tick t) {
    Tick morning=t/Day*Day+32;
    return t<morning?morning:morning+Day;
}
bool scheduled(Stage s) {
    return s==Stage::Working || s==Stage::Transit || s==Stage::Inbound ||
           s==Stage::Invoiced || s==Stage::Active;
}
bool finishedTrading(const World& w) {
    if(!closingOnly(w)) return false;
    if(liquidationDate(w)>w.now) return false;
    for(const auto& j:w.jobs)
        if((scheduled(j.stage) && j.due>w.now) || (beforeDelivery(j.stage) && j.deadline>w.now)) return false;
    for(const auto& b:w.bills) if(b.due>w.now) return false;
    return true;
}
void billsDue(World& w) {
    orderBills(w);
    Amount unpaid=0;
    for(auto& b:w.bills) if(b.due<=w.now && b.amount) {
        const auto gap=billBlock(w,b);
        if(!gap.empty()) {
            if(b.due==w.now) notice(w,"应付 "+cash(w,b.amount)+" 保留，暂不能跨境结算。"+gap);
            continue;
        }
        const Amount amount=std::min(w.book.cash(),b.amount);
        pay(w,b.site,0,Payables,Cash,amount,"支付到期账款");
        if(b.supplier) receive(actor(w,b.supplier),amount);
        b.amount-=amount;
        if(b.amount) {
            if(!b.arrears) b.arrears=w.now;
            b.due=w.now+Day;unpaid+=b.amount;
        }
    }
    if(unpaid) {
        // One failed settlement, irrespective of how many vintages it holds.
        w.credit=std::max(0,w.credit-2);
        notice(w,"未付账款 "+cash(w,unpaid)+"。请安排资金或申请重组。");
    }
    w.bills.erase(std::remove_if(w.bills.begin(),w.bills.end(),[](const Bill& b){
        return !b.amount;
    }),w.bills.end());
    if(w.rescue && w.rescueDue<=w.now) {
        const Amount paid=std::min(w.book.cash(),w.rescue);
        pay(w,0,0,Borrowings,Cash,paid,"救助款到期归还");
        w.rescue-=paid;
        w.rescueDue=w.rescue?w.now+Day:0;
        if(!w.rescue) w.rescueLate=0;
        else if(!w.rescueLate) w.rescueLate=w.now;
        if(w.rescue) notice(w,"救助尚未结清，仍需偿还 "+cash(w,w.rescue));
    }
}
void lossOfStock(World& w,Unit& u) {
    if(!u.stock || !perishables(u.kind)) return;
    const int lost=std::min(u.stock,std::max(1,u.stock/(u.kind==Food?4:14)));
    const auto value=takeStock(u,0,lost);
    pay(w,u.id,0,Materials,Inventory,value,"过期库存损耗");
}
void financeCharges(World& w) {
    const auto e=localMarket(w,mainSite(w)).econ;
    const Amount debt=-w.book.get(Borrowings);
    // Carry fractional interest to the next day. Split the multiplication so
    // a large loan does not overflow before the division.
    const auto rate=bounded(e.lending,0,100000);
    const Amount rem=debt%3650000*rate+w.interestRest;
    const Amount value=debt/3650000*rate+rem/3650000;
    w.interestRest=rem%3650000;
    if(!debt) w.interestRest=0;
    if(value) {
        const auto ordinary=w.lender?ratio(value,debt-w.rescue,debt):0;
        if(ordinary) settleCost(w,0,Funding,ordinary,"借款计息",w.lender);
        if(value>ordinary) settleCost(w,0,Funding,value-ordinary,"外部融资计息");
    }
    const Amount deposits=-w.book.get(Deposits);
    if(deposits>0) {
        settleCost(w,0,Funding,interest(deposits,bounded(e.policy,0,2000),1),"存款利息");
        if(pathAt(w,mainSite(w).city).pressure>600 || w.credit<45) {
            const Amount requested=std::max<Amount>(1,deposits/12);
            pay(w,0,0,Deposits,Cash,std::min(requested,w.book.cash()),"存款人提款");
            if(w.book.cash()<deposits/5) notice(w,"集中提款，流动性不足。暂停放款并补充现金。");
        }
    }
}
bool delegated(World& w,const Command& c) {
    // Manager failures must be atomic too. A small working set handles the
    // commands whose failure can occur after their first posting.
    try {
        if(c.op==Op::Deliver || c.op==Op::Start || c.op==Op::Collect) {
            World candidate=w;
            perform(candidate,c,true);
            w=std::move(candidate);
        } else perform(w,c,true);
        return true;
    } catch(const std::invalid_argument& e) {
        notice(w,"员工等待批准 · "+std::string(e.what()),c.target);
        return false;
    }
}
bool awaitingShipment(const World& w,int id) {
    for(const auto& j:w.jobs) if(j.site==id && j.stage==Stage::Inbound) return true;
    return false;
}
bool restock(World& w,int id,int units,const Job* signedOrder=nullptr) {
    const Unit& u=unit(w,id);
    const int grade=signedOrder?(signedOrder->legacy?0:signedOrder->quality):u.quality;
    const int have=usableStock(u,grade);
    if(!needsStock(u) || have>=units) return true;
    if(u.quality<grade) {
        notice(w,"已签订单需要"+std::string(gradeName(grade))+"品质，请调整采购档位");
        return false;
    }
    if(awaitingShipment(w,id)) return false;
    if(!(u.authorized&Purchasing)) {
        notice(w,"网点 #"+to_string(id)+" 缺货，亲自采购或授权采购");
        return false;
    }
    Command buy;
    buy.op=Op::Buy; buy.site=id; buy.value=units-have;
    const auto& supplier=actor(w,firmId(u.kind==Retail?partnerId(u):u.city,0));
    if(supplier.insolvent || supplier.lots<buy.value) {
        const auto extra=(stockPrice(w,id,true)-stockPrice(w,id))*buy.value;
        const auto q=signedOrder?Quote{}:quote(w,id,units);
        if((signedOrder && signedOrder->gross<=signedOrder->cost+signedOrder->fee+extra) ||
           (!signedOrder && (!q.reason.empty() || q.contribution<=extra ||
            q.contribution-extra<ratio(q.total,u.minMargin,10000) ||
            u.spent+outstandingCommitments(w,id)+q.commitment+extra>u.budget ||
            availableCapital(w)<q.upfront+q.bridge+outstandingCommitments(w)+u.reserve+extra))) {
            notice(w,"供应不足，备选渠道可能亏损，需本人决定");
            return false;
        }
        buy.option=1;
    }
    if(!delegated(w,buy)) return false;
    return usableStock(unit(w,id),grade)>=units;
}
}
namespace engine {
void closeDay(World& w) {
    for(auto& u:w.sites) {
        if(u.closes.empty()) u.closes.push_back({});
        if(!trading(u)) continue;
        const auto m=localMarket(w,u);
        settleCost(w,u.id,Payroll,payroll(w,u),u.overtime?"工资及已发生加班费":"当日工资");
        u.payrollStaff=0;u.overtime=0;
        for(const auto& j:w.jobs)
            if(j.site==u.id && j.stage==Stage::Working && j.shift && j.due>nextMorning(w.now))
                u.overtime=u.staff;
        settleCost(w,u.id,Rent,m.rent,"网点租金");
        settleCost(w,u.id,Operations,siteOverhead(w,u),"场地、设备及固定运营支出");
        lossOfStock(w,u);
        u.spent=0; u.demandUsed=0;
        closeCustomers(w,u);
    }
    financeCharges(w);
    for(auto& u:w.sites) append(u.closes,outletTotals(u),31);
    auto s=today(w);
    append(w.days,s,90);
    if(w.days.size()>=3 && s.profit<0 && w.days[w.days.size()-2].profit<0 &&
       w.days[w.days.size()-3].profit<0 && availableCapital(w)<dailyCost(w)*7)
        notice(w,"连续亏损，现金不足 7 天。检查库存、账期和工资。");
    if(s.cash<=0) notice(w,"现金耗尽。可以催收、融资、重组或自愿清算。");
    evaluateChallenge(w);
    w.opening=s.cash; w.openingIncome=w.book.income(); w.openingProfit=w.book.profit();
    w.dailyJobs=0;w.capex=0;w.financeFlow=0;
}
void adjustCity(World& w,int id,Path& path) {
    const auto d=date(w.now);
    int workers=0,sites=0;
    for(const auto& u:w.sites) if(trading(u) && u.city==id) {workers+=u.staff;++sites;}
    path.jobs=workers;
    auto branch=[&](const std::string& description) {
        ++path.branches;
        const auto text=std::string(cityName(id,w.now))+" · "+description;
        append(w.branches,Event{w.now,text},64);
        notice(w,"本局分岔 · "+text);
    };
    // Relative size matters. A single shop cannot set the world's rates.
    const int weight=bounded(workers/5+sites*3+path.influence/4,0,300);
    const int leverage=bounded(int(std::min<Amount>(200,ratio(w.book.liabilities(),100,
                                          std::max<Amount>(1,w.book.assets())))),0,200);
    const int stress=bounded((leverage-45)*weight/10+path.defaultIndex,0,1000);
    path.pressure=(path.pressure*3+stress)/4;
    const bool systemic=workers>0 && weight>=65;
    // A response to a shock is only possible where the event applied.
    // Local effects start at the next monthly close, never in advance.
    bool baseline=false;
    const int previous=chronicle::dayKey(at(d.month==1?d.year-1:d.year,d.month==1?12:d.month-1));
    const int current=chronicle::dayKey(w.now);
    if(systemic) for(const auto* e:chronicle::timeline(id,w.now,-1,false))
        if(e->from>=previous && e->from<current && e->credit>=50) baseline=true;
    if(systemic && path.pressure>=550 && (path.lastShock==0 || d.year-path.lastShock>4)) {
        path.lastShock=d.year;path.growthShift=-430;path.rateShift=240;path.fxShift=1400;
        branch("企业杠杆与客户违约叠加，信贷收缩提前。融资成本上升、需求下降。");
    } else if(baseline && systemic && leverage<25 && path.defaultIndex<60) {
        path.growthShift=250; path.rateShift=-70; path.fxShift=-350;
        branch("集团维持低负债和供应链付款，缓和本地衰退，融资溢价下降。");
    } else {
        path.growthShift=path.growthShift*95/100;
        path.rateShift=path.rateShift*96/100;
        path.fxShift=path.fxShift*97/100;
    }
    if(systemic && path.innovation>=400*(path.techYears+1) && path.techYears<5) {
        ++path.techYears;
        branch("持续研发并扩大商业应用，技术扩散较基准提前 "+to_string(path.techYears)+" 年。");
    }
}
void adjustHistory(World& w) {
    adjustCity(w,w.spec.city,w.path);
    for(auto& local:w.otherPaths) adjustCity(w,local.city,local.path);
}
void month(World& w) {
    marketCycle(w);
    ventureMonth(w);
    adjustHistory(w);
    for(auto& u:w.sites) {
        if(!trading(u)) continue;
        if(u.assetValue) {
            const Amount depreciation=std::max<Amount>(1,u.assetValue/60);
            pay(w,u.id,0,world::Depreciation,Equipment,depreciation,"设备月度折旧");
            u.assetValue-=depreciation;
        }
    }
    const Amount profit=w.book.profit()-w.monthProfit;
    if(profit>0) {
        const auto tax=ratio(profit,localMarket(w,mainSite(w)).tax,10000);
        settleCost(w,0,Tax,tax,"上月经营所得税估算");
        if(w.ownerShare<100 && !overdueBalance(w)) {
            const Amount share=std::min(freeForGrowth(w)/5,ratio(profit-tax,100-w.ownerShare,200));
            if(share) {
                // Distribution is an equity withdrawal, not a tax-deductible operating cost.
                pay(w,0,0,Capital,Cash,share,"股东分配");
            }
        }
    }
    w.monthProfit=w.book.profit();
    if(date(w.now).month==1) note(w,"新年度经济基准已更新，查看当地市场及利率。");
}
void runManagers(World& w) {
    for(int id=1;id<=int(w.sites.size());++id) {
        const auto policy=unit(w,id).authorized;
        if(!policy || !trading(unit(w,id)) || unit(w,id).stopUntil>w.now) continue;
        unit(w,id).lastManaged=w.now;
        std::vector<int> pending;
        for(const auto& j:w.jobs) if(j.site==id && (j.stage==Stage::Accepted || j.stage==Stage::Ready ||
             j.stage==Stage::Overdue)) pending.push_back(j.id);
        bool halted=false;
        for(int number:pending) {
            auto& j=active(w,number);
            if(!contractBlock(w,j).empty()) continue;
            const auto stage=j.stage;
            Command c;c.site=id;c.target=number;
            if(stage==Stage::Ready && (policy&Fulfilment)) c.op=Op::Deliver;
            else if(stage==Stage::Accepted && (policy&Fulfilment)) {
                if(staffing(w,id)>=capacity(unit(w,id))) continue;
                if(!restock(w,id,j.units,&j)) {halted=true;break;}
                c.op=Op::Start;
            } else if(stage==Stage::Overdue && (policy&Collections)) {
                if(j.kind==Bank || j.gross-j.advance>unit(w,id).budget) {
                    notice(w,"重大逾期业务，需本人决定催收、展期或核销",j.id);
                    halted=true;break;
                }
                c.op=Op::Collect;
            }
            else continue;
            if(!delegated(w,c)) {halted=true;break;}
        }
        compact(w);
        if(halted || w.now%Day<32 || w.now%Day>=80 || !(policy&SalesDesk)) continue;
        if(!w.attention.empty() && starting(unit(w,id))) continue;
        const int limit=capacity(unit(w,id));
        for(int i=0;i<limit && staffing(w,id)<limit;++i) {
            auto q=feasibleOffer(w,id,true);
            const auto& team=unit(w,id);
            const bool reviewing=team.kind==Bank && !starting(team) && q.principal && q.available;
            if(reviewing && !delegationBlock(w,team,q).empty()) {
                // Screen the queue without consuming it. If the entire queue
                // fails, the owner can still change terms or review it manually.
                Unit trial=team;
                for(int n=1;n<q.available;++n) {
                    ++trial.customers[trial.segment].served;
                    ++trial.demandUsed;
                    const auto candidate=offerFor(w,trial,0);
                    if(!delegationBlock(w,trial,candidate).empty()) continue;
                    auto& outlet=unit(w,id);
                    outlet.customers[outlet.segment].served+=n;
                    outlet.demandUsed+=n;
                    note(w,"网点 #"+to_string(id)+" 筛除 "+to_string(n)+" 份不符合条件的贷款申请");
                    q=candidate;
                    break;
                }
            }
            if(!q.reason.empty() && !reviewing) break;
            auto& outlet=unit(w,id);
            const auto block=delegationBlock(w,outlet,q);
            if(!block.empty()) {
                const auto text=policyNotice(id)+block;
                if(!outlet.notified || outlet.notified/Day!=w.now/Day) {
                    if(!outlet.spent && (reviewing || w.jobs.empty() || outlet.reserve>=availableCapital(w) ||
                        q.commitment>outlet.budget || q.defaultBps>outlet.riskLimit)) notice(w,text);
                    else note(w,text);
                    outlet.notified=w.now;
                }
                break;
            }
            if(w.now%Day==32 && w.attention.empty() && outlet.notified!=w.now) {
                const auto review=fasterSettlement(w,outlet,q,true);
                if(!review.title.empty()) {
                    notice(w,policyNotice(id)+review.reason);
                    outlet.notified=w.now;
                    outlet.lastManaged=0; // resume after one tick if the owner declines
                    break;
                }
            }
            if(!restock(w,id,q.units)) break;
            Command sign;sign.site=id;sign.op=Op::Accept;sign.value=q.units;
            if(!delegated(w,sign)) break;
            if(!(policy&Fulfilment)) {notice(w,"员工已接洽新业务，等待本人开工",w.jobs.back().id);break;}
            Command start;start.op=Op::Start;start.site=id;start.target=w.jobs.back().id;
            if(!delegated(w,start)) break;
        }
    }
}
} // namespace engine
Tick nextEvent(const World& w) {
    Tick next=std::min(nextMorning(w.now),std::min(nextClose(w.now),nextMonth(w.now)));
    const Tick midnight=w.now/Day*Day+Day;
    if(w.spec.version>=2 && midnight<next && chronicle::boundary(midnight)) next=midnight;
    for(const auto& j:w.jobs) if(scheduled(j.stage) && j.due>w.now) next=std::min(next,j.due);
    for(const auto& j:w.jobs) if(beforeDelivery(j.stage) && j.deadline>w.now) next=std::min(next,j.deadline);
    for(const auto& b:w.bills) if(b.due>w.now) next=std::min(next,b.due);
    if(w.rescue && w.rescueDue>w.now) next=std::min(next,w.rescueDue);
    const auto end=liquidationDate(w);
    if(end>w.now) next=std::min(next,end-w.now>Day?end-Day:end);
    for(const auto& u:w.sites) {
        if(!u.campaigns.empty() && u.campaigns.front().end>w.now)
            next=std::min(next,u.campaigns.front().end);
        if(u.stopUntil>w.now) next=std::min(next,u.stopUntil);
        if(u.authorized) next=std::min(next,u.lastManaged?nextMorning(w.now):w.now+1);
    }
    return next;
}
bool advance(World& w,Tick target) {
    require(!w.bankrupt,"已清算，请选择再创业");
    require(target>w.now && target<at(2401),"请选择当前时刻以后、2401 年以前的目标时间");
    if(pendingDecision(w)) throw std::invalid_argument(decisionMessage(w));
    if(finishedTrading(w)) throw std::invalid_argument(decisionMessage(w));
    clearAttention(w,0);
    while(w.now<target) {
        const auto next=nextEvent(w);
        require(next>w.now,"时间调度异常");
        if(next>target) {w.now=target;break;}
        w.now=next;
        for(auto& u:w.sites) expireCampaigns(u,w.now);
        // First suspend new commitments. Already-due obligations remain
        // on the books even at an exact midnight change of regime.
        if(w.now%Day==0) inspectHistory(w);
        if(w.now%Day==0 && date(w.now).day==1) closeCredit(w);
        // At equal timestamps: receipts/inbound goods, work, due bills,
        // day close, month open, then delegated actions in branch order.
        for(int pass=0;pass<2;++pass) {
            for(auto& j:w.jobs) if(scheduled(j.stage) && j.due<=w.now &&
                (pass==1)==(j.stage==Stage::Working)) onEvent(w,unit(w,j.site),j);
        }
        expireOrders(w);compact(w);
        billsDue(w);
        if(w.now%Day==80) closeDay(w);
        if(w.now%Day==0 && date(w.now).day==1) month(w);
        checkSolvency(w);
        if(w.bankrupt) return false;
        distribute(w);
        if(pendingDecision(w)) {
            w.attention=decisionMessage(w);w.attentionJob=0;
            return false;
        }
        if(finishedTrading(w)) return false;
        runManagers(w);
        distribute(w);
        if(!w.attention.empty()) return false;
    }
    return true;
}
} // namespace world
