#include "desk.hpp"
#include <algorithm>
#include <set>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;
namespace ch=world::chronicle;
namespace {
string refsIn(const std::vector<string>& lines) {
    std::set<string> refs;
    for(const auto& text:lines) {
        auto at=text.find('[');
        while(at!=string::npos) {
            const auto end=text.find(']',at);
            if(end==string::npos) break;
            for(auto start=at+1;start<end;) {
                const auto pos=std::min(end,text.find(',',start));
                auto key=text.substr(start,pos-start);
                if(ch::source(key)) refs.insert(key);
                start=pos+1;
            }
            at=text.find('[',end);
        }
    }
    string result;
    for(const auto& ref:refs) result+=ref+",";
    return result;
}
}
bool WorldDesk::stopped() const {
    return w().bankrupt || world::pendingDecision(w()) ||
           (world::closingOnly(w()) && w().jobs.empty() && w().bills.empty());
}
void WorldDesk::switchLocal(int id) {
    spec.mode=world::Mode::Local;
    spec.city=id;spec.partner=0;choosePartner=false;
    if(!world::eligibility(id,world::at(spec.year),spec.kind).empty()) spec.kind=world::Retail;
    filter.clear();region.clear();continent=-1;listPage=0;unlockedOnly=archiveOnly=false;
}
void WorldDesk::crossExample() {
    // A concrete direction for each period. Only used on explicit request.
    const int supplier=spec.year==1920?36:spec.year==1990?4:spec.year>=2001?28:257;
    const int store=spec.year==1920?257:spec.year==1990?28:spec.year>=2001?3:298;
    spec.city=store;spec.partner=supplier;spec.kind=world::Retail;
    spec.mode=world::Mode::CrossBorder;
    choosePartner=false;listPage=0;continent=-1;filter.clear();region.clear();unlockedOnly=archiveOnly=false;
}
void WorldDesk::blocks(float x,float top,float width,float height) {
    auto t=world::at(spec.year);
    const auto blocked=ch::evaluate(spec.city,spec.city,t,spec.kind,ch::Action::Local);
    const bool wrongMarket=spec.mode==world::Mode::Mainland && string(world::city(spec.city).iso)!="CN";
    const bool cross=spec.mode==world::Mode::CrossBorder;
    const bool badPartner=blocked.allowed() && cross;
    const auto why=badPartner?ch::trade(spec.city,spec.partner,t,spec.kind):blocked;
    const float y=top+233;
    const int font=std::min(15,18*100/a.game_->textScale);
    label(wrongMarket?"内地创业 · 地区范围不符":string(ch::statusName(why.status))+"  /  "+why.form,
          x,y+13,width,16,Warn,true);
    string cause=wrongMarket?"这个地区另有经营制度。可切换至当地创业，按该地的年份和行业核对。":why.condition;
    if(r().measure(cause,font,int(width)).height>103)
        cause="此时无法确认所选经营形式。请打开历史档案查看当期条件和资料出处。";
    r().text(cause,x,y+34,font,Ink,int(width));
    const float bottom=top+height-15;
    bool choices=false;
    for(int k=0;k<world::RouteCount;++k)
        if(world::eligibility(spec.city,t,k).empty()) choices=true;
    if(wrongMarket && choices) {
        button("切换当地创业",x,bottom-148,width,40,[this]{switchLocal(spec.city);},Style::Primary,Icon::Pin);
    } else if(choices) {
        button("经营路线  ·  "+string(world::route(spec.kind).business),x,bottom-148,width,40,
               [this]{popup(Routes);},Style::Plain,Icon::Briefcase);
    } else label(why.status==ch::Status::Reserved?"请改选首期地点，换年不会解除版本预留":"可更换上方年份或选择其他市场",
                 x,bottom-128,width,14,Muted);
    if(cross) {
        const auto prompt=spec.year==1920?"范例  ·  纽约购入横滨生丝":
                          spec.year==1990?"范例  ·  香港经代理从深圳进货":
                          spec.year>=2001?"范例  ·  广州从香港进货":"范例  ·  多伦多从纽约进货";
        button(prompt,x,bottom-96,width,42,[this]{crossExample();},Style::Primary,Icon::Link);
    } else {
        const char* options[]={"中国香港","中国澳门","中国台北"};
        const float cell=(width+6)/3;
        for(int i=0;i<3;++i) if(world::eligibility(28+i,t,world::Retail).empty()) {
            button(options[i],x+cell*i,bottom-96,cell-6,41,[this,i]{switchLocal(28+i);},Style::Selected);
        }
    }
    button(why.status==ch::Status::Reserved?"查看预留城市档案":"查阅当期限制",x,bottom-44,width,44,[this,badPartner]{
        showHistory(badPartner?spec.partner:spec.city,spec.kind,badPartner?2:0);
    },Style::Plain,Icon::Book);
}

void WorldDesk::showHistory(int id,int activity,int tab) {
    subject=id;subjectKind=activity;historyTab=tab;popup(Almanac);
}
void WorldDesk::almanac() {
    const bool live=playing();
    const auto t=live?w().now:world::at(screen==Home?opening().year:spec.year,1,1,8);
    const int origin=live?w().spec.city:screen==Home?subject:spec.city;
    const int target=screen==Setup && subject==spec.city && spec.partner?spec.partner:subject;
    auto box=a.modal(1090,800,string(world::cityName(subject,t))+"  /  "+world::stamp(t,false)+
                     "  /  "+world::route(subjectKind).business,Icon::Book,false);
    const float x=box.x+24,y=box.y,b=box.w-48;
    std::vector<string> tabs={"六项背景","事件年表","经营准入","资料出处"};
    if(live) tabs.emplace_back("本局分岔");
    choice(tabs,historyTab,x,y+83,b,[this](int n){historyTab=n;a.modalScroll_=0;},39);
    std::vector<string> lines;
    if(!historyTab || historyTab==3) lines=ch::dossier(subject,t,subjectKind);
    if(historyTab==1 || historyTab==3) {
        auto items=ch::history(subject,t,-1,true);
        lines.insert(lines.end(),items.begin(),items.end());
    }
    if(historyTab==2 || historyTab==3) {
        auto items=ch::rights(origin,target,t,subjectKind);
        lines.insert(lines.end(),items.begin(),items.end());
        if(live && u().city!=origin && u().city!=target)
            lines.push_back("当前网点线路　"+ch::trade(u().city,target,t,u().kind).reason());
        if(live) {
            const auto gap=world::expansionBlock(w(),target,subjectKind,Op::Branch);
            if(!gap.empty()) lines.push_back("本集团设点条件　"+gap);
        }
        lines.push_back("当地经营者　"+string(world::cityName(subject,t))+" · 逐条核对");
        for(int k=0;k<world::RouteCount;++k)
            lines.push_back(string(world::route(k).business)+"　"+ch::evaluate(subject,subject,t,k,ch::Action::Local).reason());
    }
    if(historyTab==3) {
        if(live) for(const auto& office:w().sites) if(office.city==subject) {
            auto sheet=world::arrangementStatement(w(),office);
            lines.insert(lines.end(),sheet.begin(),sheet.end());
        }
        const string ids=refsIn(lines)+ch::snapshot(subject,t).sources;
        lines=ch::citations(ids,true);
    }
    if(historyTab==4) {
        lines=world::businessHistory(w(),subject,subjectKind);
        auto it=std::find_if(lines.begin(),lines.end(),[](const string& line){return line.find("历史基准与本局")==0;});
        lines.erase(lines.begin(),it);
        if(w().branches.empty()) lines.emplace_back("尚未记录企业决策造成的局部变化。");
    }
    const float start=y+139,foot=y+box.h-66;
    float row=start;
    a.scrollArea(start,foot-10,a.modalScroll_);
    const int size=std::min(16,22*100/a.game_->textScale);
    int index=0;
    for(const auto& line:lines) {
        const bool url=line.compare(0,8,"https://")==0;
        const bool blocked=line.find("历史受限")!=string::npos || line.find("暂停待处置")!=string::npos;
        const auto pos=line.find("　");
        const bool pair=!url && pos!=string::npos && pos>0 && pos<=42 && historyTab!=3;
        const float inset=pair?208.f:12.f;
        const auto content=pair?line.substr(pos+3):line;
        const int width=int(b-inset-(url?134:17));
        const int font=url?std::max(9,size-1):size;
        const auto h=std::max(43.f,float(r().measure(content,font,width).height)+19);
        if((index++%2)==0 && !url) r().round(x,row,b,h,5,Linen);
        if(pair) label(line.substr(0,pos),x+13,row+22,inset-24,15,blocked?Warn:Teal,true);
        r().text(content,x+inset,row+9,font,blocked?Warn:url?Muted:Ink,width);
        if(url) button("复制链接",x+b-116,row+4,106,34,[line]{SDL_SetClipboardText(line.c_str());},Style::Plain,Icon::Link);
        row+=h+4;
    }
    a.finish(row+3);
    a.endArea(a.modalScroll_,a.maxModalScroll_);
    a.scrollbar(x+b+8,start,foot-start-10,a.modalScroll_,a.maxModalScroll_);
    const char* captionLine[]={"当年全年统计不参与年初决策。地区指标只提供背景。","仅显示已发生或已公布事件。冲击幅度为模拟值。",
        "本地、贸易、投资与汇款分别核验。获准交易不代表获准设点。","资料编号可交叉查询。链接可复制，查看档案无需联网。",
        "左侧为历史基准，右侧为本局。经营决定只影响有关市场。"};
    label(captionLine[historyTab],x,foot+20,b-398,14,Muted);
    button("上翻",x+b-378,foot,89,42,[this]{a.scroll(-280);},Style::Plain,Icon::Left,a.modalScroll_<=0);
    button("下翻",x+b-283,foot,89,42,[this]{a.scroll(280);},Style::Plain,Icon::Right,a.modalScroll_>=a.maxModalScroll_);
    button("返回",x+b-181,foot,181,42,[this]{popup(None);},Style::Primary,Icon::Check);
}

void WorldDesk::review() {
    pause();
    for(const auto& office:w().sites) if(office.standing==world::Standing::Review || office.tradeReview) {
        selected=office.id;kind=office.kind;
        popup(Disposition);
        return;
    }
}
void WorldDesk::resolution() {
    const auto& office=u();
    auto box=a.modal(852,518,"历史限制  /  "+locationName(selected),Icon::Alert,false);
    const float x=box.x+25,y=box.y,b=box.w-50;
    label("时钟已停在 "+world::stamp(w().now)+"    /    存档 "+slot,x,y+103,b,16,Warn,true);
    const int font=std::min(16,21*100/a.game_->textScale);
    r().text(office.ruling,x,y+130,font,Ink,int(b));
    r().round(x,y+264,b,87,6,Linen);
    label("旧合同、库存、设备和债务留在原账，员工暂停承接新业务。",x+15,y+289,b-30,15,Pine,true);
    label("迁往另一市场需要已有合格网点，或通过该地设点和投资换汇核验。",x+15,y+323,b-30,14,Muted);
    const auto width=(b-18)/3;
    if(office.tradeReview) {
        act("解除交易伙伴",x,y+369,width,46,Op::Partner,0,0,0,Style::Primary);
        button("改选贸易伙伴",x+width+9,y+369,width,46,[this]{open(Cities);},Style::Plain,Icon::Link);
    } else {
        act("退出并清理存量",x,y+369,width,46,Op::Withdraw,0,0,0,Style::Plain);
        button("核对迁入市场",x+width+9,y+369,width,46,[this]{open(Cities);},Style::Plain,Icon::Globe);
        if(world::canArrange(w(),office))
            act("按当时安排封存",x+2*width+18,y+369,width,46,Op::Arrange,0,0,0,Style::Primary);
    }
    button("查阅历史档案",x,y+445,194,44,[this]{showHistory(u().city,u().kind);},Style::Plain,Icon::Book);
    if(world::canArrange(w(),office))
        button("核对交接清单",x+(b-198)/2,y+445,198,44,[this]{showHistory(u().city,u().kind,4);},Style::Plain,Icon::Report);
    button("先查看原账",x+b-193,y+445,193,44,[this]{open(Finance);},Style::Selected,Icon::Report);
}
} // namespace gui
