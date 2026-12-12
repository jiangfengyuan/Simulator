#include "group.hpp"
#include <iostream>
#include <limits>

#define CHECK(expr) do { if(!(expr)) {std::cerr<<"FAIL line "<<__LINE__<<": " #expr <<" ("<<error<<")\n"; return 1;} } while(0)
using namespace group;
namespace {
std::string error;
Command cmd(const char* verb,int unit=1,Money amount=0,const char* arg="") {
    Command c;c.verb=verb;c.company=unit;c.amount=amount;c.arg=arg;return c;
}
bool act(State& s,const Command& c){return apply(s,c,error);}
bool tick(State& s){return settle(s,error);}
}
int main() {
    State won;
    for(const auto& p:sim::sectors()) {
        auto s=start(p.id); CHECK(valid(s)); const auto b=sim::firstWeekQuote(p.id);
        auto order=cmd("order",1,0,"standard"); auto q=quote(s,order);
        CHECK(q.accepted && q.cost==b.outlay && q.gross==b.receivable && q.due==b.dueWeek);
        CHECK(act(s,order) && groupCash(s)==b.cashAfterSigning && valid(s));
        CHECK(!act(s,order) && groupCash(s)==b.cashAfterSigning);
        CHECK(tick(s) && valid(s) && groupCash(s)==b.cashAfterSettlement);
        CHECK(s.reports.back().open==120000 && s.reports.back().close==b.cashAfterSettlement);
        for(int week=2;week<=26;++week) {
            if(week<=23) CHECK(act(s,order));
            CHECK(tick(s) && valid(s));
        }
        CHECK(s.completed==23 && s.ended && s.won && s.reports.size()==26);
        CHECK(!tick(s) && !act(s,order)); won=s;
    }
    auto retail=start("retail"); auto order=cmd("order",1,0,"standard");
    auto candidate=start("manufacturing");
    CHECK(!prepareAction(retail,cmd("unknown"),candidate,error));
    CHECK(!prepareSettlement(won,candidate,error) && candidate.companies.front().sector=="manufacturing");
    CHECK(prepareAction(retail,order,candidate,error) && retail.contracts.empty() && candidate.contracts.size()==1);
    State settled;
    CHECK(prepareSettlement(candidate,settled,error) && candidate.week==1 && settled.week==2);
    CHECK(groupCash(settled)==125080 && groupCash(candidate)==112400);
    auto finalWeek=retail;
    finalWeek.week=sim::maxWeek-1; finalWeek.won=true; finalWeek.mode=sim::Mode::Sandbox;
    const auto rush=cmd("order",1,0,"rush");
    CHECK(!quote(finalWeek,rush).accepted && !act(finalWeek,rush) && groupCash(finalWeek)==120000);
    CHECK(act(finalWeek,order) && tick(finalWeek) && finalWeek.completed==1);
    CHECK(finalWeek.week==sim::maxWeek && !act(finalWeek,order));
    auto exhausted=retail; exhausted.nextContract=1000000000;
    CHECK(!quote(exhausted,order).accepted && !act(exhausted,order));
    CHECK(act(retail,order) && groupCash(retail)==112400);
    CHECK(tick(retail) && groupCash(retail)==125080 && retail.lastClosed.size()==1);
    CHECK(retail.lastClosed[0].delivered && retail.lastClosed[0].id==1);
    auto factory=start("manufacturing");
    CHECK(act(factory,order) && groupCash(factory)==105000 && tick(factory) && groupCash(factory)==100700);
    CHECK(tick(factory) && tick(factory) && factory.reports.back().receipts==25608 && factory.completed==1);
    auto damaged=factory;
    damaged.lastClosed[0].reserved=2; CHECK(!valid(damaged));
    damaged=factory; damaged.reports[1].open++; CHECK(!valid(damaged));
    damaged=factory; damaged.reports[0].expenses=-1; CHECK(!valid(damaged));
    damaged=factory; damaged.weekOpening++; CHECK(!valid(damaged));
    damaged=won; damaged.completed=0; CHECK(!valid(damaged));
    damaged=won; damaged.companies[0].debt=1; CHECK(!valid(damaged));
    damaged=retail; damaged.ended=true; CHECK(!valid(damaged));

    auto r=start("retail"); auto large=order; large.terms={3,120,60,1};
    CHECK(!quote(r,large).accepted && !act(r,large) && !r.companies[0].ordered);
    large.terms.price=92;
    CHECK(!quote(r,large).accepted);
    CHECK(act(r,cmd("resource",1,2)) && r.companies[0].stock==2);
    const auto terms=quote(r,large); CHECK(terms.accepted && terms.advance>0);
    CHECK(act(r,large) && r.companies[0].stock==0 && r.contracts[0].advance==terms.advance);
    damaged=r; damaged.contracts[0].advance++; CHECK(!valid(damaged));
    damaged=r; damaged.contracts[0].deliverWeek--; CHECK(!valid(damaged));
    damaged=r; damaged.contracts[0].due++; CHECK(!valid(damaged));
    damaged=r; damaged.companies[0].ordered=false; CHECK(!valid(damaged));
    damaged=r; damaged.contracts.push_back(r.contracts[0]);
    damaged.contracts.back().id=damaged.nextContract++; CHECK(!valid(damaged));
    const Money atSigning=groupCash(r);
    CHECK(tick(r) && groupCash(r)==atSigning-2400 && r.completed==0);
    CHECK(tick(r) && r.completed==1 && r.reports.back().receipts==terms.gross-terms.advance);
    auto budget=start("software");
    CHECK(act(budget,cmd("budget",1,8000)) && !act(budget,order));
    CHECK(act(budget,cmd("budget",1,8500)) && act(budget,order));
    CHECK(!act(budget,cmd("resource",1,1)) && !act(budget,cmd("budget",1,7000)));
    CHECK(tick(budget) && budget.companies[0].spent==0 && budget.companies[0].weeklyBudget==8500);

    // The lender owns both reservation and physical capacity, even if the borrower merges later.
    auto pooled=start("software");
    CHECK(act(pooled,cmd("expand",1,0,"research")));
    const auto total=groupCash(pooled);
    CHECK(act(pooled,cmd("fund",2,18000)) && groupCash(pooled)==total);
    CHECK(usable(pooled,2)==18000 && !act(pooled,cmd("borrow",2,60001)));
    auto project=cmd("order",2,0,"rush"); project.resourceUnit=1; project.terms.delivery=2;
    CHECK(!quote(pooled,project).accepted);
    CHECK(act(pooled,cmd("pool",1)) && act(pooled,cmd("pool",2)));
    CHECK(groupCash(pooled)==total && usable(pooled,2)==total);
    CHECK(act(pooled,project) && find(pooled,1)->used==2 && find(pooled,2)->used==0);
    CHECK(pooled.contracts[0].unit==2 && pooled.contracts[0].signer==2);
    auto forged=pooled; forged.contracts[0].signer=1; CHECK(!valid(forged));
    CHECK(act(pooled,cmd("takeover",2)) && act(pooled,cmd("merge",2)));
    CHECK(find(pooled,2)->org==Org::Division && pooled.contracts[0].unit==2 &&
          pooled.contracts[0].resourceUnit==1 && pooled.contracts[0].reserved==2);
    CHECK(tick(pooled) && find(pooled,1)->used==2 && !act(pooled,order));
    auto divisionOrders=pooled;
    CHECK(act(divisionOrders,cmd("order",2,0,"standard")) && valid(divisionOrders));
    CHECK(divisionOrders.contracts.size()==2 && divisionOrders.contracts[0].unit==2 &&
          divisionOrders.contracts[0].signer==2 && divisionOrders.contracts[1].unit==2 &&
          divisionOrders.contracts[1].signer==1);
    CHECK(tick(pooled) && find(pooled,1)->used==2 && !act(pooled,order));
    CHECK(tick(pooled) && find(pooled,1)->used==0 && act(pooled,order));
    const int due=pooled.contracts.front().due;
    while(pooled.week<=due) CHECK(tick(pooled));
    int n=0;for(const auto& e:pooled.ledger) if(e.contract==1 && e.kind=="receivable")++n;
    CHECK(n==1 && find(pooled,2)->cash==0);
    auto leave=start("retail"); CHECK(act(leave,cmd("expand",1,0,"software")));
    CHECK(act(leave,cmd("pool",1)) && act(leave,cmd("pool",2)) &&
          act(leave,cmd("order",2,0,"standard")));
    CHECK(find(leave,2)->cash<0 && !act(leave,cmd("leave",2)) && !act(leave,cmd("leave",1)));
    CHECK(act(leave,cmd("fund",2,10000)) && act(leave,cmd("leave",2)));

    auto minority=start("software"); CHECK(act(minority,cmd("invest",1,0,"retail")));
    CHECK(stake(minority,2)==20 && find(minority,2)->cash==0);
    CHECK(!act(minority,cmd("order",2,0,"standard")) && !act(minority,cmd("pool",2)) &&
          !act(minority,cmd("merge",2)) && !act(minority,cmd("dividend",2,100)));
    for(int i=0;i<4;++i) CHECK(tick(minority));
    Money declared=0,share=0;
    for(const auto& e:minority.ledger) {
        if(e.kind=="outside_dividend_declared") declared=-e.amount;
        if(e.kind=="dividend_received") share=e.amount;
    }
    CHECK(declared>0 && share==declared/5 && groupCash(minority)==find(minority,1)->cash);
    CHECK(act(minority,cmd("invest",2,0,"retail")) && act(minority,cmd("invest",2,0,"retail")));
    CHECK(stake(minority,2)==60 && !act(minority,cmd("pool",2)));
    CHECK(act(minority,cmd("dividend",2,100)) && act(minority,cmd("acquire",2,0,"retail")) &&
          stake(minority,2)==100 && act(minority,cmd("pool",2)));
    // A 60%-owned independent company cannot use the parent's cash to meet its fixed bills.
    auto shortfall=start("software");
    for(int i=0;i<3;++i) CHECK(act(shortfall,cmd("invest",1,0,"retail")));
    CHECK(groupCash(shortfall)>0 && usable(shortfall,2)==0 && !act(shortfall,cmd("pool",2)));
    CHECK(tick(shortfall) && shortfall.ended && !shortfall.won &&
          groupCash(shortfall)>0 && find(shortfall,2)->cash<0);
    // Repeated internal transfers, dividends and pool entry/exit never create group cash.
    auto cycle=start("retail");CHECK(act(cycle,cmd("expand",1,0,"software")));
    const auto before=groupCash(cycle), wallet=usable(cycle,1);
    for(int i=0;i<4;++i) {
        CHECK(act(cycle,cmd("fund",2,3000)) && act(cycle,cmd("dividend",2,3000)));
        CHECK(act(cycle,cmd("pool",1)) && act(cycle,cmd("pool",2)) &&
              act(cycle,cmd("leave",2)) && act(cycle,cmd("leave",1)));
        CHECK(before==groupCash(cycle) && wallet==usable(cycle,1) && usable(cycle,2)==0);
    }
    CHECK(!act(cycle,cmd("acquire",2,0,"software")) && before==groupCash(cycle));
    auto sandbox=won, developer=won;
    CHECK(act(sandbox,cmd("sandbox")) && !act(sandbox,cmd("developer")) &&
          !act(sandbox,cmd("grant",1,10000)) && tick(sandbox));
    CHECK(act(sandbox,cmd("expand",1,0,"retail")) && tick(sandbox) &&
          usable(sandbox,2)<0 && !sandbox.ended);
    auto prepaid=cmd("order",2,0,"standard"); prepaid.terms.price=88; prepaid.terms.advance=80;
    CHECK(!act(sandbox,prepaid) && !act(sandbox,cmd("credit-resource",2,1)));
    CHECK(act(sandbox,cmd("fund",2,20000)) && act(sandbox,prepaid));
    CHECK(act(developer,cmd("developer")) && act(developer,cmd("grant",1,10000)));
    auto low=developer, high=developer;
    CHECK(act(low,cmd("market",1,0,"low")) && act(high,cmd("market",1,0,"high")));
    CHECK(quote(low,order).gross<quote(high,order).gross && act(low,order));
    auto locked=low.contracts.back().total;
    CHECK(act(low,cmd("market",1,0,"high")) && low.contracts.back().total==locked);
    auto invalid=developer;
    invalid.companies[0].cash=std::numeric_limits<Money>::max(); CHECK(!valid(invalid));
    invalid=pooled; invalid.companies[0].used=999; CHECK(!valid(invalid));
    std::cout<<"OK: weekly campaigns, negotiated terms, resources, cash pools, mergers, minority holdings and repeatable markets.\n";
}
