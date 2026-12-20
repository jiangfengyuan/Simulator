#include "app.hpp"
#include "business/desk.hpp"
#include <algorithm>
#include <cmath>

namespace gui {
using namespace theme;
using std::to_string;

float App::clock() const {
    if(options_.graphicsCheck) return inspectionTime_;
    return motionEnabled()?(frameTime_%1200000)/1000.f:0.f;
}
float App::animate(Motion& track,float target,int settleMs) {
    const auto value=track.sample(target,frameTime_,motionEnabled(),settleMs);
    if(track.moving()) refreshSoon_=true;
    return value;
}
float App::margin() const {return std::max(24.f,(W()-1450.f)/2);}
void App::finish(float bottomY) {contentEnd_=std::max(contentEnd_,bottomY);}
void App::scrollArea(float start,float end,int& value) {
    clipTop_=start; clipBottom_=end;
    renderer_->clip({0,start,W(),end-start});
    renderer_->setOffsetY(-float(value));
    contentEnd_=start;
    inScroll_=true;
}
void App::endArea(int& value,int& maximum) {
    renderer_->setOffsetY(0);
    renderer_->clearClip();
    inScroll_=false;
    maximum=std::max(0,int(std::ceil(contentEnd_-clipBottom_)));
    if(value>maximum) refreshSoon_=true;
    value=std::min(value,maximum);
}
void App::scrollbar(float x,float y,float h,int value,int maximum) {
    if(maximum<=0 || h<=1) return;
    const float thumb=std::min(h,std::max(34.f,h*h/(h+maximum)));
    const float top=y+(h-thumb)*value/maximum;
    bool over=false;
    if(drawingModal_ || lastLayer_==0) {
        track_.hit={x-6,y,16,h};
        track_.thumb=thumb;track_.top=top;track_.max=maximum;
        const Point p{mouseX_,mouseY_};
        over=track_.dragging || SDL_PointInRectFloat(&p,&track_.hit);
    }
    const float width=over?8.f:4.f;
    renderer_->round(x+2-width/2,y,width,h,width/2,alpha(Muted,36));
    renderer_->round(x+2-width/2,top,width,thumb,width/2,alpha(Teal,over?237:148));
}
void App::panel(float x,float y,float w,float h,Color color,float radius) {
    radius=std::min(radius,6.f);
    renderer_->shadow(x,y,w,h,radius,12);
    renderer_->round(x,y,w,h,radius,color);
    renderer_->round(x,y,w,h,radius,alpha(Ink,34),1);
}
void App::title(const std::string& label,float x,float y,float w,Icon icon) {
    if(icon!=Icon::None) {renderer_->icon(icon,x+10,y,21,Teal);x+=30;w-=30;}
    renderer_->label(label,x,y,w,17,Ink,Align::Left,true);
}
void App::pageTitle(const std::string& name,const std::string& sub) {
    const float x=margin(),cy=(top()+body())/2+1;
    auto& r=*renderer_;
    const auto width=r.measureHeading(name,26).width;
    r.heading(name,x,cy,float(width+2),26,Pine);
    if(!sub.empty()) {
        r.rectangle(x+width+19,cy-9,1,18,alpha(Muted,90));
        r.label(sub,x+width+36,cy,W()*.43f-width-42,14,Muted,Align::Left,false,true);
    }
}
void App::badge(const std::string& txt,float x,float cy,float w,Color fg,Color bg,Icon icon) {
    auto& r=*renderer_;
    const float h=row(25);
    r.round(x,cy-h/2,w,h,5,bg);
    r.round(x,cy-h/2,w,h,5,alpha(fg,64),1);
    if(icon!=Icon::None) { r.icon(icon,x+16,cy,15,fg); x+=20;w-=20; }
    r.label(txt,x+5,cy,w-10,12,fg,Align::Center,true);
}
void App::meter(float x,float y,float w,float value,Color color,Color bg,float h) {
    renderer_->round(x,y,w,h,h/2,bg);
    if(value>0) renderer_->round(x,y,std::min(w,std::max(h,w*value)),h,h/2,color);
}
void App::valueLine(const std::string& name,const std::string& value,float x,float cy,float w,Color color,bool strong) {
    const int cap=world_?2200/game_->textScale:32;
    renderer_->label(name,x,cy,w*.47f,std::min(14,cap),Muted);
    renderer_->label(value,x+w*.48f,cy,w*.52f,std::min(strong?18:15,cap),color,Align::Right,strong);
}

// Each visible control and its hit rectangle share the same layout, scroll transform and modal layer.
bool App::Hotspot::overObject(Point p) const {
    if(linked.w<=0 || !SDL_PointInRectFloat(&p,&linked)) return false;
    // Cut the four empty corners from the projected building's bounding box.
    // The same diamond caps work at every camera scale and window aspect.
    const float inset=std::abs((p.x-linked.x)*2/linked.w-1)*cap;
    return p.y>=linked.y+inset && p.y<=linked.y+linked.h-inset;
}

bool App::hot(const std::string& name,Rect rect,Action action,bool disabled,Rect linked,float cap) {
    if(!drawingModal_ && lastLayer_>0) return false;
    if(rect.w<=0 || rect.h<=0) return false;
    rect.y+=renderer_->offsetY();
    const int index=int(hotspots_.size());
    if(linked.h>0) linked.y+=renderer_->offsetY();
    hotspots_.push_back({rect,std::move(action),name,disabled,inScroll_,linked,false,cap});
    const Point p{mouseX_,mouseY_};
    if(inScroll_) finish(rect.y+rect.h-renderer_->offsetY()+5);
    const bool hit=SDL_PointInRectFloat(&p,&rect) ||
        (mouseX_<mapWidth() && mouseY_>=top() && mouseY_<bottom() && hotspots_.back().overObject(p));
    if(!disabled && (!inScroll_ || (mouseY_>=clipTop_ && mouseY_<clipBottom_)) && hit) {
        hover_=index;
        return true;
    }
    return !disabled && index==focus_;
}

void App::button(const std::string& label,float x,float y,float w,float h,Action action,
                 Style style,Icon icon,bool disabled,int size) {
    const bool over=hot(label,{x,y,w,h},std::move(action),disabled);
    if(world_) {
        // Bound the type by the key height, including the 200% text preset.
        // Narrow transport keys should not shrink just their longest label.
        const float limit=w<=48?16.f:std::min(24.f,h*.53f);
        size=std::min(size,int(limit*100/game_->textScale));
    }
    Color fg=Ink,bg=over?Foam:White,edge=over?Teal:rgb(178,181,163);
    switch(style) {
        case Style::Primary: fg=White;bg=over?Pine:Teal;edge=bg;break;
        case Style::Dark: fg=White;bg=over?Pine:Navy;edge=bg;break;
        case Style::Gold: fg=Night;bg=over?Honey:Gold;edge=bg;break;
        case Style::Ghost: fg=Teal;bg=over?Foam:alpha(White,0);edge=bg;break;
        case Style::Glass: fg=White;bg=over?alpha(Teal,225):alpha(Night,185);edge=alpha(White,over?155:75);break;
        case Style::Selected: fg=Pine;bg=Foam;edge=Teal;break;
        case Style::Danger: fg=Warn;bg=over?Peach:Paper;edge=alpha(Warn,120);break;
        case Style::Quiet: fg=over?Gold:White;bg=alpha(White,over?28:0);edge=alpha(White,0);break;
        default: break;
    }
    if(disabled) {
        if(style==Style::Glass || style==Style::Quiet) {
            bg=alpha(Night,74);fg=alpha(Dim,190);edge=alpha(Dim,64);
        } else {bg=rgb(232,234,227);fg=rgb(97,111,104);edge=rgb(214,218,210);}
    }
    auto& r=*renderer_;
    const int index=int(hotspots_.size())-1;
    const bool pressed=over && pressedControl_>=0 && pressedControl_==index;
    // Keep the full hit target stable even while the face of the key moves.
    if(pressed && (animatedControl_!=index || animatedName_!=label)) {
        animatedControl_=index;animatedName_=label;
        pressMotion_.reset();
        animate(pressMotion_,0);
    }
    if(index>=0 && index==animatedControl_ && animatedName_==label) {
        const float depth=animate(pressMotion_,pressed?1.f:0.f,170);
        if(!pressed && !pressMotion_.moving()) animatedControl_=-1;
        if(motionEnabled()) {
            const float inset=std::min(3.f,w*.014f)*depth;
            x+=inset;w-=2*inset;y+=1.5f*depth;h-=2*depth;
        }
    }
    const float radius=std::min(6.f,h*.24f);
    if(bg.a) r.round(x,y,w,h,radius,bg);
    if(edge.a) r.round(x,y,w,h,radius,edge,1.15f);
    if((style==Style::Gold || style==Style::Primary) && !disabled)
        r.rectangle(x+6,y+1,w-12,1,alpha(White,style==Style::Gold?140:49));
    if(pressed) {
        r.round(x,y,w,h,radius,alpha(Night,36));
    }
    const float is=icon==Icon::None?0:std::min(h*.55f,float(size+4)), pad=is?8.f:0;
    const bool bold=style==Style::Gold || style==Style::Primary || style==Style::Dark || style==Style::Selected;
    const float tw=std::min(w-16-is-pad,float(r.measure(label,size,0,bold).width+1));
    const float start=x+(w-is-pad-tw)/2;
    if(is) r.icon(icon,start+is/2,y+h/2,is,fg);
    r.label(label,start+is+pad,y+h/2,tw,size,fg,Align::Center,bold);
}
void App::iconButton(Icon icon,const std::string& label,float x,float y,float d,Action action,Style style,bool disabled) {
    const auto count=hotspots_.size();
    const bool over=hot(label,{x,y,d,d},std::move(action),disabled);
    if(hotspots_.size()>count) hotspots_.back().tooltip=true;
    bool dark=style==Style::Quiet || style==Style::Glass;
    Color fg=dark?(over?Gold:White):(over?Teal:Ink);
    auto& r=*renderer_;
    if(style==Style::Glass) r.round(x,y,d,d,d/2,alpha(Night,over?236:192));
    if(style==Style::Gold) r.round(x,y,d,d,d/2,over?Honey:Gold);
    if(style==Style::Plain || style==Style::Glass)
        r.round(x,y,d,d,style==Style::Plain?9.f:d/2,dark?alpha(White,85):Line,1.2f);
    if(over && style!=Style::Gold) r.round(x,y,d,d,style==Style::Glass?d/2:9,dark?alpha(White,22):Foam);
    r.icon(icon,x+d/2,y+d/2,d*.54f,disabled?alpha(fg,80):fg);
}
void App::field(const std::string& label,Input input,const std::string& value,float x,float y,float w) {
    auto& r=*renderer_;
    float h=row(39),cy=y+row(27)+h/2;
    r.label(label,x,y+row(10),w,13,Muted);
    const bool over=hot(label,{x,cy-h/2,w,h},[this,input,value]{activateInput(input,value);});
    r.round(x,cy-h/2,w,h,8,White);
    r.round(x,cy-h/2,w,h,8,over?Teal:rgb(192,209,203),1.3f);
    const bool money=input==Input::Amount || input==Input::PolicyLimit || input==Input::PolicyReserve;
    std::string display=value;
    if(money && !value.empty()) {
        const size_t sign=value.front()=='-'?1:0;
        for(size_t pos=value.size();pos>sign+3;pos-=3) display.insert(pos-3,",");
    }
    r.label(display.empty()?"未填写":display,x+12,cy,w-42,15,value.empty()?Muted:Ink,
            money?Align::Right:Align::Left,false,!money);
    r.icon(Icon::Pencil,x+w-18,cy,15,over?Teal:Muted);
}
void App::stepper(const std::string& label,Input input,int value,int lo,int hi,int step,float x,float y,
                  float w,const std::string& unit,std::function<void(int)> set) {
    auto& r=*renderer_;
    float h=row(38),cy=y+row(27)+h/2,d=std::min(h,w*.25f);
    r.label(label,x,y+row(10),w,13,Muted);
    r.round(x,cy-h/2,w,h,8,White);r.round(x,cy-h/2,w,h,8,rgb(193,208,202),1.15f);
    iconButton(Icon::Minus,"减少"+label,x,cy-d/2,d,[=]{set(std::max(lo,value-step));},Style::Ghost,value<=lo);
    const bool over=hot(label,{x+d,cy-h/2,w-2*d,h},[this,input,value]{activateInput(input,to_string(value));});
    r.label(to_string(value)+unit,x+d,cy,w-2*d,16,over?Teal:Ink,Align::Center,true);
    iconButton(Icon::Plus,"增加"+label,x+w-d,cy-d/2,d,[=]{set(std::min(hi,value+step));},Style::Ghost,value>=hi);
}
void App::tabs(const std::vector<std::string>& items,int& selected,float x,float y,float w,float h) {
    auto& r=*renderer_;
    r.round(x,y,w,h,7,rgb(221,224,210));
    const float cell=(w-8)/items.size();
    for(int i=0;i<int(items.size());++i) {
        float a=x+4+cell*i;
        const bool on=i==selected;
        bool over=hot(items[i],{a,y+3,cell,h-6},[this,&selected,i]{selected=i;scroll_=0;});
        if(on || over) r.round(a,y+4,cell,h-8,5,on?Deep:White);
        r.label(items[i],a+7,y+h/2,cell-14,14,on?White:over?Teal:Ink,Align::Center,on);
    }
}
void App::pageTabs(const std::vector<std::string>& items,int& selected,float width) {
    const float w=std::min(W()*.5f,width*(big()?1.28f:1.f)),h=row(42);
    tabs(items,selected,W()-margin()-w,(top()+body()-h)/2,w,h);
}
void App::toggle(const std::string& label,bool on,float x,float cy,float w,Action action,bool disabled) {
    auto& r=*renderer_;
    bool over=hot(label,{x,cy-row(18),w,row(36)},std::move(action),disabled);
    r.label(label,x,cy,w-52,14,disabled?Muted:over?Teal:Ink);
    r.round(x+w-40,cy-11,40,22,11,disabled?Line:on?Teal:rgb(155,171,170));
    r.dot(x+w-(on?11:29),cy,8,White);
}

void App::topBar() {
    auto& r=*renderer_;
    const float h=top(),cy=h/2;
    r.gradient(0,0,W(),h,Navy,Night,true);
    r.rectangle(0,h-1,W(),1,alpha(Gold,130));
    const bool back=hot("游戏菜单",{10,9,65,h-18},[this]{showDialog(Dialog::Pause);});
    r.icon(Icon::Sail,42,cy-1,39,back?Honey:Gold);
    r.rectangle(80,cy-18,1,36,alpha(White,48));
    const bool compact=W()<1180.f;
    const float actionW=compact?133.f:big()?166.f:151.f,weekW=compact?123.f:big()?152.f:142.f;
    const float right=W()-22-actionW, timeX=right-weekW;
    const float left=98,companyW=std::min(318.f,W()*(compact?.18f:.192f));
    const auto* c=game_->company(game_->selectedCompany);
    const bool over=hot("选择公司",{left-7,8,companyW,h-16},[this]{showDialog(Dialog::Companies);});
    if(over) r.round(left-7,8,companyW,h-16,8,alpha(White,18));
    const auto company=c->name.empty()?sim::industryProfile(c->sector).name:c->name;
    const auto sub=std::string(c->id==1?"总部":"业务 "+to_string(c->id))+"   /   "+orgName(c->org);
    r.label(company,left,cy-row(10),companyW-42,17,White,Align::Left,true,true);
    r.label(sub,left,cy+row(14),companyW-42,13,Dim,Align::Left,false,true);
    r.icon(Icon::Down,left+companyW-25,cy,17,over?Gold:Dim);
    float x=left+companyW+10,cell=(timeX-x)/3;
    const Icon glyphs[]={Icon::Wallet,Icon::In,Icon::Bills};
    const std::string names[]={"集团现金","业务应收","已承诺付款"};
    const Money values[]={desk_.groupCash,desk_.receivable,desk_.committed};
    const Color colors[]={Gold,Mint,Honey};
    for(int i=0;i<3;++i) {
        bool hovered=hot(names[i],{x,8,cell,h-16},[this,i]{navigate(Page::Finance,i==0?0:1);});
        if(hovered) r.round(x,8,cell,h-16,8,alpha(White,18));
        r.icon(glyphs[i],x+12,cy-row(13),16,colors[i]);
        r.label(names[i],x+26,cy-row(13),cell-36,13,Dim);
        if(i) r.rectangle(x-5,cy-14,1,28,alpha(White,31));
        r.label(cash(values[i]),x+4,cy+row(10),cell-20,cell<141?17:20,values[i]<0?Coral:White,Align::Left,true);
        x+=cell;
    }
    bool info=hot("挑战与进度",{timeX,7,weekW-8,h-14},[this]{navigate(Page::Reports,1);});
    r.rectangle(timeX,cy-18,1,36,alpha(White,48));
    const auto& s=game_->state();
    const auto& p=desk_.challenge;
    const bool challengeMode=s.mode==sim::Mode::Challenge;
    const int time=s.week-(s.ended?1:0);
    r.label(challengeMode?"第 "+to_string(time)+" / "+to_string(p.deadline)+" 周":week(time),timeX+16,cy-row(10),weekW-34,16,info?Gold:White,Align::Center,true);
    if(challengeMode) meter(timeX+18,cy+14,weekW-38,float(time)/p.deadline,Gold,alpha(White,45),5);
    else r.label(modeName(s.mode),timeX+16,cy+row(14),weekW-34,12,Mint,Align::Center);
    button(s.ended?"查看结果":"结算本周",right,cy-23,actionW,46,[this]{
        showDialog(game_->state().ended?Dialog::Result:Dialog::Settle);
    },Style::Gold,s.ended?Icon::Flag:Icon::Fast,false,16);
}

void App::navBar() {
    auto& r=*renderer_;
    const float h=H()-bottom(),cy=bottom()+h/2;
    r.rectangle(0,bottom(),W(),h,Night);
    r.rectangle(0,bottom(),W(),1,alpha(White,42));
    struct Item { Page page; Icon icon; const char* label; const char* key; };
    static const Item items[]={{Page::Dashboard,Icon::Buildings,"园区","F1"},{Page::Dashboard,Icon::Screen,"经营终端","F2"},
        {Page::Orders,Icon::Folder,"订单","F7"},{Page::Finance,Icon::Wallet,"资金","F8"},
        {Page::Manager,Icon::People,"经理","F3"},{Page::Group,Icon::Buildings,"集团","F4"},
        {Page::Reports,Icon::Report,"周报","F5"},{Page::Sandbox,Icon::Lab,"沙盒","F6"}};
    const float dx=std::min(155.f,(W()-212)/8),left=(W()-8*dx)/2;
    iconButton(Icon::List,"游戏菜单",16,cy-21,42,[this]{showDialog(Dialog::Pause);},Style::Quiet);
#ifdef __APPLE__
    const char* findLabel="快速前往   Cmd + K";
#else
    const char* findLabel="快速前往   Ctrl + K";
#endif
    iconButton(Icon::Search,findLabel,62,cy-21,42,[this]{openFinder();},Style::Quiet);
    iconButton(Icon::Help,"经营指南   F12",W()-104,cy-21,42,[this]{showDialog(Dialog::Help);},Style::Quiet);
    iconButton(Icon::Gear,"显示设置",W()-58,cy-21,42,[this]{showDialog(Dialog::Settings);},Style::Quiet);
    for(int i=0;i<8;++i) {
        const auto& it=items[i];
        const bool on=game_->page==it.page && (i>1 || game_->view==(i==0?View::Office:View::Terminal));
        const float x=left+i*dx,mid=x+dx/2;
        bool over=hot(it.label,{x,bottom()+2,dx,h-2},[this,i]{
            if(i==0) {
                if(game_->page==Page::Dashboard && game_->view==View::Office) place(Place::Campus);
                else setView(View::Office);
            }
            else if(i==1) setView(View::Terminal);
            else navigate(items[i].page);
        });
        if(on || over) {
            r.gradient(x+4,bottom(),dx-8,h,alpha(on?Gold:Mint,on?38:25),alpha(White,1));
            r.round(mid-27,bottom()+1,54,3,1.5f,on?Gold:Mint);
        }
        Color fg=on?Gold:over?White:rgb(203,220,218);
        r.icon(it.icon,mid,cy-(big()?15:12),23,fg);
        r.label(it.label,x+4,cy+row(15),dx-8,15,fg,Align::Center,on);
        if(!big()) r.label(it.key,mid+18,cy-17,22,11,on?Honey:Dim);
        if((i==4 && !desk_.proposals.empty() && !game_->company(game_->selectedCompany)->approved &&
           !game_->company(game_->selectedCompany)->dismissed && desk_.proposals.front().needsApproval) ||
           (i==3 && desk_.committed>desk_.wallet)) r.dot(mid-16,cy-21,4,Coral);
    }
}

void App::toast() {
    if(noticeId_!=game_->notification()) {
        noticeId_=game_->notification();
        noticeTime_=SDL_GetTicks();
    }
    if(!noticeTime_ || game_->message().empty() || game_->pending() || input_!=Input::None || home_) return;
    bool bad=game_->messageIsError();
    if(SDL_GetTicks()-noticeTime_>(bad?6000u:2400u) || (acceptance_ && !bad)) return;
    if(dialog_!=Dialog::None && !bad) return;
    auto& r=*renderer_;
    const auto& msg=game_->message();
    const float width=std::min(W()-80.f,float(r.measure(msg,14).width+82));
    float y=dialog_==Dialog::None?bottom()-row(57):14;
    r.shadow((W()-width)/2,y,width,row(42),12);
    r.round((W()-width)/2,y,width,row(42),12,bad?Warn:Pine);
    r.icon(bad?Icon::Alert:Icon::Check,(W()-width)/2+24,y+row(21),18,bad?White:Mint);
    r.label(msg,(W()-width)/2+48,y+row(21),width-66,14,White,Align::Center);
}

void App::frame() {
    refreshSoon_=false;
    frameTime_=previewTime_?previewTime_:SDL_GetTicks();
#ifdef __APPLE__
    reduceMotion_=desktop_ && desktop_->reducedMotion();
#endif
    auto& r=*renderer_;
    r.beginFrame();
    surface_->begin(game_->graphics,world_?world_->week():game_->loaded()?game_->state().week:1,rgb(236,240,235));
    hotspots_.clear(); hover_=-1;track_.max=0;
    const int layer=input_!=Input::None?200+int(input_):game_->pending()?100:
        dialog_!=Dialog::None?int(dialog_):world_?world_->overlay():0;
    const bool returning=lastLayer_>0 && layer==0;
    if(layer!=lastLayer_ || game_->page!=lastPage_ || game_->view!=lastView_) {
        animatedControl_=-1;
        cancelPointer();
        focus_=-1; modalScroll_=maxModalScroll_=0;
        if(game_->page!=lastPage_ || game_->view!=lastView_) scroll_=0;
        lastLayer_=layer; lastPage_=game_->page; lastView_=game_->view;
    }
    bool startup=home_ || !game_->loaded() || game_->page==Page::Industries;
    if(game_->loaded() && (game_->savePath()!=deskFile_ || game_->selectedCompany!=desk_.company ||
                            game_->state().revision!=desk_.revision)) {
        const bool reset=game_->savePath()!=deskFile_ || game_->state().revision!=desk_.revision;
        deskFile_=game_->savePath();
        desk_=game_->desk();
        for(auto& offer:baseOffers_) offer.reset();
        if(reset) {
            risk_=desk_.thisWeek.risk;
            contractOrder_.clear();
            contractDetail_={};
            comparisonHistory_={};
            fetchedReport_=fetchedLedger_=-1;
            reportPage_=ledgerPage_=0;
            origin_={}; originError_.clear();
            game_->session().origin(origin_,originError_);
        }
    }
    drawingModal_=false;
    if(dialog_==Dialog::Settings && editor_.stage==gfx::DisplayEditor::Stage::Inspect) {
        r.rectangle(0,0,W(),H(),Night);
    } else if(world_) world_->render();
    else if(home_) harbor();
    else if(startup) industryPage();
    else {
        const bool room=game_->page==Page::Dashboard && game_->view==View::Office;
        if(room) spatialView();
        else {
            r.gradient(0,top(),W(),bottom()-top(),rgb(234,234,219),rgb(245,241,226));
            scrollArea(top(),bottom(),scroll_);
            switch(game_->page) {
                case Page::Dashboard:terminalDashboard();break;
                case Page::Orders:ordersPage();break;
                case Page::Manager:managerPage();break;
                case Page::Group:groupPage();break;
                case Page::Reports:reportsPage();break;
                case Page::Sandbox:sandboxPage();break;
                case Page::Finance:financePage();break;
                case Page::Industries:break;
            }
            endArea(scroll_,maxScroll_);
            scrollbar(W()-10,top()+12,bottom()-top()-24,scroll_,maxScroll_);
        }
        topBar();navBar();
    }
    if(layer) {
        drawingModal_=true;
        r.rectangle(0,0,W(),H(),rgb(4,22,30,159));
        if(input_==Input::Find) finderDialog();
        else if(input_!=Input::None) inputDialog();
        else if(game_->pending()) pendingDialog();
        else if(world_ && dialog_==Dialog::None) world_->modal();
        else dialog();
    }
    if(track_.max==0) track_.dragging=false;
    if(returning && returnFocus_.index>=0) {
        const auto& saved=returnFocus_;
        if(saved.page==game_->page && saved.view==game_->view && saved.home==home_ &&
           saved.index<int(hotspots_.size()) && !hotspots_[saved.index].disabled &&
           hotspots_[saved.index].label==saved.label) focusControl(saved.index);
        returnFocus_={};
    }
    if(focus_>=int(hotspots_.size()) || (focus_>=0 && hotspots_[focus_].disabled)) focus_=-1;
    if(focus_>=0 && focus_<int(hotspots_.size())) {
        auto& h=hotspots_[focus_];const auto rect=h.rect;
        if(h.scrollable) r.clip({0,clipTop_,W(),clipBottom_-clipTop_});
        r.round(rect.x-3,rect.y-3,rect.w+6,rect.h+6,10,Night,4);
        r.round(rect.x-3,rect.y-3,rect.w+6,rect.h+6,10,Gold,2.5f);
        if(h.scrollable) r.clearClip();
    }
    const auto tip=focus_>=0?focus_:hover_;
    if(tip>=0 && tip<int(hotspots_.size()) && hotspots_[tip].tooltip && !panning_) {
        const auto& item=hotspots_[tip];
        const auto& q=item.rect;
        const auto size=r.measure(item.label,13);
        const float w=float(size.width)+24,h=float(size.height)+13;
        const float x=std::max(8.f,std::min(W()-w-8,q.x+(q.w-w)/2));
        const float y=q.y>h+12?q.y-h-8:q.y+q.h+8;
        r.round(x,y,w,h,7,alpha(Night,243));
        r.label(item.label,x+8,y+h/2,w-16,13,White,Align::Center);
    }
    const Point pointer{mouseX_,mouseY_};
    bool hand=hover_>=0 || (track_.max>0 && (track_.dragging || SDL_PointInRectFloat(&pointer,&track_.hit)));
    const bool field=input_!=Input::None && SDL_PointInRectFloat(&pointer,&inputBox_);
    auto* cursor=field && beam_?beam_:hand && pointer_?pointer_:SDL_GetDefaultCursor();
    if(cursor && cursor!=SDL_GetCursor()) SDL_SetCursor(cursor);
    if(stats_ && !layer) telemetryPanel();
    toast();
}
} // namespace gui
