#include "app.hpp"
#include "save.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace gui {

int App::graphicsCheck() {
    if(!surface_->native() && !options_.compatibility)
        throw std::runtime_error("原生渲染未启动 · "+perf_.caps.reason);
    // No input injection, personal preferences or access to existing campaigns.
    acceptance_=true;
    acceptanceDone_=true;
    auto& p=game_->graphics;
    p={};p.clock=2;p.weather=1;p.vsync=0;p.filter=1;p.frameGen=1;
    game_->view=View::Office;game_->page=Page::Dashboard;
    std::ostringstream out;
    out<<std::fixed<<std::setprecision(2)
       <<"scenario,backend,output_w,output_h,internal_w,internal_h,lighting,scaler,framegen,"
         "real_frames,render_fps,frame_p95_ms,gpu_mean_ms,local_memory_mib,primitives,draw_calls,presented,display_fps,generated_frames,"
         "gpu_setup_ms,gpu_shadow_ms,gpu_shading_ms,gpu_resolve_ms,gpu_compose_ms,gpu_fg_input_ms\n";
    auto& t=perf_;
    const auto original=game_->state().revision;
    auto sample=[&](const std::string& label,Place where,int frames=90,bool moving=false) {
        inspectionTime_=0;
        place(where);centerMap();
        std::vector<double> intervals;
        double gpu=0;
        gfx::Telemetry::PhaseTimes phases{};
        int samples=0,presented=0;
        auto generation=t.generation;
        for(int n=0;n<20;++n) drawFrame();
        auto start=SDL_GetTicksNS(),before=start;
        for(int j=0;j<frames;++j) {
            SDL_PumpEvents();
            if(moving) {
                inspectionTime_=(j+1)/60.f;
                panX_=mapWidth()*.103f*std::sin(inspectionTime_*1.68f);
                panY_=(bottom()-top())*.061f*std::sin(inspectionTime_*1.42f);
            }
            surface_->beforeInput();
            drawFrame();
            const auto end=SDL_GetTicksNS();
            gpu+=t.gpuTime;
            if(t.phaseTimesValid) {
                ++samples;
                float total=0;
                for(std::size_t k=0;k<phases.size();++k) {
                    phases[k]+=t.phases[k];total+=t.phases[k];
                }
                if(std::abs(total-t.gpuTime)>.02f)
                    throw std::runtime_error("GPU 分段时间合计异常");
            }
            presented+=t.presented;
            if(t.presented>1) generation=t.generation;
            intervals.push_back((end-before)*.000001);
            before=end;
        }
        const double hz=1.e9*frames/double(before-start);
        std::sort(intervals.begin(),intervals.end());
        if(game_->state().week!=1 || game_->state().revision!=original || game_->desk().cash!=120000)
            throw std::runtime_error("查看场景不应改变经营进度");
        std::ostringstream row;
        row<<std::fixed<<std::setprecision(2)<<label<<','<<t.caps.api<<','<<t.outputW<<','<<t.outputH
            <<','<<t.internalW<<','<<t.internalH<<','<<t.lighting<<','<<t.scaler<<','<<(presented>frames?generation:t.generation)
            <<','<<frames<<','<<hz<<','<<intervals[std::size_t(std::ceil(frames*.95))-1]<<','
            <<gpu/frames<<','<<t.caps.usedMiB<<','<<t.instances<<','<<t.draws<<','<<presented<<','<<hz*presented/frames<<','<<(presented-frames);
        for(float sum:phases) {
            row<<',';
            if(samples) row<<std::setprecision(4)<<sum/samples;
        }
        out<<row.str()<<'\n';
        std::cout<<row.str()<<" "<<t.notes<<std::endl;
        capture(label);
        drawFrame();
    };
    if(surface_->native()) {
        p.light=1;
        sample("01-raster",Place::Campus);
        if(t.caps.ray) {
            p.light=2;sample("02-rays",Place::Campus);
            p.light=3;p.priority=1;sample("03-path",Place::Campus);
        }
        p.light=0;p.filter=0;
        for(int i=0;i<3;++i) {
            p.priority=i;sample("profile-"+std::to_string(i),Place::Campus,240,true);
        }
        p.priority=1;
        for(int i=2;i<6;++i) if(t.caps.filters[i]) {
            p.filter=i;
            sample("scaler-"+std::to_string(i),Place::Campus);
            if(t.caps.generators[i]) {
                p.frameGen=2;
                sample("generation-"+std::to_string(i),Place::Campus,240,true);
                if(t.caps.maxMultiplier>2) {
                    p.multiplier=t.caps.maxMultiplier;
                    sample("multiframe-"+std::to_string(i),Place::Campus,120,true);
                    p.multiplier=2;
                    for(int j=0;j<6;++j) drawFrame();
                }
                // Switch away from the viewport and enter an interior with
                // frame generation requested. Neither presentation path owns
                // any business state.
                setView(View::Terminal);
                for(int j=0;j<5;++j) drawFrame();
                if(t.presented!=1) throw std::runtime_error("经营终端不应插帧");
                place(Place::Building);drawFrame();
                const int w=options_.width,h=options_.height;
                resize(std::max(720,w-80),std::max(480,h-55));
                for(int j=0;j<9;++j) drawFrame();
                resize(w,h);
                place(Place::Campus);
                for(int j=0;j<8;++j) drawFrame();
                p.frameGen=1;
                // Exercise the delayed frame-generation shutdown before
                // another scaler takes ownership of depth and motion.
                drawFrame();drawFrame();
            }
        }
        p.filter=1;p.light=1;p.priority=0;
        for(int i=1;i<=4;++i) {
            p.weather=i;p.clock=i;
            sample("weather-"+std::to_string(i),Place::City,16);
        }
        p.weather=1;p.clock=4;sample("night",Place::Campus,24);
        p.clock=2;sample("city",Place::City);sample("atlas",Place::World,16);
        map_.building=Facility::Headquarters;
        sample("headquarters",Place::Building,24);
        map_.room=Room::Director;
        sample("director",Place::Department,24);
        sample("office",Place::Desk,24);
        graphicTab_=3;showDialog(Dialog::Settings);
        capture("device");drawFrame();showDialog(Dialog::None);
    } else sample("compat",Place::Campus);
    std::string error;
    if(!storage::writeNewFile(joinPath(options_.outputDirectory,"graphics.csv"),out.str(),error))
        throw std::runtime_error(error);
    return 0;
}
} // namespace gui
