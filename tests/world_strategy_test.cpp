// Reproducible cohort simulations. All purchases, staffing, qualifications
// and collections go through player commands. No free capital or forced RNG.
#include "world/engine.hpp"
#include "world/codec.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

using namespace world;
namespace {
void valid(const World& w) {
    std::string e;
    if(!check(w,e)) throw std::runtime_error(stamp(w.now)+" "+e);
}
void act(World& w,Op op,Amount value=0,int target=0,int option=0) {
    Command cmd;cmd.op=op;cmd.value=value;cmd.target=target;cmd.option=option;
    execute(w,cmd);
}
void policy(World& w,int strategy) {
    const auto k=w.spec.kind;
    const Amount day=dailyCost(w);
    act(w,Op::Budget,w.initial*2);
    act(w,Op::Reserve,day*(strategy==0?7:strategy==1?3:1));
    if(financial(k)) {
        act(w,Op::Risk,strategy);
        if(k==Bank) act(w,Op::Terms,w.sites.front().rate+(strategy==0?0:strategy==1?25:210),0,30);
    } else if(strategy!=1) {
        act(w,Op::Price,strategy==0?106:96);
        if(strategy==2 && availableCapital(w)>12*day) {
            act(w,Op::Channel,1);
            act(w,Op::Promote,day*2);
        }
    }
    act(w,Op::Delegate,ManageAll);
}
struct Outcome {
    int completed,adjustments;
    Amount profit,overdue;
    bool bankrupt;
};
Outcome simulate(int kind,int strategy,int seed,Difficulty mode,bool trace=false,bool adapt=false,bool report=true) {
    ScenarioSpec s;s.kind=kind;s.seed=seed;s.difficulty=mode;s.challenge=true;
    auto w=create(s);
    const auto start=w.now,end=w.now+365*Day;
    bool launched=false;
    int guard=0,trainDays=0,lossDays=0,changes=0;
    Amount lowest=w.initial;
    Tick audit=nextMonth(w.now),lastStress=-1,lastTrace=-1;
    while(w.now<end && !w.bankrupt) {
        if(++guard>20000) throw std::runtime_error("no progress");
        if(w.now>=audit) {
            valid(w);audit=nextMonth(w.now);
        }
        lowest=std::min(lowest,w.book.cash());
        if(trace && lastTrace!=w.now/Day) {
            lastTrace=w.now/Day;
            const auto q=feasibleOffer(w,1,true);
            const auto& outlet=w.sites.front();
            std::cerr<<stamp(w.now,false)<<" cash="<<w.book.cash()<<" paid="<<outlet.receipts
                     <<" orders="<<w.completed<<" demand="<<q.available<<" size="<<q.units
                     <<" margin="<<q.contribution<<" bridge="<<q.bridge<<" reserve="<<outlet.reserve
                     <<" status="<<engine::delegationBlock(w,outlet,q)<<" "<<w.attention<<"\n";
            if(w.now==outlet.notified) for(int i=0;i<3;++i) {
                const auto p=compareOffer(w,1,i);
                std::cerr<<p.customer<<" units="<<p.quote.units<<" contribution="<<p.quote.contribution
                         <<" upfront="<<p.quote.upfront<<" bridge="<<p.quote.bridge
                         <<" status="<<engine::delegationBlock(w,outlet,p.quote)<<"\n";
            }
        }
        const auto* j=job(w,w.attentionJob);
        if(j && j->stage==Stage::Review) {
            act(w,availableCapital(w)>j->cost/5?Op::Fix:Op::Cancel,0,j->id);
            continue;
        }
        if(j && j->stage==Stage::Overdue) {act(w,Op::Collect,0,j->id);continue;}
        if(j && j->client && firm(w,j->client)->insolvent && engine::beforeDelivery(j->stage)) {
            act(w,Op::Cancel,0,j->id);continue;
        }
        if(adapt && launched && !w.attention.empty()) {
            const auto change=adjustment(w,1);
            if(!change.title.empty()) {
                execute(w,change.proposal);
                ++changes;
                if(trace) std::cerr<<stamp(w.now)<<" "<<change.title<<" "<<change.reason<<"\n";
            }
        }
        auto& u=w.sites.front();
        if(w.book.cash()==0 || overdueBalance(w)) {
            // No automatic rescue: observe the consequences of this policy.
            if(w.now/Day!=lastStress) {lastStress=w.now/Day;++lossDays;}
        } else if(!launched) {
            if(engine::starting(u) && u.delivered) {
                auto p=permit(w,1);
                if(u.staff<p.staff && availableCapital(w)>dailyCost(w)*4) {act(w,Op::Hire);continue;}
                if(u.skill<p.skill && availableCapital(w)>dailyCost(w)*5) {act(w,Op::Train);continue;}
                if(financial(kind)?p.mandateGap.empty():p.gap.empty()) {
                    act(w,financial(kind)?Op::Mandate:Op::Licence);
                    trainDays=int((w.now-start)/Day);
                    continue;
                }
                if(u.staff>1 && !u.authorized) {act(w,Op::Delegate,ManageAll);continue;}
            } else if(!engine::starting(u) && (highBarrier(kind)?u.specialistDone:u.delivered>0)) {
                if(u.staff==1 && availableCapital(w)>dailyCost(w)*2) {act(w,Op::Hire);continue;}
                if(u.staff>1) {
                    if((kind==Farm || kind==Property) && availableCapital(w)>dailyCost(w)*8)
                        act(w,Op::Equipment);
                    policy(w,strategy);launched=true;
                    continue;
                }
            }
            if(!u.authorized) {
                auto cmd=recommended(w,1);
                if(cmd.op!=Op::Acknowledge) {execute(w,cmd);continue;}
            }
        }
        if(launched && kind==Mine && u.resource<10 && availableCapital(w)>dailyCost(w)*(6+2*u.equipment))
            act(w,Op::Equipment);
        const auto before=w.now;
        const auto next=launched || w.sites.front().authorized || w.book.cash()==0?nextClose(w.now):nextDecision(w,1);
        advance(w,std::min(end,next));
        if(w.now<=before) throw std::runtime_error("clock did not advance");
    }
    valid(w);
    if(w.now!=end && !w.bankrupt) throw std::runtime_error("premature termination");
    if(!w.completed && !w.bankrupt) throw std::runtime_error("no customer ever served");
    if(!launched && !w.bankrupt && !overdueBalance(w))
        throw std::runtime_error("no business launch: "+nextStep(w,1));
    if(seed==1) {
        auto copy=engine::unpack(dump(w));valid(copy);
        if(digest(copy)!=digest(w)) throw std::runtime_error("snapshot differs");
    }
    if(report) std::cout<<route(kind).key<<','<<int(mode)<<','<<strategy<<','<<seed<<','<<launched<<','<<trainDays
             <<','<<w.completed<<','<<operatingProfit(w)<<','<<w.book.cash()<<','<<lowest<<','<<overdueBalance(w)
             <<','<<w.credit<<','<<w.won<<','<<w.bankrupt<<','<<lossDays<<','<<w.sites[0].late<<','<<changes<<'\n';
    return {w.completed,changes,operatingProfit(w),overdueBalance(w),w.bankrupt};
}
void reviewPolicy(int kind,int strategy) {
    const auto original=simulate(kind,strategy,1,Difficulty::Realistic,false,false,false);
    const auto revised=simulate(kind,strategy,1,Difficulty::Realistic,false,true,false);
    if(!revised.adjustments || revised.bankrupt || revised.overdue ||
       revised.completed<=original.completed || revised.profit<=original.profit)
        throw std::runtime_error(std::string(route(kind).key)+" policy change failed to improve a blocked business");
}
}
int main(int argc,char** argv) {
    if(argc==6 && (std::string(argv[1])=="--trace" || std::string(argv[1])=="--trace-adapt")) {
        try {
            const int k=findRoute(argv[2]),mode=std::stoi(argv[3]),strategy=std::stoi(argv[4]),seed=std::stoi(argv[5]);
            if(k<0 || mode<0 || mode>1 || strategy<0 || strategy>2 || seed<1) return 2;
            simulate(k,strategy,seed,Difficulty(mode),true,std::string(argv[1])=="--trace-adapt");
            return 0;
        } catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
    }
    const bool adapt=argc>1 && std::string(argv[1])=="--adapt";
    const bool full=adapt || (argc>1 && std::string(argv[1])=="--all");
    const int filter=argc==3?findRoute(argv[2]):-1;
    if((argc>1 && !full) || (argc>2 && filter<0) || argc>3) return 2;
    std::cout<<"route,difficulty,strategy,seed,launched,training,delivered,profit,cash,minimum,overdue,credit,won,liquidated,stress,late,adjustments\n";
    int bad=0;
    for(int k=0;k<RouteCount;++k) {
        if(filter>=0 && k!=filter) continue;
        if(!full && k!=Retail && k!=Bank && k!=Freight && k!=Build && k!=Hotel && k!=Fund) continue;
        for(int mode=0;mode<2;++mode) for(int strategy=0;strategy<3;++strategy)
            for(int seed=1;seed<=(full?30:1);++seed) {
                try {simulate(k,strategy,seed,Difficulty(mode),false,adapt);}
                catch(const std::exception& e) {
                    ++bad;
                    if(bad<=20) std::cerr<<route(k).key<<" mode="<<mode<<" strategy="<<strategy
                                          <<" seed="<<seed<<" "<<e.what()<<"\n";
                }
            }
    }
    if(!full) for(int k:{Bank,Freight,Sports}) {
        try {reviewPolicy(k,k==Bank?2:0);}
        catch(const std::exception& e) {++bad;std::cerr<<e.what()<<"\n";}
    }
    if(bad) std::cerr<<bad<<" invalid runs\n";
    return bad?1:0;
}
