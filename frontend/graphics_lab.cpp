#include "app.hpp"
#include "graphics/quality.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gui {
using namespace theme;
using Stage=gfx::DisplayEditor::Stage;
namespace {
std::string number(float value) {
    if(value<0) return "—";
    char s[24];
    std::snprintf(s,sizeof(s),"%.1f",double(value));
    return s;
}
const char* const legs[]={"晴日园区","城市交通","雨后街道","夜间灯光","经理办公室","缩放与进楼"};
float clamp(float v,float lo,float hi) {return std::max(lo,std::min(hi,v));}
}

void App::startInspection(bool detection) {
    auto& e=editor_;
    if(!surface_->native()) return;
    e.end();e.message.clear();e.stats={};e.scene=surface_->lastView();
    if(e.scene.clip.w<2 || e.scene.clip.h<2 || detection) {
        const float w=mapWidth(),h=bottom()-top();
        e.scene.clip={0,top(),w,h};
        const float aw=std::min(w,2.2f*h),ah=std::min(h,.605f*w);
        e.scene.area={(w-aw)/2,top()+(h-ah)/2,aw,ah};
        e.scene.map={};e.scene.map.where=Place::Campus;
        e.scene.week=game_->loaded()?game_->state().week:1;
        e.scene.time=clock();
    }
    e.scene.map.highlight=-1;
    e.stage=detection?Stage::Test:Stage::Pair;
    if(!detection) {
        e.proof=std::make_shared<gfx::Comparison>();
        e.pairFrames=80;
        // Capture both sides after the same number of samples. Allow local
        // Ultra accumulation to converge before timing the final 48 frames.
        for(const auto* request:{&game_->graphics,&e.draft}) {
            auto telemetry=perf_;
            const auto q=gfx::resolveGraphics(*request,telemetry,0);
            if(q.light==3 && q.accumulation==4 && q.filter==1) e.pairFrames=256;
        }
    } else {
        e.pressure=false;e.recommend=e.slowest=e.target=0;
    }
    focus_=-1;hotspots_.clear();
}

// Work is advanced by the regular event loop so a slow GPU never traps
// keyboard input in a nested benchmarking loop.
bool App::inspectionFrame() {
    auto& e=editor_;
    const bool test=e.stage==Stage::Test;
    const auto now=SDL_GetTicksNS();
    if(!e.since) e.since=now;
    const float elapsed=float(now-e.since)/1.e9f;
    auto view=e.scene;
    auto p=(!test && e.side==0)?game_->graphics:e.draft;
    p.vsync=0;p.frameGen=1;
    // Freeze the simulation, weather and camera. Exposure, grading and
    // post-processing are settings and should remain visible in A/B.
    p.clock=e.draft.clock;p.weather=e.draft.weather;
    if(test) {
        const Place scenes[]={Place::Campus,Place::City,Place::City,Place::Campus,Place::Department,Place::Campus};
        const int hours[]={2,2,3,4,4,2};
        p.clock=hours[e.side];p.weather=e.side==2?5:1;
        view.map.where=scenes[e.side];view.time=elapsed;
        view.map.building=Facility::Headquarters;view.map.room=Room::Director;
        if(e.side==1 || e.side==2) view.area.x+=view.area.w*.12f*std::sin(elapsed);
        if(e.side==5) {
            const Place route[]={Place::Campus,Place::Building,Place::Department,Place::Desk,Place::Campus};
            view.map.where=route[std::min(4,int(elapsed/2))];
            const float k=.22f*(1-std::cos(elapsed*3.14159265f));
            view.area.x-=view.area.w*k*.5f;view.area.y-=view.area.h*k*.5f;
            view.area.w*=1+k;view.area.h*=1+k;
        }
        // Measure one stable candidate. Dynamic resolution would otherwise
        // silently mix different costs in each percentile.
        if(!p.preset) p.preset=gfx::recommendedGrade(perf_.caps);
    }
    p.inspection=true;p.restart=e.frame==0;
    frameStart_=now;
    auto& r=*renderer_;
    r.beginFrame();surface_->begin(p,view.week,Night);
    surface_->scene(view.area,view.clip,view.map,view.time);
    const float progress=test?std::min(1.f,elapsed/10):std::min(1.f,float(e.frame)/e.pairFrames);
    const std::string header=test?"设备测试   "+std::to_string(e.side+1)+" / 6     "+legs[e.side]:
        std::string("画面对比    ")+(e.side?"B    待应用":"A    当前设置");
    r.label(header,24,top()/2,W()-234,18,Honey,Align::Left,true);
    r.label("Esc  取消",W()-194,top()/2,168,15,White,Align::Right);
    const int total=test?6:2;
    meter(22,H()-40,W()-44,(e.side+progress)/total,Gold,Deep,6);
    const int warm=test?8:e.pairFrames-48;
    const bool done=test?(elapsed>=10.f && e.frame>warm+1):e.frame>=e.pairFrames;
    bool captured=true;
    if(done && !test) {
        auto* pic=surface_->read();
        captured=e.proof->store(pic,surface_->pixels(view.clip),e.side);
        SDL_DestroySurface(pic);
    }
    surface_->present();
    const auto end=SDL_GetTicksNS();
    if(!captured) {
        e.end();e.message="无法采集当前尺寸，请缩小窗口后重试。";return true;
    }
    if(e.frame>=warm && !done) {
        e.intervals.push_back(double(end-e.last)*1.e-6);
        e.gpu+=perf_.gpuTime;e.peak=std::max(e.peak,perf_.caps.usedMiB);
    }
    e.last=end;++e.frame;
    if(!done) return true;
    auto& result=e.stats[e.side];
    double duration=0;
    for(double dt:e.intervals) duration+=dt;
    std::sort(e.intervals.begin(),e.intervals.end());
    const auto count=e.intervals.size();
    if(!count || duration<=0) {e.end();e.message="有效帧不足，请重新测量。";return true;}
    const auto tail=(count+99)/100;
    double slow=0;
    for(std::size_t i=count-tail;i<count;++i) slow+=e.intervals[i];
    result.low=slow>0?float(tail*1000./slow):0;
    result.fps=float(count*1000./duration);result.ms=float(e.gpu/count);
    result.p95=float(e.intervals[std::size_t(std::ceil(count*.95))-1]);
    result.memory=e.peak;result.width=perf_.internalW;result.height=perf_.internalH;
    result.lighting=perf_.lighting;result.scaler=perf_.scaler;
    e.resetLeg();
    if(++e.side==total) {
        e.stage=test?Stage::Results:Stage::Inspect;
        if(test) {
            for(int i=0;i<total;++i) {
                const auto& leg=e.stats[i];
                if(leg.p95>e.stats[e.slowest].p95) e.slowest=i;
                if(perf_.caps.memoryMiB>0 && leg.memory>perf_.caps.memoryMiB*.88f) e.pressure=true;
            }
            const float worst=e.stats[e.slowest].p95;
            e.target=p.budget(perf_.lightingMode);
            const float budget=1000.f/e.target;
            const int change=worst>budget*1.65f?-2:(e.pressure || worst>budget*1.08f)?-1:worst<budget*.57f?1:0;
            // A benchmark never selects the extreme or experimental mode.
            e.recommend=std::max(1,std::min(4,p.preset+change));
        }
        focus_=-1;refreshSoon_=true;
    }
    return true;
}

void App::cancelEditorStep() {
    if(editor_.expires) restoreWindow();
    editor_.end();focus_=-1;hotspots_.clear();refreshSoon_=true;
}
void App::changeZoom(float factor) {
    auto& e=editor_;
    const auto a=e.image;
    const float before=e.zoom;
    e.zoom=clamp(e.zoom*factor,1,4);
    if(a.w>0 && a.h>0) {
        const float dx=clamp((mouseX_-a.x)/a.w,0,1)-.5f,dy=clamp((mouseY_-a.y)/a.h,0,1)-.5f;
        e.cx=clamp(e.cx+dx*(1/before-1/e.zoom),.5f/e.zoom,1-.5f/e.zoom);
        e.cy=clamp(e.cy+dy*(1/before-1/e.zoom),.5f/e.zoom,1-.5f/e.zoom);
    }
}
void App::comparisonDialog() {
    auto& e=editor_;auto& r=*renderer_;
    const float box=W()*.5f;
    r.rectangle(0,0,W(),H(),Night);
    for(int i=0;i<2;++i) {
        const auto& d=e.stats[i];
        const float x=i*box+22,w=box-44;
        r.label(std::string(i?"B   待应用   ":"A   当前   ")+d.lighting+"  ·  "+d.scaler,x,25,w,16,
                i?Honey:Mint,Align::Left,true);
        r.label(number(d.fps)+" FPS    GPU "+number(d.ms)+" ms    P95 "+number(d.p95)+" ms",
                x,52,w,14,White);
        r.label(std::to_string(d.width)+" × "+std::to_string(d.height)+"    "+number(d.memory)+" MiB",x,76,w,13,Dim);
    }
    const float scale=std::min((W()-36)/e.proof->w,(H()-178)/e.proof->h);
    const float w=e.proof->w*scale,h=e.proof->h*scale;
    e.image={(W()-w)/2,93+(H()-178-h)/2,w,h};
    const auto a=e.image;const float mid=a.x+a.w*e.split;
    surface_->compare(e.proof,a,e.split,e.zoom,e.cx,e.cy);
    r.rectangle(mid-2,a.y,4,h,alpha(Night,140));r.rectangle(mid-1,a.y,2,h,Honey);
    r.round(mid-20,a.y+h/2-16,40,32,8,Paper);
    r.icon(Icon::Left,mid-8,a.y+h/2,14,Teal);r.icon(Icon::Right,mid+8,a.y+h/2,14,Teal);
    const float y=H()-63;
    button("返回设置",20,y,125,43,[this]{cancelEditorStep();},Style::Glass,Icon::Left);
    if(W()>940) r.label("拖动分割线或按 ← →    滚轮放大    "+number(e.zoom)+"×",158,y+21,W()-612,14,Honey,Align::Center);
    iconButton(Icon::Minus,"缩小对照",W()-434,y,43,[this]{changeZoom(.5f);},Style::Glass);
    iconButton(Icon::Plus,"放大对照",W()-382,y,43,[this]{changeZoom(2);},Style::Glass);
    button("还原",W()-312,y,126,43,[this]{editor_.draft=game_->graphics;cancelEditorStep();},Style::Plain);
    button("应用设置",W()-172,y,150,43,[this]{cancelEditorStep();applyDisplay();},Style::Gold,Icon::Check);
}
void App::detectionDialog() {
    auto& e=editor_;auto& r=*renderer_;
    auto a=modal(934,662,"设备实测   /   真实渲染帧",Icon::Chart,false);
    const float x=a.x+24,w=a.w-48,y=a.y+82,line=(a.h-273)/6;
    const bool compact=w<700 || big();
    auto cell=[&](const std::string& word,float cy,float from,float span,Color c,bool bold=false) {
        r.label(word,x+from*w+7,cy,span*w-14,14,c,Align::Right,bold,true);
    };
    for(int i=0;i<6;++i) {
        const auto& d=e.stats[i];
        const float cy=y+line*(i+.5f);
        if(i==e.slowest) r.round(x,cy-line/2,w,line,6,Honey);
        else if(i%2==0) r.round(x,cy-line/2,w,line,6,Linen);
        r.label(legs[i],x+12,cy,w*.21f,14,Ink,Align::Left,true,true);
        cell(number(d.fps)+" FPS",cy,.22f,.19f,Teal,true);
        if(!compact) cell("1% 低帧  "+number(d.low),cy,.41f,.19f,Muted);
        cell("P95  "+number(d.p95)+" ms",cy,compact?.41f:.60f,compact?.29f:.20f,Ink);
        cell("GPU  "+number(d.ms)+" ms",cy,compact?.70f:.80f,compact?.30f:.20f,Muted);
    }
    const bool manual=e.draft.preset!=0;
    const float bottom=a.y+a.h;
    r.label(std::string("推荐   ")+gfx::gradeName(e.recommend)+"   ·   "+e.stats[0].lighting+" / "+e.stats[0].scaler,
            x+8,bottom-166,w-16,16,Teal,Align::Left,true,true);
    std::string reason=std::string(legs[e.slowest])+"耗时最长   P95 "+number(e.stats[e.slowest].p95)+
        " ms    目标 "+std::to_string(e.target)+" FPS  /  "+number(1000.f/e.target)+" ms";
    if(e.pressure) reason+="    显存接近上限";
    r.label(reason,x+8,bottom-131,w-16,14,Ink,Align::Left,false,true);
    r.label(manual?"已指定模板。记录后切回「设备推荐」才会生效。":"仅更新自动项。已锁定的照明、重建或采样档位保持不变。",
            x+8,bottom-98,w-16,14,Muted,Align::Left,false,true);
    const float width=std::min(205.f,(w-22)/3);
    button("保留当前",x,bottom-66,width,44,[this]{cancelEditorStep();},Style::Plain);
    if(!manual) button("对比推荐",x+w-2*width-10,bottom-66,width,44,[this]{
        editor_.draft.measured=editor_.recommend;
        editor_.draft.device=gfx::deviceCode(perf_.caps);
        startInspection(false);
    },Style::Dark,Icon::Scale);
    button("记录推荐",x+w-width,bottom-66,width,44,[this]{
        game_->graphics.measured=editor_.draft.measured=editor_.recommend;
        game_->graphics.device=editor_.draft.device=gfx::deviceCode(perf_.caps);
        game_->storeDisplay();cancelEditorStep();editor_.message="已在本机记录检测结果。";
    },Style::Primary,Icon::Check);
}

bool App::setWindowMode(const gfx::Preferences& p) {
    int count=0;SDL_DisplayID* displays=SDL_GetDisplays(&count);
    const SDL_DisplayID id=p.screen?(p.screen<=count && displays?displays[p.screen-1]:0):
        SDL_GetDisplayForWindow(window_);
    SDL_free(displays);
    if(!id) {editor_.message="找不到所选显示器。";return false;}
    const int w[]={0,1280,1600,1920,2560,2560,3440,3840,5120};
    const int h[]={0,720,900,1080,1440,1600,1440,2160,2880};
    const float hz[]={0,30,48,60,75,90,120,144,165,240};
    const auto* desktop=SDL_GetDesktopDisplayMode(id);
    SDL_DisplayMode candidate{};
    if(p.windowMode==2) {
        if(!desktop || !SDL_GetClosestFullscreenDisplayMode(id,p.resolution?w[p.resolution]:desktop->w,
            p.resolution?h[p.resolution]:desktop->h,hz[p.refresh],true,&candidate) ||
            (p.resolution && (candidate.w!=w[p.resolution] || candidate.h!=h[p.resolution])) ||
            (p.refresh && std::abs(candidate.refresh_rate-hz[p.refresh])>1.f)) {
            editor_.message="显示器不支持这个分辨率与刷新率组合。";return false;
        }
    }
    if(!SDL_SetWindowFullscreen(window_,false)) return false;
    SDL_SyncWindow(window_);
    if(p.screen && !SDL_SetWindowPosition(window_,SDL_WINDOWPOS_CENTERED_DISPLAY(id),
                                          SDL_WINDOWPOS_CENTERED_DISPLAY(id))) return false;
    if(!p.windowMode && p.resolution && !SDL_SetWindowSize(window_,w[p.resolution],h[p.resolution])) return false;
    if(!SDL_SetWindowFullscreenMode(window_,p.windowMode==2?&candidate:nullptr)) return false;
    if(!SDL_SetWindowFullscreen(window_,p.windowMode!=0)) return false;
    SDL_SyncWindow(window_);
    return true;
}
void App::restoreWindow() {
    auto& e=editor_;
    e.expires=0;
    SDL_SetWindowFullscreen(window_,false);SDL_SyncWindow(window_);
    SDL_SetWindowPosition(window_,e.oldX,e.oldY);
    SDL_SetWindowSize(window_,e.oldW,e.oldH);
    SDL_SetWindowFullscreenMode(window_,e.hadMode?&e.oldMode:nullptr);
    SDL_SetWindowFullscreen(window_,e.oldFullscreen);SDL_SyncWindow(window_);
    e.draft.screen=game_->graphics.screen;e.draft.windowMode=game_->graphics.windowMode;
    e.draft.resolution=game_->graphics.resolution;e.draft.refresh=game_->graphics.refresh;
    e.draft.hdr=game_->graphics.hdr;
    e.message="已恢复原来的显示模式。";focus_=-1;hotspots_.clear();
}
void App::applyDisplay() {
    auto& e=editor_;auto& p=e.draft;const auto& old=game_->graphics;
    if(!e.expires && (p.windowMode!=old.windowMode || p.screen!=old.screen ||
       p.resolution!=old.resolution || p.refresh!=old.refresh || p.hdr!=old.hdr)) {
        e.message.clear();
        SDL_GetWindowPosition(window_,&e.oldX,&e.oldY);SDL_GetWindowSize(window_,&e.oldW,&e.oldH);
        e.oldFullscreen=(SDL_GetWindowFlags(window_)&SDL_WINDOW_FULLSCREEN)!=0;
        const auto* mode=SDL_GetWindowFullscreenMode(window_);
        e.hadMode=bool(mode);if(mode) e.oldMode=*mode;
        if(!setWindowMode(p)) {
            const auto message=e.message.empty()?std::string(SDL_GetError()):e.message;
            restoreWindow();e.message=message;return;
        }
        e.expires=SDL_GetTicks()+15000;focus_=-1;refreshSoon_=true;return;
    }
    e.expires=0;
    game_->graphics=p;game_->storeDisplay();showDialog(Dialog::None);
}
} // namespace gui
