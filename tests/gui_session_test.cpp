#include "game.hpp"
#include "ui_motion.hpp"
#include "business/route_arc.hpp"
#include "save.hpp"
#include <sqlite3.h>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <iostream>

#define CHECK(x) do { if(!(x)) { std::cerr << __LINE__ << " " #x << " " << error << "\n"; return 1; } } while(0)

int main() {
    std::string error;
    gui::Motion single,many;
    for(auto* m:{&single,&many}) {
        CHECK(m->sample(0,0,true)==0 && !m->moving());
        CHECK(m->sample(5,8,true)==0 && m->moving());
    }
    for(int ms=16;ms<128;ms+=8) many.sample(5,ms,true);
    const float value=single.sample(5,128,true);
    CHECK(value>0 && value<5 && std::abs(many.sample(5,128,true)-value)<.0001f);
    CHECK(single.sample(0,128,true)==value);
    CHECK(single.sample(0,129,true)>value);
    CHECK(single.sample(0,900,true)==0 && !single.moving());
    CHECK(many.sample(3,132,false)==3 && !many.moving());
    many.reset();
    CHECK(many.sample(1,6,true)==1 && !many.moving());
    using gui::atlas::Coord;
    int edges=0,segments=0;
    bool continuous=true;
    auto line=[&](Coord a,Coord b,float phase) {
        continuous&=std::abs(b.lon-a.lon)<=180 && std::abs(a.lat)<=90 && std::abs(b.lat)<=90 &&
                    phase>0 && phase<=1;
        if(std::abs(b.lon)==180) ++edges;
        ++segments;
    };
    gui::atlas::connection({114,23},{114,23},line);
    CHECK(!segments);
    gui::atlas::connection({139.6,35.4},{-74,40.7},line);
    CHECK(continuous && edges==1 && segments>10);
    gui::atlas::connection({-177,-19},{176,-16},line);
    CHECK(continuous && edges==2);
    gui::atlas::connection({0,0},{180,0},line);
    CHECK(continuous && segments>60);
    gui::Options parsed;
    auto parse=[&](std::initializer_list<const char*> args) {
        parsed={};
        return gui::parseOptions(static_cast<int>(args.size()),args.begin(),parsed,error);
    };
    CHECK(parse({"gui","--graphics-check","--output-dir","隔离验收","--compat"}) && parsed.compatibility && parsed.graphicsCheck);
    CHECK(!parse({"gui","--graphics-check","--output-dir","root","--preferences","old.cfg"}));
    CHECK(!parse({"gui","--graphics-check","--output-dir","root","--slot","main"}));
    CHECK(!parse({"gui","--graphics-check","--acceptance","--output-dir","root"}));
    CHECK(!parse({"gui","--graphics-check"}));
    CHECK(parse({"gui","--graphics-check","--smoke","--output-dir","test"}) && parsed.graphicsSmoke && !parsed.warp);
    CHECK(!parse({"gui","--smoke","--output-dir","test"}));
    CHECK(!parse({"gui","--graphics-check","--warp","--output-dir","test"}));
    CHECK(!parse({"gui","--graphics-check","--smoke","--save","real.sqlite3","--output-dir","test"}));
    for(const auto* other:{"--calibrate","--quality-matrix","--compat"})
        CHECK(!parse({"gui","--graphics-check","--smoke",other,"--output-dir","test"}));
    CHECK(!parse({"gui","--graphics-check","--smoke","--study-frames","60","--output-dir","test"}));
#ifdef _WIN64
    CHECK(parse({"gui","--graphics-check","--smoke","--warp","--output-dir","test"}) && parsed.warp);
#else
    CHECK(!parse({"gui","--graphics-check","--smoke","--warp","--output-dir","test"}));
#endif
    CHECK(parse({"gui","--graphics-check","--output-dir","test","--study-frames","600","--study-runs","3"})
          && parsed.studyFrames==600 && parsed.studyRuns==3);
    CHECK(!parse({"gui","--study-frames","600"}));
    CHECK(!parse({"gui","--graphics-check","--output-dir","test","--study-profile","dlaa"}));
    CHECK(!parse({"gui","--graphics-check","--output-dir","test","--study-frames","600","--compat"}));
    CHECK(!parse({"gui","--graphics-check","--output-dir","test","--study-frames","60","--study-profile","invalid"}));
    for(const auto* v:{"standard","high","dlaa","extreme","dlss-quality","fsr","xess","metalfx","rr","quality-rr"}) {
        CHECK(parse({"gui","--graphics-check","--output-dir","test","--study-frames","60","--study-profile",v}));
        CHECK(parsed.studyProfile==v);
    }
    CHECK(!parse({"gui","--graphics-check","--output-dir","test","--study-runs","2"}));
    CHECK(!parse({"gui","--graphics-check","--output-dir","test","--study-frames","59"}));
    CHECK(!parse({"gui","--graphics-check","--output-dir","test","--study-frames","600","--study-runs","6"}));
    CHECK(!parse({"gui","--save","--acceptance"}) && !error.empty());
    CHECK(!parse({"gui","--output-dir",""}));
    CHECK(!parse({"gui","--quit-after-frames","0"}));
    CHECK(!parse({"gui","--width","800junk"}));
    CHECK(!parse({"gui","--height","9999999999999999999999999999999"}));
    CHECK(!parse({"gui","--text-scale","140"}));
    CHECK(!parse({"gui","--acceptance-limit","5"}));
    CHECK(!parse({"gui","--acceptance","--quit-after-frames","1"}));
    CHECK(!parse({"gui","--expect-week","3"}));
    CHECK(!parse({"gui","--quit-after-frames","1","--expect-cash","125080元"}));
    CHECK(parse({"gui","--quit-after-frames","1","--expect-week","1","--start","retail"}));
    CHECK(parse({"gui","--expect-week","1","--quit-after-frames","1"}) && !parsed.direct);
    CHECK(!parse({"gui","--import","old.sav"}));
    CHECK(!parse({"gui","--import","old.sav","--slot","unused","--start","retail"}));
    CHECK(!parse({"gui","--import","old.sav","--slot","unused","--save","other.db"}));
    CHECK(parse({"gui","--import","旧版.sav","--slot","unused","--quit-after-frames","1","--expect-week","1"}));
    CHECK(parsed.explicitSlot && parsed.slot=="unused" && parsed.importPath=="旧版.sav" && parsed.direct);
#ifdef __APPLE__
    CHECK(!parse({"gui","--sample-seconds","300"}));
    CHECK(!parse({"gui","--benchmark","--output-dir","bench","--slot","other"}));
    CHECK(!parse({"gui","--benchmark","--output-dir","bench","--sample-seconds","3601"}));
    CHECK(parse({"gui","--sample-seconds","10","--benchmark","--output-dir","bench"}));
    CHECK(parsed.benchmarkSeconds==10 && parsed.direct);
#endif
    CHECK(parse({"gui","--quit-after-frames","1","--expect-cash","-1","--save","经营/测试.sqlite3"}));
    CHECK(parsed.checkCash && parsed.expectedCash==-1 && parsed.direct && parsed.savePath=="经营/测试.sqlite3");
    CHECK(parse({"gui","--acceptance","--acceptance-limit","5","--output-dir","验收"}));
    CHECK(parsed.acceptance && parsed.acceptanceLimit==5 && parsed.outputDirectory=="验收" && parsed.preferencePath.empty());
    const auto tag="ui-"+std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    gui::Options options;
    options.slot=tag;
    options.preferencePath=tag+".cfg";
    struct LocalFiles {
        std::vector<std::string> files;
        ~LocalFiles(){for(const auto& file:files)std::remove(file.c_str());}
    } cleanup{{options.preferencePath,gui::slotPath(tag),gui::slotPath(tag+"-copy"),gui::slotPath(tag+"-other")}};
    { std::ofstream cfg(options.preferencePath); cfg<<"view=terminal\ntextScale=150\nalias.1=原显示名\n"; }
    gui::Game a(options);
    CHECK(a.create("retail",error));
    CHECK(a.view==gui::View::Terminal && a.textScale==150);
    CHECK(parse({"gui","--text-scale","100"}));
    parsed.preferencePath=options.preferencePath;
    CHECK(gui::Game(parsed).textScale==100);
    CHECK(a.labels && a.motion);
    a.setLabels(false);a.setMotion(false);
    gui::Game adjusted(options);
    CHECK(!adjusted.labels && !adjusted.motion && adjusted.view==gui::View::Terminal);
    a.graphics.fields([](const char*,int& v,int,int highest){v=highest;});
    a.storeDisplay();
    gui::Game restored(options);
    int checked=0;
    restored.graphics.fields([&](const char*,int v,int,int highest){checked+=v==highest?1:-100;});
    CHECK(checked>=18 && restored.graphics.multiplier==6 && restored.legacyAlias(1)=="原显示名");
    CHECK(!storage::writePreferences(options.preferencePath,"view=office\ngfx.priority=3\n",error));
    CHECK(!storage::writePreferences(options.preferencePath,"view=office\ngfx.book=25\n",error));
    CHECK(!storage::writePreferences(options.preferencePath,"view=office\ngfx.frames=999\n",error));
    CHECK(!storage::writePreferences(options.preferencePath,"view=office\ngfx.multiplier=7\n",error));
    CHECK(!storage::writePreferences(options.preferencePath,"view=office\ngfx.multiplier=1\n",error));
    CHECK(!storage::writePreferences(options.preferencePath,"view=office\ngfx.unrelated=1\n",error));
    CHECK(gui::Game(options).graphics.priority==2);
    a.setLabels(true);a.setMotion(true);
    CHECK(a.legacyAlias(1)=="原显示名" && a.companyName(1)!="原显示名");
    CHECK(a.setCompanyName(1,"  云港商贸  ") && a.companyName(1)=="云港商贸");
    CHECK(a.state().revision==1 && a.state().week==1 && a.desk().cash==120000);
    group::Command newUnit;
    newUnit.verb="expand"; newUnit.arg="software";
    a.preview(newUnit);
    CHECK(a.pending()->effects().allowed && a.pending()->effects().after>0);
    CHECK(a.previewRisk().company==2 && a.previewRisk().shortfall==3500);
    CHECK(!a.cashRisk().company && a.state().companies.size()==1);
    a.cancel();
    CHECK(!a.previewRisk().company && !a.previewRisk().shortfall);
    a.terms.price=150;
    CHECK(a.counterPrice("standard")==110 && a.counterPrice("rush")==0);
    a.terms={};
    CHECK(a.forkTo(tag+"-copy",error));
    CHECK(a.setCompanyName(1,"云港总店") && a.reopen(error) && a.companyName(1)=="云港总店");
    CHECK(a.openBranch(tag+"-copy",error) && a.companyName(1)=="云港商贸");
    CHECK(!a.setCompanyName(1,std::string(385,'x')) && !a.setCompanyName(1,"a\nb"));
    CHECK(!a.setCompanyName(1,std::string("\xf0\x9f",2)) && a.companyName(1)=="云港商贸");
    sqlite3* lock=nullptr;
    CHECK(sqlite3_open(a.savePath().c_str(),&lock)==SQLITE_OK);
    CHECK(sqlite3_exec(lock,"BEGIN IMMEDIATE",nullptr,nullptr,nullptr)==SQLITE_OK);
    CHECK(!a.setCompanyName(1,"锁定期间的更名") && a.companyName(1)=="云港商贸");
    CHECK(sqlite3_exec(lock,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK);
    sqlite3_close(lock);
    CHECK(a.reopen(error) && a.companyName(1)=="云港商贸" && a.state().revision==1);
    CHECK(a.setCompanyName(1,"") && a.company(1)->name.empty());
    options.slot=tag+"-other";
    gui::Game b(options);
    CHECK(b.create("manufacturing",error) && b.company(1)->name.empty());
    b.terms.advance=20;
    b.terms.delivery=1;
    auto quote=b.quoteOrder("standard");
    CHECK(quote.due==4 && quote.advance>0 && quote.accepted);
    b.previewOrder("standard");
    const auto offer=b.pending();
    b.setView(gui::View::Office);
    CHECK(b.pending()==offer && b.pending()->effects().orderQuote.advance==quote.advance);
    CHECK(quote.maximumPrice==103 && b.counterPrice("standard")==0);
    CHECK(!b.settle(error) && !b.setCompanyName(1,"冲突") && b.pending()==offer);
    CHECK(b.state().revision==0 && b.state().week==1);
    CHECK(b.commit(error) && !b.commit(error) && b.state().contracts.size()==1);
    CHECK(b.setCompanyName(1,"华南制造") && b.state().contracts[0].signer==1);
    CHECK(b.settle(error) && b.reopen(error) && b.companyName(1)=="华南制造");
    CHECK(b.state().contracts[0].due==4 && b.state().week==2);
    options.preferencePath=b.savePath();
    gui::Game conflict(options);
    CHECK(conflict.open(error));
    conflict.setView(gui::View::Terminal);
    CHECK(conflict.messageIsError() && b.reopen(error) && b.companyName(1)=="华南制造");
    gui::Options disguised;
    disguised.preferencePath=disguised.savePath=tag+"-misnamed.cfg";
    cleanup.files.push_back(disguised.savePath);
    gui::Game hiddenDb(disguised);
    CHECK(hiddenDb.create("retail",error));
    hiddenDb.setView(gui::View::Terminal);
    CHECK(hiddenDb.messageIsError() && hiddenDb.reopen(error) && hiddenDb.desk().cash==120000);

    gui::Options root;
    root.dataDirectory=u8"存档 槽";
    root.rememberSlot=true;
    gui::Game first(root);
    CHECK(first.savePath()==u8"存档 槽/gui-main.sqlite3" && first.create("retail",error));
    CHECK(first.options().preferencePath==u8"存档 槽/simulator_gui.cfg");
    CHECK(first.branchPath("../escape").empty() && !first.forkTo("../escape",error));
    CHECK(first.forkTo("trial",error) && !first.forkTo("trial",error));
    CHECK(first.openBranch("trial",error) && first.savePath()==first.branchPath("trial"));
    first.setView(gui::View::Terminal);
    first.setTextScale(150);
    first.previewOrder("standard");
    auto pending=first.pending();
    CHECK(sqlite3_open(first.savePath().c_str(),&lock)==SQLITE_OK);
    CHECK(sqlite3_exec(lock,"BEGIN IMMEDIATE",nullptr,nullptr,nullptr)==SQLITE_OK);
    CHECK(!first.commit(error) && first.pending()==pending && first.desk().cash==120000);
    CHECK(first.state().revision==0 && first.state().week==1);
    CHECK(sqlite3_exec(lock,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK);
    CHECK(first.commit(error) && !first.pending() && first.desk().cash==112400);
    CHECK(sqlite3_exec(lock,"BEGIN IMMEDIATE",nullptr,nullptr,nullptr)==SQLITE_OK);
    CHECK(!first.settle(error) && first.state().week==1 && first.desk().cash==112400 && first.state().revision==1);
    CHECK(sqlite3_exec(lock,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK);
    CHECK(sqlite3_close(lock)==SQLITE_OK);
    CHECK(first.settle(error));
    gui::Game restart(root);
    CHECK(restart.slot()=="trial" && restart.open(error) && restart.desk().cash==125080 && restart.state().week==2);
    CHECK(restart.textScale==150 && restart.view==gui::View::Terminal);
    // The harbor passes an explicit path when the player picks another slot.
    auto picked=root;
    picked.slot="main";
    picked.savePath=restart.branchPath(picked.slot);
    gui::Game fromList(picked);
    CHECK(fromList.slot()=="main" && fromList.open(error) && fromList.state().week==1);
    CHECK(gui::Game(root).slot()=="main");
    auto direct=root;
    direct.explicitSlot=true;
    direct.slot="trial";
    gui::Game fromCLI(direct);
    CHECK(fromCLI.slot()=="trial" && fromCLI.open(error) && fromCLI.state().week==2);
    CHECK(gui::Game(root).slot()=="trial");
    CHECK(!restart.openBranch("missing",error) && restart.desk().cash==125080);
    CHECK(restart.importTo(restart.savePath(),"copy",error) && restart.slot()=="copy");
    CHECK(!restart.importTo(restart.savePath(),"main",error) && restart.slot()=="copy");
    const std::string old=u8"存档 槽/旧 版.sav";
    CHECK(storage::create(sim::start("manufacturing"),old,error));
    CHECK(restart.importTo(old,"legacy",error) && restart.selectedSector=="manufacturing");
    CHECK(restart.openBranch("main",error) && restart.desk().cash==120000);
    gui::Options custom;
    custom.savePath=u8"存档 槽/自选.db";
    custom.dataDirectory="elsewhere";
    custom.preferencePath=u8"存档 槽/自选 偏好.cfg";
    gui::Game explicitFile(custom);
    CHECK(!explicitFile.create("software",error,"bad\nname") && !explicitFile.loaded());
    CHECK(explicitFile.create("software",error,"  海湾百货  ") && explicitFile.state().revision==0);
    CHECK(explicitFile.forkTo("another",error) && !explicitFile.forkTo("../invalid",error));
    CHECK(explicitFile.branchPath("another")==u8"存档 槽/gui-another.sqlite3");
    CHECK(explicitFile.openBranch("another",error) && explicitFile.selectedSector=="software");
    CHECK(explicitFile.companyName(1)=="海湾百货");
    explicitFile.setTextScale(150);
    CHECK(gui::Game(custom).textScale==150);
    { std::ofstream cfg(options.preferencePath); cfg<<"view=terminal\ntextScale=150junk\nalias.1bad=错误名称\n"; }
    gui::Game malformed(options);
    CHECK(malformed.textScale==100 && malformed.legacyAlias(1).empty());
    const std::string oversized="view=terminal\nalias.1="+std::string(128*1024,'z');
    { std::ofstream cfg(options.preferencePath,std::ios::binary); cfg<<oversized; }
    gui::Game large(options);
    CHECK(large.view==gui::View::Office && large.legacyAlias(1).empty());
    large.setLabels(false);
    CHECK(large.messageIsError() && std::ifstream(options.preferencePath,std::ios::binary|std::ios::ate).tellg()==std::streamoff(oversized.size()));
    return 0;
}
