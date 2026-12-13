#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gui {
using namespace theme;
using std::to_string;

float App::bookWidth() const {
    return game_->graphics.panels && haveSpace_ ? std::max(318.f,W()*game_->graphics.book*.01f) : 0;
}

void App::resizeBook(float x) {
    game_->graphics.book=std::max(26,std::min(42,int(std::round(100*(W()-x)/W()))));
    shiftMap(0,0);
    hotspots_.clear();
    refreshSoon_=true;
}

float App::sunHour() const {
    return gfx::solarHour(game_->graphics.clock,clock());
}

void App::paper(Rect a,unsigned seed) {
    auto& r=*renderer_;
    r.round(a.x,a.y,a.w,a.h,5,Paper);
    r.gradient(a.x,a.y+5,24,a.h-10,rgb(167,122,55,34),alpha(Paper,0),true);
    r.gradient(a.x+a.w-9,a.y+4,9,a.h-8,alpha(Paper,0),rgb(138,98,44,22),true);
    // Very short, stationary fibres. Decorative noise never uses the simulation RNG.
    auto fraction=[&seed]{ seed=1664525u*seed+1013904223u; return float(seed>>8)/16777216.f; };
    for(int i=0;i<260;++i) {
        const float px=a.x+5+fraction()*(a.w-12), py=a.y+4+fraction()*(a.h-9);
        r.line(px,py,px+fraction()*3,py+.8f,alpha(Brass,11),1.0f);
    }
}

void App::locate(Facility building,Room room) {
    showDialog(Dialog::None);
    place(Place::Campus);
    visit(int(building));
    visit(int(room)%3);
}

void App::journal(float left,bool popup) {
    auto& r=*renderer_;
    const float full=popup?std::min(W()-48,480.f):W()-left;
    const float y=popup?22:top(), h=popup?H()-44:bottom()-y;
    const float x=left+33, w=full-60;
    const float scale=h/574.f;
    const auto& state=game_->state();
    auto* c=game_->company(game_->selectedCompany);
    const bool risk=desk_.thisWeek.risk.company!=0;
    const bool needs=map_.pendingManager;
    int due=0;Money bills=0;
    for(auto& b:state.payables) if(b.unit==c->id && b.due<=state.week) {++due;bills+=b.amount;}
    const Color leather=rgb(62,48,36),edge=rgb(166,126,79);
    r.rectangle(left,y,full,h,leather);
    r.gradient(left,y,full,12,rgb(25,12,8,100),alpha(Navy,0));
    r.rectangle(left+6,y+6,full-12,h-12,alpha(edge,105));
    r.round(left+17,y+14,full-27,h-23,5,rgb(201,183,148));
    r.round(left+15,y+12,full-27,h-24,5,rgb(226,214,185));
    paper({left+13,y+10,full-28,h-24});
    r.rectangle(left+24,y+11,1,h-26,alpha(Warn,48));
    for(int j=0;j<9;++j) {
        float cy=y+30+j*(h-62)/8;
        r.dot(left+18,cy+1,4,rgb(111,87,54));
        r.round(left+3,cy-2,17,5,2,rgb(143,103,60));
        r.rectangle(left+4,cy-1,15,1,Honey);
    }
    auto Y=[&](float pos){return y+scale*pos;};
    auto rule=[&](float pos) {r.rectangle(x,Y(pos),w,1,Line);};
    const auto sized=[&](int intended,float room) {
        return std::min(intended,std::max(9,int(scale*room*100/game_->textScale)));
    };
    r.heading("本周管理簿",x,Y(40),w-119,sized(24,32),Pine);
    const std::string stamp=state.ended?"已结束":risk?"有缺口":needs?"待审批":"第 "+to_string(state.week)+" 周";
    const auto seal=risk || needs?Warn:Brass;
    const float sy=Y(55)-Y(25);
    r.round(x+w-119,Y(25),79,sy,3,alpha(seal,12));
    r.round(x+w-119,Y(25),79,sy,3,alpha(seal,200),1.2f);
    r.round(x+w-116,Y(25)+3,73,sy-6,2,alpha(seal,124),1.f);
    r.label(stamp,x+w-113,Y(40),67,sized(13,19),seal,Align::Center,true);
    iconButton(Icon::Close,popup?"关闭管理簿":"收起管理簿",x+w-34,Y(40)-16,32,[this,popup]{
        if(popup) showDialog(Dialog::None);
        else {game_->graphics.panels=0;game_->storeDisplay();centerMap();}
    },Style::Ghost);
    r.rectangle(x,Y(68),w,1.6f,Teal);rule(71);
    auto entry=[&](float v,Icon icon,const std::string& label,const std::string& hint,Color color,Action action){
        const float mid=Y(v),rh=scale*47;
        const bool over=hot(label,{x-4,mid-rh/2,w+8,rh},action);
        if(over) r.round(x-5,mid-rh/2+1,w+10,rh-2,3,Foam);
        r.icon(icon,x+11,mid,20,color);
        r.label(label,x+31,mid,w*.46f-23,sized(15,23),Ink,Align::Left,true);
        r.label(hint,x+w*.48f,mid,w*.52f-21,sized(14,22),color,Align::Right,true);
        r.icon(Icon::Right,x+w-6,mid,14,Muted);
        rule(v+23);
    };
    entry(96,Icon::Folder,"客户订单",c->ordered?"本周已签":state.ended?"已结束":!map_.owned?"查看持股":"比较报价",
        c->ordered?Teal:Brass,[this]{navigate(Page::Orders,map_.signedOrder?1:0);});
    entry(143,Icon::Mail,"经理来信",needs?"等待批准":c->approved?"已批准":desk_.proposals.empty()?"查看授权":"查看安排",
        needs?Warn:Teal,[this]{navigate(Page::Manager);});
    entry(190,Icon::Bills,"到期账单",due?cash(bills):"本周无到期款",due?Warn:Muted,[this]{navigate(Page::Finance,1);});
    auto section=[&](float v,const std::string& name,const std::string& link,Action action){
        const bool hi=hot(name,{x,Y(v-20),w,Y(40)-y},action);
        if(hi) r.round(x-4,Y(v-18),w+8,scale*36,4,alpha(Teal,18));
        r.heading(name,x,Y(v),w*.59f,sized(18,24),Pine);
        r.label(link,x+w*.6f,Y(v),w*.4f-17,sized(13,20),hi?Teal:Brass,Align::Right,true);
        r.icon(Icon::Right,x+w-6,Y(v),14,Brass);
    };
    section(241,"集团现金流","资金明细",[this]{navigate(Page::Finance);});
    auto value=[&](float v,const std::string& label,const std::string& amount,Color mark,bool strong=false){
        r.label(label,x+6,Y(v),w*.41f,sized(strong?15:14,strong?21.f:19.f),strong?mark:Muted,Align::Left,strong);
        r.label(amount,x+w*.42f,Y(v),w*.58f-7,sized(strong?21:16,strong?28.f:21.f),mark,Align::Right,strong);
    };
    const auto& report=desk_.thisWeek.report;
    const auto net=report.close-desk_.groupCash-report.receipts;
    value(278,"当前现金",cash(desk_.groupCash),Ink);
    value(310,"预计收款",desk_.thisWeek.available?change(report.receipts):"—",Teal);
    value(342,"其他净收支",desk_.thisWeek.available?change(net):"—",net<0?Warn:Muted);
    r.round(x-4,Y(363),w+8,Y(407)-Y(363),4,risk?Peach:Foam);
    value(385,"预计期末",desk_.thisWeek.available?cash(report.close):"—",risk?Warn:Pine,true);
    section(433,map_.signedOrder?"本周合同":"订单比较","进入销售部",[this]{locate(Facility::Trade,Room::Sales);});
    if(!map_.signedOrder && map_.owned && !state.ended && !risk) {
        std::string detail="合同总额（元）   ·   选择订单预览";
        Color detailColor=Muted;
        for(int i=0;i<2;++i) {
            const auto& q=i?desk_.rush:desk_.standard;
            const float col=(w-10)/2,xx=x+i*(col+10),yy=Y(456);
            const float hh=Y(528)-yy;
            const std::string name=i?"加急单":"普通单";
            const bool over=hot("比较"+name,{xx,yy,col,hh},[this,i]{previewOffer(i!=0);});
            const Color accent=!q.accepted?Warn:i?Brass:Teal;
            r.round(xx,yy,col,hh,5,over?(q.accepted?Foam:Peach):White);
            r.round(xx,yy,col,hh,5,over?accent:Line,over?1.8f:1.f);
            r.icon(i?Icon::Bolt:Icon::Folder,xx+18,yy+hh*.27f,16,accent);
            r.label(name,xx+32,yy+hh*.27f,col-54,sized(13,18),accent,Align::Left,true);
            r.icon(Icon::Right,xx+col-13,yy+hh*.27f,12,accent);
            r.label(q.gross?cash(q.gross):"查看原因",xx+10,yy+hh*.68f,col-20,sized(18,24),
                    q.accepted?Ink:Warn,Align::Left,true);
            if(over) {
                const auto& e=baseOffer(i!=0).effects();
                detail=e.allowed?"签后 "+cash(e.after)+"   ·   "+week(q.due)+"收款":
                       e.cashShortfall?"还差 "+cash(e.cashShortfall):e.reason;
                detailColor=e.allowed?Pine:Warn;
            }
        }
        r.label(detail,x,Y(544),w,sized(13,18),detailColor,Align::Center,false,true);
    } else {
        std::string text=state.ended?"查看挑战结果":risk?"查看资金缺口  "+cash(risk_.shortfall):map_.owned?
            "查看履约中的合同":"查看投资权益";
        button(text,x,Y(465),w,56*scale,[this,risk]{
            if(game_->state().ended) showDialog(Dialog::Result);
            else if(risk) {selectCompany(risk_.company);amount_=risk_.shortfall;navigate(Page::Finance);}
            else if(map_.owned) navigate(Page::Orders,1);
            else navigate(Page::Group);
        },risk?Style::Danger:Style::Primary,risk?Icon::Alert:Icon::Arrow);
    }
}
} // namespace gui
