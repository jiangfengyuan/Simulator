#include "engine.hpp"

#include <numeric>

namespace world {
using namespace engine;

const char* accountName(int account) {
    static const char* names[]={"现金","库存","在制与待交付","应收账款","营业设备","贷款本金","长期投资","贷款损失准备",
        "应付账款","借款本金","客户存款","客户预付","股东投入净额","销售与服务","利息收入","佣金及管理费",
        "其他收益","已交付成本","薪酬","租金","市场推广","运营费","资金成本","信用损失","税费","折旧","汇兑损益"};
    static_assert(sizeof(names)/sizeof(*names)==AccountCount,"Account labels");
    return account>=0 && account<AccountCount? names[account]:"未知科目";
}
void Book::post(int debit,int credit,Amount amount) {
    require(debit>=0 && debit<AccountCount && credit>=0 && credit<AccountCount && debit!=credit,
            "借贷科目无效");
    require(amount>=0 && amount<=MaxAmount && balance[debit]<=MaxAmount-amount &&
            balance[credit]>=amount-MaxAmount,"金额超出账本上限");
    balance[debit]+=amount;
    balance[credit]-=amount;
}
Amount Book::income() const {
    return -std::accumulate(balance.begin()+Sales,balance.begin()+Materials,Amount(0));
}
Amount Book::profit() const {
    return -std::accumulate(balance.begin()+Sales,balance.end(),Amount(0));
}
Amount Book::assets() const {
    return std::accumulate(balance.begin(),balance.begin()+Payables,Amount(0));
}
Amount Book::liabilities() const {
    return -std::accumulate(balance.begin()+Payables,balance.begin()+Capital,Amount(0));
}
Amount Book::equity() const {return profit()-balance[Capital];}
bool Book::valid() const {
    for(int i=0;i<AccountCount;++i) {
        auto n=balance[i];
        if(n>MaxAmount || n< -MaxAmount || (i<Allowance && n<0) ||
           (i>=Allowance && i<Capital && n>0)) return false;
    }
    return assets()==liabilities()+equity() && balance[LoanBook]>=-balance[Allowance];
}
const Unit* site(const World& w,int id) {
    return id>0 && id<=int(w.sites.size())?&w.sites[id-1]:nullptr;
}
const Job* job(const World& w,int id) {
    for(const auto& j:w.jobs) if(j.id==id) return &j;
    return nullptr;
}
const Firm* firm(const World& w,int id) {
    return id>0 && id<=int(w.firms.size())?&w.firms[id-1]:nullptr;
}
Amount currentUnits(const World& w,Amount value) {
    return ratio(value,currency(w.spec.city,w.now).scale,w.bookScale);
}
Amount bookUnits(const World& w,Amount value) {
    return ratio(value,w.bookScale,currency(w.spec.city,w.now).scale);
}
std::string cash(const World& w,Amount value) {
    return currency(w.spec.city,w.now).book+" "+number(currentUnits(w,value));
}
Amount interest(Amount principal,int rate,int days) {
    require(principal>=0 && rate>=0 && rate<=1000000 && days>=0 && days<=36600,"利息期限或利率无效");
    return ratio(principal,Amount(rate)*days,3650000);
}
Amount availableCapital(const World& w) {
    return std::max<Amount>(0,w.book.cash()+w.book.get(Deposits)/5+w.book.get(Payables)+w.book.get(Advances));
}
Amount dailyCost(const World& w) {
    Amount value=0;
    for(const auto& u:w.sites) {
        if(!trading(u)) continue;
        value+=siteCost(w,u);
    }
    const auto e=localMarket(w,mainSite(w)).econ;
    return value+interest(-w.book.get(Borrowings),e.lending,1)+
        interest(-w.book.get(Deposits),bounded(e.policy,0,2000),1);
}
Summary today(const World& w) {
    Summary s;
    s.time=w.now; s.cash=w.book.cash(); s.change=s.cash-w.opening;
    s.sales=w.book.income()-w.openingIncome; s.profit=w.book.profit()-w.openingProfit;
    s.investing=w.capex; s.financing=w.financeFlow; s.operating=s.change-s.investing-s.financing;
    s.completed=w.dailyJobs;
    return s;
}
namespace engine {
void note(World& w,const std::string& text) {append(w.events,Event{w.now,text},64);}
void notice(World& w,const std::string& text,int id) {
    note(w,text);
    if(w.attention.empty() || id==0) {
        w.attention=text;
        w.attentionJob=id;
    }
}
void clearAttention(World& w,int id) {
    if(!id || id==w.attentionJob) {w.attention.clear();w.attentionJob=0;}
}
void pay(World& w,int unitId,int jobId,int debit,int credit,Amount amount,const std::string& desc) {
    if(amount==0) return;
    if(credit==Cash) require(w.book.cash()>=amount,"现金不足，请缩小规模或先安排融资");
    w.book.post(debit,credit,amount);
    const Amount delta=debit==Cash?amount:credit==Cash?-amount:0;
    if(delta) {
        const int other=debit==Cash?credit:debit;
        if(other==Equipment || other==Investments) w.capex+=delta;
        if(other==Capital || other==Borrowings) w.financeFlow+=delta;
    }
    if(unitId>0) {
        auto& u=unit(w,unitId);
        if(credit>=Sales && credit<Materials) u.sales+=amount;
        if(debit>=Sales && debit<Materials) u.sales-=amount;
        if(debit>=Materials) u.outlay+=amount;
        if(credit>=Materials) u.outlay-=amount;
    }
    append(w.ledger,Entry{w.now,unitId,jobId,debit,credit,amount,desc},256);
}
void logArrears(World& w,int siteId,int creditor,Amount amount) {
    // A later missed payroll cannot inherit an earlier liquidation date.
    // The buffered mode has no statutory clock and can roll overdue balances.
    auto due=std::find_if(w.bills.rbegin(),w.bills.rend(),[&](const Bill& b) {
        return b.site==siteId && b.supplier==creditor && b.arrears &&
            (b.arrears==w.now || w.spec.difficulty==Difficulty::Standard);
    });
    if(due!=w.bills.rend()) due->amount+=amount;
    else {
        require(w.bills.size()<MaxBills,"未付明细已满，须先处理逾期账款");
        w.bills.push_back({siteId,creditor,w.now+Day,amount,w.now});
    }
}
void settleCost(World& w,int siteId,int account,Amount amount,const std::string& label,int lender) {
    const auto paid=std::min(w.book.cash(),amount);
    pay(w,siteId,0,account,Cash,paid,label);
    if(lender) {
        auto& creditor=actor(w,lender).book;
        creditor.post(Cash,InterestIncome,paid);
        creditor.post(Receivables,InterestIncome,amount-paid);
    }
    if(paid<amount) {
        const auto unpaid=amount-paid;
        pay(w,siteId,0,account,Payables,unpaid,label+"未付");
        logArrears(w,siteId,lender,unpaid);
        notice(w,label+"不足，已记为应付。可催收、融资、重组或清算。");
    }
}
Amount baseAmount(const World& w,int cityId,Amount local) {
    if(cityId==w.spec.city) return bookUnits(w,local);
    auto h=economy(w.spec.city,w.now,w.path), f=economy(cityId,w.now,pathAt(w,cityId));
    if(h.money.book==f.money.book) return bookUnits(w,local);
    return bookUnits(w,ratio(local,h.spot,f.spot));
}
Amount foreignAmount(const World& w,int cityId,Amount local) {
    if(cityId==w.spec.city) return currentUnits(w,local);
    auto h=economy(w.spec.city,w.now,w.path), f=economy(cityId,w.now,pathAt(w,cityId));
    if(h.money.book==f.money.book) return currentUnits(w,local);
    return ratio(currentUnits(w,local),f.spot,h.spot);
}
}
Market localMarket(const World& w,const Unit& u) {
    Market m=market(u.city,w.now,u.kind,pathAt(w,u.city));
    for(auto* a:{&m.input,&m.price,&m.wage,&m.rent,&m.capital})
        *a=std::max<Amount>(1,baseAmount(w,u.city,*a));
    return m;
}

Amount openingCapital(const World& w,const Unit& u) {
    const auto m=localMarket(w,u);
    const auto day=siteCost(w,u);
    const auto& r=route(u.kind);
    const int production=std::max(1,(r.hours+23)/24);
    const int cycle=production+r.term;
    const auto realistic=w.spec.difficulty==Difficulty::Realistic;
    Amount cushion=m.capital;
    if(realistic) cushion=ratio(cushion,bounded(80-(m.econ.lending-500)/100,65,90),100);
    if(highBarrier(u.kind))
        return std::max(cushion,u.kind==Fund || u.kind==Broker?m.capital:day*18);
    // Order cash is not available until the buyer pays. Cover materials for
    // overlapping batches plus a two-person shift through the first settlement.
    const auto rate=variableRate(u.kind);
    const Amount supplies=(m.input+ratio(m.price,rate,100))*r.lot;
    const int batches=std::min(4,1+(cycle-1)/production);
    const auto floatNeeded=supplies*batches+(cycle+(realistic?3:6))*(day+m.wage);
    return std::max(cushion,floatNeeded);
}
namespace {
Unit headquarters(World& w,const ScenarioSpec& spec) {
    w.spec=spec;
    w.now=w.foundedAt=at(spec.year,1,1,8);
    w.bookScale=currency(spec.city,w.now).scale;
    Unit u; u.entered=w.now; u.city=spec.city; u.kind=spec.kind; u.partner=spec.partner;
    u.licensed=!highBarrier(u.kind);
    return u;
}
}
Amount openingCapital(const ScenarioSpec& spec) {
    World w;
    const auto u=headquarters(w,spec);
    return openingCapital(w,u);
}
World create(const ScenarioSpec& spec) {
    need(validateScenario(spec));
    World w;
    auto u=headquarters(w,spec);
    const auto m=localMarket(w,u);
    const auto capital=openingCapital(w,u);
    u.budget=capital/2;
    u.reserve=siteCost(w,u)*3;
    u.rate=bounded(m.econ.lending+149,150,3000);
    w.sites.push_back(u);w.path.jobs=u.staff;
    w.initial=w.opening=capital;
    pay(w,1,0,Cash,Capital,capital,"创办人投入");
    w.financeFlow=0;
    seedFirms(w);
    syncCity(w,w.sites.front());
    note(w,operatingLimits(w,u).ownerOnly()?
        "执照限业主本人摆摊。请亲自进货、营业和收银，留足下一次进货的现金。":
        "顾客与企业已经就位。先定价、备料并亲自完成业务，之后可以授权员工。");
    if(spec.partner) note(w,"已联系 "+std::string(cityName(spec.partner,w.now))+" 的跨境伙伴，检查运输和汇兑成本。");
    return w;
}
} // namespace world
