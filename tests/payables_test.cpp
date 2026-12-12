#include "group.hpp"
#include <algorithm>
#include <iostream>

using namespace group;
#define CHECK(e) do { if (!(e)) { std::cerr<<"FAIL "<<__LINE__<<": " #e "\n"; return 1; } } while(0)
namespace {
Command cmd(const char* verb,int unit=1,Money amount=0) {
    Command c; c.verb=verb; c.company=unit; c.amount=amount; return c;
}
int postings(const State& s,int id,const std::string& kind,Money delta) {
    return static_cast<int>(std::count_if(s.ledger.begin(),s.ledger.end(),[&](const Ledger& e){
        return e.kind==kind && e.amount==delta && e.payable==id;
    }));
}
}
int main() {
    std::string reason;
    auto s=start("retail");
    auto lastBill=s; lastBill.won=true; lastBill.mode=sim::Mode::Sandbox;
    lastBill.week=sim::maxWeek-3;
    CHECK(apply(lastBill,cmd("credit-resource",1,1),reason) && settle(lastBill,reason));
    CHECK(!apply(lastBill,cmd("credit-resource",1,1),reason) && lastBill.payables.size()==1);
    CHECK(settle(lastBill,reason) && settle(lastBill,reason) && lastBill.payables.empty());
    const Money unitPrice=sim::industryProfile("retail").outlay/4;
    CHECK(apply(s,cmd("budget",1,3*unitPrice),reason));
    Money startCash=groupCash(s);
    int initial=s.companies.front().stock;
    CHECK(!apply(s,cmd("credit-resource",1,4),reason) && s.payables.empty() && s.nextPayable==1);
    CHECK(apply(s,cmd("credit-resource",1,2),reason) && s.payables.size()==1 && valid(s));
    const auto p=s.payables.front();
    CHECK(p.id==1 && p.unit==1 && p.issuedWeek==1 && p.due==3 && p.amount==2*unitPrice && p.units==2);
    CHECK(s.companies[0].stock==initial+2 && groupCash(s)==startCash &&
          s.companies[0].spent==2*unitPrice && committedCash(s,1)==2*unitPrice);
    CHECK(postings(s,p.id,"supplier_credit",0)==1 && postings(s,p.id,"supplier_payment",-p.amount)==0);
    CHECK(!apply(s,cmd("credit-resource",1,2),reason) && s.payables.size()==1 && s.nextPayable==2);
    CHECK(apply(s,cmd("credit-resource",1,1),reason) && s.nextPayable==3);
    CHECK(committedCash(s,1)==3*unitPrice);
    CHECK(!apply(s,cmd("resource",1,1),reason)); // issue-date commitment also consumes the cash budget
    auto bad=s; bad.payables[0].due=2; CHECK(!valid(bad));
    bad=s; bad.payables[1].id=p.id; CHECK(!valid(bad));
    bad=s; bad.payables[0].unit=99; CHECK(!valid(bad));
    bad=s; bad.payables[1].amount=0; CHECK(!valid(bad));
    bad=s; bad.nextPayable=2; CHECK(!valid(bad));
    for(int w=1;w<=2;++w) {
        CHECK(settle(s,reason) && valid(s) && s.payables.size()==2);
        CHECK(s.reports.back().payablesPaid==0 && s.companies[0].spent==0);
    }
    // Paying an earlier bill is obligatory even with no new spending budget.
    CHECK(apply(s,cmd("budget",1,0),reason));
    auto replay=s;
    CHECK(settle(s,reason) && settle(replay,reason) && valid(s));
    const auto r=s.reports.back();
    CHECK(r.payablesPaid==3*unitPrice && r.close==r.open-r.expenses-r.payablesPaid &&
          s.payables.empty() && committedCash(s,1)==0 && groupCash(s)==groupCash(replay));
    CHECK(postings(s,1,"supplier_payment",-2*unitPrice)==1 && postings(s,2,"supplier_payment",-unitPrice)==1);
    CHECK(settle(s,reason) && s.reports.back().payablesPaid==0 && s.nextPayable==3);
    CHECK(postings(s,1,"supplier_payment",-2*unitPrice)==1);

    auto org=start("retail"); auto expand=cmd("expand"); expand.arg="manufacturing";
    CHECK(apply(org,expand,reason) && org.companies.size()==2);
    const Money equip=sim::industryProfile("manufacturing").overhead;
    CHECK(apply(org,cmd("credit-resource",2,1),reason));
    CHECK(committedCash(org,1)==0 && committedCash(org,2)==equip);
    CHECK(apply(org,cmd("pool",1),reason) && apply(org,cmd("pool",2),reason));
    CHECK(committedCash(org,1)==equip && committedCash(org,2)==equip);
    CHECK(apply(org,cmd("merge",2),reason) && find(org,2)->cash==0);
    CHECK(committedCash(org,1)==equip && committedCash(org,2)==equip && org.payables[0].unit==2);
    for(int i=0;i<3;++i) CHECK(settle(org,reason) && valid(org));
    CHECK(find(org,2)->cash==0 && org.payables.empty() && org.reports.back().payablesPaid==equip);
    bool traced=false;
    for(const auto& e:org.ledger) if(e.kind=="supplier_payment")
        traced=traced || (e.unit==2 && e.payable==1 && e.amount==-equip);
    CHECK(traced && groupCash(org)==find(org,1)->cash);
    auto minority=start("retail"); auto invest=cmd("invest"); invest.arg="software";
    CHECK(apply(minority,invest,reason) && !apply(minority,cmd("credit-resource",2,2),reason));
    CHECK(!managerApply(minority,cmd("credit-resource",1,1),reason) && minority.payables.empty());
    std::cout<<"OK: supplier credit, commitments, due dates, budget, shared pool and assumption after merger.\n";
}
