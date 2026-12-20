#include "app.hpp"
#include "geography.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace gui {
using namespace theme;
using std::to_string;

void App::office() {
    auto& r=*renderer_;
    const auto& s=game_->state();
    const auto* c=game_->company(game_->selectedCompany);
    const auto& p=desk_.challenge;
    const auto hq=std::any_of(s.holdings.begin(),s.holdings.end(),[](const group::Holding& h){return h.percent>50;});
    // Fit the painted scene and its interaction points together. Reserve the HUD
    // margins at very wide aspect ratios rather than losing the desk foreground.
    const float artW=std::min(W(),H()*2.25f),x0=(W()-artW)*.5f;
    const float artH=surface_->native()?std::min(artW*.61f,bottom()-top()):std::max(artW*9/16,bottom()-top());
    const float y0=top()+(bottom()-top()-artH)*.60f;
    r.rectangle(0,0,W(),H(),Deep);
    std::vector<float> balance;
    for(size_t i=s.reports.size()>8?s.reports.size()-8:0;i<s.reports.size();++i)
        balance.push_back(float(s.reports[i].close));
    balance.push_back(float(desk_.groupCash));
    if(surface_->native()) {
        auto desk=map_;
        desk.sites=hq?2:1;
        const int n=desk.balanceCount=std::min(6,int(balance.size()));
        const auto first=balance.end()-n;
        float norm=1;
        for(auto it=first;it!=balance.end();++it) norm=std::max(norm,std::abs(*it));
        for(int i=0;i<n;++i) desk.balance[i]=int(std::round(first[i]*100/norm));
        r.landscape({x0,y0,artW,artH},{0,top(),W(),bottom()-top()},desk,clock());
    } else r.officeScene({x0,y0,artW,artH},hq,clock(),balance);
    r.gradient(x0,top(),artW,48,alpha(Night,60),alpha(Night,0));
    r.gradient(x0,bottom()-104,artW,104,alpha(Night,0),alpha(Night,104));
    r.gradient(x0,top(),artW*.35f,bottom()-top(),alpha(Night,100),alpha(Night,0),true);
    if(!surface_->native()) sparkles(x0+artW*.532f,y0+artH*.288f,artW*.35f,artH*.067f);
    auto project=[&](int i) {
        auto p=iso::deskObjects[i];
        auto uv=iso::deskCamera.p(p.u,p.v,p.z);
        return SDL_FPoint{uv.x/1280,uv.y/620};
    };
    if(motionEnabled()) {
        // A few wisps of steam rise above the cup, independently of simulation time.
        const float coffeeX=x0+artW*(surface_->native()?project(4).x:hq?.828f:.846f);
        const float coffeeY=y0+artH*(surface_->native()?project(4).y:hq?.55f:.504f);
        for(int j=0;j<3;++j) for(int i=0;i<14;++i) {
            const float u=std::fmod(clock()*.37f+j/3.f+i*.018f,1.f);
            const float px=coffeeX+(j-1)*5+std::sin(7*u+clock()+j)*3;
            const float py=coffeeY-artH*.055f*u;
            r.line(px,py,px+.55f*std::cos(7*u+clock()+j),py-1.6f,alpha(White,int(40*std::sin(3.14159f*u))),2.5f);
        }
    }

    const float w=std::min(356.f,std::max(300.f,artW*.256f)),x=x0+std::max(20.f,artW*.022f);
    const float h=std::min(bottom()-top()-38,big()?471.f:395.f),y=top()+std::min(42.f,(bottom()-top()-h)*.35f);
    const float inside=w-40;
    r.shadow(x,y,w,h,15,75);
    r.round(x,y,w,h,15,alpha(Paper,250));
    r.round(x+5,y+5,w-10,h-10,11,rgb(214,197,157),1);
    r.round(x+19,y-4,38,54,4,Pine);
    r.triangle({x+19,y+51},{x+38,y+42},{x+57,y+51},Paper);
    r.icon(Icon::List,x+38,y+21,22,Honey);
    r.label("本周要务",x+72,y+30,w-94,21,Ink,Align::Left,true);
    const bool already=c->ordered;
    const bool owner=desk_.ownership>50;
    int due=0,bills=0;
    for(const auto& b:s.payables) {
        if(b.unit!=c->id) continue;
        ++bills;if(b.due<=s.week) ++due;
    }
    const bool needs=!desk_.proposals.empty() && desk_.proposals.front().needsApproval && !c->approved && !c->dismissed;
    const auto profile=sim::industryProfile(c->sector);
    const float first=y+58,rowH=(h-58)*.205f;
    auto entry=[&](int i,Icon icon,std::string label,const std::string& info,Action action,Color color,Color bg) {
        float yy=first+i*rowH,cy=yy+rowH*.5f;
        const bool active=hot(label,{x+12,yy,w-24,rowH-2},std::move(action));
        if(active) r.round(x+11,yy,w-22,rowH-2,8,Foam);
        r.round(x+20,cy-18,36,36,10,bg); r.icon(icon,x+38,cy,21,color);
        r.label(label,x+69,cy-row(11),w-110,15,Ink,Align::Left,true);
        r.label(info,x+69,cy+row(13),w-106,13,color,Align::Left,false,true);
        r.icon(Icon::Right,x+w-26,cy,16,active?Teal:Muted);
        if(i<2) r.rectangle(x+68,yy+rowH-1,w-90,1,Line);
    };
    std::string contractState=already?"已签约，查看履约进度":s.ended?"本局已结束":!owner?"参股企业，无签单权":
        profile.contract+(desk_.standard.accepted?"  ·  可签约":"  ·  需调整");
    entry(0,already?Icon::Check:Icon::Folder,"客户订单",contractState,[this,already]{
        navigate(Page::Orders,already?1:0);},already?Teal:Brass,already?Foam:Cream);
    entry(1,Icon::Mail,"经理来信",c->dismissed?"本周不执行":c->approved?"已批准，结算时复核":
        needs?"有提案等你批准":desk_.proposals.empty()?"查看授权与工作记录":"查看本周安排",
        [this]{navigate(Page::Manager);},needs?Warn:Teal,needs?Peach:Foam);
    entry(2,Icon::Bills,"往来账单",due?to_string(due)+" 笔本周到期":
        bills?to_string(bills)+" 笔待付":desk_.dueThisWeek?"本周应收 "+cash(desk_.dueThisWeek):"本周没有到期账单",
        [this]{navigate(Page::Finance,1);},due?Warn:Blue,due?Peach:Mist);
    const float bar=first+rowH*3+10;
    r.rectangle(x+20,bar,inside,1,rgb(210,205,188));
    const bool target=hot("查看挑战",{x+12,bar+4,w-24,y+h-bar-12},[this]{navigate(Page::Reports,1);});
    const float delta=y+h-bar;
    r.icon(Icon::Flag,x+29,bar+.21f*delta,19,Brass);
    r.label(s.mode==sim::Mode::Challenge?"挑战进度":modeName(s.mode),x+48,bar+.21f*delta,inside*.58f,14,target?Teal:Ink,Align::Left,true);
    r.label(s.ended?(s.won?"已达成":"未达成"):s.mode==sim::Mode::Challenge?
        "剩 "+to_string(std::max(0,p.deadline-s.week+1))+" 周":week(s.week),x+w*.54f,bar+.21f*delta,w*.46f-20,13,Muted,Align::Right);
    if(s.mode==sim::Mode::Challenge) {
        const float col=(inside-13)/2;
        const std::string labels[]={"集团现金","已收尾款","贷款"};
        const std::string values[]={digits(p.cash)+" / "+digits(p.requiredCash),to_string(p.completed)+" / "+to_string(p.requiredOrders)+" 单",p.debt?cash(p.debt):"已清零"};
        const float ratios[]={float(p.cash)/p.requiredCash,float(p.completed)/p.requiredOrders,p.debt?0.f:1.f};
        for(int i=0;i<3;++i) {
            float left=i==2?x+33+col:x+20,width=i?col:inside,cy=bar+delta*(i?.739f:.443f);
            const float portion=i?.46f:.34f;
            r.label(labels[i],left,cy,width*portion,12,Muted);
            r.label(values[i],left+width*portion,cy,width*(1-portion),12,i==2 && p.debt?Warn:Teal,Align::Right,true);
            meter(left,cy+delta*.117f,width,ratios[i],i==2 && p.debt?Coral:Teal,Line,4);
        }
    } else {
        valueLine("当前市场",s.market>0?"旺盛":s.market<0?"低迷":"正常",x+20,bar+delta*.5f,inside,Teal);
        valueLine("累计回款",to_string(p.completed)+" 单",x+20,bar+delta*.75f,inside,Ink);
    }

    // Coordinates are fractions of the original illustration, including the clickable object.
    auto pin=[&](float ax,float ay,float areaW,float areaH,const std::string& name,Icon icon,Action action,bool priority) {
        if(surface_->native()) {
            auto uv=project(icon==Icon::Mail?0:icon==Icon::Buildings?1:icon==Icon::Folder?2:3);
            ax=uv.x;ay=uv.y;
        }
        const float cx=x0+artW*ax,cy=y0+artH*ay;
        const float pw=big()?153.f:127.f,ph=big()?44.f:37.f;
        const float raise=std::min(63.f,artH*.07f);
        const float py=std::max(top()+12,cy-raise-ph*.5f);
        const float left=std::max(x+w+9,std::min(W()-pw-8,cx-pw*.5f));
        const float hitWidth=std::max(pw,artW*areaW);
        const float hitLeft=std::max(x+w+4,cx-hitWidth/2);
        const Rect hit{hitLeft,py,std::max(left+pw,cx+hitWidth/2)-hitLeft,std::min(bottom()-py,cy+areaH*artH/2-py)};
        const bool over=hot(name,hit,std::move(action));
        const float baseY=py-(over && motionEnabled()?4.f:0.f);
        const Color fg=over||priority?Night:White,bg=over||priority?Gold:alpha(Navy,239);
        const float foot=std::max(left+18,std::min(left+pw-18,cx));
        r.line(foot,baseY+ph,cx,cy,alpha(Night,170),4);
        r.line(foot,baseY+ph,cx,cy,Paper,1.7f);
        float pulse=motionEnabled()?1.5f*std::sin(clock()*2+ax*5):0;
        r.dot(cx,cy,(over?14.f:10.f)+pulse,alpha(Night,106));
        r.dot(cx,cy,9+pulse,alpha(Paper,210),1.5f);
        r.dot(cx,cy,4.6f,priority||over?Gold:White);
        r.shadow(left,baseY,pw,ph,ph/2,75);
        r.round(left,baseY,pw,ph,ph/2,bg);
        r.round(left,baseY,pw,ph,ph/2,alpha(Paper,186),1.2f);
        r.icon(icon,left+23,baseY+ph/2,19,priority||over?Night:Honey);
        r.label(name,left+37,baseY+ph/2,pw-48,15,fg,Align::Center,true);
    };
    pin(.435f,hq?.495f:.47f,.156f,.20f,"经理来信",Icon::Mail,[this]{navigate(Page::Manager);},needs);
    pin(.676f,.487f,.20f,.27f,"集团管理",Icon::Buildings,[this]{navigate(Page::Group);},false);
    pin(.454f,.77f,.285f,.21f,"客户订单",Icon::Folder,[this,already]{navigate(Page::Orders,already?1:0);},owner&&!already&&!s.ended);
    pin(.82f,.757f,.22f,.22f,"财务账本",Icon::Book,[this]{navigate(Page::Finance,1);},due>0);
}

// Evaluate each default quote at most once per company and revision. A fresh
// preview on activation preserves the player's separate negotiated draft.
const play::Preview& App::baseOffer(bool rush) {
    auto& entry=baseOffers_[rush?1:0];
    if(!entry) {
        group::Command order;
        order.verb="order"; order.arg=rush?"rush":"standard";
        order.company=game_->selectedCompany;
        entry.reset(new play::Preview(game_->session().preview(order)));
    }
    return *entry;
}

void App::previewOffer(bool rush) {
    showDialog(Dialog::None);
    game_->preview(baseOffer(rush).command());
}

void App::offerSheet(float x,float y,float w) {
    auto& r=*renderer_;
    const float pad=21, a=x+pad, width=w-2*pad;
    const float head=row(55),hh=row(33),rh=row(65),foot=row(42);
    const float h=head+hh+2*rh+foot;
    panel(x,y,w,h);
    r.heading("本周报价",a,y+head/2,width*.25f,21,Pine);
    r.label("按默认条款试算",a+width*.23f,y+head/2,width*.48f,14,Muted,Align::Right);
    button("调整条款",x+w-164,y+(head-row(36))/2,144,row(36),[this]{navigate(Page::Orders);},
           Style::Plain,Icon::Sliders,false,14);
    r.rectangle(x+1,y+head,w-2,hh,Linen);
    const char* names[]={"订单","合同总额","签约后现金","尾款到账","预计集团期末"};
    const float pos[]={0,.16f,.33f,.52f,.66f,.865f};
    for(int i=0;i<5;++i)
        r.label(names[i],a+width*pos[i],y+head+hh/2,width*(pos[i+1]-pos[i])-10,13,Muted,
                i==0?Align::Left:i==3?Align::Center:Align::Right);
    for(int i=0;i<2;++i) {
        const bool rush=i==1;
        const auto& e=baseOffer(rush).effects();
        const auto& q=e.orderQuote;
        const float yy=y+head+hh+rh*i,mid=yy+rh/2;
        const bool hovered=hot(rush?"终端预览加急单":"终端预览普通单",{x+3,yy,w-6,rh},
                               [this,rush]{previewOffer(rush);});
        if(hovered) r.round(x+3,yy+1,w-6,rh-2,4,Foam);
        r.icon(rush?Icon::Bolt:Icon::Folder,a+12,mid,21,rush?Brass:Teal);
        r.label(rush?"加急单":"普通单",a+36,mid,width*pos[1]-37,16,Ink,Align::Left,true);
        auto col=[&](int idx,const std::string& value,int size,Color fg,bool bold) {
            r.label(value,a+width*pos[idx],mid,width*(pos[idx+1]-pos[idx])-10,size,fg,
                    idx==3?Align::Center:Align::Right,bold);
        };
        if(q.gross>0) col(1,cash(q.gross),17,Ink,true);
        if(e.allowed) {
            col(2,cash(e.after),17,Ink,false);
            col(3,week(q.due),14,Muted,false);
            const bool risk=e.endOfWeek.risk.company!=0;
            col(4,e.endOfWeek.available?cash(e.endOfWeek.report.close):"—",19,risk?Warn:Pine,true);
        } else {
            const std::string message=e.cashShortfall>0?"资金还差 "+cash(e.cashShortfall):
                q.needed>q.available?resourceName(q.resource)+"还差 "+to_string(q.needed-q.available)+" 单位":e.reason;
            r.icon(Icon::Alert,a+width*.37f,mid,17,Warn);
            r.label(message,a+width*.37f+17,mid,width*.48f-10,15,Warn,Align::Left,false,true);
        }
        const float buttonX=a+width*.895f,bw=width*.105f;
        if(hovered) r.round(buttonX,mid-row(18),bw,row(36),5,Teal);
        const Color fg=hovered?White:e.allowed?Teal:Warn;
        r.label(e.allowed?"预览":"原因",buttonX+3,mid,bw-23,14,fg,Align::Center,true);
        r.icon(Icon::Right,buttonX+bw-15,mid,15,fg);
        r.rectangle(a,yy+rh-1,width,1,Line);
    }
    r.icon(Icon::Info,a+9,y+h-foot/2,16,Muted);
    r.label("选择一行查看收付明细。预览不会签约，也不会改动已编辑的条款。",a+27,y+h-foot/2,width-27,13,Muted);
    finish(y+h+12);
}

void App::terminalDashboard() {
    auto& r=*renderer_;
    const auto* c=game_->company(game_->selectedCompany);
    const float x=margin(),w=W()-2*x,y=body(),gap=16;
    pageTitle("经营终端",game_->companyName(c->id));
    const float bh=row(39),by=(top()+body()-bh)*.5f;
    button("公司更名",W()-x-306,by,138,bh,[this]{activateInput(Input::Alias,game_->company(game_->selectedCompany)->name);},
        Style::Plain,Icon::Pencil,desk_.ownership<=50||game_->state().ended);
    button("现金与预算",W()-x-156,by,156,bh,[this]{navigate(Page::Finance);},Style::Primary,Icon::Wallet);
    const float h=row(118),cw=(w-gap)/4;
    const std::string names[]={"业务账面余额","可安排资金","本周应收尾款","预计集团期末"};
    const std::string values[]={cash(desk_.cash),cash(desk_.spendable),cash(desk_.dueThisWeek),
        desk_.thisWeek.available?cash(desk_.thisWeek.report.close):"已结束"};
    const std::string notes[]={orgName(c->org)+"  ·  持股 "+to_string(desk_.ownership)+"%",
        desk_.weeklyBudget<0?"周预算不限额":"周预算 "+cash(desk_.weeklyBudget),
        "未收合计 "+cash(desk_.receivable),desk_.thisWeek.available?
        "比期初 "+change(desk_.thisWeek.report.close-desk_.thisWeek.report.open)+" 元":"查看挑战结果"};
    const Icon glyphs[]={Icon::Wallet,Icon::Balance,Icon::In,Icon::Chart};
    panel(x,y,3*cw,h);
    for(int i=0;i<4;++i) {
        const bool dark=i==3;
        const float left=x+cw*i+(dark?gap:0);
        const bool active=hot(names[i],{left,y,cw,h},[this,i]{
            if(i==3) navigate(Page::Reports); else navigate(Page::Finance,i==2?1:0);
        });
        if(dark) {
            panel(left,y,cw,h,Deep);
            r.rectangle(left+20,y,46,3,Gold);
        } else if(i) r.rectangle(left,y+19,1,h-38,Line);
        if(active) r.round(left+2,y+2,cw-4,h-4,5,dark?Honey:Teal,2);
        r.icon(glyphs[i],left+29,y+row(25),20,dark?Honey:Teal);
        r.label(names[i],left+48,y+row(25),cw-81,14,dark?White:Muted);
        r.icon(Icon::Right,left+cw-21,y+row(25),14,dark?Dim:Muted);
        const bool risk=dark && desk_.thisWeek.risk.company;
        r.label(values[i],left+19,y+row(60),cw-38,27,dark?(risk?Coral:Mint):Ink,Align::Left,true);
        r.label(notes[i],left+19,y+row(94),cw-38,13,dark?Dim:Muted);
    }
    float ty=y+h+gap;
    const auto& state=game_->state();
    if(!c->ordered && !state.ended && desk_.ownership>50) {
        offerSheet(x,ty,w);
        ty+=row(260)+gap;
    }
    const bool scheduled=state.week>1 || !state.contracts.empty() || !state.payables.empty();
    if(scheduled) {
        timeline(x,ty,w,row(166));
        ty+=row(166)+gap;
    }
    contractTable(x,ty,w);
}

void App::timeline(float x,float y,float w,float h) {
    auto& r=*renderer_;
    panel(x,y,w,h);
    title("资金时间线",x+19,y+row(26),w*.55f,Icon::Calendar);
    r.label("按已签合同与供应商账单统计    /    元",x+w*.55f,y+row(26),w*.45f-22,13,Muted,Align::Right);
    const auto& state=game_->state();
    const int first=std::max(1,state.week-1);
    const float left=x+24,cell=(w-48)/6,bar=y+row(84);
    r.rectangle(left,bar-1,cell*6,2,Line);
    for(int i=0;i<6;++i) {
        const int wk=first+i;
        const bool now=wk==state.week,past=wk<state.week;
        const float cx=left+(i+.5f)*cell,a=left+i*cell;
        if(now) {
            r.round(a+4,bar-row(38),cell-8,row(108),5,alpha(Teal,15));
            r.rectangle(a+5,bar-1,cell-10,2,Teal);
        }
        r.label(week(wk)+(now?"   本周":past?"   实际":""),a+3,bar-row(21),cell-6,13,now?Teal:Muted,Align::Center,true);
        if(now) r.dot(cx,bar,10,alpha(Teal,40));
        r.dot(cx,bar,now?6.f:4.f,now?Teal:past?Brass:rgb(156,181,173));
        Money due=0,bills=0;
        for(const auto& c:state.contracts)
            if(c.due==wk && (c.unit==game_->selectedCompany || (c.legacy&&!c.unit&&game_->selectedCompany==1)))
                due+=c.total-c.advance;
        for(const auto& b:state.payables) if(b.due==wk && b.unit==game_->selectedCompany) bills+=b.amount;
        std::string line1=due?"应收  +"+digits(due):"应收  —";
        std::string line2=bills?"应付  -"+digits(bills):"应付  —";
        if(past) {
            line1="集团期末";line2="无记录";
            for(const auto& report:state.reports) if(report.week==wk) line2=cash(report.close);
        }
        r.label(line1,a+2,bar+row(26),cell-4,14,due?Teal:Muted,Align::Center);
        r.label(line2,a+2,bar+row(54),cell-4,14,bills?Warn:past?Ink:Muted,Align::Center);
    }
}

void App::contractTable(float x,float y,float w) {
    auto& r=*renderer_;
    const auto& contracts=game_->state().contracts;
    const float rh=row(47),head=row(58),hh=row(36);
    if(contracts.empty()) {
        const float h=row(84);
        panel(x,y,w,h);
        r.icon(Icon::Folder,x+34,y+h/2,26,Teal);
        r.label("暂无履约中的合同",x+64,y+row(28),w-270,16,Ink,Align::Left,true);
        r.label("签约后可在这里追踪交付进度和回款时间。",x+64,y+row(56),w-270,14,Muted);
        button("洽谈订单",x+w-165,y+(h-row(38))/2,145,row(38),[this]{navigate(Page::Orders);},
               Style::Primary,Icon::Plus,game_->state().ended,14);
        finish(y+h+8);return;
    }
    const float h=head+hh+rh*contracts.size()+12;
    panel(x,y,w,h);
    title("履约中的合同    "+to_string(contracts.size()),x+20,y+head/2,w-210,Icon::Folder);
    button("洽谈订单",x+w-165,y+(head-row(35))/2,145,row(35),[this]{navigate(Page::Orders);},Style::Primary,Icon::Plus,game_->state().ended,14);
    float topY=y+head;
    const std::string labels[]={"编号","所属业务","签约周","交付周","回款周","合同额（元）","状态"};
    const float widths[]={.09f,.235f,.104f,.104f,.104f,.186f,.177f};
    r.rectangle(x+1,topY,w-2,hh,Linen);
    float left=x+13;
    for(int i=0;i<7;++i) {
        float col=(w-26)*widths[i];
        bool over=hot("排序"+labels[i],{left,topY,col,hh},[this,i]{
            contractOrder_.clear();
            if(i==sortColumn_) sortAscending_=!sortAscending_;
            else {sortColumn_=i;sortAscending_=true;}
        });
        const bool sort=sortColumn_==i;
        r.label(labels[i],left+5,topY+hh/2,col-(sort?28:12),13,sort||over?Teal:Muted,
            i==5?Align::Right:i>1?Align::Center:Align::Left,sort);
        if(sort) r.icon(sortAscending_?Icon::Up:Icon::Down,left+col-13,topY+hh/2,13,Teal);
        left+=col;
    }
    // Sort indices once per revision or header click, preserving the source order for ties.
    if(contractOrder_.size()!=contracts.size()) {
        contractOrder_.resize(contracts.size());
        std::iota(contractOrder_.begin(),contractOrder_.end(),std::size_t{0});
        std::map<int,std::string> names;
        if(sortColumn_==1) {
            for(const auto& unit:game_->state().companies) names.emplace(unit.id,game_->companyName(unit.id));
            names.emplace(0,game_->companyName(0)); // Legacy receivables have no company ID.
        }
        std::stable_sort(contractOrder_.begin(),contractOrder_.end(),[&](std::size_t a,std::size_t b) {
            const auto& l=contracts[sortAscending_?a:b];
            const auto& right=contracts[sortAscending_?b:a];
            switch(sortColumn_) {
            case 1: return names.at(l.unit)<names.at(right.unit);
            case 2: return l.signedWeek<right.signedWeek;
            case 3: return l.deliverWeek<right.deliverWeek;
            case 4: return l.due<right.due;
            case 5: return l.total<right.total;
            case 6: return l.delivered<right.delivered;
            default: return l.id<right.id;
            }
        });
    }
    topY+=hh;
    for(const auto index:contractOrder_) {
        const auto& contract=contracts[index];
        const bool over=hot("查看合同 #"+to_string(contract.id),{x+6,topY,w-12,rh},[this,id=contract.id]{
            selectedContract_=id;showDialog(Dialog::Contract);
        });
        // Keep off-screen rows in the keyboard order without drawing their text.
        const float screenY=topY+r.offsetY();
        if(screenY+rh<=clipTop_ || screenY>=clipBottom_) {topY+=rh;continue;}
        if(over || contract.id==selectedContract_) r.rectangle(x+6,topY,w-12,rh,Foam);
        const std::string data[]={"#"+to_string(contract.id),game_->companyName(contract.unit),
            contract.legacy?"—":to_string(contract.signedWeek),contract.legacy?"—":to_string(contract.deliverWeek),
            to_string(contract.due),digits(contract.total),contract.delivered?"待回款":"待交付"};
        left=x+13;
        for(int i=0;i<7;++i) {
            const float col=(w-26)*widths[i],cy=topY+rh/2;
            if(i==6) badge(data[i],left+col*.2f,cy,col*.6f,contract.delivered?Teal:Brass,contract.delivered?Foam:Cream);
            else r.label(data[i],left+5,cy,col-12,14,i==0?Teal:Ink,i==5?Align::Right:i>1?Align::Center:Align::Left,i==5,i==1);
            left+=col;
        }
        r.icon(Icon::Right,x+w-24,topY+rh/2,15,Muted);
        topY+=rh; r.rectangle(x+16,topY-1,w-32,1,Line);
    }
    finish(y+h+22);
}
} // namespace gui
