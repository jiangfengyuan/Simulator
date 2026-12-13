#include "world/world.hpp"
#include "world/codec.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

using namespace world;
namespace {
using std::string;
using std::to_string;
int tracing=-1,days=90;
void expect(bool ok,const string& why) {
    if(!ok) throw std::runtime_error(why);
}
void valid(const World& w) {
    string detail;
    if(!check(w,detail)) throw std::runtime_error(stamp(w.now)+" "+detail);
}
void doIt(World& w,Op op,Amount value=0,int target=0) {
    Command c;c.op=op;c.value=value;c.target=target;
    execute(w,c);valid(w);
}
void manual(World& w,int count) {
    const int goal=w.completed+count;
    for(int i=0;i<count*30 && w.completed<goal;++i) {
        const auto c=recommended(w,1);
        if(c.op==Op::Acknowledge) advance(w,nextDecision(w,1));
        else execute(w,c);
        valid(w);
    }
    expect(w.completed>=goal,"no first delivery: "+quote(w,1).reason);
}
World business(int kind,bool challenge=false) {
    ScenarioSpec spec;spec.kind=kind;spec.challenge=challenge;
    auto w=create(spec);valid(w);
    return w;
}
void establish(World& w) {
    const int kind=w.spec.kind;
    if(highBarrier(kind)) {
        auto p=permit(w,1);
        manual(w,p.completed);
        while(w.sites[0].staff<p.staff) doIt(w,Op::Hire);
        while(w.sites[0].skill<p.skill) doIt(w,Op::Train);
        if(financial(kind)) doIt(w,Op::Mandate);
        else {
            // Retain service earnings until the company can meet its own
            // capital requirement. No test-only financing or licence bypass.
            for(int i=0;i<400 && !permit(w,1).gap.empty();++i) manual(w,1);
            doIt(w,Op::Licence);
        }
        advance(w,w.sites[0].stopUntil);
        valid(w);
    }
    manual(w,1);
    // Starter files already signed may finish while the licence is pending.
    for(int i=0;highBarrier(kind) && !w.sites[0].specialistDone && i<6;++i) manual(w,1);
    if(w.sites[0].staff==1) doIt(w,Op::Hire);
    if(kind==Farm || kind==Property) doIt(w,Op::Equipment);
    doIt(w,Op::Budget,w.initial*2);
    doIt(w,Op::Delegate,ManageAll);
}
void operate(World& w,Tick target) {
    const int k=w.spec.kind;
    for(int i=0;i<days*40 && w.now<target;++i) {
        const auto before=w.now;
        const Tick until=std::min(target,tracing==k?nextEvent(w):nextClose(w.now));
        advance(w,until);
        expect(w.now>before,"no clock progress");
        valid(w);
        if(k==Mine && w.sites[0].resource<10 && availableCapital(w)>dailyCost(w)*12)
            doIt(w,Op::Equipment);
        if(w.attentionJob) {
            const auto* j=job(w,w.attentionJob);
            if(j && j->stage==Stage::Review) doIt(w,Op::Fix,0,j->id);
            else if(j && j->stage==Stage::Overdue) doIt(w,Op::Collect,0,j->id);
            else if(j && j->stage==Stage::Ready && j->client && firm(w,j->client)->insolvent)
                doIt(w,Op::Cancel,0,j->id);
        }
        if(tracing==k) {
            const auto q=quote(w,1);
            const auto* f=firm(w,firmId(3,2));
            std::cout<<stamp(w.now)<<" #"<<w.completed<<" AR "<<number(w.book.get(Receivables))
                     <<" cash "<<number(w.book.cash())<<" jobs "<<w.jobs.size()
                     <<" market "<<number(f->book.cash())<<" risk "<<f->defaults<<" credit "<<w.credit
                     <<" quote "<<number(q.contribution)<<" avail "<<q.available
                     <<" "<<w.attention<<" ; "<<q.reason<<"\n";
        }
        if(w.book.cash()==0) break;
    }
}
void endurance() {
    int failed=0;
    for(int k=0;k<RouteCount;++k) {
        if(tracing>=0 && k!=tracing) continue;
        auto w=business(k);
        try {
            establish(w);
            const auto first=w.completed;
            const auto initial=w.book.equity();
            const auto target=w.now+days*Day;
            operate(w,target);
            const auto income=w.book.equity()-initial;
            const auto& u=w.sites.front();
            std::cout<<route(k).key<<" "<<stamp(w.now)<<" +"<<w.completed-first<<" deliveries, change "
                     <<cash(w,income)<<", cash "<<cash(w,w.book.cash())<<", open "<<w.jobs.size()
                     <<", stock "<<u.stock<<", credit "<<w.credit<<"\n";
            expect(w.now==target && w.book.cash()>0,"stopped: "+w.attention);
            expect(w.completed>first || (u.kind==Property && u.repeated>0),"no follow-through: "+quote(w,1).reason);
            auto restored=engine::unpack(dump(w));
            valid(restored);
            expect(digest(w)==digest(restored),"save and restore");
        } catch(const std::exception& e) {
            ++failed;
            std::cerr<<route(k).key<<" "<<stamp(w.now)<<" "<<e.what()<<" / "<<w.attention<<"\n";
        }
    }
    expect(!failed,to_string(failed)+" route(s) need attention");
}
void challenge() {
    auto win=business(Retail,true);
    establish(win);
    const auto deadline=at(2010)+181*Day+80;
    operate(win,deadline-1);
    expect(win.now==deadline-1 && !win.challengeDone,"challenge ended early");
    auto expired=win;
    --expired.priorReceiptMonth;
    advance(expired,deadline);valid(expired);
    expect(expired.challengeDone && !expired.won && challengeStatus(expired).find("回款月数 1/2")!=string::npos,
           "stale receipt credited to the wrong month");
    advance(win,deadline);valid(win);
    expect(win.challengeDone && win.won && win.completed>=10,"attainable 26-week retail challenge");
    const auto result=challengeStatus(win);
    advance(win,deadline+Day);
    expect(win.now>deadline && win.won && result==challengeStatus(win),"keep playing after success");
    auto loss=business(Retail,true);
    operate(loss,deadline);
    for(int i=0;i<200 && loss.now<deadline;++i) advance(loss,deadline);
    valid(loss);
    expect(loss.challengeDone && !loss.won && challengeStatus(loss).find("主营净利差")!=string::npos,"unexplained failure at the deadline");
}
} // namespace
int main(int argc,char** argv) {
    try {
        if(argc==2 && string(argv[1])=="--year") days=365;
        else if(argc==2) {tracing=findRoute(argv[1]);expect(tracing>=0,"unknown business route");}
        endurance();
        if(tracing<0) challenge();
        std::cout<<"World campaigns passed\n";return 0;
    }
    catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
}
