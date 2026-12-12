#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gui {
using namespace theme;
using std::to_string;
namespace {
std::string one(float value) {
    if(value<=0)return "—";
    char number[32];
    std::snprintf(number,sizeof(number),"%.1f",double(value));
    return number;
}
std::string dimensions(int w,int h) {
    return w>0?to_string(w)+" × "+to_string(h):"—";
}
}

void App::settingsDialog() {
    auto& r=*renderer_;
    auto a=modal(864,668,"显示与性能",Icon::Sliders);
    const float x=a.x+26,w=a.w-52,b=a.y+a.h-75;
    const std::string items[]={"画质","环境","界面","设备"};
    for(int i=0;i<4;i++)
        button(items[i],x+i*(w+8)/4,a.y+82,(w+8)/4-8,42,[this,i]{
            graphicTab_=i;modalScroll_=0;focus_=-1;
        },graphicTab_==i?Style::Primary:Style::Plain);
    scrollArea(a.y+133,b-10,modalScroll_);
    auto& p=game_->graphics;
    float y=a.y+143;
    auto choose=[&](std::string caption,int& value,const std::vector<std::string>& entries,
                    std::function<bool(int)> allowed={},int offset=0) {
        const float titleWidth=big()?205.f:167.f;
        r.label(caption,x,y+21,titleWidth-8,15,Ink,Align::Left,true);
        const float col=(w-titleWidth+6)/entries.size();
        for(int i=0;i<int(entries.size());++i) {
            button(entries[i],x+titleWidth+col*i,y,col-6,42,[this,&value,i,offset]{
                value=i+offset;
                auto& settings=game_->graphics;
                if(&value==&settings.frameGen && i==2) settings.vsync=0;
                game_->storeDisplay();refreshSoon_=true;
            },i+offset==std::min(value,offset+int(entries.size())-1)?Style::Selected:Style::Plain,Icon::None,allowed && !allowed(i),14);
        }
        y+=54;
    };
    auto option=[&](const std::string& name,int& value,bool enabled=true) {
        toggle(name,value!=0,x,y+22,w,[this,&value]{
            value=!value;
            auto& settings=game_->graphics;
            if(&value==&settings.vsync && value && settings.frameGen==2) settings.frameGen=1;
            game_->storeDisplay();
        },!enabled);
        y+=50;
    };
    auto tip=[&](const std::string& txt,Color color=Muted) {
        y+=r.text(txt,x,y+4,13,color,int(w-13)).height+15;
    };
    const auto& cap=perf_.caps;
    if(graphicTab_==0) {
        if(!cap.native) {
            tip("兼容渲染使用轻量二维沙盘。当前可在此调整刷新率与垂直同步，其他三维选项已隐藏。",Brass);
            if(!cap.reason.empty()) tip(cap.reason);
        } else {
            choose("渲染偏好",p.priority,{"分辨率优先","光照优先","帧率至上"});
            static const char* explanation[]={"保持屏幕原生细节，性能紧张时先降低光照成本。",
                "优先间接照明与玻璃反射，允许降低场景内部渲染分辨率。",
                "优先响应和高刷新，按帧耗时调节场景精度。"};
            tip(explanation[p.priority]);
            choose("照明方式",p.light,{"自动","常规","光追","路径追踪"},[&](int i){return i<2||cap.ray;});
            choose("重建方式",p.filter,{"自动","原生","DLSS","FSR","XeSS","MetalFX"},[&](int i){return cap.filters[i];});
            choose("帧生成",p.frameGen,{"自动","关闭","开启"},[&](int i){
                return i!=2 || std::any_of(cap.generators.begin(),cap.generators.end(),[](bool a){return a;});
            });
            if(std::any_of(cap.generators.begin(),cap.generators.end(),[](bool a){return a;})) {
                if(p.frameGen==2 && cap.maxMultiplier>2) {
                    std::vector<std::string> choices;
                    for(int n=2;n<=cap.maxMultiplier;++n) choices.push_back("×"+to_string(n));
                    choose("帧生成倍率",p.multiplier,choices,{},2);
                }
                tip("开启帧生成会关闭垂直同步。倍率包含真实帧，额外帧不会提高操作采样率。");
            }
            choose("阴影精度",p.shadow,{"低","中","高"});
            choose("模型细节",p.detail,{"低","中","高"});
            option("反射与水面高光",p.reflections,cap.native);
            if(cap.hdr) option("高动态范围显示",p.hdr);
            if(cap.filters[2]||cap.filters[3]||cap.filters[4]||cap.filters[5])
                option(cap.reconstruction?"自动选择厂商重建器与 DLSS 光线重建":"自动选择厂商重建器",p.neural);
            tip("灰色选项在当前设备或所装组件下不可用。打开「设备」可查看实际渲染方式。");
        }
        choose("帧率上限",p.cap,{"自动","30","60","90","120","144"});
        option("垂直同步",p.vsync);
    } else if(graphicTab_==1) {
        choose("时段",p.clock,{"循环","清晨","白天","黄昏","夜晚"});
        choose("天气",p.weather,{"随季节","晴朗","薄雾","小雨","降雪"});
        if(cap.native) choose("街区人车",p.activity,{"精简","适中","繁忙"});
        option("镜头过渡",p.transition);
        toggle("环境动效",game_->motion,x,y+23,w,[this]{game_->setMotion(!game_->motion);});y+=59;
        tip("每 13 个经营周换季。循环模式下，日出到次日日出约 20 分钟。只有确认结算才推进经营时间。");
    } else if(graphicTab_==2) {
        r.label("文字大小",x,y+23,180,15,Ink,Align::Left,true);
        for(int i=0;i<5;++i) {
            const int size=100+i*25;
            const float cell=(w-172)/5;
            button(to_string(size)+"%",x+172+cell*i,y,cell-7,44,[this,size]{
                game_->setTextScale(size);renderer_->setTextScale(size);
                scroll_=modalScroll_=0;focus_=-1;
            },game_->textScale==size?Style::Selected:Style::Plain);
        }
        y+=59;
        option("常驻本周管理簿    B",p.panels);
        toggle("常显地点名称    V",game_->labels,x,y+23,w,[this]{game_->setLabels(!game_->labels);});y+=53;
        const bool full=(SDL_GetWindowFlags(window_)&SDL_WINDOW_FULLSCREEN)!=0;
        toggle("全屏显示    Alt + Enter",full,x,y+23,w,[this,full]{SDL_SetWindowFullscreen(window_,!full);});y+=52;
        toggle("性能图表    Ctrl + F11",stats_,x,y+23,w,[this]{stats_=!stats_;});y+=52;
        tip("拖动管理簿的装订边调整宽度。在窄窗口中用 B 翻开管理簿。F10 快速切换 100% 和 150% 字号。");
    } else {
        auto entry=[&](const std::string& key,const std::string& value){
            r.label(key,x,y+17,188,14,Muted);
            r.label(value.empty()?"—":value,x+194,y+17,w-194,14,Ink,Align::Right,true);y+=36;
        };
        entry("图形设备",cap.gpu);
        entry("处理器",cap.cpu);
        if(cap.logical) {
            auto line=to_string(cap.physical)+" 核 / "+to_string(cap.logical)+" 线程";
            if(cap.largestL3) line+=" · 最大 L3 "+to_string(cap.largestL3)+" MiB";
            entry("处理器拓扑",line);
            entry("街区并行构建上限",to_string(cap.workers)+" 个任务");
        }
        entry("驱动",cap.driver);
        entry("渲染器",backend_+(cap.native?"  ·  原生三维":"  ·  兼容"));
        entry(cap.uma?"统一内存用量 / 预算":"显存用量 / 预算",one(cap.usedMiB)+" / "+one(cap.memoryMiB)+" MiB");
        entry("实际照明与重建",perf_.lighting+"   /   "+perf_.scaler);
        entry("实际帧生成",perf_.generation);
        if(cap.reflex) entry("低延迟","NVIDIA Reflex");
        else if(cap.generators[4]) entry("低延迟","Intel XeLL");
        if(perf_.phaseTimesValid) {
            const char* phases[]={"模型与文字上传","太阳阴影","场景着色","时域重建","画面与管理簿合成","帧生成输入准备"};
            for(int i=0;i<int(perf_.phases.size());++i) {
                const float ms=perf_.phases[i];
                entry(phases[i],ms<.05f?"< 0.05 ms":one(ms)+" ms");
            }
            tip("各项为最近完成的 GPU 命令耗时。交换链中的插帧与显示器等待另计。");
        }
        entry("输出尺寸",dimensions(perf_.outputW,perf_.outputH));
        entry("场景内部尺寸",dimensions(perf_.internalW,perf_.internalH));
        if(!cap.reason.empty())tip(cap.reason,Brass);
        if(!perf_.notes.empty())tip(perf_.notes);
    }
    finish(y+8);endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+10,a.y+148,b-174-a.y,modalScroll_,maxModalScroll_);
    button("保存截图",x,b+5,173,46,[this]{showDialog(Dialog::None);capture("manual-screenshot");},Style::Plain,Icon::Save);
    r.label("更改自动保存到本机",x+189,b+28,w-383,13,Muted,Align::Center);
    button("完成",x+w-173,b+5,173,46,[this]{showDialog(Dialog::None);},Style::Primary,Icon::Check);
}

void App::trackFrame(double elapsed) {
    const auto now=SDL_GetTicksNS();
    const float delta=lastFrame_?float(now-lastFrame_)/1e6f:0;
    lastFrame_=now;
    auto& t=perf_;
    if(delta<=0 || delta>500 || lastLayer_!=0) {samples_=0;return;}
    t.graph[t.head]=delta;
    cpuHistory_[t.head]=float(elapsed);
    presentedHistory_[t.head]=t.presented;
    t.head=(t.head+1)%int(t.graph.size());
    samples_=std::min(int(t.graph.size()),samples_+1);
    if(t.head%5) return;
    auto data=t.graph;
    float duration=0,work=0;
    int presented=0;
    for(int i=0;i<samples_;++i) {
        const auto n=(t.head+99-i)%100;
        data[i]=t.graph[n];duration+=data[i];work+=cpuHistory_[n];presented+=presentedHistory_[n];
    }
    std::sort(data.begin(),data.begin()+samples_);
    t.cpuTime=work/samples_;t.p95=data[int(std::ceil(samples_*.95))-1];
    t.low=1000.f/data[int(std::ceil(samples_*.99))-1];
    t.renderFps=1000*samples_/duration;
    t.displayFps=1000*presented/duration;
}

void App::telemetryPanel() {
    auto& t=perf_;auto& r=*renderer_;
    const float x=17,y=home_?84:top()+77,w=394;
    r.round(x,y,w,202,7,alpha(Night,238));
    auto text=[&](int i,const std::string& s,Color c=White){r.label(s,x+15,y+19+i*25,w-30,13,c);};
    text(0,t.caps.gpu.empty()?backend_:t.caps.gpu,Honey);
    text(1,"渲染 "+one(t.renderFps)+" FPS    提交 "+one(t.displayFps)+" FPS    P99 换算 "+one(t.low));
    text(2,"CPU "+one(t.cpuTime)+" ms    GPU "+one(t.gpuTime)+" ms    P95 "+one(t.p95)+" ms");
    text(3,dimensions(t.outputW,t.outputH)+"    "+t.lighting+"    "+t.scaler+"    帧生成 "+t.generation);
    text(4,"场景 "+dimensions(t.internalW,t.internalH)+"   内存 "+one(t.caps.usedMiB)+" / "+one(t.caps.memoryMiB)+" MiB");
    r.rectangle(x+17,y+163,w-34,1,alpha(Gold,120));
    for(int i=0;i<99;i++) {
        float h=std::min(54.f,t.graph[(t.head+1+i)%100]*1.8f);
        r.rectangle(x+17+i*3.64f,y+193-h,2.75f,h,h>31?Coral:Mint);
    }
}
} // namespace gui
