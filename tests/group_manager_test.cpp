#include "group.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#define CHECK(e) do { if (!(e)) { std::cerr << "FAIL line " << __LINE__ << ": " #e "\n"; return 1; } } while (0)

using namespace group;
namespace {
bool command(State& s, const char* verb, int id=1, Money amount=0) {
    Command c; c.verb=verb; c.company=id; c.amount=amount;
    std::string message;
    return apply(s,c,message);
}
bool delegate(State& s, int id, Policy p) {
    Command c; c.company=id; c.verb="policy"; c.policy=p;
    std::string message;
    return apply(s,c,message);
}
const Audit* manager(const State& s,int id,const std::string& verb,const std::string& status) {
    for(auto a=s.audit.rbegin(); a!=s.audit.rend(); ++a)
        if(a->unit==id && a->actor=="manager" && a->action==verb && a->status==status) return &*a;
    return nullptr;
}
State pooled() {
    State s=start("manufacturing");
    Company child=s.companies.front();
    child.id=2; child.org=Org::Pool; child.cash=0;
    child.stock=0; child.policy.orders=true; child.policy.approval=false; child.policy.priority=1;
    s.companies[0].org=Org::Pool;
    s.companies[0].cash=26000;
    s.companies[0].policy=child.policy; s.companies[0].policy.priority=2;
    s.nextCompany=3; s.holdings.push_back({2,100}); s.companies.push_back(child);
    return s;
}
}
int main() {
    Policy p; p.orders=true;
    auto pending=start("manufacturing");
    CHECK(delegate(pending,1,p) && valid(pending));
    const auto balance=groupCash(pending);
    const auto list=proposals(pending);
    CHECK(!list.empty() && list.back().command.verb=="order" && !list.back().alternative.empty());
    const auto signature=planSignature(pending,1);
    CHECK(!signature.empty() && planSignature(pending,1)==signature && balance==groupCash(pending));
    // Manager trials must keep existing approvals and append only the winning plan.
    auto active=pooled();
    active.companies[0].cash=120000;
    active.companies[0].policy.approval=true;
    active.companies[1].policy.approval=true;
    CHECK(command(active,"credit-resource",2,1));
    CHECK(command(active,"approve",1) && command(active,"approve",2));
    const auto priorEntries=active.audit.size();
    const auto priorLedger=active.ledger.size();
    const auto plans=proposals(active);
    CHECK(plans.size()==2 && active.audit.size()==priorEntries && active.ledger.size()==priorLedger);
    runManagers(active);
    CHECK(valid(active) && active.contracts.size()==2 && active.nextContract==3);
    CHECK(active.payables.size()==1 && active.ledger.front().payable==1);
    CHECK(active.audit.size()==priorEntries+2 && active.ledger.size()==priorLedger+2);
    CHECK(active.audit[priorEntries-1].action=="approve");
    CHECK(active.audit[priorEntries].unit==2 && active.audit.back().unit==1);
    CHECK(active.contracts[0].unit==2 && active.contracts[1].unit==1);
    runManagers(pending);
    CHECK(!pending.companies[0].ordered && groupCash(pending)==balance &&
          manager(pending,1,"order","skipped"));
    CHECK(command(pending,"approve") && pending.companies[0].approved);
    runManagers(pending);
    const auto* entry=manager(pending,1,"order","executed");
    CHECK(pending.companies[0].ordered && pending.contracts.size()==1 && entry &&
          entry->expected==entry->actual && entry->actual==groupCash(pending)-balance &&
          pending.contracts[0].managerSigned && entry->contract==pending.contracts[0].id &&
          !entry->reason.empty() && !entry->alternative.empty());
    const auto after=groupCash(pending);
    runManagers(pending);
    CHECK(pending.contracts.size()==1 && after==groupCash(pending));

    auto revoked=start("software");
    CHECK(delegate(revoked,1,p) && command(revoked,"approve") && command(revoked,"takeover"));
    runManagers(revoked);
    CHECK(!revoked.companies[0].ordered && proposals(revoked).empty());
    auto refused=start("software");
    CHECK(delegate(refused,1,p) && command(refused,"dismiss"));
    runManagers(refused);
    CHECK(!refused.companies[0].ordered && manager(refused,1,"hold","dismissed"));

    auto changed=start("manufacturing"); changed.companies[0].cash=18000;
    CHECK(delegate(changed,1,p));
    const auto oldKey=planSignature(changed,1);
    CHECK(!oldKey.empty() && command(changed,"approve") && command(changed,"borrow",1,20000));
    CHECK(planSignature(changed,1)!=oldKey);
    runManagers(changed);
    CHECK(changed.contracts.empty() && manager(changed,1,"order","skipped"));

    p.approval=false; p.reserve=115000;
    auto limited=start("manufacturing");
    CHECK(delegate(limited,1,p));
    runManagers(limited);
    CHECK(limited.contracts.empty() && limited.companies[0].debt==0 && manager(limited,1,"hold","skipped"));
    p.finance=true;
    CHECK(delegate(limited,1,p));
    runManagers(limited);
    CHECK(limited.contracts.size()==1 && limited.companies[0].debt>0 &&
          usable(limited,1)>=115000 && manager(limited,1,"borrow","executed"));
    CHECK(valid(limited));

    auto small=start("software"); p.reserve=0; p.limit=1;
    CHECK(delegate(small,1,p));
    const auto exception=proposals(small);
    CHECK(exception.size()==1 && exception[0].command.arg=="standard" && exception[0].needsApproval);
    runManagers(small);
    CHECK(small.contracts.empty() && groupCash(small)==120000 && manager(small,1,"order","skipped"));
    auto oneOff=small;
    CHECK(command(oneOff,"approve"));
    runManagers(oneOff);
    CHECK(oneOff.contracts.size()==1 && oneOff.companies[0].policy.limit==1);
    auto hardLimit=small;
    CHECK(command(hardLimit,"budget",1,1) && !command(hardLimit,"approve"));
    runManagers(hardLimit);
    CHECK(hardLimit.contracts.empty());
    p.limit=50000; p.capacity=0;
    CHECK(delegate(small,1,p));
    runManagers(small);
    CHECK(small.contracts.empty());
    p.capacity=50;
    CHECK(delegate(small,1,p));
    runManagers(small);
    CHECK(small.contracts.size()==1 && small.companies.front().used==1);

    auto stock=start("retail"); stock.companies.front().stock=0;
    p.capacity=100; p.resources=false;
    CHECK(delegate(stock,1,p));
    const auto withNoProcurement = proposals(stock);
    CHECK(withNoProcurement.size()==1 && withNoProcurement.front().command.arg=="standard");
    p.resources=true;
    CHECK(delegate(stock,1,p));
    runManagers(stock);
    CHECK(stock.contracts.size()==1 && manager(stock,1,"resource","executed") &&
          manager(stock,1,"order","executed") && valid(stock));
    const auto before=groupCash(stock);
    runManagers(stock);
    CHECK(before==groupCash(stock) && stock.contracts.size()==1);

    // A player signs the retail order and authorizes only cash replenishment.
    auto shop=start("retail"); shop.companies[0].stock=1;
    Policy procurement; procurement.resources=true; procurement.limit=1; procurement.approval=false;
    CHECK(delegate(shop,1,procurement));
    auto partialPlan=proposals(shop);
    CHECK(partialPlan.size()==1 && partialPlan[0].command.verb=="resource" &&
          partialPlan[0].command.amount==1 && partialPlan[0].needsApproval);
    CHECK(command(shop,"approve"));
    const auto oldPurchase=planSignature(shop,1);
    Command playerOrder; playerOrder.company=1; playerOrder.verb="order"; playerOrder.arg="standard";
    std::string reason;
    CHECK(apply(shop,playerOrder,reason) && shop.companies[0].ordered && shop.companies[0].stock==0);
    CHECK(!planSignature(shop,1).empty() && oldPurchase!=planSignature(shop,1));
    const auto manualContract=shop.contracts[0]; const auto manualCash=groupCash(shop);
    runManagers(shop);
    CHECK(shop.companies[0].stock==0 && groupCash(shop)==manualCash && manager(shop,1,"resource","skipped"));
    CHECK(command(shop,"approve"));
    const auto buying=proposals(shop);
    CHECK(buying.size()==1 && buying[0].command.amount==2 && buying[0].expected<0);
    auto takeover=shop, dismissed=shop;
    CHECK(command(takeover,"takeover") && proposals(takeover).empty());
    runManagers(takeover); CHECK(groupCash(takeover)==manualCash && takeover.contracts.size()==1);
    CHECK(command(dismissed,"dismiss")); runManagers(dismissed);
    CHECK(groupCash(dismissed)==manualCash && manager(dismissed,1,"hold","dismissed"));
    runManagers(shop);
    const auto* purchase=manager(shop,1,"resource","executed");
    CHECK(purchase && purchase->actual==buying[0].expected && shop.companies[0].stock==2);
    CHECK(shop.contracts.size()==1 && shop.contracts[0].id==manualContract.id && !shop.contracts[0].managerSigned &&
          shop.companies[0].debt==0 && shop.companies[0].ordered);
    CHECK(proposals(shop)[0].command.verb=="hold" && !command(shop,"approve"));
    CHECK(settle(shop,reason) && shop.completed==1 && shop.lastClosed[0].id==manualContract.id);

    const Money unitPrice=sim::industryProfile("retail").outlay/4;
    auto constrained=start("retail"); constrained.companies[0].stock=0;
    procurement.approval=false; procurement.limit=10000; procurement.finance=true;
    CHECK(delegate(constrained,1,procurement) && command(constrained,"budget",1,unitPrice));
    runManagers(constrained);
    CHECK(constrained.companies[0].stock==1 && constrained.companies[0].spent==unitPrice);
    CHECK(proposals(constrained)[0].command.verb=="hold" && constrained.contracts.empty());
    auto reserved=start("retail"); reserved.companies[0].stock=0;
    procurement.reserve=120000;
    CHECK(delegate(reserved,1,procurement));
    runManagers(reserved);
    CHECK(reserved.companies[0].stock==0 && reserved.companies[0].debt==0 && groupCash(reserved)==120000);
    auto nonInventory=start("software");
    CHECK(delegate(nonInventory,1,procurement) && proposals(nonInventory)[0].command.verb=="hold");
    runManagers(nonInventory); CHECK(nonInventory.companies[0].capacity==2 && nonInventory.contracts.empty());
    auto stockPool=start("retail"); auto& head=stockPool.companies[0];
    head.cash=3*unitPrice; head.stock=0; head.org=Org::Pool;
    procurement.reserve=0; head.policy=procurement;
    Company subsidiary=head; subsidiary.id=2; subsidiary.cash=0; subsidiary.policy.priority=1;
    stockPool.companies.push_back(subsidiary); stockPool.holdings.push_back({2,100}); stockPool.nextCompany=3;
    // One unit's funds remain available after the other unit's unpaid supplier invoice.
    stockPool.payables.push_back({1,1,1,3,2,2*unitPrice}); stockPool.nextPayable=2;
    CHECK(valid(stockPool)); runManagers(stockPool);
    CHECK(find(stockPool,2)->stock==1 && find(stockPool,1)->stock==0 &&
          groupCash(stockPool)==2*unitPrice && find(stockPool,2)->debt==0 && stockPool.contracts.empty());

    auto pool=pooled(); CHECK(valid(pool));
    auto swapped=pool;
    std::reverse(swapped.companies.begin(),swapped.companies.end());
    runManagers(pool); runManagers(swapped);
    CHECK(pool.contracts.size()==1 && pool.contracts[0].unit==2 && !find(pool,1)->ordered &&
          swapped.contracts.size()==1 && swapped.contracts[0].unit==2 && groupCash(pool)==groupCash(swapped));
    auto tie=pooled(); tie.companies[0].policy.priority=tie.companies[1].policy.priority;
    runManagers(tie);
    CHECK(tie.contracts.size()==1 && tie.contracts[0].unit==1);

    auto minority=pooled();
    minority.companies[0].policy={};
    minority.companies[0].org=minority.companies[1].org=Org::Independent;
    minority.companies[1].cash=50000;
    minority.holdings[0].percent=40;
    CHECK(valid(minority) && proposals(minority).empty());
    runManagers(minority);
    CHECK(minority.contracts.empty() && minority.companies[1].cash==50000);
    std::string report;
    auto live=start("manufacturing"); p.approval=false;
    CHECK(delegate(live,1,p) && settle(live,report) && valid(live) && live.week==2);
    CHECK(manager(live,1,"order","executed") && live.contracts.size()==1 &&
          live.contracts[0].signedWeek==1 && !live.companies[0].ordered);
    const auto signedDeal=live.contracts[0];
    CHECK(command(live,"takeover"));
    while(live.week<=signedDeal.due) CHECK(settle(live,report));
    const auto* collected=manager(live,1,"receivable","collected");
    CHECK(collected && collected->contract==signedDeal.id &&
          collected->actual==signedDeal.total-signedDeal.advance);
    std::cout<<"OK: manager permissions, approval binding, budgets, resources, scheduling and takeover.\n";
}
