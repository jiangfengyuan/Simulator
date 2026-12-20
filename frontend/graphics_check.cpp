#include "app.hpp"
#include "graphics/quality.hpp"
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
    if(options_.studyFrames) return graphicsStudy();
    auto activate=[&](const std::string& label) {
        for(int i=0;i<int(hotspots_.size());++i) if(hotspots_[i].label==label && !hotspots_[i].disabled) {
            press(i);return;
        }
        throw std::runtime_error("无法使用设置按钮 "+label);
    };
    if(options_.calibrate) {
        const auto revision=game_->state().revision;
        p.filter=perf_.caps.filters[2]?2:1;p.light=perf_.caps.ray?3:1;p.pt=1;
        if(p.filter==2) p.dlss=5;
        const auto initial=p.qualityKey();
        place(Place::Desk);drawFrame();
        const auto before=surface_->lastView();
        showDialog(Dialog::Settings);
        startInspection(true);
        while(editor_.running()) {
            SDL_PumpEvents();surface_->beforeInput();drawFrame();
        }
        if(editor_.stage!=gfx::DisplayEditor::Stage::Results || !editor_.recommend ||
           editor_.recommend>4 || initial!=p.qualityKey() || game_->state().revision!=revision)
            throw std::runtime_error("设备检测未保持原始设置和游戏进度");
        for(const auto& leg:editor_.stats) {
            if(leg.fps<=0 || leg.low<=0 || leg.p95<=0 || leg.width<=0) throw std::runtime_error("检测帧不完整");
            std::cout<<"Calibration "<<leg.lighting<<" / "<<leg.scaler<<" "<<leg.fps
                     <<" fps, p95 "<<leg.p95<<" ms, GPU "<<leg.ms<<" ms"<<std::endl;
        }
        capture("device-analysis");drawFrame();
        auto expected=p;
        expected.measured=editor_.recommend;expected.device=gfx::deviceCode(perf_.caps);
        activate("对比推荐");
        while(editor_.running()) {SDL_PumpEvents();surface_->beforeInput();drawFrame();}
        if(editor_.stage!=gfx::DisplayEditor::Stage::Inspect || p.qualityKey()!=initial ||
           expected.qualityKey()!=editor_.draft.qualityKey())
            throw std::runtime_error("对比推荐覆盖了手动项目或直接应用了设置");
        if(editor_.scene.map.where!=Place::Desk || editor_.scene.clip.w!=before.clip.w ||
           editor_.scene.time!=before.time || editor_.scene.area.h!=before.area.h)
            throw std::runtime_error("实测后未恢复原来的办公桌机位");
        capture("recommendation-pair");drawFrame();
        activate("应用设置");
        if(expected.qualityKey()!=p.qualityKey() || game_->state().revision!=revision)
            throw std::runtime_error("检测确认改变了非自动项目");
        std::cout<<"Calibration confirmed: grade="<<p.measured<<" only automatic settings"<<std::endl;
        showDialog(Dialog::None);
        return 0;
    }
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
        for(int n=0;n<(options_.graphicsSmoke?4:20);++n) drawFrame();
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
    if(options_.graphicsSmoke) {
        // Real scenes and UI with a short path for machines without an
        // accelerated display. This does not replace performance studies.
        if(options_.warp && t.caps.api!="Direct3D 12 WARP")
            throw std::runtime_error("WARP 图形检查未启动软件设备");
        p.resetQuality(2);p.light=1;p.filter=1;p.inspection=true;
        map_.room=Room::Director;map_.building=Facility::Headquarters;
        sample("smoke-campus",Place::Campus,6);
        p.clock=3;p.weather=5;
        sample("smoke-office",Place::Department,6);
        p.clock=4;p.weather=1;
        sample("smoke-desk",Place::Desk,6);
    } else if(options_.qualityMatrix) {
        // Every group uses identical geometry, clock, traffic and camera.
        // Disable the adaptive controller here so no measured sample changes tier.
        p.inspection=true;
        map_.room=Room::Director;map_.building=Facility::Headquarters;
        struct Setup {const char* name;Place where;int hour,sky;};
        const Setup views[]={{"plaza",Place::Campus,3,5},{"avenue",Place::City,4,3},
                             {"window",Place::Department,2,1},{"lamp",Place::Desk,4,1},
                             {"office-night",Place::Department,4,1}};
        for(const auto& v:views) {
            for(int i=0;i<(t.caps.fullPath?7:t.caps.ray?6:1);++i) {
                const char* modes[]={"base","rt1","rt2","rt3","pt1","pt2","full"};
                p.resetQuality(4);p.filter=1;p.clock=v.hour;p.weather=v.sky;
                p.light=i==0?1:i<=3?2:3;
                p.rt=i>0 && i<=3?i:2;p.pt=i>=5?2:1;p.fullPath=i==6;
                sample(std::string(modes[i])+"-"+v.name,v.where,120);
                if(t.lightingMode!=p.light || (p.fullPath && t.lighting!="全路径追踪 · 实验") ||
                   t.rtLevel!=p.rt || t.ptLevel!=p.pt || t.presented!=1)
                    throw std::runtime_error("画质对照与实际生效档位不一致");
            }
        }
        for(int i=1;i<=5;++i) {
            p.resetQuality(i);p.clock=3;p.weather=3;p.filter=1;p.priority=0;
            sample("preset-"+std::to_string(i),Place::Campus,90,true);
            if(t.quality!=i) throw std::runtime_error("整体画质与请求不一致");
        }
        if(t.caps.ray && t.caps.filters[2]) {
            p.resetQuality(4);p.clock=3;p.weather=3;p.filter=2;p.rr=1;
            p.dlss=5;p.light=2;sample("dlaa-rt",Place::Campus,120,true);
            p.light=3;sample("dlaa-pt",Place::Campus,120,true);
            if(t.caps.reconstruction) {
                p.rr=2;sample("dlaa-rr",Place::Campus,120,true);
                p.dlss=4;sample("quality-rr",Place::Campus,120,true);
                if(t.caps.fullPath) {
                    p.pt=2;p.fullPath=1;
                    sample("full-rr",Place::Campus,120,true);
                    if(t.lighting!="全路径追踪 · 实验" || t.scaler.find("+ RR")==std::string::npos ||
                       t.presented!=1) throw std::runtime_error("全路径追踪与光线重建未同时启用");
                }
            }
        }
    } else if(surface_->native()) {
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
        if(t.caps.filters[2]) {
            p.light=1;p.filter=2;
            for(int i=1;i<=5;++i) {
                p.dlss=i;
                sample("dlss-"+std::to_string(i),Place::Campus,48);
                if(t.upscale!=i || t.scaler.find("DLSS")==std::string::npos)
                    throw std::runtime_error("DLSS 档位与实际渲染不一致");
            }
            p.dlss=0;p.light=0;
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
                // The second reconstruction view must still send frame
                // generation tags and constants to the presentation view.
                const auto reconstruction=t.scaler;
                for(const auto placeId:{Place::Desk,Place::Campus,Place::Desk,Place::Campus}) {
                    place(placeId);
                    for(int j=0;j<12;++j) {surface_->beforeInput();drawFrame();}
                    if(!t.caps.filters[i] || !t.caps.generators[i] || t.scaler!=reconstruction)
                        throw std::runtime_error("切换办公桌后重建或帧生成不可用 "+t.notes);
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
        for(int i=1;i<=5;++i) {
            p.weather=i;p.clock=i==5?3:i;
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
        p.light=1;p.filter=1;p.frameGen=1;p.weather=3;p.clock=3;
        place(Place::Campus);drawFrame();
        graphicTab_=0;showDialog(Dialog::Settings);
        capture("quality");drawFrame();
        graphicTab_=9;capture("upscale");drawFrame();
        graphicTab_=8;capture("paths");drawFrame();
        if(t.caps.ray) {
            if(t.caps.fullPath) {
                activate("实验性全路径追踪");
                if(editor_.draft.fullPath || !editor_.warn) throw std::runtime_error("全路径追踪缺少警告");
                capture("path-warning");drawFrame();
                activate("保持当前设置");drawFrame();
                if(editor_.draft.fullPath || p.fullPath) throw std::runtime_error("全路径追踪取消无效");
                activate("实验性全路径追踪");drawFrame();activate("确认开启");drawFrame();
                if(!editor_.draft.fullPath || editor_.draft.light!=3 || p.fullPath)
                    throw std::runtime_error("全路径追踪需要显示为待应用");
                activate("关闭全路径追踪");drawFrame();
            }
            activate("标准");drawFrame();
            if(editor_.draft.light!=3 || editor_.draft.pt!=1 || editor_.draft.fullPath)
                throw std::runtime_error("路径追踪标准档启用失败");
            const auto origin=p.qualityKey();
            activate("画面对比");
            for(int n=0;n<540 && editor_.running();++n) {surface_->beforeInput();drawFrame();}
            if(editor_.stage!=gfx::DisplayEditor::Stage::Inspect || !editor_.proof ||
               editor_.stats[0].lighting==editor_.stats[1].lighting ||
               editor_.stats[0].fps<=0 || editor_.stats[1].fps<=0 || p.qualityKey()!=origin)
                throw std::runtime_error("冻结对比失败或更改了玩家设置");
            for(int side=0;side<2;++side) {
                const auto& stats=editor_.stats[side];
                if(stats.low<=0 || stats.p95<=0 || stats.target!=p.budget(side?3:1) ||
                   (t.phaseTimesValid && (stats.shade<=0 || stats.resolve<0 || stats.shade+stats.resolve>stats.ms+.05f)))
                    throw std::runtime_error("画面对比的帧时间或 GPU 分项不一致");
            }
            capture("quality-pair");drawFrame();
            editor_.split=.27f;editor_.zoom=2;capture("quality-zoom");drawFrame();
            activate("还原");
            if(editor_.draft.qualityKey()!=origin) throw std::runtime_error("还原未重置草稿");
            if(p.qualityKey()!=origin || game_->state().revision!=original)
                throw std::runtime_error("取消对比意外修改当前配置或经营进度");
        }
        showDialog(Dialog::None);
    } else sample("compat",Place::Campus);
    if(!options_.qualityMatrix) {
        // Exercise the actual navigation, including the shorter Windows on
        // Arm list after selecting the fourth desktop tier. Test both the
        // unedited (smoke) and unsaved (full check) settings states.
        const auto saved=p.qualityKey();
        graphicTab_=0;showDialog(Dialog::Settings);drawFrame();
        activate("设备");drawFrame();
        if(!options_.graphicsSmoke) editor_.draft.exposure=p.exposure?0:1;
        const auto draft=editor_.draft.qualityKey();
        const char* labels[]={"最低配置","推荐配置","极致配置","超级配置"};
        struct Platform {const char* label;int levels;const char* screenshot;};
        const Platform pages[]={{"Windows x64",4,"requirements-x64"},{"Windows ARM64",2,"requirements-arm64"},
                                {"macOS",4,"requirements-mac"}};
        int index=0;
        for(const auto& page:pages) {
            activate(page.label);drawFrame();
            ++index;
            if(editor_.hardwarePage!=index || editor_.hardwareTier!=0)
                throw std::runtime_error("切换硬件平台时未返回该平台的最低配置");
            for(int i=0;i<page.levels;++i) {
                activate(labels[i]);
                if(i+1==page.levels) capture(page.screenshot);
                drawFrame();
                if(editor_.hardwareTier!=i || p.qualityKey()!=saved || editor_.draft.qualityKey()!=draft ||
                   game_->state().revision!=original)
                    throw std::runtime_error("查看配置表切换失败或意外修改画质与经营数据");
            }
        }
        activate("本机信息");drawFrame();
        if(editor_.hardwarePage || editor_.draft.qualityKey()!=draft || p.qualityKey()!=saved)
            throw std::runtime_error("返回本机信息丢失了草稿");
        showDialog(Dialog::None);
        std::cout<<"Hardware reference verified: 10 targets, settings and campaign unchanged"<<std::endl;
    }
    if(SDL_GetHintBoolean("MIMI_DISABLE_RAYS",false) && (t.caps.ray || t.caps.fullPath ||
       t.lightingMode>1)) throw std::runtime_error("已禁用射线查询，渲染器仍在报告光追");
    std::string error;
    if(!storage::writeNewFile(joinPath(options_.outputDirectory,"graphics.csv"),out.str(),error))
        throw std::runtime_error(error);
    return 0;
}

// Reproducible motion, including first frames after entering another scene.
// Capture and disk writes are outside all measured intervals. Never drive a
// real campaign, a player's preferences or a synthetic frame generator.
int App::graphicsStudy() {
    if(!surface_->native()) throw std::runtime_error("帧时间研究需要原生渲染器");
    auto& p=game_->graphics;
    auto& t=perf_;
    const auto original=game_->state().revision;
    const int frames=options_.studyFrames,runs=std::max(1,options_.studyRuns);
    const auto profile=options_.studyProfile.empty()?"standard":options_.studyProfile;
    const bool high=profile=="high"; // Recommended Mac target: High, raster, native resolution.
    const bool extreme=profile=="extreme",rr=profile=="rr" || profile=="quality-rr";
    const int filter=profile=="fsr"?3:profile=="xess"?4:profile=="metalfx"?5:
                     profile=="dlaa" || profile=="dlss-quality" || rr?2:1;
    if(!t.caps.filters[filter] || (extreme && !t.caps.fullPath) ||
       (rr && (!t.caps.reconstruction || !t.caps.ray)))
        throw std::runtime_error("当前硬件或运行库不支持所选测试组合 "+profile);
    const int scale=profile=="dlss-quality" || profile=="quality-rr" || filter>=3?4:5;
    const char* scalers[]={"","时域抗锯齿","DLSS","FSR","XeSS","MetalFX"};
    std::string scaler=scalers[filter];
    if(filter==2 && scale==5) scaler+=" · DLAA";
    else if(filter>1) scaler+=" · 质量";
    std::ostringstream out,raw;
    out<<std::fixed<<std::setprecision(4)
       <<"scenario,run,real_frames,render_fps,frame_p95_ms,frame_p99_ms,low_1_fps,max_ms,over_50ms,"
         "gpu_mean_ms,submit_ms,peak_mib,output_w,output_h,internal_w,internal_h,lighting,scaler,"
         "gpu_setup_ms,gpu_shadow_ms,gpu_shading_ms,gpu_resolve_ms,gpu_compose_ms,gpu_fg_input_ms\n";
    raw<<std::fixed<<std::setprecision(4)
       <<"scenario,run,frame,interval_ms,gpu_ms,submit_ms,place,internal_w,internal_h,lighting,scaler,"
         "viewport_w,viewport_h,profile,rt_level,pt_level,generated_frames\n";
    struct Shot { const char* name; Place where; int hour,weather,motion; };
    const Shot shots[]={
        {"campus",Place::Campus,2,1,0},{"pan",Place::Campus,2,1,1},
        {"zoom",Place::Campus,2,1,2},{"rain",Place::City,3,3,1},
        {"twilight",Place::Campus,3,1,0},{"night",Place::Campus,4,3,0},
        {"window",Place::Department,3,1,0},{"lamp",Place::Desk,4,1,0},
        {"enter",Place::Campus,2,1,3}
    };
    map_.building=Facility::Headquarters;map_.room=Room::Director;
    const int lastPass=!high && t.caps.ray?3:1;
    for(int run=1;run<=runs;++run) for(int pass=rr?2:1;pass<=lastPass;++pass) {
        const int light=extreme?std::min(3,pass+1):pass;
        const bool full=extreme && pass==3;
        const char* prefix=extreme?(pass==1?"rt3-":pass==2?"pt2-":"full-"):
                                   (light==1?"base-":light==2?"rt-":"pt-");
        p.resetQuality(high?3:extreme?5:4);
        if(!high) {
            p.detail=extreme?4:2;p.activity=2;p.shadow=4;p.reflections=1;
            p.rt=extreme?3:2;p.pt=extreme?2:1;p.sampling=extreme?3:2;
        }
        p.light=light;p.priority=0;p.filter=filter;p.vsync=0;p.frameGen=1;
        p.dlss=filter==2?scale:0;p.scale=filter>=3?scale-1:0;p.rr=rr?2:1;
        p.inspection=true;p.fullPath=full;
        const auto expectedScaler=scaler+(rr?" + RR":"");
        const char* expectedLight=full?"全路径追踪 · 实验":light==1?"常规光照":light==2?"光线追踪":"路径追踪";
        for(const auto& shot:shots) {
            const std::string name=std::string(prefix)+shot.name;
            p.clock=shot.hour;p.weather=shot.weather;
            inspectionTime_=0;place(shot.where);
            const int warmup=extreme && light==3 && !shot.motion?256:48;
            for(int i=0;i<warmup;++i) {SDL_PumpEvents();surface_->beforeInput();drawFrame();}
            struct Record {
                double dt;
                float gpu,submit;
                int location,w,h,viewportW,viewportH;
            };
            std::vector<Record> rows;rows.reserve(frames);
            std::vector<double> times;times.reserve(frames);
            double gpu=0,submit=0,peak=-1;
            gfx::Telemetry::PhaseTimes phases{};
            int phaseCount=0;
            auto begin=SDL_GetTicksNS(),before=begin;
            for(int j=0;j<frames;++j) {
                SDL_Event event;
                while(SDL_PollEvent(&event)) {
                    if(event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                       (event.type==SDL_EVENT_KEY_DOWN && event.key.scancode==SDL_SCANCODE_ESCAPE))
                        throw std::runtime_error("已停止帧时间研究");
                }
                if(shot.motion) inspectionTime_=(j+1)/60.f;
                if(shot.motion==1) {
                    panX_=mapWidth()*.103f*std::sin(inspectionTime_*1.68f);
                    panY_=(bottom()-top())*.061f*std::sin(inspectionTime_*1.42f);
                } else if(shot.motion==2) {
                    zoom_=1.f+.6f*(1.f-std::cos(inspectionTime_*2.f));
                } else if(shot.motion==3) {
                    const Place route[]={Place::Campus,Place::Building,Place::Department,Place::Desk,Place::Department,Place::Campus};
                    const Place next=route[(j/std::min(45,frames/6))%6];
                    if(map_.where!=next) place(next);
                }
                surface_->beforeInput();drawFrame();
                const auto now=SDL_GetTicksNS();
                if(t.presented!=1 || t.lighting!=expectedLight || t.scaler!=expectedScaler ||
                   t.quality!=p.preset || t.autoStep!=0 ||
                   t.rtLevel!=(high?1:p.rt) || t.ptLevel!=(high?1:p.pt) || (scale==5 &&
                   (t.internalW!=t.viewportW || t.internalH!=t.viewportH)))
                    throw std::runtime_error("帧时间研究发生意外回退或插帧 "+name+" "+t.lighting+" "+t.scaler+" "+t.notes);
                rows.push_back({(now-before)*1.e-6,t.gpuTime,t.submitTime,int(map_.where),
                                t.internalW,t.internalH,t.viewportW,t.viewportH});
                before=now;
                times.push_back(rows.back().dt);
                gpu+=t.gpuTime;submit+=t.submitTime;peak=std::max(peak,double(t.caps.usedMiB));
                if(t.phaseTimesValid) {
                    ++phaseCount;
                    for(std::size_t i=0;i<phases.size();++i) phases[i]+=t.phases[i];
                }
            }
            std::sort(times.begin(),times.end());
            auto pct=[&](double q){return times[std::size_t(std::ceil(frames*q))-1];};
            double slow=0;
            const int tail=(frames+99)/100;
            for(int k=0;k<tail;++k) slow+=times[frames-1-k];
            const double hz=1.e9*frames/double(before-begin);
            out<<name<<','<<run<<','<<frames<<','<<hz<<','<<pct(.95)<<','<<pct(.99)<<','<<1000*tail/slow
               <<','<<times.back()<<','<<(times.end()-std::upper_bound(times.begin(),times.end(),50.0))
               <<','<<gpu/frames<<','<<submit/frames<<','<<peak<<','<<t.outputW<<','<<t.outputH<<','
               <<t.internalW<<','<<t.internalH<<','<<t.lighting<<','<<t.scaler;
            for(auto sum:phases) {out<<',';if(phaseCount) out<<sum/phaseCount;}
            out<<'\n';
            for(int j=0;j<frames;++j) {
                const auto& a=rows[j];
                raw<<name<<','<<run<<','<<j<<','<<a.dt<<','<<a.gpu<<','<<a.submit<<','<<a.location<<','
                   <<a.w<<','<<a.h<<','<<t.lighting<<','<<t.scaler<<','<<a.viewportW<<','<<a.viewportH<<','
                   <<profile<<','<<t.rtLevel<<','<<t.ptLevel<<",0\n";
            }
            if(game_->state().revision!=original || game_->state().week!=1 || game_->desk().cash!=120000)
                throw std::runtime_error("采样不应改变经营数据");
            std::cout<<name<<" #"<<run<<" "<<hz<<" FPS, P95 "<<pct(.95)<<" ms"<<std::endl;
            if(run==1 && shot.motion!=3) {capture(name);drawFrame();}
        }
    }
    std::string error;
    if(!storage::writeNewFile(joinPath(options_.outputDirectory,"study.csv"),out.str(),error) ||
       !storage::writeNewFile(joinPath(options_.outputDirectory,"frames.csv"),raw.str(),error))
        throw std::runtime_error(error);
    return 0;
}
} // namespace gui
