#include "desk.hpp"
#include "../paths.hpp"

#include <algorithm>
#include <stdexcept>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;

bool WorldDesk::parseLaunch(App& app,int argc,char** argv,Options& base,Text& error) {
    bool legacy=false,explicitWorld=false;
    std::vector<const char*> args{argv[0]};
    for(int i=1;i<argc;++i) {
        const string flag=argv[i];
        if(flag=="--legacy") {legacy=true;continue;}
        if(flag=="--world" || flag=="--world-check") explicitWorld=true;
        if(flag=="--save" || flag=="--import" || flag=="--expect-week" || flag=="--expect-cash" ||
           flag=="--acceptance" || flag=="--graphics-check" || flag=="--benchmark") legacy=true;
        args.push_back(argv[i]);
    }
    if(legacy && explicitWorld) {error="新版世界不能与旧版存档或旧版验收选项混用";return false;}
    if(legacy) return parseOptions(int(args.size()),args.data(),base,error);
    auto desk=std::make_shared<WorldDesk>(app);
    args.resize(1);
    for(int i=1;i<argc;++i) {
        const string flag=argv[i];
        if(flag=="--world") continue;
        if(flag=="--world-check") {desk->checking=true;continue;}
#ifdef __APPLE__
        if(flag=="--offscreen") {desk->offscreen=true;continue;}
        if(flag=="--motion-preview") {desk->motionPreview=true;continue;}
#endif
        if(flag=="--challenge") {desk->startup.spec.challenge=desk->startup.newWorld=true;continue;}
        if(flag=="--start" || flag=="--slot" || flag=="--start-year" || flag=="--city" ||
           flag=="--partner-city" || flag=="--mode" || flag=="--difficulty" || flag=="--seed" || flag=="--name" || flag=="--year") {
            if(i+1>=argc || string(argv[i+1]).compare(0,2,"--")==0) {error="缺少参数 "+flag;return false;}
            if(!world::parseSetting(desk->startup,flag,argv[++i],error)) return false;
        } else args.push_back(argv[i]);
    }
    if(!parseOptions(int(args.size()),args.data(),base,error)) return false;
    if(desk->offscreen && !desk->checking) {error="--offscreen 只能用于 --world-check";return false;}
    if(desk->motionPreview && !desk->offscreen) {error="--motion-preview 需要 --world-check --offscreen";return false;}
    if(desk->checking) {
        if(base.outputDirectory.empty() || !base.preferencePath.empty() || desk->startup.newWorld ||
           desk->startup.explicitSlot || base.quitAfterFrames) {
            error="请单独使用 --world-check --output-dir 新目录";return false;
        }
        base.quitAfterFrames=1;
    }
    base.direct=true;
    app.world_=desk;
    return true;
}
bool WorldDesk::prepare(Text& error) {
    auto& options=a.options_;
    if(checking) {
        if(SDL_GetPathInfo(options.outputDirectory.c_str(),nullptr)) {
            error="验收需指定尚不存在的输出目录";return false;
        }
        options.dataDirectory=options.outputDirectory;
        options.preferencePath=joinPath(options.dataDirectory,"world-check.cfg");
    }
    directory=joinPath(options.dataDirectory,"Worlds");
    if(!SDL_CreateDirectory(directory.c_str())) {error="无法建立世界存档目录 "+directory+"  "+SDL_GetError();return false;}
    if(!world::ordinaryDirectory(directory)) {error="Worlds 需要为普通目录";return false;}
    return true;
}
bool WorldDesk::initialize(Text& error) {
    scan();
    if(startup.newWorld || startup.explicitSlot) {
        spec=startup.spec;
        return enter(startup.slot,startup.newWorld,error);
    }
    return true;
}
void WorldDesk::scan() {
    slots.clear();
    int n=0;
    char** entries=SDL_GlobDirectory(directory.c_str(),"world-*.sqlite3",0,&n);
    if(!entries) {info("无法列出存档",SDL_GetError(),true);return;}
    for(int i=0;i<n;++i) {
        const string file=entries[i];
        if(file.size()<=14) continue;
        const string name=file.substr(6,file.size()-14);
        SDL_PathInfo detail{};
        if(world::validName(name) && SDL_GetPathInfo(world::storagePath(directory,name).c_str(),&detail)
            && detail.type==SDL_PATHTYPE_FILE) slots.push_back({name,detail.modify_time});
    }
    SDL_free(entries);
    std::sort(slots.begin(),slots.end(),[this](const App::Slot& lhs,const App::Slot& rhs) {
        if(lhs.modified!=rhs.modified) return lhs.modified>rhs.modified;
        // Some filesystems round modification times to the same second.
        if((lhs.name==slot)!=(rhs.name==slot)) return lhs.name==slot;
        return lhs.name<rhs.name;
    });
    archivePage=0;
}
string WorldDesk::unused(const Text& stem) const {
    if(!exists(world::storagePath(directory,stem))) return stem;
    for(int i=2;i<10000;++i) {
        const string id=stem+"-"+to_string(i);
        if(!exists(world::storagePath(directory,id))) return id;
    }
    return "run-"+uniqueTag();
}
bool WorldDesk::enter(const Text& name,bool create,Text& error) {
    std::unique_ptr<world::Session> fresh(new world::Session);
    const auto path=world::storagePath(directory,name);
    if(!(create?fresh->create(spec,path,error):fresh->open(path,error))) return false;
    session=std::move(fresh);
    const auto& active=session->activePath();
    const bool copied=active!=path;
    const auto prefix=active.find_last_of("/\\");
    const auto filename=active.substr(prefix==string::npos?0:prefix+1);
    slot=copied?filename.substr(6,filename.size()-14):name;
    selected=w().primary;
    spec=w().spec;
    kind=u().kind;
    destination=u().partner?u().partner:(u().city==3?4:3);
    stock=100;count=jobPage=groupPage=ledgerPage=holdingPage=0;fraction=0;holdings=false;
    guideRetail=w().spec.difficulty==world::Difficulty::Standard &&
        w().spec.city==3 && w().spec.year==2010 && u().kind==world::Retail &&
        !u().partner && !w().failures && w().completed<2;
    pause();feedback.clear();open(Today);
    if(world::pendingDecision(w())) review();
    else if(copied) info("已生成历史升级副本","当前进度保存到 "+slot+"。原档 "+name+" 保持不变。");
    return true;
}
void WorldDesk::start(bool guided) {
    if(guided) {spec=world::ScenarioSpec{};archiveName=unused("guangzhou");}
    string error;
    if(!enter(archiveName,true,error)) info("尚未开业",error,true);
}
void WorldDesk::load(const Text& name) {
    string error;
    if(!enter(name,false,error)) info("无法打开世界",error,true);
}
bool WorldDesk::showConflict() {
    if(!playing() || !session->needsReload()) return false;
    heading="存档已有变化";
    explanation="本次操作未写入。重新读取后时间仍会暂停，需要你再次确认经营决定。";
    popup(Conflict);
    return true;
}
void WorldDesk::select(int id) {
    if(!world::site(w(),id)) return;
    selected=id;count=jobPage=0;stock=100;kind=u().kind;
    open(Today);
}
void WorldDesk::branchCopy() {
    if(showConflict()) return;
    edit("另存世界","新存档从此刻开始独立演进。当前世界仍会自动保存。",unused("branch"),[this](const Text& name) {
        if(!world::validName(name)) return Text("使用 1 至 48 位英文字母、数字、- 或 _");
        string err;
        if(session->forkTo(world::storagePath(directory,name),err)) info("已建立独立存档","副本 "+name+" 可在主菜单读取。当前仍在经营 "+slot+"。");
        else if(showConflict()) return Text{};
        return err;
    });
}
int WorldDesk::week() const {return playing()?int((w().now-w().foundedAt)/(7*world::Day))+1:1;}
string WorldDesk::resumeStatus() const {
    if(!playing()) return "World menu";
    return "World resume: route="+string(world::route(u().kind).key)+" date="+world::stamp(w().now)+
        " week="+to_string(week())+" cash="+money(w().book.cash())+" revision="+to_string(w().revision);
}
bool WorldDesk::animated() const {
    return !a.lastLayer_ && a.motionEnabled() && (screen==Home || screen==Studio);
}
int WorldDesk::nextUpdateMs() const {
    if(!speed) return 1000;
    const auto rate=Uint64(world::Day)*speed;
    const auto untilTick=(60000-fraction+rate-1)/rate;
    const auto elapsed=SDL_GetTicks()-lastTime;
    return elapsed<untilTick ? int(untilTick-elapsed):0;
}
void WorldDesk::pause() {speed=0;lastTime=SDL_GetTicks();}
void WorldDesk::play(int scale) {
    if(scale && showConflict()) return;
    if(!scale || !playing() || stopped()) {pause();return;}
    resumeSpeed=speed=scale;lastTime=SDL_GetTicks();
}
void WorldDesk::update() {
    const Uint64 now=SDL_GetTicks();
    const auto elapsed=std::min<Uint64>(now-lastTime,1000);
    lastTime=now;
    if(!speed || checking) return;
    if(!playing() || pop!=None || a.dialog_!=App::Dialog::None || a.input_!=App::Input::None ||
       !(SDL_GetWindowFlags(a.window_)&SDL_WINDOW_INPUT_FOCUS)) {pause();return;}
    fraction+=elapsed*world::Day*speed;
    const Tick ticks=Tick(fraction/60000);
    fraction%=60000;
    if(ticks) simulate(w().now+ticks,true);
}
void WorldDesk::simulate(Tick target,bool continuous) {
    if(showConflict()) return;
    if(world::pendingDecision(w())) {review();return;}
    if(!continuous) {pause();fraction=0;}
    string error;
    // An early click on the clock should not spend the tutorial's whole
    // trading day before the player has learned how to start or hand over.
    if(guideRetail && w().days.empty() && target>=world::nextClose(w().now)) {
        if(w().completed) target=world::nextClose(w().now);
        else if(w().sites.size()==1 && !u().partner && world::recommended(w(),1).op!=Op::Acknowledge) {
            heading="这笔生意还没有收款";
            explanation="推进到 20:00 会结算今天的工资和房租。建议先点「"+world::nextStep(w(),1)+
                "」。也可以跳过引导，按原计划推进时间。";
            skipTarget=target;
            popup(SkipDay);
            return;
        }
    }
    const auto before=w().days.empty()?0:w().days.back().time;
    if(!session->advanceTo(target,w().revision,error)) {
        if(!showConflict()) info("时间已暂停",error,true);
        return;
    }
    if(world::pendingDecision(w())) {open(Today);review();return;}
    if(!w().attention.empty()) {
        pause();
        const int outlet=world::attentionSite(w());
        if(outlet && outlet!=selected) {selected=outlet;count=jobPage=0;kind=u().kind;}
        if(screen!=Jobs || (outlet && !w().attentionJob)) open(Today);
    }
    if(!w().days.empty() && w().days.back().time!=before && guideRetail && w().days.size()==1 && w().completed) {
        pause();open(Today);statementTab=0;popup(Statement);
    }
}
void WorldDesk::advanceDate() {
    edit("推进到日期","填写 YYYY-MM-DD。抵达当日 08:00，途中遇到需要处理的事件会暂停。",
         world::stamp(w().now+7*world::Day,false),[this](const Text& v) {
        if(v.size()!=10 || v[4]!='-' || v[7]!='-' || v.find_first_not_of("0123456789-")!=string::npos ||
           v.find_last_of('-')!=7 || v.find('-',5)!=7) return Text("请按年、月、日填写，如 2010-01-08");
        try {
            const auto t=world::at(std::stoi(v.substr(0,4)),std::stoi(v.substr(5,2)),std::stoi(v.substr(8,2)),8);
            if(t<=w().now || world::stamp(t,false)!=v) return Text("请选择当前时间之后的有效日期");
            simulate(t);
        } catch(const std::exception&) {return Text("日期无效");}
        return Text{};
    });
}
void WorldDesk::Camera::move(float factor,Point pivot,Point delta,bool studio) {
    const float next=std::max(1.f,std::min(studio?3.35f:6.f,scale*factor));
    if(next==1) {scale=1;dx=dy=0;subject=-1;return;}
    // Keep the geographic point under the fingers as the scale changes.
    // Studio fills the view. The atlas can be focused on either edge city.
    const float ratio=next/scale;
    const float limit=studio?next-1:next;
    auto project=[=](float offset,float at,float length,float shift) {
        const float bound=length*limit/2;
        return std::max(-bound,std::min(bound,(offset-at)*ratio+at+shift));
    };
    dx=project(dx,pivot.x-bounds.x-bounds.w/2,bounds.w,delta.x);
    dy=project(dy,pivot.y-bounds.y-bounds.h/2,bounds.h,delta.y);
    scale=next;
}
void WorldDesk::key(SDL_Scancode key) {
    if(key==SDL_SCANCODE_ESCAPE) {
        if(pop!=None) popup(None);
        else if(screen==Home) popup(Quit);
        else if(screen==Studio && where!=Place::Campus) where=where==Place::Department?Place::Building:Place::Campus;
        else open(!playing() || screen==Today?Home:Today);
        return;
    }
    if(pop==Almanac && (key==SDL_SCANCODE_LEFT || key==SDL_SCANCODE_RIGHT)) {
        const int tabs=playing()?5:4;
        historyTab=(historyTab+tabs+(key==SDL_SCANCODE_LEFT?-1:1))%tabs;
        a.modalScroll_=0;
    }
    if(pop!=None) return;
    if(screen==Home && (key==SDL_SCANCODE_LEFT || key==SDL_SCANCODE_RIGHT)) {
        browse(key==SDL_SCANCODE_LEFT?-1:1);
        return;
    }
    if(screen==Home && key==SDL_SCANCODE_H) {
        showHistory(opening().city,opening().kind);
        return;
    }
    if(screen==Home && (key==SDL_SCANCODE_RETURN || key==SDL_SCANCODE_KP_ENTER)) {
        previewOpening();
        return;
    }
    if(screen==Setup || screen==Cities || screen==Studio) {
        auto& camera=screen==Studio?studioCamera:atlasCamera;
        if(key==SDL_SCANCODE_0) {camera={};a.hotspots_.clear();return;}
        if(key==SDL_SCANCODE_EQUALS || key==SDL_SCANCODE_MINUS) {
            const auto b=camera.bounds;
            camera.move(key==SDL_SCANCODE_EQUALS?1.25f:.8f,{b.x+b.w/2,b.y+b.h/2},{},screen==Studio);
            a.hotspots_.clear();
            return;
        }
    }
    if(key==SDL_SCANCODE_H && (playing() || screen==Setup)) {
        showHistory(playing()?u().city:spec.city,playing()?u().kind:spec.kind);
        return;
    }
    if(key==SDL_SCANCODE_F12) {popup(Help);return;}
    if(!playing()) return;
    if(key==SDL_SCANCODE_SPACE) play(speed?0:resumeSpeed);
    if(key==SDL_SCANCODE_N && !w().bankrupt) simulate(world::nextEvent(w()));
    if(key==SDL_SCANCODE_M) open(Cities);
    if(key>=SDL_SCANCODE_F1 && key<=SDL_SCANCODE_F8) open(Screen(Today+(key-SDL_SCANCODE_F1)));
}
void WorldDesk::open(Screen next) {
    a.animatedControl_=-1;
    pinnedJob=0;
    if(next==Home) {
        pause();session.reset();scan();
        markDay=lightDay=-1;markUnit=-1;pageMark.reset();pauseMark.reset();
    }
    if(next==Setup) {
        spec=world::ScenarioSpec{};spec.mode=world::Mode::Local;
        archiveName=unused("enterprise");choosePartner=false;
    }
    if(next==Cities || next==Setup) {
        listPage=0;filter.clear();region.clear();continent=-1;unlockedOnly=archiveOnly=false;
        atlasCamera={};
    }
    if(next==Studio) {where=Place::Campus;studioCamera={};}
    screen=next;pop=None;
    a.scroll_=a.maxScroll_=a.modalScroll_=0;a.focus_=-1;a.hotspots_.clear();
}
void WorldDesk::popup(Overlay which) {
    pause();pop=which;
    if(which==Statement) {breakdown.reset();a.animate(breakdown,0);}
    if(which==Routes) routePage=(playing()?kind:spec.kind)/12;
    a.modalScroll_=0;a.focus_=-1;a.hotspots_.clear();
}
void WorldDesk::info(Text name,Text detail,bool bad) {
    heading=std::move(name);explanation=std::move(detail);popup(bad?Error:Notice);
}
void WorldDesk::edit(Text name,Text detail,Text initial,InputHandler action) {
    pause();caption=std::move(name);hint=std::move(detail);finishEdit=std::move(action);
    a.activateInput(App::Input::WorldText,initial);
}
void WorldDesk::finishInput() {
    auto handler=finishEdit;
    const string value=a.inputValue_;
    try {a.inputError_=handler(value);}
    catch(const std::exception& e) {a.inputError_=e.what();}
    if(a.inputError_.empty()) {a.cancelInput();finishEdit={};}
}
void WorldDesk::integer(Text name,Text detail,int value,int low,int high,std::function<void(int)> action) {
    edit(std::move(name),std::move(detail),to_string(value),[low,high,action](const Text& s) {
        long long n=0;
        if(!parseInteger(s,n) || n<low || n>high) return "请输入 "+to_string(low)+" 至 "+to_string(high)+" 的整数";
        action(int(n));return Text{};
    });
}
void WorldDesk::amount(Text name,Op op,Amount initial,int target,int option) {
    auto value=world::number(world::currentUnits(w(),initial));
    value.erase(std::remove(value.begin(),value.end(),','),value.end());
    edit(name,"按总部记账货币 "+world::currency(w().spec.city,w().now).book+" 填写，最多两位小数。",value,
         [this,name,op,target,option](const Text& v) {
            Amount n=0;
            if(!world::parseAmount(v,n)) return Text("金额无效，请用数字和小数点填写");
            propose(op,world::bookUnits(w(),n),target,option,name);
            return Text{};
         });
}
void WorldDesk::preview(world::Command cmd,Text name) {
    if(showConflict()) return;
    proposed=session->preview(cmd);
    heading=name.empty()?"确认经营决定":std::move(name);
    popup(Confirm);
}
void WorldDesk::propose(Op op,Amount value,int target,int option,Text name) {
    world::Command cmd;
    cmd.op=op;cmd.value=value;cmd.site=selected;cmd.target=target;cmd.option=option;
    preview(cmd,std::move(name));
}
void WorldDesk::commit() {
    const auto op=proposed.command.op;
    string error;
    if(!session->commit(proposed,error)) {
        if(!showConflict()) info("未执行",error,true);
        return;
    }
    popup(None);feedback=proposed.effect;feedbackAt=w().now;
    if(op==Op::Accept || op==Op::Start || op==Op::Deliver || op==Op::Cancel ||
       op==Op::Mandate || op==Op::Licence || op==Op::Fix || op==Op::Collect ||
       op==Op::Position || op==Op::PositionWithReserve || op==Op::Segment || op==Op::Pass) count=0;
    if(op==Op::Accept || op==Op::Start || op==Op::Fix || op==Op::Deliver || op==Op::Mandate ||
       op==Op::Licence || op==Op::Liquidate || op==Op::Restart) {
        if(op==Op::Restart) {
            selected=1;kind=u().kind;guideRetail=false;holdings=false;
            groupPage=jobPage=holdingPage=0;
        }
        open(Today);
    }
    if(op==Op::Branch || op==Op::Acquire) select(w().sites.back().id);
    if(op==Op::Position || op==Op::PositionWithReserve) a.scroll_=0;
    if(op==Op::Joint) {holdings=true;open(Group);}
    if(op==Op::Withdraw || op==Op::Arrange || op==Op::Relocate) {
        guideRetail=false;
        if(op==Op::Relocate) select(w().primary);
        else open(Jobs);
    }
    if(world::pendingDecision(w())) review();
}
bool WorldDesk::staffRunning() const {
    if(w().bankrupt || world::overdueBalance(w()) || u().authorized!=world::ManageAll || !w().attention.empty() ||
       (guideRetail && w().days.empty())) return false;
    for(const auto& j:w().jobs) if(j.site==selected &&
        (j.stage==world::Stage::Review || j.stage==world::Stage::Overdue)) return false;
    return true;
}
void WorldDesk::recommend() {
    if(world::pendingDecision(w())) {review();return;}
    if(w().bankrupt) {popup(Routes);return;}
    if(staffRunning()) {simulate(world::nextClose(w().now));return;}
    auto cmd=world::recommended(w(),selected);
    if(cmd.op==Op::Acknowledge) simulate(world::nextDecision(w(),selected));
    else preview(cmd,world::nextStep(w(),selected));
}
string WorldDesk::title() const {
    return w().spec.name.empty()?string(world::cityName(world::mainSite(w()).city,w().now))+world::route(world::mainSite(w()).kind).business:w().spec.name;
}
string WorldDesk::locationName(int id) const {
    auto* site=world::site(w(),id);
    return site?"#"+to_string(id)+" "+world::cityName(site->city,w().now)+" · "+world::route(site->kind).business:"";
}
void WorldDesk::label(const Text& s,float x,float y,float width,int size,Color color,bool bold,Align align) {
    // Leave space between adjacent baselines at high text zoom.
    const int height=size>30?55:size>=26?39:size>=20?28:size>=16?22:20;
    const bool display=bold && size>=23 && align==Align::Left;
    size=std::min(size,height*100/a.game_->textScale);
    if(width<=0 || s.empty()) return;
    if(display) r().heading(s,x,y,width,size,color,align);
    else r().label(s,x,y,width,size,color,align,bold);
}
void WorldDesk::metric(const Text& name,const Text& value,float x,float y,float width,Color color) {
    label(name,x,y+10,width,13,Muted);
    label(value,x,y+38,width,21,color,true);
}
void WorldDesk::button(const Text& s,float x,float y,float b,float h,Action on,Style style,Icon icon,bool disabled) {
    a.button(s,x,y,b,h,std::move(on),style,icon,disabled,h<38?14:15);
}
void WorldDesk::act(const Text& s,float x,float y,float b,float h,Op op,Amount value,int target,int option,Style style,bool disabled) {
    button(s,x,y,b,h,[this,s,op,value,target,option]{propose(op,value,target,option,s);},
           style,Icon::None,disabled || (playing() && session->needsReload()));
}
void WorldDesk::choice(const std::vector<Text>& labels,int current,float x,float y,float b,
                       const std::function<void(int)>& action,float h) {
    const float step=(b+5)/float(labels.size());
    for(int i=0;i<int(labels.size());++i)
        button(labels[i],x+i*step,y,step-5,h,[i,action]{action(i);},i==current?Style::Selected:Style::Plain);
}
void WorldDesk::end(float y) {
    const float top=a.clipTop_,bottom=a.clipBottom_;
    a.finish(y+18);a.endArea(a.scroll_,a.maxScroll_);
    a.scrollbar(a.W()-10,top+8,bottom-top-16,a.scroll_,a.maxScroll_);
}
} // namespace gui
