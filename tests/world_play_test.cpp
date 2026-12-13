#include "world/engine.hpp"
#include "world/codec.hpp"

#include <iostream>
#include <stdexcept>

using namespace world;
namespace {
void expect(bool ok,const std::string& why) {
    if(!ok) throw std::runtime_error(why);
}
World start(int kind=Retail,bool challenge=false) {
    ScenarioSpec s;s.kind=kind;s.challenge=challenge;
    return create(s);
}
void valid(const World& w) {
    std::string error;
    if(!check(w,error)) throw std::runtime_error(stamp(w.now)+" "+error);
}
void act(World& w,Op op,Amount n=0,int target=0,int option=0,int site=1) {
    Command c;c.site=site;c.op=op;c.target=target;c.value=n;c.option=option;
    execute(w,c);
    valid(w);
}
void reject(World& w,Op op,Amount n=0,int target=0,int option=0) {
    const auto before=digest(w);
    try {act(w,op,n,target,option);}
    catch(const std::invalid_argument&) {
        expect(before==digest(w),"a rejected command changed the world");
        return;
    }
    throw std::runtime_error("expected rejection for command "+std::to_string(int(op)));
}
void until(World& w,Tick end) {
    while(w.now<end && !w.bankrupt) {
        const Tick earlier=w.now;
        advance(w,end);valid(w);
        expect(w.now>earlier,"clock stalled");
    }
}
void manual(World& w,int n) {
    const int target=w.completed+n;
    for(int i=0;i<80*n && w.completed<target;++i) {
        auto c=recommended(w,1);
        if(c.op==Op::Acknowledge) advance(w,nextDecision(w,1));
        else execute(w,c);
        valid(w);
    }
    expect(w.completed==target,"unable to finish a recommended contract");
}
void quality() {
    auto w=start();
    act(w,Op::Quality,0);act(w,Op::Buy,100);act(w,Op::Quality,2);
    const auto q=quote(w,1,60);
    expect(q.upfront==60*stockPrice(w,1),"cheap stock counted as premium");
    act(w,Op::Accept,60);
    act(w,Op::Quality,0);
    bool blocked=false;
    try {act(w,Op::Start,0,1);} catch(const std::invalid_argument&) {blocked=true;}
    expect(blocked && w.sites[0].stock==100,"order quality not binding");
}
void commitments() {
    auto w=start();
    act(w,Op::Buy,20);
    const auto price=stockPrice(w,1);
    act(w,Op::Accept,20);
    const auto q=quote(w,1,30);
    expect(q.stockNeeded==30 && q.upfront==30*price,"promised stock was offered again");
    act(w,Op::Accept,30);
    expect(engine::outstandingCommitments(w)==30*price,"signed materials missing from cash forecast");
    act(w,Op::Buy,12);
    expect(engine::outstandingCommitments(w)==18*price,"paid stock was charged twice");
    act(w,Op::Quality,0);act(w,Op::Buy,18);
    expect(engine::outstandingCommitments(w)==18*price,"wrong grade reduced funding need");
    act(w,Op::Quality,1);act(w,Op::Buy,18);
    expect(!engine::outstandingCommitments(w),"fulfilled purchase remains reserved");
    act(w,Op::Start,0,1);
    expect(!engine::outstandingCommitments(w) && quote(w,1).stockNeeded==10,"inventory allocation drift");
    auto b=start(Build);
    act(b,Op::Accept);
    const auto& j=b.jobs.front();
    expect(j.advance && engine::outstandingCommitments(b)==std::max<Amount>(0,j.cost+j.fee-j.advance),
           "advance deducted twice from construction liquidity");
}
void marketing() {
    auto a=start(), b=a;
    act(a,Op::Promote,100000);
    for(auto* w:{&a,&b}) {
        until(*w,at(2010,1,7,8));
        act(*w,Op::Promote,100);
        until(*w,at(2010,1,9,8));
    }
    expect(quote(a,1).audience==quote(b,1).audience,"tiny top-up renewed old spend");
    auto base=start();
    manual(base,1);until(base,at(2010,1,2,8));
    auto organic=quote(base,1);
    act(base,Op::Promote,10000);
    auto paid=quote(base,1);
    expect(organic.returning && paid.units>organic.available && paid.promoted==paid.units-organic.available &&
           !quote(base,1,organic.available).promoted,"organic or repeat customers attributed to advertising");
    act(base,Op::Segment,1);
    expect(!quote(base,1).promoted,"campaign leaked to a different audience");
}
void payroll() {
    auto w=start();
    act(w,Op::Shift,1);act(w,Op::Buy,100);
    act(w,Op::Accept,30);act(w,Op::Accept,30);
    act(w,Op::Start,0,1);act(w,Op::Start,0,2);
    until(w,w.jobs[0].due);act(w,Op::Deliver,0,1);act(w,Op::Deliver,0,2);
    auto normal=w;
    act(w,Op::Shift,0);
    until(w,nextClose(w.now));until(normal,nextClose(normal.now));
    expect(w.book.get(Payroll)==normal.book.get(Payroll) && w.book.get(Payroll)>5500,
           "overtime already worked vanished");
    auto evening=start();
    until(evening,at(2010,1,1,14));act(evening,Op::Shift,1);act(evening,Op::Buy,60);
    act(evening,Op::Accept,60);act(evening,Op::Start,0,1);act(evening,Op::Shift,0);
    expect(evening.jobs[0].due==at(2010,1,1,22),"test must finish after day close");
    until(evening,evening.jobs[0].due);act(evening,Op::Deliver,0,1);
    const auto paid=evening.book.get(Payroll);
    until(evening,nextClose(evening.now));
    expect(paid>5500 && evening.book.get(Payroll)-paid==5500,"evening shift charged on two days");
    auto late=start();
    until(late,at(2010,1,1,19));act(late,Op::Buy,60);act(late,Op::Accept,60);act(late,Op::Start,0,1);
    expect(late.jobs[0].due>=at(2010,1,2,15),"store staffed at 03:00");
}
void booking() {
    for(int k:{Hotel,Sports,School}) {
        auto w=start(k);
        const auto before=availableCapital(w);
        act(w,Op::Accept);
        expect(w.book.cash()>before && availableCapital(w)<=before,"advance available for unrelated investment");
        until(w,w.now+10*Day);
        expect(w.jobs.empty() && !w.book.get(Advances) && !w.book.income(),"idle advance never refunded");
    }
}
void delegatedBooking() {
    ScenarioSpec s;s.kind=Sports;s.seed=2;s.difficulty=Difficulty::Realistic;
    auto w=create(s);manual(w,1);
    act(w,Op::Hire);act(w,Op::Budget,w.initial*2);
    act(w,Op::Reserve,dailyCost(w)*7);act(w,Op::Price,106);
    act(w,Op::Delegate,ManageAll);
    until(w,w.now+5*Day);
    expect(w.completed>1 && !w.sites[0].late && !overdueBalance(w),
           "staff signed a prepaid booking but could not use its own advance to fulfil it");
}
void advice() {
    auto w=start();
    act(w,Op::Price,50);
    expect(quote(w,1).contribution<0 && recommended(w,1).op!=Op::Buy,"recommended loss-making purchase");
    act(w,Op::Buy,100);
    expect(recommended(w,1).op!=Op::Accept,"recommended loss-making order");
}
void competition() {
    auto w=start();
    manual(w,1);until(w,at(2010,1,2,8));
    auto q=quote(w,1);
    act(w,Op::Hire);
    expect(quote(w,1).audience==q.audience,"hiring manufactured new customers");
}
void challenge() {
    auto w=start(Retail,true);
    act(w,Op::Buy,600);
    for(int i=1;i<=10;++i) {
        act(w,Op::Accept,40);act(w,Op::Start,0,i);until(w,w.jobs.front().due);act(w,Op::Deliver,0,i);
        if(i==5) {
            try {act(w,Op::Investor,49);} catch(const std::invalid_argument&) {}
        }
        until(w,at(2010,1,i+1,8));
    }
    until(w,at(2010,7,2,8));
    expect(w.challengeDone && !w.won && w.book.profit()<0,"won by selling shares at a loss");
}
void partner() {
    auto w=start(Bank);
    manual(w,5);
    act(w,Op::Hire);act(w,Op::Hire);act(w,Op::Train);act(w,Op::Train);act(w,Op::Mandate);
    until(w,(w.now/Day+2)*Day+32);
    manual(w,1);
    until(w,(w.now/Day+1)*Day+32);
    act(w,Op::Channel,1);act(w,Op::Budget,10000);act(w,Op::Delegate,ManageAll);
    const auto jobs=w.jobs.size();
    until(w,w.now+1);
    expect(w.jobs.size()==jobs,"manager signed an unaffordable contract");
    const auto before=digest(w);
    const auto revision=adjustment(w,1);
    expect(revision.proposal.op==Op::Budget && revision.proposal.value==quote(w,1).commitment &&
           digest(w)==before,"manager changed budget without review");
    execute(w,revision.proposal);
    expect(w.attention.empty(),"stale approval prompt survived a policy change");
    until(w,w.now+1);
    expect(w.jobs.size()==jobs+1,"approved budget did not restart the team");
}
void split() {
    auto all=start();
    act(all,Op::Shift,1);act(all,Op::Buy,60);
    auto halves=all;
    act(all,Op::Accept,60);act(all,Op::Start,0,1);
    for(int i=1;i<=2;++i) {act(halves,Op::Accept,30);act(halves,Op::Start,0,i);}
    until(all,all.jobs[0].due);until(halves,halves.jobs[0].due);
    act(all,Op::Deliver,0,1);act(halves,Op::Deliver,0,1);act(halves,Op::Deliver,0,2);
    const auto& a=all.sites[0];const auto& b=halves.sites[0];
    expect(a.paidBatches==b.paidBatches && all.credit==halves.credit && a.loyalty==b.loyalty &&
        a.receipts==b.receipts && a.customers[0].regulars==b.customers[0].regulars,"fragmentation rewards");
}
void choice() {
    for(int k=0;k<RouteCount;++k) {
        auto w=start(k);
        const auto before=digest(w);
        for(int segment=0;segment<3;++segment) {
            const auto plan=compareOffer(w,1,segment);
            expect(digest(w)==before && !plan.customer.empty() && !plan.terms.empty(),"quote mutated the world");
            auto copy=w;
            act(copy,Op::Position,segment);
            const auto q=quote(copy,1);
            const auto& p=plan.quote;
            expect(q.available==p.available && q.units==p.units && q.total==p.total && q.contribution==p.contribution &&
                q.cost==p.cost && q.receipt==p.receipt && q.upfront==p.upfront && q.reason==p.reason,"comparison diverged");
        }
    }
}
World licensed(int kind) {
    auto w=start(kind);
    const auto p=permit(w,1);
    manual(w,p.completed);
    while(w.sites[0].staff<p.staff) act(w,Op::Hire);
    while(w.sites[0].skill<p.skill) act(w,Op::Train);
    if(!financial(kind)) {
        for(int i=0;i<240 && !permit(w,1).gap.empty();++i) manual(w,1);
    }
    act(w,financial(kind)?Op::Mandate:Op::Licence);
    until(w,(w.now/Day+2)*Day+32);
    return w;
}
void underwritingQueue() {
    auto w=licensed(Bank);
    auto& issuer=w.sites[0].institution;
    const auto initial=quote(w,1);
    issuer.post(Capital,Cash,issuer.cash()-2*initial.principal);
    valid(w);
    act(w,Op::Accept);
    const auto next=quote(w,1);
    expect(next.available && !next.reason.empty(),"two pending loans pledged the same issuer funds");
    reject(w,Op::Accept);
    act(w,Op::Cancel,0,w.jobs.front().id);
    expect(quote(w,1).reason.empty(),"cancelling the first file did not free the lending limit");
}
void underwriting() {
    auto w=licensed(Bank);
    auto q=quote(w,1);
    expect(q.principal && q.mandated && q.service>q.cost && q.contribution==q.service-q.cost-q.fee &&
        q.riskLoss==ratio(q.principal,Amount(q.defaultBps)*q.lgd,100000000),"wrong risk or service income");
    reject(w,Op::Price,180);
    act(w,Op::Quality,0);
    const auto fast=quote(w,1);
    expect(fast.defaultBps>q.defaultBps && fast.service<q.service && fast.principal==q.principal,"review price exploit");
    act(w,Op::Quality,1);act(w,Op::Pass);
    auto next=quote(w,1);
    expect(next.buyer!=q.buyer && next.available==q.available-1 && next.principal!=q.principal &&
        !w.book.get(LoanBook),"decline did not move the application queue");
    act(w,Op::Accept);
    const auto id=w.jobs.back().id;
    act(w,Op::Terms,3000,0,90);act(w,Op::Risk,2);
    const auto& original=*job(w,id);
    expect(original.principal==next.principal && original.chance==next.defaultBps &&
        original.gross==next.total && original.term==next.term,"repriced signed loan");
    act(w,Op::Start,0,id);until(w,job(w,id)->due);act(w,Op::Deliver,0,id);
    expect(w.sites[0].institution.get(LoanBook)==next.principal && !w.book.get(LoanBook),"bank principal mixed");
    expect(!w.sites[0].customers[0].regulars && !job(w,id)->returning,"customer eligible to borrow again before repayment");
    auto settled=w;
    until(settled,job(settled,id)->due);
    expect(!job(settled,id) && settled.sites[0].customers[0].regulars==1,"paid loan did not become eligible");
    until(w,(w.now/Day+1)*Day+32);
    act(w,Op::Risk,1);act(w,Op::Terms,680,0,30);
    act(w,Op::RiskLimit,0);act(w,Op::Delegate,ManageAll);
    const int first=w.nextJob;
    const int available=quote(w,1).available;
    until(w,w.now+1);
    expect(w.nextJob==first && !w.attention.empty() && quote(w,1).available==available,"silently rejected whole queue");
    act(w,Op::RiskLimit,250);act(w,Op::MinimumMargin,10000);
    until(w,w.now+1);
    expect(w.nextJob==first && !w.attention.empty(),"minimum margin bypass");
    act(w,Op::MinimumMargin,0);act(w,Op::Channel,1);act(w,Op::Budget,36000);
    until(w,w.now+1);
    expect(w.nextJob==first+2 && w.sites[0].spent+authorizedCommitments(w,1)<=36000,
        "budget did not include channel fees");
}
void mine() {
    auto w=licensed(Mine);
    const auto tonnes=w.sites[0].resource;
    const int lines=w.sites[0].equipment;
    act(w,Op::Equipment);
    expect(w.sites[0].resource==tonnes+120 && w.sites[0].equipment==lines,"exploration bought extra machinery");
    act(w,Op::MineLine);
    expect(w.sites[0].resource==tonnes+120 && w.sites[0].equipment==lines+1,"expansion created minerals");
}
void distress() {
    ScenarioSpec s;s.difficulty=Difficulty::Realistic;
    auto w=create(s);
    expect(openingCapital(s)==w.initial && w.initial<start().initial,"difficulty opening preview");
    act(w,Op::Promote,w.book.cash());
    reject(w,Op::Rescue);
    until(w,nextClose(w.now));
    const auto deadline=liquidationDate(w);
    expect(deadline==w.now+14*Day && overdueBalance(w)>0 && !priorities(w,1).empty(),"arrears clock not started");
    until(w,deadline-1);
    expect(!w.bankrupt && liquidationDate(w)==deadline,"arrears date drift");
    auto resolved=engine::unpack(dump(w));
    act(resolved,Op::Restructure);
    expect(!overdueBalance(resolved) && !liquidationDate(resolved),"restructuring did not clear past-due flag");
    until(resolved,deadline);
    expect(!resolved.bankrupt,"old bankruptcy deadline survived restructuring");
    until(w,deadline);
    expect(w.bankrupt && w.failures==1 && w.branches.back().note.find("自动清算")!=std::string::npos,"automatic liquidation failed");
    act(w,Op::Restart,0,0,Retail);
    expect(!w.bankrupt && w.failures==1 && !liquidationDate(w) && !w.customerCash,"bad restart");
    auto liquidated=start(Retail,true);
    act(liquidated,Op::Liquidate);
    act(liquidated,Op::Restart,0,0,Retail);
    expect(liquidated.challengeDone && !liquidated.won && challengeStatus(liquidated).find("提前清算")!=std::string::npos,
           "liquidation erased challenge results");
    auto buffered=start();
    act(buffered,Op::Promote,buffered.book.cash());
    until(buffered,buffered.now+16*Day);
    expect(!buffered.bankrupt && overdueBalance(buffered)>0,"standard forced liquidation");
    act(buffered,Op::Rescue);
    reject(buffered,Op::Rescue);
}
void arrearsFirst() {
    auto w=start();
    act(w,Op::CreditBuy,10);
    const auto future=w.bills[0].amount;
    act(w,Op::Promote,w.book.cash());
    until(w,nextClose(w.now));
    const auto overdue=overdueBalance(w);
    expect(overdue>0,"test needs arrears");
    reject(w,Op::Repay,overdue+future);
    act(w,Op::Rescue);act(w,Op::Repay,overdue);
    expect(!overdueBalance(w) && w.bills.size()==1 && w.bills.front().amount==future,"paid future bill first");
}
void rotatingArrears() {
    ScenarioSpec s;s.difficulty=Difficulty::Realistic;
    auto w=create(s);
    // Hold equity in stock. An emergency loan can pay only one payroll.
    act(w,Op::Buy,600);
    until(w,nextClose(w.now));
    const auto first=overdueBalance(w);
    const auto deadline=liquidationDate(w);
    until(w,nextClose(w.now));
    expect(first && overdueBalance(w)>first && liquidationDate(w)==deadline,"first bill not retained");
    act(w,Op::Loan,first);act(w,Op::Repay,first);
    expect(liquidationDate(w)==deadline+Day,"fresh debt inherited the previous deadline");
    auto copy=engine::unpack(dump(w));valid(copy);
    until(copy,deadline);
    expect(!copy.bankrupt && liquidationDate(copy)==deadline+Day,"cleared debt caused premature liquidation");
    until(copy,deadline+Day);
    expect(copy.bankrupt,"remaining arrears did not mature");
}
void calendar() {
    auto w=start(Freight);
    manual(w,1);
    const auto due=w.jobs.front().due;
    const Amount receipt=ratio(w.jobs.front().gross-w.jobs.front().advance,9,10);
    until(w,due-Day);
    const Amount owed=w.book.cash()-dailyCost(w)+1000;
    expect(owed>0 && receipt>1000,"unexpected freight cash profile");
    // A bill falling due one tick before the collection cannot use that
    // receipt. Equal timestamps use the real settlement order.
    engine::pay(w,1,0,Operations,Payables,owed,"应付运费");
    w.bills.push_back({1,0,due-1,owed});valid(w);
    const auto state=digest(w);
    const auto plan=forecast(w);
    const auto& first=plan.days.front();
    expect(first.receipts==receipt && first.obligations==owed && first.operations==dailyCost(w) &&
           first.lowest==-1000 && first.balance==receipt-1000,"missed an intraday cash deficit");
    Amount last=plan.opening,low=last;
    for(const auto& d:plan.days) {
        expect(d.balance==last+d.receipts-d.operations-d.obligations && d.lowest<=std::min(d.balance,last),
               "calendar did not reconcile");
        low=std::min(low,d.lowest);last=d.balance;
    }
    expect(plan.gap==-low && sevenDayGap(w)==plan.gap && digest(w)==state,"forecast changed the world");
    w.bills.front().due=due;
    const auto simultaneous=forecast(w);
    expect(simultaneous.days.front().lowest>0 && simultaneous.days.front().balance==first.balance,
           "same-tick receipt was counted after the bill");
    auto credit=start();
    act(credit,Op::CreditBuy,10);
    const auto week=forecast(credit);
    expect(week.opening==credit.book.cash() && week.days.back().balance==week.opening-dailyCost(credit)*7,
           "bills outside the forecast window charged early");
    until(credit,credit.now+7*Day);
    expect(forecast(credit).days.back().obligations==credit.bills.front().amount,"seventh-day due bill missing");
}
void statements() {
    auto w=start();
    manual(w,1);until(w,nextClose(w.now));
    const auto first=reviewOutlet(w.sites.front(),7);
    expect(first.days==1 && first.totals.receipts==60000 && first.totals.sales==60000 &&
        first.totals.costs==46000 && first.totals.shipped==60,"retail opening statement");
    act(w,Op::Hire);act(w,Op::Delegate,ManageAll);
    for(int day=1;day<=40;++day) {
        if(day%5==0) act(w,Op::Promote,5000);
        until(w,nextClose(w.now));
        for(int window:{7,30}) {
            const auto group=reviewPeriod(w,window);
            const auto outlet=reviewOutlet(w.sites.front(),window);
            const auto& m=outlet.totals;
            expect(group.days==std::min(window,day+1) && group.days==outlet.days &&
                   group.completed==m.completed && group.sales==m.sales && m.sales==m.receipts,
                   "outlet and consolidated revenue disagree");
            Amount expense=0;
            for(int d=std::max(1,day-window+1);d<=day;++d) if(d%5==0) expense+=5000;
            expect(m.marketing==expense && m.attributed<=m.receipts && m.returning<=m.shipped,"marketing window");
        }
    }
    expect(w.sites.front().closes.size()==31 && !reviewAdvice(w,7).empty(),"retained too many periods");
    auto copy=engine::unpack(dump(w));valid(copy);
    expect(digest(copy)==digest(w) && reviewOutlet(copy.sites.front(),30).totals.returning>0,
        "history or repeat sales lost on resume");
    auto live=copy;
    const auto target=copy.now+7*Day;
    until(copy,target);
    while(live.now<target) advance(live,live.now+1);
    expect(outcomeDigest(live)==outcomeDigest(copy),"day-by-day activity changed the outcome");
}
void tamper() {
    auto w=start();
    act(w,Op::Promote,10000);act(w,Op::Buy,100);act(w,Op::Accept,60);
    auto invalid=[](const World& world) {std::string error;expect(!check(world,error),"corrupt snapshot accepted");};
    auto bad=w;bad.sites[0].lots.front().grade=3;invalid(bad);
    bad=w;bad.sites[0].campaigns.front().cost+=100;invalid(bad);
    bad=w;bad.jobs.front().deadline=w.now;invalid(bad);
    bad=w;bad.jobs.front().deadline=0;invalid(bad);
    bad=w;bad.jobs.front().lgd=10001;invalid(bad);
    bad=w;bad.jobs.front().hold=-1;invalid(bad);
    bad=w;bad.sites[0].riskLimit=-1;invalid(bad);
    bad=w;bad.sites[0].closes.push_back({});bad.sites[0].closes.back().completed=2;invalid(bad);
    bad=w;bad.lastMonthCash=-1;invalid(bad);
}
}
int main() {
    int failed=0;
    auto run=[&](const char* name,void (*test)()){
        try {test();std::cout<<name<<" passed\n";}
        catch(const std::exception& e) {++failed;std::cerr<<name<<": "<<e.what()<<"\n";}
    };
    run("stock",quality);run("commitments",commitments);run("campaigns",marketing);run("hours",payroll);run("booking",booking);run("prepayments",delegatedBooking);
    run("advice",advice);run("demand",competition);run("challenge",challenge);run("budget",partner);
    run("split",split);run("comparison",choice);run("underwriting",underwriting);run("issuer limits",underwritingQueue);
    run("mining",mine);run("arrears",arrearsFirst);run("debt age",rotatingArrears);run("solvency",distress);
    run("cash calendar",calendar);run("statements",statements);run("validation",tamper);
    return failed?1:0;
}
