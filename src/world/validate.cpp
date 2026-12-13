#include "engine.hpp"

namespace world {
namespace {
bool boundedMoney(Amount x) {return x>=0 && x<=MaxAmount;}
// Multiple jobs can belong to one account. Check each addition before the
// much larger open-job limit can overflow a signed balance on loading.
bool addToAccount(Amount& balance,Amount value) {
    if(!boundedMoney(value) || balance>MaxAmount-value) return false;
    balance+=value;
    return true;
}
bool moneySet(std::initializer_list<Amount> amounts) {
    return std::all_of(amounts.begin(),amounts.end(),boundedMoney);
}
bool signedTotals(std::initializer_list<Amount> amounts) {
    for(auto n:amounts) if(n < -MaxAmount*AccountCount || n > MaxAmount*AccountCount) return false;
    return true;
}
bool between(int n,int min,int max) {return n>=min && n<=max;}
bool validRoute(int n) {return between(n,0,RouteCount-1);}
bool validTime(Tick t) {return t>=0 && t<at(2450);}
bool place(int i) {return between(i,1,CityCount);}
bool party(int n) {return between(n,0,CityCount*3);}
}
bool check(const World& w,std::string& error) {
    error.clear();
    auto fail=[&](const char* reason){error=reason;return false;};
    if(w.migrated || w.spec.version<DataVersion) {
        const auto& s=w.spec;
        if(!between(s.version,1,DataVersion) || !place(s.city) || !validRoute(s.kind) ||
           std::find(std::begin(Years),std::end(Years),s.year)==std::end(Years) ||
           !between(int(s.mode),0,2) || !between(s.partner,0,CityCount) ||
           ((s.mode==Mode::CrossBorder)!=(s.partner!=0)) || s.partner==s.city ||
           (s.mode==Mode::Mainland && std::string(city(s.city).iso)!="CN") ||
           !readable(s.name,96)) return fail("原存档起始条件异常");
    } else {
        error=validateRecordedScenario(w.spec);
        if(!error.empty()) return false;
    }
    if(!w.book.valid()) return fail("总账不平衡");
    if(w.spec.version>=3 && (!between(int(w.spec.difficulty),0,1) ||
       (w.legacyChallenge && (!w.spec.challenge || !w.migrated)) ||
       w.rescueLate<0 || w.rescueLate>w.now || (w.rescueLate && !w.rescue) ||
       !between(w.receiptMonth,0,30000) || !between(w.priorReceiptMonth,0,w.receiptMonth) ||
       !moneySet({w.customerCash,w.lastMonthCash,w.priorMonthCash}))) return fail("经营周期记录异常");
    if(w.foundedAt<at(w.spec.year,1,1,8) || w.now<w.foundedAt || w.now>=at(2401) ||
       !validTime(w.restrictedUntil) || !validTime(w.rescueDue) ||
       w.revision<0 || w.revision>=100000000000LL || !between(w.nextJob,1,1000000000) ||
       !between(w.ownerShare,51,100) || !between(w.credit,0,100) ||
       w.bookScale!=(w.spec.version==1?chronicle::v1Scale(w.spec.city,w.spec.year):
                     currency(w.spec.city,at(w.spec.year)).scale) ||
       !moneySet({w.opening,w.initial,w.rescue}) || !w.initial || w.rescue> -w.book.get(Borrowings) ||
       !party(w.lender) || w.interestRest<0 || w.interestRest>=3650000 ||
       (w.rescue>0 && w.rescueDue<=w.now && !w.bankrupt) || w.won>w.challengeDone ||
       !between(w.failures,0,100000000) || !between(w.completed,0,w.nextJob-1) ||
       !signedTotals({w.openingIncome,w.openingProfit,w.monthProfit,w.capex,w.financeFlow}) ||
       !readable(w.attention,2048) || (w.attentionJob && (w.attention.empty() || !job(w,w.attentionJob))) ||
       w.dailyJobs<0 || w.dailyJobs>w.completed ||
       w.sites.empty() || w.sites.size()>128 || w.sites.front().city!=w.spec.city || !site(w,w.primary) ||
       w.otherPaths.size()>CityCount || w.ventures.size()>128 || w.earnings.size()>1024 ||
       w.ledger.size()>256 || w.days.size()>90 || w.events.size()>64 || w.branches.size()>64 ||
       w.jobs.size()>MaxOpenJobs || w.bills.size()>(w.spec.version>=3?MaxBills:1024) || w.firms.size()!=CityCount*3 ||
       (w.bankrupt && (!w.jobs.empty() || !w.bills.empty()))) return fail("世界状态或版本不一致");
    auto validPath=[](const Path& p) {
        return !(!between(p.rateShift,-5000,5000) || !between(p.growthShift,-5000,5000) ||
       !between(p.fxShift,-8000,10000) || !between(p.techYears,-5,5) ||
       !between(p.pressure,0,1000) || !between(p.innovation,0,1000000000) ||
       !between(p.jobs,-10000,10000) || !between(p.influence,0,100000000) ||
       !between(p.defaultIndex,0,10000) || !between(p.entrants,0,10000000) ||
       !between(p.failures,0,100000000) || !between(p.branches,0,100000000) ||
       !between(p.lastShock,0,2400));
    };
    if(!validPath(w.path)) return fail("市场记录无效");
    std::array<bool,CityCount+1> used{};
    used[w.spec.city]=true;
    for(const auto& p:w.otherPaths) {
        if(!place(p.city) || used[p.city] || !validPath(p.path)) return fail("异地市场记录无效");
        used[p.city]=true;
    }
    Amount deliveredCount=0;
    Amount inventory=0,work=0,due=0,advances=0,loans=0,loss=0,bills=0,assets=0,stakes=0;
    int id=0;
    for(const auto& u:w.sites) {
        if(u.id!=++id || !place(u.city) || !validRoute(u.kind) || !between(u.partner,0,CityCount) ||
           (u.partner && u.partner==u.city) || !between(u.staff,1,40) || !between(u.skill,0,8) ||
           !between(u.equipment,1,32) || !between(u.price,50,180) || !between(u.quality,0,2) ||
           !between(u.segment,0,2) || !between(u.channel,0,1) || !between(u.shift,0,1) ||
           !between(u.loyalty,0,100) || !between(u.risk,0,2) || !between(u.rate,50,3600) ||
           (u.term!=15 && u.term!=30 && u.term!=90 && u.term!=180) ||
           !between(u.stock,0,2000000) || !between(u.demandUsed,0,1000000) ||
           !between(u.authorized,0,ManageAll) || (u.authorized && (u.staff<2 || !u.delivered)) ||
           !between(u.resource,0,100000000) || !between(u.delivered,0,w.completed) ||
           !between(u.repeated,0,1000000000) || !between(u.returned,0,1000000000) ||
           !between(u.failures,0,1000000000) || !signedTotals({u.sales,u.outlay}) || u.lastManaged>w.now ||
           !moneySet({u.stockCost,u.budget,u.reserve,u.spent,u.ads,u.assetValue,u.allocatedCapital}) ||
           !validTime(u.lastManaged) || !validTime(u.marketingEnd) || !validTime(u.stopUntil) ||
           (!u.stock && u.stockCost) || (!u.licensed && !highBarrier(u.kind)) || !u.institution.valid() ||
           (u.mandated && (!financial(u.kind) || u.licensed))) return fail("经营网点数据异常");
        if(w.spec.version>=2) {
            if(!between(int(u.standing),0,3) || !between(int(u.entry),0,2) ||
               (u.entry==Establishment::Local)!=(u.id==1) ||
               u.entered<w.foundedAt || u.entered>w.now || u.changed<0 || u.changed>w.now ||
               (u.changed && u.changed<u.entered) || !boundedMoney(u.threshold) ||
               !readable(u.ruling,2048) || (u.tradeReview && (!trading(u) || !u.partner)) ||
               ((!trading(u) || u.tradeReview) && (u.ruling.empty() || !u.changed || u.authorized)) ||
               (!w.bankrupt && !used[u.city])) return fail("网点准入或处置记录异常");
            if(!w.migrated) {
                const auto op=u.entry==Establishment::Local?chronicle::Action::Local:
                    u.entry==Establishment::Branch?chronicle::Action::Branch:chronicle::Action::Acquire;
                if(!chronicle::historicalDecision(w.spec.city,u.city,u.entered,u.kind,op).allowed() ||
                   (!sameMarket(w.spec.city,u.city,u.entered) && !chronicle::historicalDecision(
                       w.spec.city,u.city,u.entered,u.kind,chronicle::Action::Funding).allowed()))
                    return fail("网点设立日期无可用依据");
            }
        }
        if(w.spec.version>=3) {
            if(u.lots.size()>256 || u.campaigns.size()>2048 || !between(u.payrollStaff,0,40) ||
               !between(u.overtime,0,40) || !between(u.creditUnits,0,10000) ||
               !between(u.minMargin,0,10000) || !between(u.riskLimit,0,10000) ||
               !between(u.late,0,1000000000) || !between(u.tradingDays,0,300000) ||
               !between(u.paidBatches,0,1000000000) || u.notified<0 || u.notified>w.now ||
               !moneySet({u.marketingSpend,u.receipts,u.collectedToday})) return fail("授权或经营指标异常");
            Amount cost=0,ad=0,stock=0;
            Tick previousTime=0;
            for(const auto& b:u.lots) {
                if(!between(b.grade,0,2) || !between(b.units,1,2000000) ||
                   b.received<previousTime || b.received>w.now || !addToAccount(cost,b.cost))
                    return fail("库存批次无效");
                stock+=b.units;previousTime=b.received;
            }
            previousTime=0;
            for(const auto& c:u.campaigns) {
                if(c.end<=w.now || c.end>w.now+7*Day || c.end<previousTime ||
                   !between(c.segment,0,2) || !c.cost || !addToAccount(ad,c.cost)) return fail("推广记录无效");
                previousTime=c.end;
            }
            if(cost!=u.stockCost || stock!=u.stock || ad!=u.ads || previousTime!=u.marketingEnd ||
               ad>u.marketingSpend) return fail("库存或推广明细不符");
            for(const auto& c:u.customers) {
                if(!between(c.served,0,1000000) || !between(c.regulars,0,1000000) ||
                   !between(c.sold,0,1000000000) || !between(c.returning,0,c.sold) ||
                   !boundedMoney(c.acquiredSales)) return fail("客群记录无效");
            }
            if(u.closes.size()>31) return fail("网点结账日过多");
            OutletTotals prev;
            const auto current=engine::outletTotals(u);
            for(const auto& day:u.closes) {
                if(!signedTotals({day.sales,day.costs}) ||
                   day.receipts<prev.receipts || day.receipts>current.receipts ||
                   day.marketing<prev.marketing || day.marketing>current.marketing ||
                   day.attributed<prev.attributed || day.attributed>current.attributed ||
                   day.shipped<prev.shipped || day.shipped>current.shipped ||
                   day.returning<prev.returning || day.returning>current.returning ||
                   day.returning-prev.returning>day.shipped-prev.shipped ||
                   day.completed<prev.completed || day.completed>current.completed) return fail("网点结账记录异常");
                prev=day;
            }
        }
        deliveredCount+=u.delivered;
        inventory+=u.stockCost; assets+=u.assetValue;
    }
    if(deliveredCount!=w.completed) return fail("集团与网点交付记录不符");
    std::array<Amount,CityCount*3+1> reserved{},claims{},borrowed{},customersDue{};
    std::array<Amount,129> sponsored{},provisions{};
    std::array<int,129> occupied{};
    int previous=0;
    for(const auto& j:w.jobs) {
        auto* u=site(w,j.site);
        if(!u || j.kind!=u->kind || j.id<=previous || j.id>=w.nextJob ||
           !between(int(j.stage),int(Stage::Accepted),int(Stage::Inbound)) || !party(j.client) ||
           !between(j.partner,0,CityCount) || !between(j.units,1,j.stage==Stage::Inbound?1000000:10000) ||
           !between(j.output,0,j.units) ||
           j.signedAt>w.now || j.signedAt<w.foundedAt || !validTime(j.due) || !validTime(j.started) ||
           j.duration<0 || j.duration>366*Day || !between(j.term,0,180) || !between(j.staff,1,40) ||
           !between(j.risk,0,2) || !between(j.rate,0,3600) || !between(j.quality,0,2) ||
           !between(j.renewals,0,120) || !between(j.extensions,0,3) || !between(j.chance,0,10000) ||
           !moneySet({j.price,j.cost,j.gross,j.fee,j.foreign,j.reserve,j.principal,j.advance,j.exposure,j.received,j.loss}) ||
           j.advance>j.gross || (j.reserve && !j.client) || !moneySet({j.funding,j.service}) ||
           (j.mandated && (!financial(j.kind) || j.starter)) ||
           (j.stage!=Stage::Inbound && j.kind==Bank && !j.client)) return fail("业务记录异常");
        if(w.spec.version>=3 && (!between(j.segment,0,2) || !between(j.skill,0,8) ||
           !between(j.shift,0,1) || !between(j.lgd,0,10000) || !between(j.returning,0,j.units) ||
           !between(j.promoted,0,j.units-j.returning) || !boundedMoney(j.hold) ||
           (j.legacy && !w.migrated) || !validTime(j.deadline) ||
           (!j.legacy && j.stage!=Stage::Inbound && !j.deadline) ||
           (j.deadline && j.deadline<=j.signedAt))) return fail("合同条款异常");
        if(w.spec.version>=3 && !j.legacy) {
            const Amount pending=j.fee+(j.kind==Bank && !j.starter && !j.mandated?j.principal:0);
            if(j.stage==Stage::Accepted) {
                if(j.hold<pending || (!stockBased(j.kind) && j.hold!=pending+j.cost))
                    return fail("签约待付金额异常");
            } else if((engine::beforeDelivery(j.stage) || j.stage==Stage::Transit)?j.hold!=pending:j.hold!=0)
                return fail("履约待付金额异常");
        }
        if(j.started>w.now || (j.started && j.started<j.signedAt) ||
           (j.stage==Stage::Accepted && j.started) || (j.starter && !highBarrier(j.kind)) ||
           (j.kind!=Bank && j.kind!=Fund && j.exposure) ||
           (j.stage==Stage::Working && (!j.duration || !j.started)) ||
           (j.stage==Stage::Inbound && (j.client || !j.partner || !stockBased(j.kind))) ||
           (j.stage==Stage::Active && !financial(j.kind) && !recurring(j.kind) &&
            j.kind!=Research && j.kind!=Media)) return fail("业务阶段不符");
        if(j.stage==Stage::Working || j.stage==Stage::Review || j.stage==Stage::Ready)
            occupied[j.site]+=j.staff;
        previous=j.id;
        if(!addToAccount(reserved[j.client],j.reserve)) return fail("客户预留资金超限");
        const bool started=j.stage==Stage::Working || j.stage==Stage::Transit || j.stage==Stage::Inbound ||
                           j.stage==Stage::Ready || j.stage==Stage::Review;
        const bool invoiced=j.stage==Stage::Invoiced || j.stage==Stage::Overdue;
        if(started && !addToAccount(work,j.cost)) return fail("在制成本超限");
        if(!invoiced && j.stage!=Stage::Active && !addToAccount(advances,j.advance))
            return fail("预收款超限");
        if(invoiced && (j.starter || !financial(j.kind)) &&
           (!addToAccount(due,j.gross-j.advance) ||
            (j.client && !addToAccount(customersDue[j.client],j.gross-j.advance)))) return fail("应收款超限");
        if(!j.starter && j.kind==Bank) {
            if((j.exposure>0)!=(j.stage==Stage::Active || j.stage==Stage::Overdue) ||
               j.exposure>j.principal || j.loss>j.principal) return fail("贷款状态异常");
            if(!addToAccount(borrowed[j.client],j.exposure)) return fail("客户借款超限");
            if(j.exposure && (!addToAccount(j.mandated?sponsored[j.site]:loans,j.exposure) ||
               !addToAccount(j.mandated?provisions[j.site]:loss,j.loss))) return fail("放款或减值超限");
        }
        if(j.due<=w.now && (j.stage==Stage::Working || j.stage==Stage::Active ||
           ((j.stage==Stage::Transit || j.stage==Stage::Inbound || j.stage==Stage::Invoiced) &&
            (j.due<j.signedAt || w.spec.version==1 || contractBlock(w,j).empty())))) return fail("业务时间异常");
    }
    for(const auto& u:w.sites) {
        if(occupied[u.id]>engine::capacity(u)) return fail("工位占用超限");
        if(!w.bankrupt && (sponsored[u.id]!=u.institution.get(LoanBook) ||
           provisions[u.id]!=-u.institution.get(Allowance))) return fail("合作机构账目不符");
    }
    for(const auto& b:w.bills) {
        if(b.site<0 || b.site>id || !party(b.supplier) || !boundedMoney(b.amount) || !b.amount ||
           b.arrears<0 || b.arrears>w.now || !validTime(b.due) || (b.due<=w.now && (b.due<w.foundedAt || w.spec.version==1 ||
           billBlock(w,b).empty()))) return fail("应付记录异常");
        if(!addToAccount(bills,b.amount) || !addToAccount(claims[b.supplier],b.amount))
            return fail("应付总额超限");
    }
    id=0;
    for(const auto& f:w.firms) {
        if(f.id!=++id || !place(f.city) || !between(f.role,0,2) || firmId(f.city,f.role)!=id ||
           !validRoute(f.kind) || !party(f.supplier) || !party(f.customer) ||
           !between(f.employees,0,50) || !between(f.lots,0,1000000) || !between(f.quality,0,5) ||
           !between(f.price,50,180) || !between(f.equityShare,0,100) || !validTime(f.insolvent) ||
           !between(f.defaults,0,10000000) || !between(f.generation,0,1000000) ||
           !moneySet({f.stakeCost,f.contracted}) || !f.book.valid() ||
           !signedTotals({f.lastSales,f.lastResult}) || !between(f.contracts,0,1500000000) ||
           (!f.equityShare && f.stakeCost) ||
           borrowed[id]>-f.book.get(Borrowings) || customersDue[id]>-f.book.get(Payables) ||
           f.contracted!=reserved[id] || f.book.get(Receivables)!=claims[id])
            return fail("市场企业与业务往来不符");
        stakes+=f.stakeCost;
    }
    for(const auto& v:w.ventures) {
        if(!place(v.city) || !validRoute(v.kind) || v.entered<w.foundedAt || v.entered>w.now ||
           v.ready!=v.entered+30*Day || (v.ended && (v.ended<v.entered || v.ended>w.now)) ||
           (bool(v.ended)!=(v.cost==0)) || !v.book.valid() || !boundedMoney(v.paid) ||
           !addToAccount(stakes,v.cost) ||
           !chronicle::historicalDecision(w.spec.city,v.city,v.entered,v.kind,chronicle::Action::Joint).allowed())
            return fail("合营记录异常");
    }
    for(const auto& e:w.earnings) {
        if(!place(e.city) || !validRoute(e.kind) || e.city==w.spec.city || e.scale<=0 ||
           e.scale>MaxAmount || !boundedMoney(e.local) || !e.due || !addToAccount(due,e.due))
            return fail("境外收益明细异常");
    }
    if(!w.bankrupt && (inventory!=w.book.get(Inventory) || work!=w.book.get(Work) ||
        due!=w.book.get(Receivables) || loans!=w.book.get(LoanBook) || loss!= -w.book.get(Allowance) ||
        advances!= -w.book.get(Advances) || bills!= -w.book.get(Payables) ||
        assets!=w.book.get(Equipment) || stakes!=w.book.get(Investments))) return fail("总账和明细不符");
    Tick last=0;
    for(const auto& r:w.ledger) {
        if(r.time<last || r.time>w.now || !between(r.site,0,int(w.sites.size())) ||
           !between(r.debit,0,AccountCount-1) || !between(r.credit,0,AccountCount-1) ||
           r.debit==r.credit || !boundedMoney(r.value) || !readable(r.memo,2048))
            return fail("分录数据无效");
        last=r.time;
    }
    last=0;
    for(const auto& s:w.days) {
        if(s.time<=last || s.time>w.now || !boundedMoney(s.cash) || s.completed<0 ||
           !signedTotals({s.change,s.sales,s.profit,s.operating,s.investing,s.financing}) ||
           s.operating+s.investing+s.financing!=s.change)
            return fail("日报数据无效");
        last=s.time;
    }
    for(const auto* events:{&w.events,&w.branches}) {
        last=0;
        for(const auto& event:*events) {
            if(event.time<last || event.time>w.now || !readable(event.note,2048)) return fail("经营历史无效");
            last=event.time;
        }
    }
    return true;
}
} // namespace world
