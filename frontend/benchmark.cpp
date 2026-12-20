// Apple silicon desktop measurements. Use the real game loop and a new campaign.
#include "app.hpp"
#include "save.hpp"

#include <mach/mach.h>
#include <sys/resource.h>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace gui {
namespace {
constexpr Uint64 second=1000000000;

double cpuSeconds() {
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)) throw std::runtime_error("getrusage failed");
    auto seconds=[](timeval t) { return t.tv_sec+t.tv_usec/1e6; };
    return seconds(usage.ru_utime)+seconds(usage.ru_stime);
}

double residentMiB() {
    mach_task_basic_info_data_t info{};
    mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
    if(task_info(mach_task_self(),MACH_TASK_BASIC_INFO,reinterpret_cast<task_info_t>(&info),&count)!=KERN_SUCCESS)
        throw std::runtime_error("task_info failed");
    return double(info.resident_size)/(1024*1024);
}

struct Sample {
    Uint64 start=SDL_GetTicksNS(),last=start;
    double cpu=cpuSeconds(),rss=residentMiB(),peak=rss;
    std::vector<double> intervals,render;
    void tick(bool drawn, Uint64 renderNS) {
        const auto now=SDL_GetTicksNS();
        if(drawn) {
            intervals.push_back((now-last)/1e6);
            render.push_back(renderNS/1e6);
        }
        last=now;
        peak=std::max(peak,residentMiB());
    }
    void append(std::ostream& out) {
        const double elapsed=(last-start)/1e9,used=cpuSeconds()-cpu,finalRSS=residentMiB();
        std::sort(intervals.begin(),intervals.end());
        std::sort(render.begin(),render.end());
        out<<elapsed<<','<<intervals.size()<<','<<intervals.size()/elapsed<<',';
        const auto n=std::size_t(std::ceil(intervals.size()*.95));
        if(n) out<<intervals[n-1];
        out<<','<<100*used/elapsed<<','<<rss<<','<<peak<<','<<finalRSS<<',';
        if(n) out<<render[n-1];
    }
};
} // namespace

int App::benchmark() {
    std::string error;
    // End the normal challenge and continue in sandbox to exceed the 104-week cache.
    for(int n=1;n<=108;++n) {
        if(n==27) {
            previewCommand("sandbox");
            if(!game_->commit(error)) throw std::runtime_error(error);
        }
        game_->previewOrder("standard");
        if(!game_->commit(error) || !game_->settle(error)) throw std::runtime_error(error);
    }
    if(!game_->reopen(error) || game_->state().week!=109) throw std::runtime_error("W108 restart: "+error);
    afterLoad();
    int width=0,height=0,w=0,h=0;
    if(!SDL_GetWindowSize(window_,&width,&height) || !surface_->outputSize(&w,&h))
        throw std::runtime_error(SDL_GetError());
    std::ostringstream output;
    output<<std::fixed<<std::setprecision(3)
          <<"renderer,window,pixels,scale,scene,phase,seconds,frames,fps,p95_ms,cpu_pct_one_core,"
            "rss_start_mib,rss_peak_mib,rss_end_mib,render_p95_ms,focused_frames,occluded_frames\n";
    constexpr SDL_WindowFlags suspended=SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN;
    auto step=[&](SDL_WindowFlags state=0) {
        if(!state) surface_->beforeInput();
        bool quit=false;
        events(quit);
        if(quit || quitting_) throw std::runtime_error("Benchmark interrupted");
        const auto flags=SDL_GetWindowFlags(window_)&suspended;
        if(state?!(flags&state):flags!=0)
            throw std::runtime_error("Window state changed during measurement");
        return drawFrame();
    };
    auto transition=[&](SDL_WindowFlags state,bool enter) {
        // Window state changes are asynchronous on Cocoa. Wait for the event
        // and the actual flag before sampling, not a fixed animation delay.
        const bool hide=state==SDL_WINDOW_HIDDEN;
        const char* action=hide?(enter?"hide":"show"):(enter?"minimize":"restore");
        std::cout<<action<<" request, flags="<<SDL_GetWindowFlags(window_)<<std::endl;
        const bool requested=hide?(enter?SDL_HideWindow(window_):SDL_ShowWindow(window_)):
                                  (enter?SDL_MinimizeWindow(window_):SDL_RestoreWindow(window_));
        if(!requested) {
            std::cerr<<action<<" failed: "<<SDL_GetError()<<std::endl;
            return false;
        }
        const auto start=SDL_GetTicksNS();
        while(bool(SDL_GetWindowFlags(window_)&state)!=enter) {
            bool quit=false;events(quit);
            if(quit || quitting_) throw std::runtime_error("Benchmark interrupted");
            if(SDL_GetTicksNS()-start>10*second) {
                std::cerr<<action<<" timed out, flags="<<SDL_GetWindowFlags(window_)<<std::endl;
                return false;
            }
            SDL_Delay(10);
        }
        std::cout<<action<<" confirmed, flags="<<SDL_GetWindowFlags(window_)<<std::endl;
        return true;
    };
    auto scene=[this](int i) {
        if(i==0) place(Place::Desk);
        if(i==1) place(Place::World);
        if(i==2) navigate(Page::Reports,2);
    };
    const char* names[]={"office","world","reports"};
    auto measure=[&](int i,const std::string& phase,Uint64 duration,SDL_WindowFlags state=0) {
        Sample sample;
        int focused=0,occluded=0;
        while(sample.last-sample.start<duration) {
            const bool drawn=step(state);
            // Idle CPU and frame cadence should include the same event-driven
            // wait as interactive play. Keep scene transitions unthrottled
            // until the new content has been submitted.
            if(drawn) {
                const auto flags=SDL_GetWindowFlags(window_);
                if(flags&SDL_WINDOW_INPUT_FOCUS) ++focused;
                if(flags&SDL_WINDOW_OCCLUDED) ++occluded;
                waitForInput();
            }
            sample.tick(drawn,renderTimeNS_);
        }
        int pw=0,ph=0;
        if(!state && (!surface_->outputSize(&pw,&ph) || pw!=w || ph!=h))
            throw std::runtime_error("Render size changed during measurement");
        if(!state && sample.intervals.empty()) throw std::runtime_error("No rendered frames");
        if(state && !sample.intervals.empty()) throw std::runtime_error("Suspended window still drawing");
        std::ostringstream line;
        line<<std::fixed<<std::setprecision(3)<<backend_<<','<<width<<'x'<<height<<','<<w<<'x'<<h<<','
            <<game_->textScale<<','<<names[i]<<','<<phase<<',';
        sample.append(line);
        line<<','<<focused<<','<<occluded<<'\n';
        output<<line.str();
        std::cout<<line.str()<<std::flush;
    };
    int minima=0;
    for(int i=0;i<3;++i) {
        scene(i);
        for(int j=0;j<12;++j) step();
        if(i==2 && (reports_.size()!=12 || maxScroll_<=0)) throw std::runtime_error("Expected a long, scrollable history");
        capture(std::string("benchmark-")+names[i]);
        step();
        std::cout<<"Sampling "<<names[i]<<" for "<<options_.benchmarkSeconds<<" s"<<std::endl;
        measure(i,"idle",options_.benchmarkSeconds*second);
        if(!transition(SDL_WINDOW_HIDDEN,true)) throw std::runtime_error("Cannot hide window");
        measure(i,"hidden",5*second,SDL_WINDOW_HIDDEN);
        if(!transition(SDL_WINDOW_HIDDEN,false)) throw std::runtime_error("Cannot show window");
        step();
        if(transition(SDL_WINDOW_MINIMIZED,true)) {
            measure(i,"minimized",5*second,SDL_WINDOW_MINIMIZED);
            ++minima;
        }
        if(!transition(SDL_WINDOW_MINIMIZED,false)) throw std::runtime_error("Cannot restore window");
        step();
    }
    for(int i=0;i<24;++i) {
        scene(i%3);
        measure(i%3,"switch-"+std::to_string(i+1),second/2);
    }
    reportPage_=8;
    step();
    if(reports_.empty() || reports_.front().week!=1 || reports_.front().close!=125080)
        throw std::runtime_error("First report lost after 108 weeks");
    capture("benchmark-first-week");
    step();
    const auto name=minima==3?"performance.csv":"performance-incomplete.csv";
    if(!storage::writeNewFile(joinPath(options_.outputDirectory,name),output.str(),error))
        throw std::runtime_error(error);
    std::cout<<"Verified W1 after W108. Completed 24 scene changes."<<std::endl;
    if(minima!=3) throw std::runtime_error("Incomplete benchmark: missing minimization data. Check desktop session.");
    return 0;
}
} // namespace gui
