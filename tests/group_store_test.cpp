#include "group_store.hpp"
#include <sqlite3.h>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#include <direct.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

using std::string;
namespace {
string err;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string(#x)+" at "+std::to_string(__LINE__)+" "+err); } while(0)
struct PrivateDir {
    string path;
    PrivateDir() {
#ifdef _WIN32
        int pid=_getpid();
#else
        int pid=getpid();
#endif
        for(int i=0;i<100;++i) {
            path="group-store-test-"+std::to_string(pid)+"-"+std::to_string(i);
#ifdef _WIN32
            if(!_mkdir(path.c_str())) return;
#else
            if(!mkdir(path.c_str(),0700)) return;
#endif
            CHECK(errno==EEXIST);
        }
        throw std::runtime_error("cannot create test directory");
    }
    ~PrivateDir() {
        for(auto n:{"v1.sav","import.db","copy.db","nested.db","archive.db","invalid.db","bad.sav","discard.db","economy.db","signers.db",
                    "old-v2.db","old-v2-fork.db","named-fork.db","broken-history.db"})
            std::remove((path+"/"+n).c_str());
#ifdef _WIN32
        _wremove((std::wstring(path.begin(),path.end())+L"/模拟.db").c_str()); _rmdir(path.c_str());
#else
        std::remove((path+u8"/模拟.db").c_str()); rmdir(path.c_str());
#endif
    }
};
void corruption(const string& path,const char* sql) {
    sqlite3* d=nullptr; CHECK(sqlite3_open_v2(path.c_str(),&d,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK);
    CHECK(sqlite3_exec(d,sql,nullptr,nullptr,nullptr)==SQLITE_OK); CHECK(sqlite3_close(d)==SQLITE_OK);
}
string readFile(const string& path) {
    std::ifstream f(path,std::ios::binary); return string(std::istreambuf_iterator<char>(f),{});
}
void writeFile(const string& path,const string& data) {
    std::ofstream f(path,std::ios::binary); f<<data; f.close(); CHECK(f.good());
}
void checkCompanyNames(const PrivateDir& dir) {
    const string oldFile = dir.path + "/old-v2.db";
    const string oldFork = dir.path + "/old-v2-fork.db";
    const string namedFork = dir.path + "/named-fork.db";
    auto company = group::start("retail");
    group::Company division;
    division.id = 2;
    division.sector = "software";
    division.org = group::Org::Division;
    company.companies.push_back(division);
    company.holdings.push_back({2,100});
    company.nextCompany = 3;
    group::Command loan;
    loan.verb = "borrow";
    loan.amount = 1000;
    CHECK(group::apply(company,loan,err));
    CHECK(groupstore::create(oldFile,company,err));
    corruption(oldFile,"ALTER TABLE companies DROP COLUMN name");
    const auto original = readFile(oldFile);
    CHECK(!original.empty());

    group::State opened;
    CHECK(groupstore::load(oldFile,opened,err) && opened.companies.size()==2);
    CHECK(opened.companies[0].name.empty() && opened.companies[1].name.empty());
    CHECK(groupstore::fork(oldFile,oldFork,err,0));
    CHECK(readFile(oldFile)==original);

    opened.companies[0].name = u8"海棠集团";
    opened.companies[1].name = u8"研发 '青竹'";
    ++opened.revision;
    // The immutable audit entry fails validation after ALTER TABLE and snapshot writes.
    auto rejected = opened;
    rejected.audit.at(0).reason += " edited";
    CHECK(!groupstore::save(oldFile,rejected,0,err));
    CHECK(readFile(oldFile)==original);

    CHECK(groupstore::save(oldFile,opened,0,err));
    group::State restored;
    CHECK(groupstore::load(oldFile,restored,err));
    CHECK(restored.revision==1 && restored.companies[0].name==opened.companies[0].name);
    CHECK(restored.companies[1].org==group::Org::Division && restored.companies[1].name==opened.companies[1].name);
    CHECK(groupstore::load(oldFork,restored,err) && restored.revision==0 && restored.companies[0].name.empty());
    CHECK(groupstore::fork(oldFile,namedFork,err,1) && groupstore::load(namedFork,restored,err));
    CHECK(restored.companies[0].name==opened.companies[0].name && restored.companies[1].name==opened.companies[1].name);
    restored.companies[1].name.clear();
    ++restored.revision;
    CHECK(groupstore::save(namedFork,restored,1,err));
    CHECK(groupstore::load(namedFork,restored,err) && restored.companies[1].name.empty());
    CHECK(groupstore::load(oldFile,restored,err) && restored.companies[1].name==opened.companies[1].name);
    corruption(namedFork,"UPDATE companies SET name=hex(zeroblob(1024)) WHERE id=2");
    CHECK(!groupstore::load(namedFork,restored,err));
    CHECK(restored.revision==opened.revision && restored.companies[1].name==opened.companies[1].name);
}
void run() {
    PrivateDir dir;
    checkCompanyNames(dir);
    const auto file=dir.path+u8"/模拟.db", branch=dir.path+"/copy.db", invalid=dir.path+"/invalid.db";
    auto base=group::start("retail");
    CHECK(groupstore::create(file,base,err));
    groupstore::BranchOrigin origin;
    CHECK(groupstore::branchOrigin(file,origin,err) && !origin.known && origin.sourceName.empty());
    CHECK(!groupstore::create(file,base,err));
    group::State live;
    CHECK(groupstore::load(file,live,err));
    CHECK(live.revision==0 && live.week==1 && live.companies.at(0).sector=="retail");
    group::Command order; order.verb="order"; order.arg="standard";
    CHECK(group::apply(live,order,err)); live.revision=1;
    CHECK(groupstore::save(file,live,0,err));
    CHECK(!groupstore::save(file,live,0,err));
    CHECK(!groupstore::fork(file,branch,err,0));
    CHECK(groupstore::fork(file,branch,err,1));
    CHECK(!groupstore::fork(file,branch,err,1));
    CHECK(groupstore::branchOrigin(branch,origin,err) && origin.known &&
          origin.sourceName==u8"模拟.db" && origin.week==1 && origin.revision==1);
    CHECK(groupstore::branchOrigin(file,origin,err) && !origin.known && origin.week==0 && origin.revision==0);
    CHECK(live.contracts.size()==1 && !live.audit.empty());
    auto signedOrder=live.contracts[0];
    group::Contract archived;
    CHECK(groupstore::contract(file,signedOrder.id,archived,err) && archived.id==signedOrder.id);
    // Force a failure after meta and company replacements but before COMMIT.
    auto changed=live; ++changed.revision; changed.companies[0].cash+=10;
    changed.audit[0].reason+=" altered"; CHECK(group::valid(changed));
    CHECK(!groupstore::save(file,changed,1,err));
    group::State check;
    CHECK(groupstore::load(file,check,err) && check.revision==1 && check.companies[0].cash==live.companies[0].cash);
    CHECK(group::settle(live,err)); live.revision=2;
    CHECK(groupstore::save(file,live,1,err));
    CHECK(groupstore::load(file,check,err) && check.week==2 && check.contracts.empty());
    CHECK(groupstore::contract(file,signedOrder.id,archived,err) && archived.delivered &&
          archived.total==signedOrder.total && archived.terms.price==signedOrder.terms.price);
    CHECK(groupstore::load(branch,check,err) && check.week==1 && check.contracts.size()==1 && check.revision==1);
    CHECK(group::settle(check,err)); ++check.revision;
    CHECK(groupstore::save(branch,check,1,err));
    const auto nested=dir.path+"/nested.db";
    const auto sourceBytes=readFile(branch); CHECK(!sourceBytes.empty());
    CHECK(groupstore::fork(branch,nested,err,2) && readFile(branch)==sourceBytes);
    CHECK(groupstore::branchOrigin(nested,origin,err) && origin.known &&
          origin.sourceName=="copy.db" && origin.week==2 && origin.revision==2);
    CHECK(groupstore::branchOrigin(branch,origin,err) && origin.sourceName==u8"模拟.db" &&
          origin.week==1 && origin.revision==1);
    // Simulate an existing v2 database without the optional metadata extension.
    corruption(nested,"DROP TABLE branch_origin");
    CHECK(groupstore::branchOrigin(nested,origin,err) && !origin.known);
    // Structurally valid SQLite pages can still disagree about the last settlement.
    check.revision=42;
    const auto preserved=check.revision;
    corruption(nested,"UPDATE reports SET receipts=receipts+1");
    CHECK(!groupstore::load(nested,check,err) && check.revision==preserved);
    corruption(nested,"UPDATE reports SET receipts=receipts-1; UPDATE meta SET completed=0");
    CHECK(!groupstore::load(nested,check,err) && check.revision==preserved);
    corruption(nested,"UPDATE meta SET completed=1; DELETE FROM last_closed");
    CHECK(!groupstore::load(nested,check,err) && check.revision==preserved);
    CHECK(!groupstore::fork(nested,dir.path+"/discard.db",err));
    corruption(nested,"ALTER TABLE meta DROP COLUMN next_payable");
    CHECK(!groupstore::load(nested,check,err) && err=="存档缺少必要字段。" && check.revision==preserved);
    // A manager may sign and collect in one settlement, with no intermediate save.
    // Also preserve the supplier bill, cash budget and paid-bill ledger reference.
    auto eco=group::start("retail"); auto& boss=eco.companies[0];
    boss.policy.orders=true; boss.policy.approval=false; boss.policy.limit=8000; boss.weeklyBudget=20000;
    string economy=dir.path+"/economy.db"; CHECK(groupstore::create(economy,eco,err));
    group::Command credit; credit.verb="credit-resource"; credit.amount=2;
    CHECK(group::apply(eco,credit,err)); ++eco.revision;
    CHECK(groupstore::save(economy,eco,0,err));
    CHECK(groupstore::load(economy,eco,err) && eco.payables.size()==1 && eco.companies[0].spent>0 &&
          eco.companies[0].weeklyBudget==20000 && eco.companies[0].policy.orders);
    auto supplier=eco.payables[0]; group::Payable invoice; bool unpaid=false;
    CHECK(groupstore::payable(economy,supplier.id,invoice,unpaid,err) && unpaid && invoice.units==2);
    CHECK(group::settle(eco,err)); ++eco.revision; CHECK(groupstore::save(economy,eco,1,err));
    CHECK(groupstore::load(economy,eco,err) && eco.lastClosed.size()==1 && eco.lastClosed.front().delivered);
    auto instant=eco.lastClosed[0];
    CHECK(groupstore::contract(economy,instant.id,archived,err) && archived.unit==1 && archived.signedWeek==1 &&
          archived.resourceUnit==1 && archived.delivered && archived.managerSigned);
    bool linkedAudit=false;
    for (auto& entry:eco.audit) if(entry.contract==instant.id && entry.status=="collected") linkedAudit=true;
    CHECK(linkedAudit);
    while(eco.week<=supplier.due) {
        CHECK(group::settle(eco,err)); auto expected=eco.revision++;
        CHECK(groupstore::save(economy,eco,expected,err));
    }
    CHECK(groupstore::load(economy,eco,err) && eco.payables.empty() && eco.reports.back().payablesPaid==supplier.amount);
    CHECK(groupstore::payable(economy,supplier.id,invoice,unpaid,err) && !unpaid && invoice.amount==supplier.amount);
    bool linked=false;
    for (auto& entry:eco.ledger) if(entry.kind=="supplier_payment" && entry.payable==supplier.id) linked=true;
    CHECK(linked);
    // Historical pages are read directly, even if the active state was loaded earlier.
    corruption(economy,"UPDATE contract_archive SET advance=total+1 WHERE id=1;"
                       "UPDATE payable_archive SET amount=-1;"
                       "UPDATE audit SET actual=9223372036854775807 WHERE n=0;"
                       "UPDATE ledger SET amount=-9223372036854775808 WHERE n=0");
    CHECK(!groupstore::contract(economy,instant.id,archived,err) && archived.advance==instant.advance);
    CHECK(!groupstore::payable(economy,supplier.id,invoice,unpaid,err) && !unpaid && invoice.amount==supplier.amount);
    std::vector<group::Audit> notes(1); notes[0].week=42;
    std::vector<group::Ledger> events(1); events[0].week=42;
    CHECK(!groupstore::auditPage(economy,0,5,notes,err) && notes.size()==1 && notes[0].week==42);
    CHECK(!groupstore::ledgerPage(economy,0,5,events,err) && events.size()==1 && events[0].week==42);
    // Roll the 104-report working window. Week 27 must remain accessible on disk.
    auto longGame=base; longGame.mode=sim::Mode::Sandbox; longGame.won=true; longGame.week=131;
    longGame.historyStart=27;
    for(int w=27;w<131;++w) { group::Report r; r.week=w; r.open=r.close=120000; longGame.reports.push_back(r); }
    string archive=dir.path+"/archive.db"; CHECK(groupstore::create(archive,longGame,err));
    longGame.reports.erase(longGame.reports.begin()); auto r=longGame.reports.back(); r.week=131;
    longGame.reports.push_back(r); ++longGame.week; ++longGame.revision; ++longGame.reportBase;
    CHECK(groupstore::save(archive,longGame,0,err));
    CHECK(groupstore::load(archive,check,err) && check.reports.size()==104 && check.reports[0].week==28);
    std::vector<group::Report> page;
    CHECK(groupstore::reports(archive,27,2,page,err) && page.size()==2 && page[0].week==27);
    CHECK(!groupstore::reports(archive,27,1001,page,err) && page[0].week==27);
    CHECK(!groupstore::reports(archive,0,2,page,err) && page[0].week==27);
    // Roll more than one report out of memory and damage a record before the window.
    const auto broken=dir.path+"/broken-history.db";
    CHECK(groupstore::fork(archive,broken,err));
    auto forward=longGame;
    CHECK(group::settle(forward,err)); ++forward.revision;
    CHECK(groupstore::save(broken,forward,1,err) && forward.reportBase==2);
    corruption(broken,"UPDATE reports SET closing=-9223372036854775808 WHERE n=0");
    CHECK(!groupstore::reports(broken,27,2,page,err) && page.size()==2 && page[0].close==120000);
    corruption(broken,"DELETE FROM reports WHERE n=0");
    const auto priorWeek=check.week;
    CHECK(!groupstore::load(broken,check,err) && check.week==priorWeek);
    corruption(broken,"DELETE FROM reports; UPDATE meta SET report_base=0");
    CHECK(!groupstore::load(broken,check,err) && check.week==priorWeek);
    std::vector<group::Audit> au; std::vector<group::Ledger> le;
    CHECK(groupstore::auditPage(file,0,1,au,err) && au.size()==1);
    CHECK(groupstore::ledgerPage(file,0,1,le,err) && le.size()==1);
    CHECK(groupstore::fork(archive,invalid,err));
    CHECK(groupstore::reports(invalid,27,1,page,err) && page[0].week==27);
    corruption(invalid,"PRAGMA user_version=999");
    auto oldWeek=check.week;
    CHECK(!groupstore::load(invalid,check,err) && check.week==oldWeek);
    CHECK(!groupstore::save(invalid,longGame,0,err));
    // Stable on-disk v1 snapshot, not generated by the current writer.
    string v1=dir.path+"/v1.sav", migrated=dir.path+"/import.db";
    const string fixture=
        "SIMULATOR 1\n832ce419\nstate 4 0 96500 retail 1600 1 1 0 0 0\n"
        "businesses 2\nretail 2 100\nmanufacturing 1 40\nreceipts 2\n4 10000\n5 12000\n";
    writeFile(v1,fixture);
    CHECK(groupstore::importLegacy(v1,migrated,err) && readFile(v1)==fixture);
    CHECK(groupstore::branchOrigin(migrated,origin,err) && !origin.known);
    CHECK(!groupstore::importLegacy(v1,migrated,err));
    CHECK(groupstore::load(migrated,check,err) && check.week==4 && check.historyStart==4 && check.weekOpening==96500);
    CHECK(check.completed==1 && check.companies.size()==2 && check.companies[0].debt==1600 &&
          check.companies[0].ordered && check.companies[0].capacity==3 && check.holdings.at(0).percent==40);
    CHECK(check.companies[0].name.empty() && check.companies[1].name.empty());
    CHECK(check.contracts.size()==2 && check.contracts[0].unit==0 && check.contracts[0].legacy &&
          check.contracts[0].delivered && !check.contracts[0].signedWeek && check.contracts[0].total==10000);
    CHECK(check.ledger.empty() && check.reports.empty() && check.audit.empty());
    CHECK(group::settle(check,err)); ++check.revision;
    CHECK(groupstore::save(migrated,check,0,err));
    CHECK(check.completed==2 && check.contracts.size()==1 && check.contracts[0].total==12000);
    CHECK(groupstore::contract(migrated,1,archived,err) && archived.legacy && archived.unit==0 && archived.signer==0);
    CHECK(readFile(v1)==fixture);
    writeFile(dir.path+"/bad.sav",fixture.substr(0,fixture.size()-4));
    CHECK(!groupstore::importLegacy(dir.path+"/bad.sav",dir.path+"/discard.db",err));
    CHECK(!std::ifstream(dir.path+"/discard.db"));
    // The operating unit keeps its identity after absorption. The parent signs
    // later contracts, while the completed pre-merger contract keeps its signer.
    auto owned=group::start("software");
    group::Company child; child.id=2; child.sector="retail"; child.cash=50000; child.stock=4;
    owned.companies.push_back(child); owned.nextCompany=3; owned.holdings.push_back({2,100});
    order.company=2; CHECK(group::apply(owned,order,err));
    const int first=owned.contracts[0].id;
    auto signerDb=dir.path+"/signers.db";
    CHECK(groupstore::create(signerDb,owned,err));
    group::Command merge; merge.verb="merge"; merge.company=2;
    CHECK(group::apply(owned,merge,err) && group::settle(owned,err));
    CHECK(group::apply(owned,order,err)); ++owned.revision;
    CHECK(groupstore::save(signerDb,owned,0,err) && groupstore::load(signerDb,check,err));
    CHECK(check.lastClosed.size()==1 && check.lastClosed[0].signer==2 && check.lastClosed[0].unit==2);
    CHECK(check.contracts.size()==1 && check.contracts[0].unit==2 && check.contracts[0].signer==1);
    CHECK(groupstore::contract(signerDb,first,archived,err) && archived.signer==2 && archived.unit==2);
    CHECK(groupstore::contract(signerDb,check.contracts[0].id,archived,err) && archived.signer==1 && archived.unit==2);
}
}
int main() {
    try { run(); }
    catch(const std::exception& e) { std::cerr<<e.what()<<"\n"; return 1; }
    return 0;
}
