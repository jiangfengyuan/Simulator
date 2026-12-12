#include "group_session.hpp"
#include "group_store.hpp"
#include "save.hpp"

#include <sqlite3.h>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

// The CMake driver creates a fresh working directory for every invocation.
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << " " #x " " << error << "\n"; return 1; } } while (0)
static std::string bytes(const std::string& path) {
    std::ifstream file(path,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file),{});
}

int main() {
    std::string error;
    const auto initial=sim::start("retail");
    auto signedOrder=initial;
    CHECK(sim::tryAct(signedOrder,"order","standard",error));
    CHECK(storage::create(initial,"old game.sav",error));
#ifdef _WIN32
    CHECK(storage::writeNewFile("old game.sav.saving","keep",error));
    CHECK(!storage::saveIfCurrent(signedOrder,initial,"old game.sav",error));
    CHECK(bytes("old game.sav.saving")=="keep" && std::remove("old game.sav.saving")==0);
#else
    const int fd=open("old game.sav",O_RDONLY);
    CHECK(fd>=0 && flock(fd,LOCK_EX|LOCK_NB)==0);
    CHECK(!storage::saveIfCurrent(signedOrder,initial,"old game.sav",error));
    CHECK(close(fd)==0);
#endif
    CHECK(storage::saveIfCurrent(signedOrder,initial,"old game.sav",error));
    const auto original=bytes("old game.sav");
    CHECK(!original.empty() && !storage::saveIfCurrent(initial,initial,"old game.sav",error));
    CHECK(error.find("重新加载")!=std::string::npos && bytes("old game.sav")==original);
    CHECK(!storage::create(initial,"old game.sav",error) && bytes("old game.sav")==original);
    CHECK(!storage::create(initial,"missing/file.sav",error));
    CHECK(!groupstore::create("missing/file.db",group::start("retail"),error));
    CHECK(storage::writeNewFile("capture.bmp","first",error));
    CHECK(!storage::writeNewFile("capture.bmp","second",error) && bytes("capture.bmp")=="first");
    CHECK(storage::writeNewFile("misnamed.cfg",original,error));
    CHECK(!storage::writePreferences("misnamed.cfg","view=terminal\n",error) && bytes("misnamed.cfg")==original);
    const std::string prefs=u8"用户 设置.cfg", unicode=u8"分支 甲.sqlite3";
    std::string settings;
    CHECK(storage::writePreferences(prefs,"view=office\n",error));
    CHECK(storage::writePreferences(prefs,"view=terminal\n",error));
    CHECK(storage::readPreferences(prefs,settings,error) && settings=="view=terminal\n");
    CHECK(groupstore::importLegacy("old game.sav",unicode,error));
    CHECK(bytes("old game.sav")==original && !groupstore::importLegacy("old game.sav",unicode,error));
    group::State restored;
    CHECK(groupstore::load(unicode,restored,error) && restored.companies[0].cash==112400);
    CHECK(!groupstore::create(unicode,group::start("manufacturing"),error));
    CHECK(!groupstore::fork(unicode,unicode,error) && !groupstore::importSnapshot(unicode,unicode,error));
    CHECK(storage::writeNewFile("orphan.db-wal","retained",error));
    CHECK(!groupstore::create("orphan.db",group::start("retail"),error));
    CHECK(!groupstore::importSnapshot(unicode,"orphan.db",error));
    CHECK(!std::ifstream("orphan.db") && bytes("orphan.db-wal")=="retained");
    CHECK(!groupstore::importSnapshot("old game.sav","wrong.db",error));
    CHECK(!std::ifstream("wrong.db") && bytes("old game.sav")==original);
#ifndef _WIN32
    struct stat a{},b{};
    CHECK(link("old game.sav","hardlink.sav")==0);
    CHECK(stat("old game.sav",&a)==0 && stat("hardlink.sav",&b)==0 && a.st_ino==b.st_ino && a.st_nlink==2);
    CHECK(!storage::create(initial,"hardlink.sav",error) && bytes("hardlink.sav")==original);
    CHECK(link(unicode.c_str(),"hardlink.db")==0);
    const auto dbCopy=bytes("hardlink.db");
    CHECK(!groupstore::create("hardlink.db",group::start("retail"),error));
    CHECK(bytes("hardlink.db")==dbCopy && bytes(unicode)==dbCopy && unlink("hardlink.db")==0);
    CHECK(symlink("old game.sav","existing")==0);
    CHECK(!storage::create(initial,"existing",error));
    CHECK(!groupstore::create("existing",group::start("retail"),error));
    CHECK(bytes("existing")==original && bytes("old game.sav")==original);
    CHECK(mkdir("read only",0700)==0);
    CHECK(storage::create(initial,"read only/game.sav",error));
    CHECK(groupstore::create("read only/game.db",group::start("retail"),error));
    const auto beforeSav=bytes("read only/game.sav"), beforeDb=bytes("read only/game.db");
    CHECK(chmod("read only",0500)==0);
    CHECK(!storage::create(initial,"read only/new.sav",error));
    CHECK(!storage::saveIfCurrent(signedOrder,initial,"read only/game.sav",error));
    CHECK(!groupstore::create("read only/new.db",group::start("retail"),error));
    CHECK(!groupstore::fork(unicode,"read only/new.db",error));
    CHECK(!storage::writePreferences("read only/不可写.cfg","view=office\n",error));
    play::Session readonly;
    CHECK(readonly.open("read only/game.db",error) && !readonly.settleWeek(0,error));
    CHECK(readonly.query().week==1 && readonly.query(1).cash==120000);
    CHECK(chmod("read only",0700)==0);
    CHECK(beforeSav==bytes("read only/game.sav") && beforeDb==bytes("read only/game.db"));
#endif

    play::Session live, stale;
    group::Command order;
    order.verb="order"; order.arg="standard";
    CHECK(live.create("session.db","retail",error) && stale.open("session.db",error));
    const auto offer=stale.preview(order);
    CHECK(live.commit(live.preview(order),error));
    const auto saved=bytes("session.db");
    CHECK(!stale.commit(offer,error) && error.find("重新加载")!=std::string::npos);
    CHECK(!stale.settleWeek(0,error) && error.find("重新加载")!=std::string::npos);
    CHECK(bytes("session.db")==saved && stale.query().week==1 && stale.query(1).cash==120000);
    CHECK(stale.open("session.db",error) && stale.query(1).cash==112400);
    CHECK(live.settleWeek(1,error) && live.open("session.db",error));
    CHECK(live.query().week==2 && live.query(1).cash==125080);
    CHECK(groupstore::importSnapshot("session.db","pre-upgrade.db",error));
    const auto backup=bytes("pre-upgrade.db");
    for(int week=2;week<=108;++week) {
        if(week==27) {
            group::Command sandbox;
            sandbox.verb="sandbox";
            CHECK(live.commit(live.preview(sandbox),error));
        }
        CHECK(live.commit(live.preview(order),error));
        CHECK(live.settleWeek(live.query().revision,error));
    }
    CHECK(live.open("session.db",error) && live.query().reports.size()==104 && live.query().week==109);
    std::vector<group::Report> page;
    CHECK(live.reports(1,2,page,error) && page.size()==2 && page[0].week==1 && page[0].close==125080);
    CHECK(live.forkTo("branch.db",error) && groupstore::importSnapshot("branch.db","restored-branch.db",error));
    groupstore::BranchOrigin origin;
    CHECK(groupstore::branchOrigin("restored-branch.db",origin,error) && origin.known && origin.sourceName=="session.db");
    CHECK(groupstore::importSnapshot("pre-upgrade.db","restored.db",error) && bytes("pre-upgrade.db")==backup);
    CHECK(stale.open("restored.db",error) && stale.query().week==2 && stale.query(1).cash==125080);
    CHECK(stale.commit(stale.preview(order),error) && bytes("pre-upgrade.db")==backup);
    CHECK(!groupstore::importSnapshot("pre-upgrade.db","session.db",error));
    CHECK(live.open("session.db",error) && live.query().week==109);
    std::cout<<"Verified classic and SQLite publication, conflicts, migration, W1 after W108 and restore.\n";
}
