#include "world/world.hpp"
#include "world/codec.hpp"
#include <sqlite3.h>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace world;
namespace {
void expect(bool ok,const std::string& test) {
    if(!ok) throw std::runtime_error(test);
}
void valid(const World& w) {
    std::string e;
    if(!check(w,e)) throw std::runtime_error(stamp(w.now)+" "+e);
}
Command op(Op type,Amount n=0,int who=0,int option=0) {
    Command c;c.op=type;c.value=n;c.target=who;c.option=option;return c;
}
void apply(World& w,const Command& c) {
    execute(w,c);
    valid(w);
}
void step(World& w) {
    advance(w,nextEvent(w));valid(w);
}
void commit(Session& s,Command c) {
    const auto p=s.preview(c);
    expect(p.allowed,p.reason);
    std::string error;
    if(!s.commit(p,error)) throw std::runtime_error(error);
}
void locations() {
    int count=0,available=0,mainland=0;
    std::set<int> places;
    std::array<int,6> parts{};
    for(int i=1;i<=CityCount;++i) {
        auto& c=city(i);
        expect(c.id==i && places.insert(c.geoId).second && c.lon>=-180000 && c.lon<=180000 &&
               c.lat>=-90000 && c.lat<=90000 && c.size>0 && findCity(c.english)==i,"gazetteer "+std::to_string(i));
        ++parts.at(c.continent);
        if(std::string(c.iso)=="CN") ++mainland;
        for(auto year:Years) for(int k=0;k<RouteCount;++k) {
            ScenarioSpec s;s.year=year;s.city=i;s.kind=k;s.mode=Mode::Local;
            ++count;
            if(validateScenario(s).empty()) {
                ++available;
                auto m=market(i,at(year),k);
                expect(m.econ.fx && m.capital>0 && m.rent>0 && m.input>0 && m.price>0,"costs");
            }
        }
    }
    expect(count==61344 && available<count && available>0 && mainland==40,"city count");
    expect(parts==std::array<int,6>{{154,115,66,29,44,18}},"continent distribution");
    expect(!findCity("奥克兰") && !findCity("圣何塞") && findCity("NZ/奥克兰")==403 &&
           findCity("中国香港")==28 && findCity("中国台北")==30,"ambiguous names");
    expect(!cityStatus(4,at(1970)).empty() && cityStatus(4,at(1990)).empty(),"Shenzhen");
    expect(!cityStatus(323,at(1950)).empty() && cityStatus(323,at(1960,4,21)).empty(),"Brasilia");
    expect(!eligibility(3,at(1970),Retail).empty() && eligibility(3,at(1950),Retail).empty(),"historical form");
    expect(!eligibility(257,at(1920),Software).empty() && !eligibility(3,at(1990),Broker).empty(),"business gates");
    expect(currency(3,at(1920)).book!="CNY" && currency(152,at(2001)).cash=="FRF" &&
           currency(152,at(2001)).book=="EUR" && currency(152,at(2002)).cash=="EUR","currency change");
    auto e=economy(3,at(2010));
    expect(e.referenceYear==2009 && e.fx==6831416 && e.lending==531 && e.growth==941 && e.inflation==-73,"closed year WDI");
    expect(e.sources&PolicyRecord,"BIS");
    expect((e.sources&FxMonthly) && e.spot==6827017,"trade uses previous month end");
    expect(economy(3,at(2010,2)).spot!=e.spot,"monthly settlement changes");
    expect(economy(138,at(2001)).spot==5200000000LL && economy(138,at(2001)).fx==5200000000LL,
           "consistent Turkmen manat denominations");
    expect(currency(387,at(2010)).book=="USD" && currency(387,at(2024,4,5)).book=="ZWG","cash regime");
    expect(economy(257,at(1920)).sources&Maddison,"MPD");
    expect(economy(257,at(2035)).sources&Simulated,"extrapolation");
    expect(stamp(at(2000,2,29,23,45)+1)=="2000-03-01 00:00","leap day");
    expect(stamp(at(2100,2,28,23,45)+1)=="2100-03-01 00:00","century");
    expect(ratio(MaxAmount,MaxAmount,MaxAmount)==MaxAmount && ratio(-25,1,2)==-13,"integer maths");
    expect(interest(10000000,730,30)==60000,"interest");
    std::cout<<"gate combinations="<<count<<" open="<<available<<"\n";
}
void firstDay() {
    World w=create({});
    valid(w);
    auto q=quote(w,1);
    expect(q.units==60 && q.cost==36000 && q.total==60000,"60 goods");
    const auto initial=w.book.cash();
    apply(w,recommended(w,1));
    expect(w.sites[0].stock==100 && w.book.cash()==initial-60000 && w.book.profit()==0,"purchase");
    apply(w,recommended(w,1));apply(w,recommended(w,1));
    expect(w.jobs.front().stage==Stage::Working && w.book.get(Work)==36000,"inventory reserved");
    expect(!advance(w,nextClose(w.now)) && w.jobs[0].stage==Stage::Ready && w.now==at(2010,1,1,16),"auto pause");
    apply(w,recommended(w,1));
    expect(w.jobs.empty() && w.sites[0].stock==40 && w.book.get(Inventory)==24000 &&
        w.book.income()==60000 && w.book.profit()==24000 && today(w).change==0,"cash at handover");
    expect(quote(w,1).available==0 && recommended(w,1).op==Op::Acknowledge,"no immediate repeat in the tutorial");
    step(w);
    auto r=w.days.back();
    expect(r.change== -10000 && r.profit==14000 && r.sales==60000 && r.operating==r.change,"day close");
    expect(digest(w)==digest(engine::unpack(dump(w))),"codec");
    auto a=create({});auto b=a;
    apply(a,op(Op::Price,120));
    expect(quote(a,1).units<quote(b,1).units,"price sensitivity");
    apply(b,op(Op::Promote,20000));
    expect(quote(b,1).units>60,"marketing");
    apply(b,op(Op::Accept,8));
    apply(b,op(Op::Accept,6));
    expect(b.jobs.size()==2 && b.jobs[0].signedAt==b.jobs[1].signedAt,"same-day orders");
    expect(status(b,b.jobs[0]).find("缺货")!=std::string::npos,"stock blockage");
    for(auto& job:b.jobs) {
        job.gross=MaxAmount;
        job.advance=MaxAmount;
    }
    std::string error;
    expect(!check(b,error) && error=="预收款超限","over-limit advances rejected while accumulating");
}
void allRoutes() {
    std::set<std::string> products;
    for(int k=0;k<RouteCount;++k) {
        ScenarioSpec s;s.kind=k;
        auto w=create(s);
        for(int n=0;n<72 && w.completed==0;++n) {
            const auto c=recommended(w,1);
            if(c.op==Op::Acknowledge) step(w);else apply(w,c);
        }
        expect(w.completed>0,"first delivery "+std::string(route(k).key));
        products.insert(productName(w.sites.front()));
        expect(digest(w)==digest(engine::unpack(dump(w))),"route codec");
    }
    expect(products.size()==24,"unique starters");
}
void externalChanges() {
    std::string error;
    Session active;
    expect(!active.create({},":memory:",error) && !active.create({},"file:virtual",error),"local files only");
    expect(active.create({},"active.sqlite3",error),"active fixture");
    const auto order=active.preview(op(Op::Buy,3));
    const auto before=digest(active.query());
    const auto tick=active.query().now+1, revision=active.query().revision;
    expect(order.allowed && tick<nextEvent(active.query()),"clock-only fixture");
    auto refused=[&] {
        expect(!active.advanceTo(tick,revision,error),"clock must not advance a changed file");
        expect(!active.commit(order,error),"order must not overwrite a changed file");
        expect(!active.preview(op(Op::Buy,2)).allowed,"stale sessions must not issue new previews");
        expect(!active.forkTo("stale.sqlite3",error) && !std::ifstream("stale.sqlite3"),"stale branch");
        expect(active.needsReload() && digest(active.query())==before,"rejected writes changed memory");
    };
    // A second SQLite connection changes the data without touching the game
    // revision or stored fingerprint. The active session must keep its state.
    sqlite3* db=nullptr;
    expect(sqlite3_open("active.sqlite3",&db)==SQLITE_OK,"open second connection");
    expect(sqlite3_exec(db,"UPDATE snapshot SET payload=zeroblob(8)",nullptr,nullptr,nullptr)==SQLITE_OK,
           "external update");
    sqlite3_close(db);
    refused();
    Session reload;
    expect(!reload.open("active.sqlite3",error),"external change was overwritten");
    expect(active.create({},"busy.sqlite3",error),"busy fixture");
    const auto retry=active.preview(op(Op::Buy,3));
    expect(retry.allowed && sqlite3_open("busy.sqlite3",&db)==SQLITE_OK,"open lock holder");
    expect(sqlite3_exec(db,"BEGIN IMMEDIATE; UPDATE clock SET tick=tick+1",nullptr,nullptr,nullptr)==SQLITE_OK,
           "hold temporary lock");
    expect(!active.commit(retry,error) && !active.needsReload() && digest(active.query())==before,
           "a temporary lock must not invalidate the preview");
    expect(sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK,"release temporary lock");
    sqlite3_close(db);
    expect(active.commit(retry,error) && !active.commit(retry,error),"retry once after rollback");
    expect(reload.open("busy.sqlite3",error) && digest(reload.query())==digest(active.query()),"retry persisted");
#ifndef _WIN32
    // Unix permits moving an open file. Even a byte-identical replacement
    // needs a fresh handle, otherwise the next save updates the retired file.
    expect(active.create({},"current.sqlite3",error),"replacement fixture");
    const auto next=active.preview(op(Op::Buy,3));
    expect(next.allowed && std::rename("current.sqlite3","retired.sqlite3")==0,"retired fixture");
    {std::ifstream src("retired.sqlite3",std::ios::binary);
     std::ofstream dst("current.sqlite3",std::ios::binary);dst<<src.rdbuf();}
    expect(!active.commit(next,error) && !active.forkTo("stale.sqlite3",error),"replacement not detected");
    expect(reload.open("current.sqlite3",error) && digest(reload.query())==before &&
           reload.open("retired.sqlite3",error) && digest(reload.query())==before,"replacement changed a file");
    expect(active.open("current.sqlite3",error) && active.advanceTo(tick,revision,error),"recover on reopen");
    expect(std::rename("current.sqlite3","moved.sqlite3")==0,"move active file");
    expect(!active.advanceTo(tick+1,revision+1,error) && active.needsReload() &&
           !std::ifstream("current.sqlite3") && !std::ifstream("current.sqlite3-journal"),
           "missing file must not be recreated on save");
#endif
}
void persistence() {
    Session s,other;
    std::string error;
    const std::string name="经营进度.sqlite3";
    if(!s.create({},name,error)) throw std::runtime_error(error);
    const auto before=digest(s.query());
    expect(!other.create({},name,error) && other.open(name,error) && digest(other.query())==before,"exclusive create");
    auto stale=other.preview(op(Op::Buy,3));
    auto p=s.preview(op(Op::Buy,100));
    expect(p.allowed && digest(s.query())==before,"pure preview");
    p.command.value=1;
    expect(!s.commit(p,error),"edited preview");
    commit(s,op(Op::Buy,100));
    expect(!other.commit(stale,error) && other.needsReload() && digest(other.query())==before,"stale writer");
    auto order=s.preview(op(Op::Accept,60));
    expect(s.commit(order,error) && !s.commit(order,error),"once only");
    commit(s,op(Op::Start,0,1));
    expect(s.advanceTo(s.query().now+1,s.query().revision,error),"clock only");
    expect(other.open(name,error) && !other.needsReload() && digest(s.query())==digest(other.query()),"resume quarter-hour");
    expect(s.advanceTo(nextEvent(s.query()),s.query().revision,error),"work");
    commit(s,op(Op::Deliver,0,1));
    expect(s.forkTo("copy.sqlite3",error) && other.open("copy.sqlite3",error),"branch");
    expect(digest(s.query())==digest(other.query()),"branch hash");
    {
        Session sliced,fast;
        expect(s.forkTo("sliced.sqlite3",error) && sliced.open("sliced.sqlite3",error) &&
               s.forkTo("fast.sqlite3",error) && fast.open("fast.sqlite3",error),"clock fixtures");
        const auto target=nextClose(s.query().now);
        while(sliced.query().now<target)
            expect(sliced.advanceTo(sliced.query().now+1,sliced.query().revision,error),"quarter-hour clock");
        expect(fast.advanceTo(target,fast.query().revision,error),"batched clock");
        expect(fast.query().revision!=sliced.query().revision && outcomeDigest(fast.query())==outcomeDigest(sliced.query()),
               "playback speed changed economic outcome");
        Session reload;
        expect(reload.open("sliced.sqlite3",error) && digest(reload.query())==digest(sliced.query()),"clock persisted");
    }
    {std::ofstream bad("old.sqlite3",std::ios::binary);bad<<"legacy";}
    expect(!s.open("old.sqlite3",error) && digest(s.query())==digest(other.query()),"legacy reject");
    {std::ifstream legacy("old.sqlite3",std::ios::binary);std::string text;legacy>>text;expect(text=="legacy","legacy unchanged");}
    sqlite3* db=nullptr;
    expect(sqlite3_open("copy.sqlite3",&db)==SQLITE_OK,"open fixture");
    expect(sqlite3_exec(db,"UPDATE snapshot SET payload=zeroblob(8)",nullptr,nullptr,nullptr)==SQLITE_OK,"corrupt fixture");
    sqlite3_close(db);
    expect(!s.open("copy.sqlite3",error),"corruption refused");
}
}
int main() {
    try {
        locations(); firstDay(); allRoutes(); persistence(); externalChanges();
        std::cout<<"World checks passed\n";
    } catch(const std::exception& e) {
        std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;
    }
}
