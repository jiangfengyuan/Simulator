#include "model.hpp"
#include <algorithm>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace gui { namespace gfx {
namespace {
// Topology, not model name, drives the scheduling policy. Leave OS affinity
// and thread placement to CPPC / Thread Director / the macOS scheduler.
Processor inspect() {
    Processor p;
    p.logical=std::max(1u,std::thread::hardware_concurrency());
    p.physical=p.logical;
#ifdef _WIN32
    DWORD bytes=0;
    if(!GetLogicalProcessorInformationEx(RelationAll,nullptr,&bytes) &&
       GetLastError()==ERROR_INSUFFICIENT_BUFFER && bytes) {
        std::vector<unsigned char> data(bytes);
        auto list=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data());
        if(GetLogicalProcessorInformationEx(RelationAll,list,&bytes)) {
            unsigned cores=0,fastest=0,primary=0;
            for(DWORD pos=0;pos<bytes;) {
                auto record=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data()+pos);
                if(!record->Size || record->Size>bytes-pos) break;
                if(record->Relationship==RelationProcessorCore) {
                    ++cores;
                    const auto rank=unsigned(record->Processor.EfficiencyClass);
                    if(rank>fastest) {primary=0;fastest=rank;}
                    if(rank==fastest) ++primary;
                } else if(record->Relationship==RelationCache) {
                    const auto& cache=record->Cache;
                    if(cache.Level==3 && cache.Type==CacheUnified)
                        p.largestL3=std::max(p.largestL3,unsigned(cache.CacheSize>>20));
                }
                pos+=record->Size;
            }
            if(cores) p.physical=cores;
            if(primary && primary!=cores) p.performance=primary;
        }
    }
#elif defined(__APPLE__)
    auto query=[](const char* name,unsigned alt) {
        unsigned n=0;std::size_t length=sizeof(n);
        return sysctlbyname(name,&n,&length,nullptr,0)==0 && n?n:alt;
    };
    p.physical=query("hw.physicalcpu",p.logical);
    p.performance=query("hw.perflevel0.physicalcpu",0);
#endif
    // Large L3 domains can hold more concurrent blocks. On hybrid processors
    // cap the number of running jobs by the fast core count. This avoids a
    // long tail on mixed performance/efficiency-core systems during zoom-in.
    const auto cores=p.performance?p.performance:p.physical;
    const unsigned cap=p.largestL3>=64?10:p.performance?8:6;
    p.workers=std::max(1u,std::min(cores,cap));
    return p;
}
}
const Processor& processor() {
    static const auto info=inspect();
    return info;
}
}} // namespace gui::gfx
