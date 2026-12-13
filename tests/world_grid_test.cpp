#include "world/world.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace world;
namespace {
void run(ScenarioSpec s) {
    auto w=create(s);
    if(w.initial!=openingCapital(s)) throw std::runtime_error("opening funds differ from preview");
    std::string why;
    if(!check(w,why)) throw std::runtime_error("creation "+why);
    const auto until=w.now+Day*45;
    for(int n=0;n<120 && !w.completed && w.now<until;++n) {
        const auto cmd=recommended(w,1);
        if(cmd.op==Op::Acknowledge) advance(w,nextDecision(w,1));
        else execute(w,cmd);
    }
    if(!check(w,why)) throw std::runtime_error("delivery "+why);
    if(!w.completed) throw std::runtime_error("no delivery "+quote(w,1).reason);
    if(!w.book.income()) throw std::runtime_error("missing first revenue");
}
}
int main(int argc,char** argv) {
    const bool full=argc==2 && std::string(argv[1])=="--all";
    const auto begin=std::chrono::steady_clock::now();
    int bad=0;
    for(auto mode:{Difficulty::Standard,Difficulty::Realistic}) {
        int done=0,failed=0,locked=0;
        std::cout<<(mode==Difficulty::Standard?"standard\n":"realistic\n");
        for(int year:Years) {
            for(int city=1;city<=CityCount;++city) for(int k=0;k<RouteCount;++k) {
                if(!full && k!=(city+year/10)%RouteCount) continue;
                ScenarioSpec s;s.year=year;s.city=city;s.mode=Mode::Local;s.kind=k;s.difficulty=mode;
                if(!validateScenario(s).empty()) {++locked;continue;}
                try {run(s);++done;}
                catch(const std::exception& e) {
                    if(++failed<=30) std::cerr<<year<<" #"<<city<<" "<<world::city(city).name<<" "<<route(k).key<<" "<<e.what()<<"\n";
                }
            }
            std::cout<<"Through "<<year<<" completed="<<done<<" locked="<<locked<<" failed="<<failed<<std::endl;
        }
        const int all=int(sizeof(Years)/sizeof(Years[0]))*CityCount*(full?RouteCount:1);
        if(failed || done+locked!=all || !done) ++bad;
    }
    std::cout<<std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count()<<" seconds\n";
    return bad?1:0;
}
