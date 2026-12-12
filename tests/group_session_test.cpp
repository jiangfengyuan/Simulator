#include "group_session.hpp"
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(x) do {if(!(x)){std::cerr<<"line "<<__LINE__<<" failed: " #x <<" "<<err<<"\n"; return 1;}} while(0)
int main(){
    std::string err;
    const auto tag=std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    struct Cleanup {std::vector<std::string> names; ~Cleanup(){for(const auto& p:names)std::remove(p.c_str());}} cleanup;
    auto path=[&](const char* name){std::string p="session-test-"+tag+name+".db";cleanup.names.push_back(p);return p;};
    const auto parent=path("retail"), fork=path("branch"), factory=path("factory");
    play::Session a,b;
    group::Command order; order.verb="order"; order.arg="standard";
    CHECK(a.create(parent,"retail",err));
    auto preview=a.preview(order);
    CHECK(preview.effects().allowed && preview.effects().before==120000 && preview.effects().after==112400);
    CHECK(preview.effects().endOfWeek.available && preview.effects().endOfWeek.report.close==125080);
    CHECK(a.query(1).standard.cost==7600 && a.query(1).standard.gross==15080);
    CHECK(a.query().week==1 && a.query().revision==0 && a.query().contracts.empty());
    CHECK(a.forkTo(fork,err) && b.open(fork,err));
    play::Origin source;
    CHECK(b.origin(source,err) && source.known && source.sourceName==parent && source.week==1 && source.revision==0);
    CHECK(a.origin(source,err) && !source.known);
    CHECK(!b.commit(preview,err)); // equal revision in a different slot
    CHECK(a.commit(preview,err));
    CHECK(!a.commit(preview,err) && a.query().revision==1 && a.query().contracts.size()==1);
    CHECK(a.query(1).receivable==15080 && a.query(1).dueThisWeek==15080);
    CHECK(!a.settleWeek(0,err));
    CHECK(a.settleWeek(1,err) && a.query().reports.back().open==120000 && a.query().reports.back().close==125080);
    CHECK(!a.settleWeek(1,err) && a.query().week==2);
    const auto comparison=play::compareWeeks(a.query(),b.query());
    CHECK(comparison.size()==1 && comparison[0].hasLeft && !comparison[0].hasRight);
    CHECK(b.query().week==1 && b.query(1).cash==120000);

    CHECK(b.open(parent,err));
    auto stale=b.preview(order); CHECK(stale.effects().allowed);
    CHECK(a.commit(a.preview(order),err));
    CHECK(!b.commit(stale,err)); // second open instance saw an older revision
    CHECK(b.query().revision==2 && b.query(1).cash==125080 && !b.query().companies[0].ordered);
    CHECK(!b.forkTo(path("stale"),err));
    CHECK(b.open(parent,err) && b.query().revision==3);
    auto before=b.query().revision;
    CHECK(!b.open("unavailable-directory/no-save.db",err) && b.query().revision==before);
    CHECK(!b.create(parent,"retail",err) && b.query().revision==before);
    CHECK(!b.commit(stale,err)); // reopening invalidates all outstanding offers

    CHECK(a.create(factory,"manufacturing",err));
    auto f=a.preview(order);
    CHECK(f.effects().allowed && f.effects().after==105000 && f.effects().endOfWeek.report.close==100700);
    CHECK(f.effects().signedContracts.size()==1 && f.effects().signedContracts[0].due==3);
    CHECK(a.commit(f,err) && a.query(1).receivable==25608);
    for(int i=0;i<3;++i){auto rev=a.query().revision;CHECK(a.settleWeek(rev,err));}
    CHECK(a.query().reports[0].receipts==0 && a.query().reports[1].receipts==0 &&
          a.query().reports[2].receipts==25608 && a.query().completed==1 && a.query().contracts.empty());
    group::Command bill; bill.verb="credit-resource"; bill.amount=1;
    auto issue=a.preview(bill);
    CHECK(issue.effects().allowed && issue.effects().newBills.size()==1 && issue.effects().newBills[0].due==6);
    CHECK(a.commit(issue,err));
    group::Payable payable; bool outstanding=false;
    CHECK(a.payable(issue.effects().newBills[0].id,payable,outstanding,err) && outstanding && payable.unit==1);
    CHECK(a.query(1).challenge.unpaidSuppliers==payable.amount);
    for(int i=0;i<3;++i)CHECK(a.settleWeek(a.query().revision,err));
    CHECK(a.payable(payable.id,payable,outstanding,err) && !outstanding);
    group::Command acquire; acquire.verb="invest"; acquire.arg="software";
    auto investment=a.preview(acquire);
    CHECK(investment.effects().allowed && investment.effects().companies.back().stakeAfter==20);
    CHECK(a.commit(investment,err));
    investment=a.preview(acquire);
    CHECK(investment.effects().allowed && investment.effects().companies.back().stakeBefore==20 &&
        investment.effects().companies.back().stakeAfter==40);
    return 0;
}
