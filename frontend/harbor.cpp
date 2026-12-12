#include "app.hpp"
#include <algorithm>
#include <cmath>

namespace gui {
using namespace theme;
using std::to_string;

void App::scanSlots() {
    slots_.clear(); slotError_.clear();
    int count=0;
    const auto& dir=game_->directory();
    char** names=SDL_GlobDirectory(dir.empty()?".":dir.c_str(),"gui-*.sqlite3",0,&count);
    if(!names) {slotError_="无法读取存档目录";return;}
    for(int i=0;i<count;++i) {
        const std::string file=names[i];
        const auto name=guiSlot(file);
        SDL_PathInfo info{};
        if(!name.empty() && SDL_GetPathInfo(game_->branchPath(name).c_str(),&info) && info.type==SDL_PATHTYPE_FILE)
            slots_.push_back({name,info.modify_time});
    }
    SDL_free(names);
    std::sort(slots_.begin(),slots_.end(),[](const Slot& a,const Slot& b) {
        return a.modified==b.modified?a.name<b.name:a.modified>b.modified;
    });
}
void App::pickSlot(const std::string& path) {
    Options opts=options_;
    opts.savePath=path;
    auto base=fileName(path);
    opts.slot=guiSlot(base);
    if(opts.slot.empty()) opts.slot=base;
    auto next=std::unique_ptr<Game>(new Game(opts));
    std::string err;
    if(!next->open(err)) {
        slotError_="无法打开 "+base+"    "+err;
        game_->notify(slotError_,true);
        return;
    }
    home_=false;
    game_=std::move(next);
    afterLoad();
}

void App::goHome() {
    home_=true;
    if(game_->loaded()) game_->page=Page::Dashboard;
    showDialog(Dialog::None);scroll_=0;
    scanSlots();
}

void App::newGame() {
    home_=false;
    dialog_=Dialog::None;
    founder_.clear();slotError_.clear();compared_.clear();industryFilter_=0;
    newSlot_="main";
    for(int i=2;exists(game_->branchPath(newSlot_));++i) newSlot_="company-"+to_string(i);
    game_->selectedSector="retail";
    navigate(Page::Industries);
}

void App::createCompany() {
    auto opts=options_;
    opts.slot=newSlot_;
    const bool custom=!game_->loaded() && !options_.savePath.empty() && !acceptance_ && newSlot_==options_.slot;
    opts.savePath=custom?options_.savePath:game_->branchPath(newSlot_);
    auto next=std::unique_ptr<Game>(new Game(opts));
    std::string err;
    if(!validSlot(newSlot_) || exists(opts.savePath)) {
        game_->notify("存档名已使用，请更换名称",true);return;
    }
    if(!next->create(game_->selectedSector,err)) {game_->notify(err,true);return;}
    game_=std::move(next);
    afterLoad();
    if(!founder_.empty() && !game_->setCompanyName(1,founder_)) return;
    noticeId_=game_->notification();
}

void App::sparkles(float x,float y,float w,float h) {
    if(!game_->motion) return;
    auto& r=*renderer_;
    const float t=clock();
    for(int i=0;i<38;++i) {
        const float a=std::sin(i*4.42f+t*(1.45f+i%4*.26f));
        if(a<.58f) continue;
        const float xx=x+w*((131*i+21)%401)/401.f,yy=y+h*((71*i+123)%389)/389.f;
        const float b=(a-.58f)*2.3f;
        r.line(xx-3*b,yy,xx+3*b,yy,alpha(White,int(210*b)),1.5f);
        if(i%4==0) r.line(xx,yy-3*b,xx,yy+3*b,alpha(Honey,int(240*b)));
    }
}

void App::harbor() {
    auto& r=*renderer_;
    r.harbor({0,0,W(),H()},clock());
    r.gradient(0,0,W()*.56f,H(),rgb(4,27,38,219),rgb(5,37,48,0),true);
    r.gradient(0,H()*.74f,W(),H()*.26f,alpha(Night,0),alpha(Night,147));
    sparkles(W()*.39f,H()*.56f,W()*.25f,H()*.1f);
    const float w=std::min(W()*.293f,H()*.535f), x=W()*.074f,center=x+w/2;
    const float th=w*.432f;
    const float y=std::max(45.f,H()*.47f-(th+284)*.5f);
    r.wordmark({x-8,y,w+16,(w+16)*.431f});
    const float sub=y+th+36;
    r.rectangle(x+18,sub,w*.19f,1,alpha(Honey,150));
    r.rectangle(x+w-18-w*.19f,sub,w*.19f,1,alpha(Honey,150));
    r.label("企 业 经 营 模 拟",x+w*.21f,sub,w*.58f,18,Honey,Align::Center,true);

    const bool loaded=game_->loaded();
    const float buttonW=w*.87f,bx=center-buttonW/2;
    float by=sub+44;
    auto choice=[&](const std::string& name,Icon icon,bool on,Action fn) {
        const bool over=hot(name,{bx,by,buttonW,55},std::move(fn));
        const float left=bx+(over&&game_->motion?4.f:0.f);
        r.shadow(left,by,buttonW,55,12,on?48:22);
        r.round(left,by,buttonW,55,12,on?(over?Honey:Gold):(over?alpha(Pine,240):alpha(Navy,202)));
        r.round(left,by,buttonW,55,12,on?Honey:alpha(White,100),1.2f);
        r.icon(icon,left+32,by+27,23,on?Night:Honey);
        r.label(name,left+64,by+27,buttonW-128,19,on?Night:White,Align::Center,true);
        r.icon(Icon::Right,left+buttonW-28,by+27,18,on?Navy:Dim);
        by+=68;
    };
    if(loaded) {
        choice("继续经营",Icon::Play,true,[this]{
            home_=false; navigate(Page::Dashboard);
            if(game_->state().ended) showDialog(Dialog::Result);
        });
        r.label(game_->companyName(1)+"   ·   "+week(game_->state().week),bx,by+3,buttonW,13,White,Align::Center,false,true);
        by+=29;
    }
    choice("创办企业",Icon::Briefcase,!loaded,[this]{newGame();});
    choice("读取存档",Icon::Archive,false,[this]{showDialog(Dialog::Slots);});
    if(!slotError_.empty()) r.label(slotError_,bx,by+12,buttonW,13,Coral,Align::Center,false,true);
    iconButton(Icon::Help,"经营指南",W()-132,26,44,[this]{showDialog(Dialog::Help);},Style::Glass);
    iconButton(Icon::Gear,"游戏设置",W()-76,26,44,[this]{showDialog(Dialog::Settings);},Style::Glass);
    iconButton(Icon::Exit,"退出游戏",26,H()-66,42,[this]{showDialog(Dialog::Exit);},Style::Quiet);
    r.label("SIMULATOR   /   "+std::string(SIMULATOR_VERSION),78,H()-44,220,12,alpha(White,204));
    r.icon(Icon::Pin,W()-141,H()-43,18,Honey);
    r.label("鹭湾市",W()-121,H()-43,85,14,White,Align::Center,true);
}

void App::slotDialog() {
    const auto a=modal(660,562,"读取存档",Icon::Archive);
    auto& r=*renderer_;
    const float x=a.x+26,w=a.w-52,by=a.y+a.h-76;
    r.label("按最近保存时间排列",x,a.y+90,w,14,Muted);
    scrollArea(a.y+113,by-14,modalScroll_);
    float y=a.y+116;
    if(slots_.empty()) r.label("这个目录里还没有游戏存档",x,y+45,w,16,Muted,Align::Center);
    for(const auto& item:slots_) {
        const auto path=game_->branchPath(item.name);
        bool current=game_->loaded() && path==game_->savePath();
        const bool hovered=hot("读取 "+item.name,{x,y,w,row(59)},[this,path]{pickSlot(path);});
        r.round(x,y,w,row(59),9,hovered?Foam:current?Cream:Linen);
        float cy=y+row(29);
        r.icon(Icon::Save,x+26,cy,22,Teal);
        r.label(item.name,x+52,cy,w-215,16,Ink,Align::Left,true,true);
        if(current) badge("当前存档",x+w-155,cy,104,Brass,Cream);
        r.icon(Icon::Right,x+w-26,cy,20,Teal);
        y+=row(66);
    }
    finish(y);
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+9,a.y+114,by-a.y-132,modalScroll_,maxModalScroll_);
    button("导入副本…",x,by+6,164,44,[this]{chooseImport();},Style::Plain,Icon::Archive,!!selection_);
    r.label(slotError_.empty()?"关闭源存档后导入，保留原件":slotError_,x+174,by+28,w-358,13,
            slotError_.empty()?Muted:Warn,Align::Center,false,true);
    button("创办企业",x+w-174,by+6,174,44,[this]{newGame();},Style::Primary,Icon::Plus);
}

void App::industryPage() {
    auto& r=*renderer_;
    r.harbor({0,0,W(),H()},clock());
    r.rectangle(0,0,W(),H(),alpha(Night,182));
    r.gradient(0,0,W(),H()/2,alpha(Navy,195),alpha(Navy,8));
    const float gap=19, x=margin(), w=W()-2*x, heroW=w*.37f;
    const float left=w-gap-heroW, right=x+left+gap;
    iconButton(Icon::Left,"返回主菜单",x,22,44,[this]{goHome();},Style::Glass);
    r.label("选择创业行业",x+61,43,267,26,White,Align::Left,true);
    r.label("启动资金  ¥120,000     /     26 周经营挑战",x+left*.42f,44,left*.58f,15,Honey,Align::Right,true);
    button("经营指南",W()-x-134,23,134,42,[this]{showDialog(Dialog::Help);},Style::Glass,Icon::Help);
    const float y=88,h=H()-y-24;
    panel(x,y,left,h);
    const float tabsH=row(41),ty=y+15;
    tabs({"全部 22","库存","设备","工时"},industryFilter_,x+16,ty,left-32,tabsH);
    const float listTop=ty+tabsH+14,base=y+h-row(68);
    const int cols=big()||left<660?2:3;
    const float cell=(left-24)/cols,dy=std::max(row(53),(base-listTop-5)/8);
    int count=0;
    scrollArea(listTop,base-1,scroll_);
    const auto& sectors=sim::sectors();
    for(int i=0;i<int(sectors.size());++i) {
        const auto& s=sectors[i];
        if(industryFilter_ && int(group::resourceType(s.id))!=industryFilter_-1) continue;
        const float xx=x+16+cell*(count%cols),yy=listTop+dy*(count/cols)+2,cw=cell-8,ch=dy-7;
        ++count;
        const bool selected=s.id==game_->selectedSector;
        const bool hovered=hot(s.name,{xx,yy,cw,ch},[this,id=s.id]{game_->selectedSector=id;});
        r.round(xx,yy,cw,ch,9,selected?Pine:hovered?Foam:Linen);
        const int index=sectorIndex(s.id);
        const float size=std::min(40.f,ch-8);
        r.sectorArt(index,{xx+5,yy+(ch-size)/2,size,size},6);
        r.label(s.name,xx+size+16,yy+ch/2,cw-size-40,14,selected?White:Ink,Align::Left,selected);
        if(std::find(compared_.begin(),compared_.end(),i)!=compared_.end())
            r.icon(Icon::Check,xx+cw-15,yy+ch/2,15,selected?Gold:Teal);
        else if(selected) r.icon(Icon::Right,xx+cw-14,yy+ch/2,15,Gold);
    }
    finish(listTop+dy*((count+cols-1)/cols));
    endArea(scroll_,maxScroll_);
    scrollbar(x+left-9,listTop,base-listTop-3,scroll_,maxScroll_);
    const auto& id=game_->selectedSector;
    const int chosen=int(std::find_if(sectors.begin(),sectors.end(),[&](const sim::Sector& s){return s.id==id;})-sectors.begin());
    const bool compared=std::find(compared_.begin(),compared_.end(),chosen)!=compared_.end();
    const float bh=row(39),by=base+(row(68)-bh)/2;
    r.rectangle(x+16,base,left-32,1,Line);
    button(compared?"移出对比":"加入对比",x+16,by,148,bh,[this,chosen]{
        auto it=std::find(compared_.begin(),compared_.end(),chosen);
        if(it!=compared_.end()) compared_.erase(it);
        else if(compared_.size()<3) compared_.push_back(chosen);
    },Style::Plain,compared?Icon::Minus:Icon::Plus,!compared && compared_.size()>=3);
    for(int i=0;i<int(compared_.size());++i) {
        const auto chosenId=sectors[compared_[i]].id;
        const float a=x+179+i*44;
        bool over=hot("查看"+sectors[compared_[i]].name,{a,by,38,bh},[this,chosenId]{game_->selectedSector=chosenId;});
        r.sectorArt(sectorIndex(chosenId),{a,by+bh/2-17,34,34},7);
        if(over || id==chosenId) r.round(a-2,by+bh/2-19,38,38,9,Teal,2);
    }
    button("对比行业  "+to_string(compared_.size())+"/3",x+left-182,by,166,bh,[this]{showDialog(Dialog::Compare);},Style::Primary,Icon::Balance,compared_.size()<2);

    panel(right,y,heroW,h);
    const float hx=right+20,hw=heroW-40;
    const float artH=std::max(99.f,std::min(h*.34f,h-(big()?425.f:366.f)));
    r.sectorArt(sectorIndex(id),{right+5,y+5,heroW-10,artH},10);
    const auto p=sim::industryProfile(id);
    const auto q=sim::firstWeekQuote(id);
    const auto resource=group::resourceType(id);
    float bodyY=y+artH+5;
    const float actionY=y+h-17-row(47),fieldY=actionY-row(69);
    const float available=fieldY-bodyY;
    r.label(p.name,hx,bodyY+available*.13f,hw-101,21,Ink,Align::Left,true);
    badge(resourceName(resource)+"型",right+heroW-114,bodyY+available*.13f,94,Teal,Foam);
    r.label("首周普通单    /    "+p.contract,hx,bodyY+available*.275f,hw,14,Muted);
    valueLine("签约垫付",cash(q.outlay),hx,bodyY+available*.435f,hw);
    valueLine("签后现金",cash(q.cashAfterSigning),hx,bodyY+available*.57f,hw);
    valueLine(week(q.dueWeek)+"收款",cash(q.receivable),hx,bodyY+available*.705f,hw,Teal);
    r.rectangle(hx,bodyY+available*.80f,hw,1,Line);
    valueLine("首周期末预计",cash(q.cashAfterSettlement),hx,bodyY+available*.9f,hw,Teal,true);
    const float fw=hw*.55f;
    if(hot("公司名称",{hx,fieldY,fw,row(49)},[this]{activateInput(Input::Founder,founder_);}))
        r.round(hx,fieldY,fw,row(49),6,Foam);
    r.icon(Icon::Pencil,hx+11,fieldY+row(25),17,Teal);
    r.label(founder_.empty()?"自定义公司名":founder_,hx+28,fieldY+row(25),fw-32,14,Teal,Align::Left,false,true);
    const bool custom=!game_->loaded() && !options_.savePath.empty() && !acceptance_ && newSlot_==options_.slot;
    if(hot("存档名称",{hx+fw,fieldY,hw-fw,row(49)},[this]{activateInput(Input::NewSlot,newSlot_);},custom))
        r.round(hx+fw,fieldY,hw-fw,row(49),6,Foam);
    r.label("存档  "+(custom?fileName(options_.savePath):newSlot_),hx+fw+5,fieldY+row(25),hw-fw-9,13,Muted,Align::Right,false,true);
    button("创办公司",hx,actionY,hw,row(47),[this]{createCompany();},Style::Gold,Icon::Sail,false,17);
}

void App::compareDialog() {
    auto& r=*renderer_;
    const auto a=modal(1010,big()?624.f:545.f,"首周方案对比",Icon::Balance);
    const float cw=(a.w-36)/compared_.size();
    for(int i=0;i<int(compared_.size());++i) {
        auto sector=sim::sectors()[compared_[i]];
        const auto q=sim::firstWeekQuote(sector.id);
        const float x=a.x+26+i*cw,y=a.y+88,w=cw-16;
        r.sectorArt(sectorIndex(sector.id),{x,y,w,125},10);
        r.label(sector.name,x,y+row(24)+125,w,18,Ink,Align::Left,true);
        const float fy=y+125+row(60);
        valueLine("签约垫付",cash(q.outlay),x,fy,w);
        valueLine("首周费用",cash(q.overhead),x,fy+row(31),w);
        valueLine("尾款到账",week(q.dueWeek),x,fy+row(62),w);
        valueLine("尾款金额",cash(q.receivable),x,fy+row(93),w);
        valueLine("预计期末",cash(q.cashAfterSettlement),x,fy+row(133),w,Teal,true);
        button("选择此行业",x,a.y+a.h-row(44)-19,w,row(44),[this,sector]{
            game_->selectedSector=sector.id; industryFilter_=0; scroll_=0; showDialog(Dialog::None);
        },game_->selectedSector==sector.id?Style::Primary:Style::Plain);
    }
}
} // namespace gui
