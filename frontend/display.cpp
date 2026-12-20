#include "app.hpp"
#include "graphics/quality.hpp"
#include "graphics/requirements.hpp"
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
    using Stage=gfx::DisplayEditor::Stage;
    auto& e=editor_;
    auto& p=e.draft;
    auto& r=*renderer_;
    auto& cap=perf_.caps;
    if(e.stage==Stage::Inspect) {comparisonDialog();return;}
    if(e.stage==Stage::Results) {detectionDialog();return;}
    if(e.warn || e.replacing || e.expires) {
        const bool full=e.warn;
        const auto a=modal(678,365,full?"实验性全路径追踪":e.expires?"保留显示模式？":"应用画质模板？",Icon::Alert,false);
        const float x=a.x+30,y=a.y+94,w=a.w-60;
        std::string msg;
        if(full) msg="主视线、直接光、间接光和倒影都会使用射线求交。开启后帧率可能大幅下降，显存消耗增加，运动中可能有噪点。仅影响三维场景，可随时返回混合路径追踪。";
        else if(e.expires) msg="画面是否正常？若未确认，原来的显示模式将在 "+
            to_string((e.expires-std::min(e.expires,SDL_GetTicks())+999)/1000)+" 秒后自动恢复。";
        else msg=std::string("选择「")+gfx::gradeName(e.templateIndex)+"」将清除手动画质覆盖，包括照明、采样、重建与后期设置。显示模式、帧率限制和经营数据保持不变。";
        r.text(msg,x,y,16,Ink,int(w));
        button(full?"保持当前设置":e.expires?"还原":"取消",x,a.y+a.h-78,w*.45f,48,
               [this]{cancelEditorStep();},Style::Plain);
        button(full?"确认开启":e.expires?"保留设置":"使用模板",x+w*.55f,a.y+a.h-78,w*.45f,48,[this]{
            auto& editor=editor_;
            if(editor.expires) {applyDisplay();return;}
            if(editor.warn) {editor.draft.light=3;editor.draft.fullPath=1;editor.draft.custom=1;}
            else editor.draft.resetQuality(editor.templateIndex);
            cancelEditorStep();
        },full?Style::Danger:Style::Primary,Icon::Check);
        return;
    }
    const auto a=modal(1224,744,"显示与性能",Icon::Sliders);
    const float left=a.x+20,start=a.y+83,b=a.y+a.h-79;
    // At 175–200% the live meter's paired lines no longer fit its
    // fixed column. Use the existing single-pane layout at those scales.
    const bool wide=a.w>=1050 && game_->textScale<=150,compact=a.w<920;
    const float rail=compact?122.f:big()?179.f:156.f,right=wide?250.f:0.f;
    const float x=left+rail+20,w=a.w-40-rail-20-right;
    const int tabs[]={0,4,5,6,7,8,9,10,11,1,2,3};
    const char* titles[]={"画质总览","环境","界面","设备","显示模式","模型与材质","光照与阴影","光线追踪","路径追踪","超分辨率","帧生成与延迟","后期处理"};
    const Icon icons[]={Icon::Sliders,Icon::Sun,Icon::Book,Icon::Chart,Icon::Screen,Icon::Buildings,
        Icon::Sun,Icon::Bolt,Icon::Lab,Icon::Scale,Icon::Fast,Icon::Pencil};
    const float pitch=std::min(48.f,(b-start)/12.f);
    r.round(left-4,start-3,rail+8,pitch*12+3,8,Linen);
    for(int row=0;row<12;++row) {
        const int tab=tabs[row];
        const bool supported=cap.native || tab<=4;
        button(titles[tab],left,start+row*pitch,rail,pitch-3,[this,tab]{
            graphicTab_=tab;modalScroll_=0;focus_=-1;editor_.message.clear();
        },graphicTab_==tab?Style::Primary:Style::Ghost,compact?Icon::None:icons[tab],!supported,14);
    }
    const bool changed=p.qualityKey()!=game_->graphics.qualityKey();
    const int calibration=gfx::measuredGrade(p,cap);
    auto previewStats=perf_;
    previewStats.notes.clear();
    const auto preview=gfx::resolveGraphics(p,previewStats,0);
    const int grade=preview.grade;
    const bool reference=graphicTab_==3 && e.hardwarePage!=0;
    if(wide) {
        const float px=x+w+22,pw=right-22;
        r.round(px,start,pw,b-start-3,9,Navy);
        r.label(reference?"本机运行":"当前运行",px+17,start+24,pw-34,16,Honey,Align::Left,true);
        r.rectangle(px+16,start+47,pw-32,1,alpha(Honey,80));
        float y=start+68;
        auto line=[&](const std::string& title,const std::string& value,Color c=White) {
            if(y+38>b-8) return;
            r.label(title,px+17,y,pw-34,13,Dim);
            r.label(value,px+17,y+24,pw-34,15,c,Align::Left,true,true);y+=62;
        };
        std::string actual=perf_.lighting;
        if(!game_->graphics.fullPath) {
            if(perf_.lightingMode==2 && perf_.rtLevel)
                actual+=std::string(" · ")+(perf_.rtLevel==3?"极致":perf_.rtLevel==2?"高":"标准");
            if(perf_.lightingMode==3) actual+=perf_.ptLevel==2?" · Ultra":" · 标准";
        }
        line("实际照明",actual,Mint);
        line("重建器",perf_.scaler);
        line("真实帧率",one(perf_.renderFps)+" FPS");
        line("GPU 耗时",one(perf_.gpuTime)+" ms");
        line("内部像素",dimensions(perf_.internalW,perf_.internalH));
        line(cap.uma?"统一内存":"显存占用",one(cap.usedMiB)+" MiB");
        line("渲染器",cap.api);
        if(perf_.autoStep) line("自动调节","负载调整 "+to_string(perf_.autoStep)+" / 3",Honey);
        if(y+22<b) r.label(changed?"更改尚未应用":"设置已同步",px+17,b-27,pw-34,14,changed?Honey:Mint);
    }
    const char* status=reference?(changed?"配置参考 · 画质草稿待应用":"配置参考 · 只读"):(changed?"待应用":"已应用");
    r.label(e.message.empty()?status:e.message,a.x+223,a.y+35,a.w-310,
            14,e.message.empty()?Teal:Brass,Align::Right,true,true);
    scrollArea(start,b-4,modalScroll_);
    float y=start+5;
    auto tip=[&](const std::string& txt,Color color=Muted) {
        y+=r.text(txt,x+1,y+2,14,color,int(w-4)).height+13;
    };
    auto section=[&](std::string word) {
        r.label(word,x,y+14,w,16,Pine,Align::Left,true);y+=39;
    };
    auto entry=[&](const std::string& key,const std::string& value) {
        r.label(key,x,y+18,w*.36f,14,Muted);
        r.label(value.empty()?"—":value,x+w*.36f,y+18,w*.64f,14,Ink,Align::Right,true,true);
        r.rectangle(x,y+37,w,1,Line);y+=40;
    };
    auto choose=[&](std::string caption,int& value,const std::vector<std::string>& entries,
                    std::function<bool(int)> allowed={},int offset=0) {
        const float labelW=big()?172.f:142.f;
        const int cells=int(entries.size());
        const bool above=(w-labelW)/cells<(big()?99:74) || compact;
        const int columns=above?std::max(1,std::min(cells,int(w/(big()?104:82)))):cells;
        const float height=big()?45.f:39.f;
        r.label(caption,x,y+(above?14:height/2),above?w:labelW-8,14,Ink,Align::Left,true);
        if(above) y+=33;
        const float leftCol=above?0:labelW,col=(w-leftCol+5)/columns;
        for(int i=0;i<cells;++i) {
            const int choice=i+offset;
            button(entries[i],x+leftCol+(i%columns)*col,y+(height+5)*(i/columns),col-5,height,[this,&value,choice]{
                auto& v=editor_.draft;
                value=choice;
                if(&value==&v.frameGen && choice==2) {v.vsync=0;if(v.latency==1) v.latency=0;}
                if(&value==&v.latency && choice==1 && v.frameGen==2) v.frameGen=1;
                if(&value==&v.light && choice!=3) v.fullPath=0;
                if(&value==&v.dlss && choice) v.filter=2;
                if(&value==&v.rr && choice==2) v.filter=2;
                if(&value==&v.filter && choice!=2 && v.rr==2) v.rr=0;
                if(&value==&v.rt && choice) {v.light=2;v.fullPath=0;}
                if(&value==&v.pt && choice) v.light=3;
                if(&value==&v.weather || &value==&v.clock) {
                    game_->graphics.weather=v.weather;game_->graphics.clock=v.clock;game_->storeDisplay();
                } else if(&value!=&v.priority && &value!=&v.screen && &value!=&v.windowMode &&
                          &value!=&v.resolution && &value!=&v.refresh && &value!=&v.cap) v.custom=1;
                editor_.message.clear();refreshSoon_=true;
            },choice==value?Style::Selected:Style::Plain,Icon::None,allowed && !allowed(i),14);
        }
        y+=(height+5)*((cells+columns-1)/columns)+8;
    };
    auto option=[&](const std::string& name,int& value,bool enabled=true) {
        toggle(name,value!=0,x,y+22,w,[this,&value]{
            auto& v=editor_.draft;
            value=!value;
            if(&value==&v.vsync && value && v.frameGen==2) v.frameGen=1;
            if(&value==&v.neural) v.custom=1;
        },!enabled);
        y+=52;
    };
    const std::vector<std::string> levels={"自动","低","中","高"},fx={"自动","关闭","标准","高"};
    auto lighting=[&]{
        choose("照明方式",p.light,{"自动","常规","光追","路径追踪"},[&](int i){return i<2||cap.ray;});
    };
    if(graphicTab_==3) {
        // Browsing the comparison sheet must never select a graphics preset.
        const int pages=1+gfx::platformCount;
        const int columns=w/pages<(big()?170.f:127.f)?2:pages;
        const float width=(w+6)/columns;
        for(int page=0;page<pages;++page) {
            const auto label=page?gfx::hardwarePlatforms[page-1].name:"本机信息";
            button(label,x+page%columns*width,y+page/columns*46,width-6,40,[this,page]{
                editor_.hardwarePage=page;editor_.hardwareTier=0;modalScroll_=0;
            },e.hardwarePage==page?Style::Dark:Style::Plain,Icon::None,false,14);
        }
        y+=46*((pages+columns-1)/columns)+7;
    }
    if(graphicTab_==0) {
        if(cap.native) {
            section("渲染偏好");
            choose("优先保障",p.priority,{"分辨率优先","光照优先","帧率至上"});
            const char* desc[]={"优先保留原生像素与 DLAA。超预算时先减少自动光照开销。",
                "先保持间接光与倒影质量，再调节自动重建档位。","以高真实帧率和流畅操控为目标，自动项优先减轻负载。"};
            tip(desc[p.priority]);
            section("整体画质");
            const int cols=compact?3:big()?4:6;
            const float span=(w+6)/cols;
            for(int i=1;i<=6;++i) {
                const bool active=i==6?p.custom:(!p.custom && i==grade);
                button(i==6?"自定义":gfx::gradeName(i),x+(i-1)%cols*span,y+((i-1)/cols)*51,span-6,45,[this,i]{
                    auto& a=editor_;
                    if(i==6) a.draft.custom=1;
                    else if(a.draft.custom) {a.templateIndex=i;a.replacing=true;}
                    else a.draft.resetQuality(i);
                },active?Style::Primary:Style::Plain,Icon::None,false,15);
            }
            y+=((6+cols-1)/cols)*51+6;
            tip(std::string(p.preset?"所选模板":calibration?"实测推荐":"设备推荐")+" · "+gfx::gradeName(grade)+
                "    手动项目会锁定，只有「自动」项随负载调整。");
            lighting();
            button("设备推荐",x,y,(w-12)/2,43,[this]{editor_.draft.preset=0;},Style::Plain,Icon::Refresh);
            button("检测我的设备",x+(w+12)/2,y,(w-12)/2,43,[this]{startInspection(true);},Style::Dark,Icon::Chart);
            y+=57;
            tip("实测约一分钟，关闭插帧并分别采集 6 段场景。确认后更新自动项的推荐值。");
            const char* lightName[]={"","常规光照","光线追踪","路径追踪"};
            const char* filters[]={"","时域抗锯齿","DLSS","FSR","XeSS","MetalFX"};
            std::string quality=preview.fullPath?"全路径追踪":lightName[preview.light];
            if(preview.light==3) quality+=preview.pt==2?" Ultra":" 标准";
            if(preview.light==2) quality+=preview.rt==3?" 极致":preview.rt==2?" 高":" 标准";
            quality+="    /    ";quality+=filters[preview.filter];
            quality+="  ";
            quality+=preview.filter==2 && preview.upscale==5?"DLAA":gfx::upscaleName(preview.upscale);
            if(preview.guided) quality+=" + RR";
            entry("预计起始档位",quality);
            entry("目标真实帧率",to_string(p.budget(preview.light))+" FPS   ·   "+
                  one(1000.f/p.budget(preview.light))+" ms");
            if(preview.light==2 && !preview.reflections && preview.ao==1 && preview.soft==1 && preview.local!=3)
                tip("已关闭主要追踪效果。可开启反射、软阴影、环境遮蔽或高档局部灯光。",Brass);
            if(!previewStats.notes.empty()) tip(previewStats.notes,Brass);
            if(!perf_.notes.empty()) tip(perf_.notes,Brass);
        } else {
            section("二维兼容渲染");
            tip(cap.reason.empty()?"当前设备采用 SDL3 兼容路径。":cap.reason);
            tip("可调节显示模式、天气与界面。立体模型、光线追踪和重建需要原生渲染器。");
        }
        if(!wide) entry("当前 GPU",one(perf_.gpuTime)+" ms  ·  "+perf_.lighting);
    } else if(graphicTab_==4) {
        section("显示与同步");
        int count=0;auto* list=SDL_GetDisplays(&count);
        std::vector<std::string> screens={"当前"};
        for(int i=0;list && i<std::min(16,count);++i) screens.push_back("屏幕 "+to_string(i+1));
        SDL_free(list);
        choose("显示器",p.screen,screens);
        choose("窗口模式",p.windowMode,{"窗口","无边框","独占全屏"});
        if(p.windowMode!=1) choose("分辨率",p.resolution,{"默认","1280×720","1600×900","1920×1080","2560×1440","2560×1600","3440×1440","3840×2160","5120×2880"});
        if(p.windowMode==2) choose("刷新率 · Hz",p.refresh,{"自动","30","48","60","75","90","120","144","165","240"});
        else tip("窗口和无边框模式使用系统刷新率。");
        choose("真实帧上限",p.cap,{"自动","30","60","90","120","144","45","不限"});
        option("垂直同步",p.vsync);
        option("HDR 高动态范围",p.hdr,cap.hdr);
        if(!cap.hdr) tip("当前输出链路未开启 HDR。更改显示模式后有 15 秒确认时间。");
    } else if(graphicTab_==5) {
        section("几何与表面");
        choose("模型细节",p.detail,{"低","中","高","极高","极致","自动"});
        choose("材质细节",p.materials,levels);
        choose("纹理过滤",p.texture,{"自动","基础","平滑","精细"});
        choose("远景细节",p.lod,levels);
        choose("树木与植被",p.vegetation,levels);
        choose("街区人车",p.activity,{"精简","适中","繁忙","自动"});
        tip("调整模型或密度可能重建场景。不同模型精度共用同一组经营入口。");
    } else if(graphicTab_==6) {
        section("光照与阴影");
        lighting();
        choose("阴影贴图",p.shadow,{"768","1536","2048","3072","4096","自动"});
        choose("软阴影",p.soft,fx);choose("接触阴影",p.contact,fx);
        choose("环境遮蔽",p.ao,fx);choose("局部灯光",p.local,fx);
        choose("反射与水面",p.reflections,{"关闭","开启","自动"});
    } else if(graphicTab_==7) {
        section("光线追踪   /   RT");
        lighting();
        if(cap.ray) {
            choose("光追精度",p.rt,{"自动","标准","高","极致"});
            choose("反射精度",p.reflectQuality,levels);
            choose("射线距离",p.rayRange,{"自动","近","中","远"});
            choose("光追软阴影",p.soft,fx);
            choose("环境遮蔽",p.ao,fx);
            choose("反射与水面",p.reflections,{"关闭","开启","自动"});
            tip("标准使用重点材质反射。高档增加粗糙倒影及局部光源阴影，极致档追踪更远并保留全精度。");
        } else tip("此设备或驱动未提供可用的硬件射线查询路径。",Brass);
    } else if(graphicTab_==8) {
        section("路径追踪   /   PT");
        lighting();
        if(cap.ray) {
            choose("混合路径追踪",p.pt,{"自动","标准","Ultra"});
            choose("间接光采样",p.sampling,{"自动","经济","分区","全精度"});
            choose("漫反射次数",p.bounces,{"自动","1","2","3","4","5","6"});
            choose("静止累积",p.accumulation,{"自动","关闭","16 帧","64 帧","256 帧"});
            button(p.fullPath?"关闭全路径追踪":"实验性全路径追踪",x,y,w,45,[this]{
                if(editor_.draft.fullPath) editor_.draft.fullPath=0;
                else editor_.warn=true;
            },Style::Danger,Icon::Alert,!cap.fullPath && !p.fullPath);y+=57;
            tip("标准档兼顾移动稳定性。Ultra 默认 4 次漫反射。全路径追踪需要额外显存与帧时间。");
            if(preview.filter>1) tip("启用厂商重建时，时域历史由重建器管理。切换到原生 TAA 可精确设置累积帧数。",Brass);
        } else tip("当前渲染器不支持路径追踪。",Brass);
    } else if(graphicTab_==9) {
        section("抗锯齿与超分辨率");
        choose("重建方式",p.filter,{"自动","原生 TAA","DLSS","FSR","XeSS","MetalFX"},[&](int i){return cap.filters[i];});
        if(cap.filters[2]) {
            choose("DLSS 模式",p.dlss,{"自动","超级性能","性能","平衡","质量","DLAA"});
            choose("DLSS 光线重建",p.rr,{"自动","关闭","开启"},[&](int i){return i!=2||cap.reconstruction;});
            tip("DLAA 使用沙盘原生像素。光线重建依赖 DLSS 和光追照明，在原生分辨率下开销较高。");
            if(preview.guided && preview.upscale==5)
                tip("DLAA + 光线重建负载较高。可用「画面对比」比较关闭光线重建或改用 DLSS 质量档的耗时。",Brass);
            if(p.rr==2 && !preview.guided) tip("光线重建暂未生效，请在照明方式中选择光追或路径追踪。",Brass);
        }
        if(p.filter>=3 || (!p.filter && !cap.filters[2]))
            choose("超分辨率质量",p.scale,{"自动","性能","平衡","质量","原生"});
        choose("画面锐化",p.sharpen,{"关闭","柔和","标准","清晰","强"});
        option("自动模式允许使用厂商重建",p.neural);
        tip("文字和管理簿始终以输出像素绘制。灰色的技术需要匹配的系统、显卡、驱动和运行库。");
    } else if(graphicTab_==10) {
        const bool fg=std::any_of(cap.generators.begin(),cap.generators.end(),[](bool v){return v;});
        section("帧生成与延迟");
        choose("帧生成",p.frameGen,{"自动","关闭","开启"},[&](int i){return i!=2 || fg;});
        if(fg && cap.maxMultiplier>2) {
            std::vector<std::string> choices;
            for(int i=2;i<=cap.maxMultiplier;++i) choices.push_back("×"+to_string(i));
            choose("帧生成倍率",p.multiplier,choices,{},2);
        }
        if(cap.reflex) choose("NVIDIA Reflex",p.latency,{"自动","关闭","低延迟"});
        if(cap.generators[4]) entry("Intel XeLL","由 XeSS 帧生成协调");
        entry("真实渲染",one(perf_.renderFps)+" FPS");
        entry("提交速率",one(perf_.displayFps)+" FPS");
        tip(fg?"生成倍率包含一个真实帧。开启后关闭垂直同步，并按需使用低延迟模式。额外帧不改变输入采样频率。":
            "当前设备未提供帧生成。首次进入三维场景后会重新查询。");
    } else if(graphicTab_==11) {
        section("后期处理");
        choose("曝光补偿",p.exposure,{"−1","−0.5","0","+0.5","+1"});
        choose("色调映射",p.tone,{"柔和","电影","中性"});
        choose("灯光泛光",p.bloom,fx);
        choose("微缩景深",p.focus,{"关闭","柔和","明显"});
        choose("暗角",p.vignette,{"关闭","柔和","明显"});
        choose("动态模糊",p.blur,{"关闭","柔和","明显"});
        tip("后期处理只作用于三维画面。默认关闭动态模糊、景深和暗角。");
    } else if(graphicTab_==1) {
        section("时段与天气");
        choose("时段",p.clock,{world_?"随经营":"循环","清晨","白天","黄昏","夜晚"});
        choose("天气",p.weather,{"随季节","晴朗","薄雾","小雨","降雪","雨后"});
        option("镜头过渡",p.transition);
        toggle("环境动效",game_->motion,x,y+22,w,[this]{game_->setMotion(!game_->motion);});y+=55;
        tip(reduceMotion_?"系统已开启「减少动态效果」，镜头和界面动效将保持静止。":
            world_?"「随经营」按游戏内时钟调整沙盘日照。手动切换时段和天气只改变画面。":
            "时段和天气切换即时生效。每 13 个经营周换季，只有确认结算才推进经营周。");
    } else if(graphicTab_==2) {
        section("经营界面");
        const float cell=(w+6)/5;
        for(int i=0;i<5;++i) {
            const int size=100+i*25;
            button(to_string(size)+"%",x+cell*i,y,cell-6,43,[this,size]{
                game_->setTextScale(size);renderer_->setTextScale(size);
                scroll_=modalScroll_=0;focus_=-1;
            },game_->textScale==size?Style::Selected:Style::Plain);
        }
        y+=58;
        option("常驻本周管理簿    B",p.panels);
        toggle("常显地点名称    V",game_->labels,x,y+22,w,[this]{game_->setLabels(!game_->labels);});y+=52;
#ifdef __APPLE__
        toggle("性能图表    Option + Cmd + P",stats_,x,y+22,w,[this]{stats_=!stats_;});y+=54;
        tip("拖动管理簿装订边调整宽度。在「显示」菜单调整字号，在「窗口」菜单切换全屏。");
#else
        toggle("性能图表    Ctrl + F11",stats_,x,y+22,w,[this]{stats_=!stats_;});y+=54;
        tip("拖动管理簿装订边调整宽度。F10 切换字号，Alt + Enter 切换全屏。");
#endif
    } else if(reference) {
        const auto& platform=gfx::hardwarePlatforms[e.hardwarePage-1];
        const int cols=w/platform.count<(big()?120.f:84.f)?2:platform.count;
        const float width=(w+6)/cols;
        for(int i=0;i<platform.count;++i) {
            button(platform.targets[i].tier,x+i%cols*width,y+i/cols*44,width-6,38,[this,i]{
                editor_.hardwareTier=i;modalScroll_=0;
            },i==e.hardwareTier?Style::Selected:Style::Plain,Icon::None,false,14);
        }
        y+=44*((platform.count+cols-1)/cols)+9;
        const auto& row=platform.targets[e.hardwareTier];
        const float indent=std::max(94.f,float(r.measure("操作系统",14).width+18));
        auto field=[&](const char* label,const char* value) {
            // The CPU and GPU alternatives may occupy more than one line.
            const auto heading=r.text(label,x,y+8,14,Muted,int(indent-8));
            const auto detail=r.text(value,x+indent,y+8,15,Ink,int(w-indent),true);
            y+=std::max(heading.height,detail.height)+16;
            r.rectangle(x,y,w,1,Line);
        };
        field("操作系统",row.os);
        field("处理器",row.processor);
        field("图形设备",row.graphics);
        field(platform.memoryLabel,row.memory);
        field("画面目标",row.goal);
        y+=13;
        if(row.note) tip(row.note,Brass);
        tip("以上为测试目标。查看配置不会更改画质。",Teal);
        tip(platform.note);
    } else {
        entry("图形设备",cap.gpu);
        entry("处理器",cap.cpu);
        if(cap.logical) {
            auto line=to_string(cap.physical)+" 核 / "+to_string(cap.logical)+" 线程";
            if(cap.largestL3) line+=" · 最大 L3 "+to_string(cap.largestL3)+" MiB";
            entry("处理器拓扑",line);
            entry("街区并行构建上限",to_string(cap.workers)+" 个任务");
        }
        if(cap.systemMiB>0) entry(cap.uma?"系统总内存 · CPU / GPU 共享":"系统内存",one(cap.systemMiB/1024.f)+" GiB");
        if(!cap.uma && cap.dedicatedMiB>0) entry("独立显存",one(cap.dedicatedMiB/1024.f)+" GiB");
        if(cap.armNvidia && cap.uma) tip("Windows ARM64 · 使用 DXGI 本地内存预算，已包含 GPU 共享区域。");
        if(gfx::limitedCache(cap)) tip("小内存模式 · 仅保留一个场景输出，缩减模型缓存。");
        entry("驱动",cap.driver);
        entry("渲染器",backend_+(cap.native?"  ·  原生三维":"  ·  兼容"));
        entry(cap.uma?"统一内存用量 / 预算":"显存用量 / 预算",one(cap.usedMiB)+" / "+one(cap.memoryMiB)+" MiB");
        entry("实际照明与重建",perf_.lighting+"   /   "+perf_.scaler);
        entry("实际帧生成",perf_.generation);
        if(cap.reflex) entry("低延迟",game_->graphics.latency==1?"关闭":"NVIDIA Reflex");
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
        entry("CPU 录制与等待",one(perf_.submitTime)+" ms");
        if(cap.native) {
            button("检测我的设备",x,y,w,43,[this]{startInspection(true);},Style::Dark,Icon::Chart);y+=54;
        }
    }
    finish(y+5);endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+6,start,b-start-5,modalScroll_,maxModalScroll_);
    r.rectangle(left,b+6,a.w-40,1,Line);
    const float rowY=b+18;
    const float sw=(a.w-72)/5;
    button("恢复默认",left,rowY,sw,44,[this]{editor_.draft=gfx::Preferences{};editor_.draft.clock=game_->graphics.clock;
        editor_.draft.weather=game_->graphics.weather;},Style::Ghost,Icon::Refresh);
    button("保存截图",left+sw+8,rowY,sw,44,[this]{showDialog(Dialog::None);capture("manual-screenshot");},Style::Plain);
    button("还原",left+(sw+8)*2,rowY,sw,44,[this]{editor_.draft=game_->graphics;editor_.message.clear();},Style::Plain,Icon::None,!changed);
    button("画面对比",left+(sw+8)*3,rowY,sw,44,[this]{startInspection(false);},Style::Dark,Icon::Scale,!cap.native);
    button(changed?"应用设置":"完成",left+(sw+8)*4,rowY,sw,44,[this]{applyDisplay();},Style::Primary,Icon::Check);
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
    const int tail=(samples_+99)/100;
    float slow=0;
    for(int j=0;j<tail;++j) slow+=data[samples_-1-j];
    t.low=1000.f*tail/slow;
    t.renderFps=1000*samples_/duration;
    t.displayFps=1000*presented/duration;
}

void App::telemetryPanel() {
    auto& t=perf_;auto& r=*renderer_;
    const float x=17,y=home_?84:top()+77,w=394;
    r.round(x,y,w,202,7,alpha(Night,238));
    auto text=[&](int i,const std::string& s,Color c=White){r.label(s,x+15,y+19+i*25,w-30,13,c);};
    text(0,t.caps.gpu.empty()?backend_:t.caps.gpu,Honey);
    text(1,"渲染 "+one(t.renderFps)+" FPS    提交 "+one(t.displayFps)+" FPS    1% Low "+one(t.low));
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
