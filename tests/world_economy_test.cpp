#include "world/engine.hpp"
#include "world/codec.hpp"
#include "world/client.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace world;
namespace {
using std::string;
using std::to_string;
void expect(bool ok,const string& problem) {if(!ok) throw std::runtime_error(problem);}
void valid(const World& w) {
    string error;
    if(!check(w,error)) throw std::runtime_error(stamp(w.now)+" "+error);
}
Command order(Op op,Amount value=0,int target=0,int option=0,int site=1) {
    Command c;c.op=op;c.value=value;c.target=target;c.option=option;c.site=site;return c;
}
void act(World& w,const Command& cmd) {
    try {execute(w,cmd);valid(w);}
    catch(const std::exception& e) {
        throw std::runtime_error(string(route(w.spec.kind).key)+" "+stamp(w.now)+" op="+to_string(int(cmd.op))+" "+e.what());
    }
}
void fails(World w,const Command& cmd) {
    try {execute(w,cmd);}
    catch(const std::invalid_argument&) {return;}
    throw std::runtime_error("unexpectedly allowed "+to_string(int(cmd.op)));
}
void step(World& w,Tick target=0) {
    advance(w,target?target:nextEvent(w));valid(w);
}
World found(int k,int year=2010,int city=3) {
    ScenarioSpec spec;spec.kind=k;spec.year=year;spec.city=city;spec.mode=Mode::Local;
    World w=create(spec);valid(w);return w;
}
void financeFixture(World& w,Amount amount) {
    // Capital injection for independent licence tests only. There is no
    // production command to conjure capital or bypass eligibility checks.
    w.book.post(Cash,Capital,amount);w.opening+=amount;valid(w);
}
void deliveries(World& w,int more) {
    const int goal=w.completed+more;
    for(int i=0;i<more*24 && w.completed<goal;++i) {
        const auto c=recommended(w,1);
        if(c.op==Op::Acknowledge) step(w,nextDecision(w,1));else act(w,c);
    }
    expect(w.completed>=goal,"stuck: "+summary(w,1));
}
void registration(World& w,bool mandate) {
    expect(highBarrier(w.spec.kind) && !w.sites[0].licensed,"licence fixture");
    auto p=permit(w,1);
    fails(w,order(Op::Licence));fails(w,order(Op::Mandate));
    deliveries(w,p.completed);
    for(int i=1;i<p.staff;++i) act(w,order(Op::Hire));
    for(int i=0;i<p.skill;++i) act(w,order(Op::Train));
    p=permit(w,1);
    if(mandate) {
        expect(p.mandateGap.empty() && !p.gap.empty(),"mandate requirements "+p.mandateGap);
        act(w,order(Op::Mandate));
    } else {
        financeFixture(w,p.capital);
        act(w,order(Op::Licence));
    }
    fails(w,order(Op::Delegate,ManageAll));
    step(w,w.sites.front().stopUntil);
    if(w.now%Day!=32) step(w,(w.now/Day+1)*Day+32);
    expect(quote(w,1).reason.empty() && !quote(w,1).starter,"not operational: "+summary(w,1));
}
void bank() {
    auto w=found(Bank);
    registration(w,false);
    auto q=quote(w,1);
    expect(q.principal==10000000 && q.total==55890 && q.funding==25890 && q.cost==12000 &&
           q.riskLoss==9000 && q.contribution==9000,"bank pricing "+summary(w,1));
    const auto budget=freeForGrowth(w);
    act(w,order(Op::Deposit,2000000));act(w,order(Op::ReturnDeposit,1000000));
    expect(freeForGrowth(w)<=budget,"customers' deposits enlarged the acquisition budget");
    const auto before=w.book;
    deliveries(w,1);
    std::cout<<"Loan issued "<<stamp(w.now)<<" change "<<w.book.cash()-before.cash()<<" vs "<<-q.cost-q.principal
             <<" gross "<<w.book.income()-before.income()<<" loan "<<w.book.get(LoanBook)<<" coverage "<<w.book.get(Allowance)<<"\n";
    expect(w.jobs.size()==1 && w.jobs[0].stage==Stage::Active &&
        w.book.get(LoanBook)==q.principal && w.book.get(Allowance)==-q.riskLoss &&
        w.book.cash()==before.cash()-q.cost-q.principal && w.book.income()==before.income(),"loan is not revenue");
    auto ordinary=w;
    ordinary.jobs[0].chance=0;
    step(ordinary,ordinary.jobs[0].due);
    expect(ordinary.jobs.empty() && !ordinary.book.get(LoanBook) && !ordinary.book.get(Allowance) &&
           -ordinary.book.get(InterestIncome)==q.total && ordinary.book.get(Funding)>0,"principal and interest");
    w.jobs.front().chance=10000;
    const auto id=w.jobs.front().id;
    step(w,w.jobs.front().due);
    expect(w.jobs.front().stage==Stage::Overdue && w.attentionJob==id,"default must interrupt");
    act(w,order(Op::Extend,0,id));
    w.jobs.front().chance=10000;step(w,w.jobs.front().due);
    act(w,order(Op::WriteOff,0,id));
    expect(w.jobs.empty() && !w.book.get(LoanBook) && !w.book.get(Allowance) && w.book.get(CreditLoss)==q.principal,
        "book provision release exactly once");
}
void intermediary() {
    for(int k:{Bank,Broker,Fund}) {
        auto w=found(k);
        registration(w,true);
        auto q=quote(w,1);
        const auto before=w.book;
        expect(q.mandated && q.service>0 && q.service<q.total,"service pricing");
        if(k==Bank) expect(q.available>=4 && q.duration==16,"insufficient bank work");
        auto online=w;
        act(online,order(Op::Channel,1));
        const auto revised=quote(online,1);
        const auto channel=ratio(q.service,5,100);
        expect(revised.fee==q.fee+channel && revised.contribution==q.contribution-channel,
               "partner channel charged on our fees");
        if(k==Bank) {
            deliveries(online,1);
            expect(online.book.profit()-before.profit()==revised.contribution,
                   "channel fee reconciles at delivery");
        }
        deliveries(w,1);
        expect(w.jobs.size()==1 && !w.book.get(LoanBook) && !w.book.get(Deposits),"segregated client cash");
        if(k==Bank) {
            expect(w.sites[0].institution.get(LoanBook)==q.principal &&
                   w.book.income()-before.income()==q.service && w.book.profit()-before.profit()==q.contribution,
                   "bank service fee");
            auto base=w;
            act(base,order(Op::Delegate,ManageAll));
            const auto first=base.completed;
            step(base,nextClose(base.now));
            std::cout<<"Bank partner "<<base.completed-first+1<<" cases, daily profit "<<cash(base,base.days.back().profit)<<"\n";
            expect(base.completed-first+1>=4 && base.days.back().profit>0,"bank operating margin");
        } else {
            expect(w.book.income()==before.income(),"unearned fees");
            auto due=w.jobs.front().due; step(w,due);
            expect(w.book.income()>before.income() && w.book.income()-before.income()<q.principal/2,"only fees received "+summary(w,1));
            if(k==Fund) expect(w.jobs.empty() || w.jobs.front().exposure>0,"fund valuation");
            if(k==Broker) expect(w.jobs.front().stage==Stage::Active,"commission and renewal");
        }
    }
}
void industrialRoutes() {
    for(int k=0;k<RouteCount;++k) {
        if(financial(k)) continue;
        auto w=found(k);
        if(highBarrier(k)) registration(w,false);
        const int first=w.completed;
        deliveries(w,1);
        expect(w.completed==first+1,"specialized delivery "+string(route(k).key));
        if(k==Farm) expect(w.days.size()>=20 && w.book.get(Receivables)>0,"farm cycle");
        if(k==Build) expect(!w.book.get(Advances) && w.book.get(Receivables)>0,"construction billing");
        if(k==Food) {
            act(w,order(Op::Buy,8));step(w,nextClose(w.now));
            expect(w.sites[0].stock<8,"perishable stock");
        }
        auto after=engine::unpack(dump(w));valid(after);
        expect(digest(after)==digest(w),"specialized recovery");
    }
}
void ongoingService() {
    auto trainee=found(Bank);
    deliveries(trainee,1);
    act(trainee,order(Op::Hire));
    act(trainee,order(Op::Delegate,ManageAll));
    step(trainee,trainee.now+14*Day);
    expect(trainee.completed>=permit(trainee,1).completed && trainee.attention.find("起步服务达标")!=string::npos,
           "staff should pause on reaching the application milestone");
    for(int kind:{School,Software}) {
        auto w=found(kind);
        act(w,order(Op::Hire));
        const int capacity=quote(w,1).clientLimit;
        expect(capacity>route(kind).lot,"initial service capacity");
        // Occupy support slots with real delivered contracts. Idle bookings
        // expire in v3 and cannot be used to fill a classroom indefinitely.
        for(int i=0;i<160 && quote(w,1).clients<capacity;++i) {
            const auto c=recommended(w,1);
            if(c.op==Op::Acknowledge) step(w,nextEvent(w));
            else act(w,c);
        }
        auto full=quote(w,1);
        expect(full.clients==capacity && full.available==0 && !full.reason.empty(),"ongoing contracts reserve staff time");
        fails(w,order(Op::Release));
        fails(w,order(Op::Accept,1));
        act(w,order(Op::Hire));
        expect(quote(w,1).clientLimit>capacity,"recruiting increases support capacity");
        act(w,order(Op::Release));
        act(w,order(Op::Equipment));
        expect(quote(w,1).clientLimit>capacity,"investing increases support capacity");
    }
}
void enterprise() {
    auto w=found(Retail);
    deliveries(w,1);
    act(w,order(Op::Hire));
    act(w,order(Op::Budget,1));act(w,order(Op::Delegate,ManageAll));
    const auto cash=w.book.cash();
    step(w,w.now+Day);
    expect(!w.attention.empty() && w.book.cash()==cash-dailyCost(w)*Amount(w.days.size()) &&
        !w.sites[0].spent && w.sites[0].stock==40,"budget must interrupt "+summary(w,1));
    act(w,order(Op::Budget,w.initial));act(w,order(Op::Reserve,w.book.cash()));
    const auto free=availableCapital(w);
    step(w,w.now+Day);
    expect(!w.attention.empty() && availableCapital(w)<=free && !w.sites[0].spent,"cash floor");
    act(w,order(Op::Reserve,20000));
    const auto start=w.now;
    auto t=w;
    const Tick target=start+40*Day;
    step(w,target);
    while(t.now<w.now) advance(t,t.now+1);
    valid(t);
    expect(digest(w)==digest(t),"15-minute and batched integration differ");
    expect(w.completed>30 && w.book.get(Tax)>0,"delegated growth and income tax "+summary(w,1));
    act(w,order(Op::Delegate,0));act(w,order(Op::Investor,10));
    expect(w.ownerShare==90,"equity issue");
    act(w,order(Op::Branch,0,4,Retail));
    const int units=w.sites[0].stock;
    if(units<10) act(w,order(Op::Buy,10,0,1));
    act(w,order(Op::Transfer,10,1,0,2));
    expect(w.sites[1].stock==0 && w.book.get(Work)>0,"in transit");
    step(w,w.now+7*Day);
    expect(w.sites[1].stock==10 && w.sites[1].assetValue>0,"internal transfer");
    auto company=found(Retail);
    financeFixture(company,25000000);
    int competitor=firmId(3,1);
    act(company,order(Op::Invest,0,competitor));act(company,order(Op::Invest,0,competitor));
    fails(company,order(Op::Invest,0,competitor));
    step(company,nextMonth(company.now));
    act(company,order(Op::Sell,0,competitor));
    expect(!company.book.get(Investments),"investment disposal");
    act(company,order(Op::Acquire,0,competitor));
    expect(company.sites.size()==2 && firm(company,competitor)->equityShare==100,"acquisition");
    fails(company,order(Op::Acquire,0,competitor));
    const auto frozen=firm(company,competitor)->book.balance;
    step(company,nextMonth(company.now));
    expect(firm(company,competitor)->book.balance==frozen && firm(company,competitor)->lastResult==0,
           "acquired firm must not keep a second automated income stream");
    std::cout<<"Manager integration "<<w.completed<<" deliveries, "<<stamp(w.now)<<"\n";
}
void crossBorder() {
    auto w=found(Retail);
    const auto id=28;
    auto borderCost=border(3,id,w.now,Retail);
    expect(borderCost.transitHours>0 && borderCost.duty>0 && borderCost.fee>0 && borderCost.rate!=1000000,"currency and duty");
    act(w,order(Op::Partner,0,id));
    const auto price=stockPrice(w,1);
    act(w,order(Op::CreditBuy,30));
    expect(w.sites[0].stock==0 && w.jobs.size()==1 && w.book.get(Work)==price*30 &&
           w.book.get(Payables)==-price*30 && w.bills.size()==1,"import credit");
    act(w,order(Op::Partner));step(w,w.jobs[0].due);
    expect(w.sites[0].stock==30 && w.jobs.empty() && w.book.get(Inventory)==price*30,"receipt and historical terms");
    step(w,w.bills[0].due);
    expect(w.bills.empty() && !w.book.get(Payables) && !firm(w,firmId(id,0))->book.get(Receivables),"vendor paid");
    auto other=found(Wholesale);
    act(other,order(Op::Partner,0,28));
    deliveries(other,1);
    expect(!other.jobs.empty() && other.jobs.front().foreign>0 && other.book.get(Receivables)>0,"foreign invoice");
    other.path.fxShift=1500;step(other,other.jobs.front().due);
    expect(other.book.get(FxDifference)!=0 && other.jobs.empty(),"conversion on collection");
    auto month=found(Wholesale);
    financeFixture(month,2000000);
    step(month,at(2010,1,24,8));act(month,order(Op::Partner,0,28));
    deliveries(month,1);
    const auto jan=month.jobs.front();
    expect(date(jan.due).month==2 && jan.foreign,"cross-month exposure");
    step(month,jan.due);
    expect(month.book.get(FxDifference)==jan.gross-engine::baseAmount(month,28,jan.foreign) &&
           month.book.get(FxDifference)!=0,"realized month-end FX");
    auto reform=found(Wholesale,1990,257);
    // Start a contract just before the FRF to EUR accounting conversion.
    reform.now=at(1998,12,23,8);financeFixture(reform,2000000);
    act(reform,order(Op::Partner,0,152));
    deliveries(reform,1);
    const auto before=reform.jobs.front();
    expect(before.foreign && date(before.due).year==1999,"legacy denomination");
    step(reform,before.due);
    const auto revalued=engine::baseAmount(reform,152,ratio(before.foreign,1000000,6559570));
    expect(reform.jobs.empty() && reform.book.get(FxDifference)==before.gross-revalued,"convert old francs once");
}
void crisis() {
    auto w=found(Retail);
    act(w,order(Op::Loan,120000));
    act(w,order(Op::Promote,w.book.cash()-25000));
    auto rescue=w;
    act(rescue,order(Op::Rescue));
    expect(rescue.rescue && rescue.rescued && rescue.restrictedUntil==rescue.now+90*Day,"rescue limit");
    fails(rescue,order(Op::Rescue));fails(rescue,order(Op::Branch,0,4,Retail));
    act(w,order(Op::Restructure));
    expect(w.ownerShare<100 && w.book.get(Borrowings)==-80000,"debt equity conversion");
    fails(w,order(Op::Loan,5000));
    act(w,order(Op::Liquidate));fails(w,order(Op::Hire));
    expect(w.bankrupt && w.failures==2,"liquidation");
    act(w,order(Op::Restart,0,0,Repair));
    expect(!w.bankrupt && !w.book.liabilities() && w.sites[0].kind==Repair && w.failures==2 &&
        w.restrictedUntil==w.now+90*Day,"restart history");
    fails(w,order(Op::Branch,0,4,Repair));
    deliveries(w,1);
    auto c=found(Factory);
    deliveries(c,1);
    auto& f=c.firms[c.jobs.front().client-1];
    f.book.post(Operations,Cash,f.book.cash());
    const auto id=c.jobs.front().id;
    step(c,c.jobs.front().due);
    expect(c.jobs.front().stage==Stage::Overdue,"insolvent client");
    act(c,order(Op::WriteOff,0,id));expect(!c.book.get(Receivables) && c.book.get(CreditLoss)>0,"bad debt");
}
void accountingEdges() {
    auto mixed=found(Retail);
    act(mixed,order(Op::Buy,17));
    const auto first=mixed.sites.front().stockCost;
    act(mixed,order(Op::Quality,2));
    const auto unit=stockPrice(mixed,1);
    const auto q=quote(mixed,1,60);
    expect(q.cost==unit*60 && q.stockNeeded==60,"standard stock cannot satisfy premium demand");
    act(mixed,order(Op::Buy,60));act(mixed,order(Op::Accept,60));act(mixed,order(Op::Start,0,1));
    expect(mixed.book.get(Work)==q.cost && mixed.book.get(Inventory)==first,"quoted cost vs actual inventory");

    auto arrears=found(Retail);
    act(arrears,order(Op::Loan,100000));
    act(arrears,order(Op::Promote,arrears.book.cash()));
    const auto creditor=arrears.lender;
    const auto opening=firm(arrears,creditor)->book.cash();
    for(int i=0;i<10;++i) {
        const auto target=nextClose(arrears.now);
        while(arrears.now<target) step(arrears,target);
    }
    const auto unpaid=arrears.book.get(Funding);
    expect(unpaid>0 && unpaid==firm(arrears,creditor)->book.get(Receivables) &&
           firm(arrears,creditor)->book.cash()==opening && arrears.bills.size()==2,
           "unpaid interest must not mint cash or accumulate duplicate bills");
    act(arrears,order(Op::Rescue));
    act(arrears,order(Op::Repay,-arrears.book.get(Payables)));
    expect(firm(arrears,creditor)->book.cash()==opening+unpaid && !firm(arrears,creditor)->book.get(Receivables),
           "unpaid interest settlement");
    act(arrears,order(Op::Liquidate));
    act(arrears,order(Op::Restart,0,0,Repair));
    expect(arrears.branches.size()==3 && arrears.path.branches==0 && arrears.failures==2,
           "rescue, winding-up and restart history");
    auto sponsored=found(Bank);
    registration(sponsored,true);deliveries(sponsored,1);
    const auto borrower=sponsored.jobs.back().client;
    const auto owed=firm(sponsored,borrower)->book.get(Borrowings);
    const auto previous=firm(sponsored,borrower)->book.income();
    act(sponsored,order(Op::Liquidate));
    act(sponsored,order(Op::Restart,0,0,Retail));
    expect(owed<0 && firm(sponsored,borrower)->book.get(Borrowings)==owed &&
           firm(sponsored,borrower)->book.income()==previous && !firm(sponsored,borrower)->contracted,
           "dissolving an agent cannot forgive its bank's principal");
    auto supplier=found(Retail);
    act(supplier,order(Op::CreditBuy,10));
    auto vendor=supplier.bills.front().supplier;
    const Amount before=firm(supplier,vendor)->book.cash(),face=supplier.bills.front().amount;
    act(supplier,order(Op::Liquidate));
    expect(firm(supplier,vendor)->book.cash()==before+face && !firm(supplier,vendor)->book.get(Receivables) &&
           !supplier.book.get(Payables),"liquidation pays available cash to suppliers");
}
void history() {
    auto base=found(Retail,1920,257);
    financeFixture(base,50000000000LL);
    auto seeded=base;
    auto begin=std::chrono::steady_clock::now();
    step(base,at(2020));expect(base.now==at(2020),"century pass");
    const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
    expect(base.days.size()==90 && base.ledger.size()==256 && base.events.size()<=64 && dump(base).size()<512*1024,"bounded history");
    step(seeded,at(1970));
    auto restored=engine::unpack(dump(seeded));step(restored,at(2020));
    expect(digest(restored)==digest(base),"century resume deterministic");
    std::cout<<"100 years in "<<elapsed<<" s, "<<dump(base).size()<<" bytes, digest "<<digest(base)<<"\n";
    auto crisis=found(Retail,1920,257);
    financeFixture(crisis,500000000);
    crisis.path.influence=800;crisis.path.innovation=410;
    step(crisis,nextMonth(crisis.now));
    expect(!crisis.branches.empty() && crisis.path.techYears==1,"technology divergence");
    crisis.path.innovation=0;crisis.path.pressure=940;
    crisis.book.post(Cash,Borrowings,2000000000);
    step(crisis,nextMonth(crisis.now));
    expect(crisis.path.rateShift>0 && crisis.path.growthShift<0 && crisis.path.lastShock,"alternate shock");
    auto alt=found(Retail,1920,257);
    financeFixture(alt,50000000000LL);
    alt.path.influence=520;
    step(alt,at(1929,11,1));
    expect(alt.path.growthShift>0 && alt.path.rateShift<0,"historical crisis mitigation");
}
}
int main() {
    try {
        bank();intermediary();industrialRoutes();ongoingService();enterprise();crossBorder();crisis();accountingEdges();history();
        std::cout<<"World economy passed\n";return 0;
    } catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
}
