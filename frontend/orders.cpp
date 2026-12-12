#include "app.hpp"
#include <algorithm>

namespace gui {
using namespace theme;
using std::to_string;

void App::ordersPage() {
    auto& r=*renderer_;
    const auto* c=game_->company(game_->selectedCompany);
    const auto profile=sim::industryProfile(c->sector);
    const auto resource=group::resourceType(c->sector);
    const float x=margin(),w=W()-2*x,y=body(),gap=16;
    pageTitle("客户订单",profile.contract);
    pageTabs({"洽谈条款","履约合同","资源采购"},orderTab_,352);
    if(orderTab_==1) {contractTable(x,y,w);return;}
    if(orderTab_==2) {
        const float left=w*.39f,h=row(419),sx=x+left+gap,sw=w-left-gap;
        panel(x,y,left,h);
        r.sectorArt(sectorIndex(c->sector),{x+6,y+6,left-12,row(162)},11);
        title("本周资源",x+20,y+row(199),left-40,Icon::Box);
        valueLine("现有库存",resource==group::Resource::Stock?to_string(c->stock)+" 单位":"不使用库存",x+20,y+row(245),left-40);
        valueLine("产能总量",to_string(c->capacity)+" 单位",x+20,y+row(279),left-40);
        valueLine("已经占用",to_string(c->used)+" 单位",x+20,y+row(313),left-40);
        meter(x+20,y+row(339),left-40,float(c->used)/std::max(1,c->capacity),Teal);
        valueLine("可安排资金",cash(desk_.spendable),x+20,y+row(380),left-40,Teal,true);

        panel(sx,y,sw,h);
        const float a=sx+22,aw=sw-44;
        title("采购与扩容",a,y+row(32),aw,Icon::Briefcase);
        stepper("采购数量",Input::Lots,lots_,1,10000,1,a,y+row(69),aw*.47f," 单位",[this](int n){lots_=n;});
        r.label(resourceName(resource)+"型业务",a+aw*.53f,y+row(83),aw*.47f,14,Muted);
        r.label(resource==group::Resource::Stock?"备货可减少签约垫付":"采购将增加可用产能",a+aw*.53f,y+row(114),aw*.47f,15,Teal);
        const std::string verbs[]={"resource","credit-resource","upgrade"};
        const std::string titles[]={"现款采购","赊购资源","业务扩容"};
        for(int i=0;i<3;++i) {
            group::Command cmd;cmd.company=c->id;cmd.verb=verbs[i];cmd.amount=lots_;
            const auto plan=game_->session().preview(cmd);
            const auto& effect=plan.effects();
            const float yy=y+row(156.f+i*82);
            r.rectangle(a,yy,aw,1,Line);
            r.label(titles[i],a,yy+row(24),aw-164,15,Ink,Align::Left,true);
            std::string msg=effect.reason;
            if(effect.allowed && !effect.newBills.empty()) {
                const auto& b=effect.newBills.front();
                msg=week(b.due)+"支付 "+cash(b.amount);
            } else if(effect.allowed) msg="立即支付 "+cash(effect.before-effect.after);
            r.label(msg,a,yy+row(54),aw-152,13,effect.allowed?Muted:Warn,Align::Left,false,true);
            button("查看预览",a+aw-136,yy+row(20),136,row(40),[this,cmd]{game_->preview(cmd);},
                   i==0?Style::Primary:Style::Plain,Icon::Right,false,14);
        }
        finish(y+h+20);return;
    }
    const float termsH=row(156),a=x+20,aw=w-40;
    panel(x,y,w,termsH);
    title("谈判条款",a,y+row(29),aw*.3f,Icon::Sliders);
    const auto sourceId=game_->resourceUnit?game_->resourceUnit:c->id;
    const auto sourceName=sourceId==c->id?"本业务":("业务 #"+to_string(sourceId));
    button(resourceName(resource)+"来源   "+sourceName,a+aw-400,y+row(12),244,row(35),[this]{showDialog(Dialog::Sources);},
           Style::Plain,Icon::Box,false,14);
    button("重置条款",a+aw-140,y+row(12),140,row(35),[this]{game_->terms={};game_->resourceUnit=0;},Style::Ghost,Icon::Refresh,false,14);
    const float cw=(aw-54)/4,dy=y+row(65);
    const auto& t=game_->terms;
    stepper("订单数量",Input::Units,t.units,1,10,1,a,dy,cw," 单位",[this](int n){game_->terms.units=n;});
    stepper("报价比例",Input::Price,t.price,60,150,1,a+cw+18,dy,cw,"%",[this](int n){game_->terms.price=n;});
    stepper("客户预付",Input::Advance,t.advance,0,80,5,a+2*(cw+18),dy,cw,"%",[this](int n){game_->terms.advance=n;});
    stepper("交付时间",Input::Delivery,t.delivery,0,4,1,a+3*(cw+18),dy,cw," 周后",[this](int n){game_->terms.delivery=n;});
    const float qy=y+termsH+gap,qh=row(300),qw=(w-gap)/2;
    quoteCard(false,x,qy,qw,qh);
    quoteCard(true,x+qw+gap,qy,qw,qh);
    finish(qy+qh+20);
}

void App::quoteCard(bool rush,float x,float y,float w,float h) {
    const auto q=game_->quoteOrder(rush?"rush":"standard");
    auto& r=*renderer_;
    const float a=x+22,aw=w-44;
    const auto title=rush?"加急单":"普通单";
    panel(x,y,w,h);
    r.round(a,y+row(17),37,37,10,rush?Cream:Foam);
    r.icon(rush?Icon::Bolt:Icon::Folder,a+18.5f,y+row(17)+18.5f,21,rush?Brass:Teal);
    r.label(title,a+51,y+row(34),aw*.46f,19,Ink,Align::Left,true);
    badge(q.accepted?"可签约":"暂不可签",a+aw-115,y+row(34),115,q.accepted?Teal:Warn,q.accepted?Foam:Peach);
    const float cell=(aw-10)/2;
    r.label("合同总额",a,y+row(78),cell,13,Muted);
    r.label(cash(q.gross),a,y+row(108),cell,23,Ink,Align::Left,true);
    r.label(q.advance>q.cost?"签约净流入":"签约净垫付",a+cell+10,y+row(78),cell,13,Muted);
    r.label(cash(std::abs(q.cost-q.advance)),a+cell+10,y+row(108),cell,23,Ink,Align::Left,true);
    r.rectangle(a,y+row(136),aw,1,Line);
    const std::string due=week(q.due)+"收 "+cash(q.gross-q.advance);
    r.label(resourceName(q.resource)+" "+to_string(q.needed)+" / "+to_string(q.available)+
           "     ·     "+week(q.deliverWeek)+"交付",a,y+row(161),cell,14,Muted);
    r.label(due,a+cell,y+row(161),cell+10,14,Teal,Align::Right,true);
    r.label(q.accepted?"垫付 "+cash(q.cost)+"     ·     客户预付 "+cash(q.advance):q.reason,
            a,y+row(198),aw,14,q.accepted?Muted:Warn,Align::Left,false,true);

    const float by=y+h-row(66),bw=aw*.47f;
    const auto* c=game_->company(game_->selectedCompany);
    const int counter=(!q.accepted && q.needed<=q.available && !c->ordered && !game_->state().ended && desk_.ownership>50)?
        game_->counterPrice(rush?"rush":"standard"):0;
    if(c->ordered || game_->state().ended) {
        button("查看合同",a,by,bw,row(44),[this]{orderTab_=1;scroll_=0;},Style::Plain,Icon::Book);
    } else if(counter>0 && game_->terms.price>counter) {
        button("接受还价 "+to_string(counter)+"%",a,by,bw,row(44),
               [this,counter]{game_->terms.price=counter;},Style::Selected,Icon::Check);
    } else if(q.needed>q.available) {
        button("补充资源",a,by,bw,row(44),[this]{orderTab_=2;scroll_=0;},Style::Plain,Icon::Box);
    } else if(!q.accepted) {
        button("资金与预算",a,by,bw,row(44),[this]{navigate(Page::Finance);},Style::Plain,Icon::Wallet);
    } else {
        r.label(rush?"Alt + R":"Alt + S",a,by+row(22),bw,13,Muted);
    }
    button(std::string("预览")+title,a+aw-bw,by,bw,row(44),[this,rush]{game_->previewOrder(rush?"rush":"standard");},
        q.accepted?(rush?Style::Dark:Style::Primary):Style::Plain,Icon::Arrow,false,15);
}

void App::financePage() {
    auto& r=*renderer_;
    const auto* c=game_->company(game_->selectedCompany);
    const auto& s=game_->state();
    const float x=margin(),w=W()-2*x,y=body();
    pageTitle("资金管理",game_->companyName(c->id));
    pageTabs({"筹资与预算","往来账单","资金流水"},financeTab_,380);
    if(financeTab_==2) {ledgerPage(x,y,w);return;}
    if(financeTab_==1) {
        struct Bill {int due,id,unit;Money amount;bool incoming;};
        std::vector<Bill> bills;
        for(const auto& b:s.payables) bills.push_back({b.due,b.id,b.unit,b.amount,false});
        for(const auto& order:s.contracts) bills.push_back({order.due,order.id,order.unit,order.total-order.advance,true});
        std::stable_sort(bills.begin(),bills.end(),[](const Bill& a,const Bill& b){return a.due<b.due;});
        const float rh=row(56),first=y+row(80);
        const float h=std::max(row(264),row(100)+rh*bills.size());
        panel(x,y,w,h);
        title("集团待收与待付",x+22,y+row(32),w*.5f,Icon::Bills);
        r.label("按到期周排序，结算时自动收付",x+w*.48f,y+row(32),w*.52f-21,14,Muted,Align::Right);
        const float left=x+19,width=w-38;
        for(int i=0;i<int(bills.size());++i) {
            const auto& b=bills[i];const float cy=first+i*rh+rh*.5f;
            bool over=false;
            if(b.incoming) over=hot("查看应收合同 #"+to_string(b.id),{left,cy-rh/2,width,rh},[this,id=b.id]{
                selectedContract_=id;showDialog(Dialog::Contract);});
            if(over) r.round(left,cy-rh/2,width,rh,7,Foam);
            r.rectangle(left,cy-rh/2,width,1,Line);
            badge(b.incoming?"应收":"应付",left+5,cy,80,b.incoming?Teal:Warn,b.incoming?Foam:Peach);
            r.label((b.incoming?"合同尾款 #":"供应账单 #")+to_string(b.id),left+107,cy,width*.18f,14,Ink);
            r.label(game_->companyName(b.unit),left+.31f*width,cy,width*.28f,14,Muted,Align::Left,false,true);
            r.label(b.due==s.week?"本周末":week(b.due)+"末",left+.61f*width,cy,width*.15f,14,b.due==s.week?Brass:Muted);
            r.label(change(b.incoming?b.amount:-b.amount)+" 元",left+.765f*width,cy,width*.235f-10,16,b.incoming?Teal:Warn,Align::Right,true);
        }
        if(bills.empty()) {
            r.icon(Icon::Check,x+w/2,y+row(109),42,Teal);
            r.label("当前没有未结清的合同尾款或供应商账单",x+22,y+row(162),w-44,16,Muted,Align::Center);
            button("洽谈订单",x+w/2-94,y+row(192),188,row(43),[this]{navigate(Page::Orders);},Style::Primary,Icon::Folder);
        }
        finish(y+h+20);return;
    }
    const float left=w*.41f,gap=16,rx=x+left+gap,rw=w-left-gap,h=row(438);
    panel(x,y,left,h);
    const float a=x+23,aw=left-46;
    title("业务资金",a,y+row(33),aw,Icon::Wallet);
    r.label("可安排资金",a,y+row(88),aw,14,Muted);
    r.label(cash(desk_.spendable),a,y+row(127),aw,31,Teal,Align::Left,true);
    r.rectangle(a,y+row(166),aw,1,Line);
    valueLine("账面余额",cash(desk_.cash),a,y+row(198),aw);
    valueLine("可调用余额",cash(desk_.wallet),a,y+row(237),aw);
    valueLine("已承诺供应商款",cash(desk_.committed),a,y+row(276),aw);
    valueLine("业务周预算",desk_.weeklyBudget<0?"不限额":cash(desk_.weeklyBudget),a,y+row(315),aw);
    valueLine("本周已用预算",cash(desk_.spent),a,y+row(354),aw);
    const auto* payer=c->org==group::Org::Division?game_->company(1):c;
    valueLine("法人贷款余额",cash(payer->debt),a,y+row(400),aw,payer->debt?Warn:Teal,true);

    panel(rx,y,rw,h);
    const float b=rx+22,bw=rw-44,half=(bw-12)/2;
    title("资金安排",b,y+row(33),bw,Icon::Bank);
    field("操作金额（元）",Input::Amount,to_string(amount_),b,y+row(70),half);
    button("全部还清",b+half+12,y+row(97),half,row(39),[this,payer]{previewCommand("repay","",payer->debt);},Style::Plain,Icon::Check,payer->debt<=0);
    const std::string verbs[]={"borrow","repay","budget","budget","fund","dividend"};
    const std::string labels[]={"申请借款","偿还贷款","设置周预算","解除预算上限","总部拨款","向总部分红"};
    const Icon icons[]={Icon::In,Icon::Out,Icon::Sliders,Icon::Refresh,Icon::Buildings,Icon::Coin};
    const bool canTransfer=c->id!=1 && c->org!=group::Org::Division && desk_.ownership>50;
    for(int i=0;i<6;++i) {
        const bool off=s.ended || desk_.ownership<=50 || (i>=4 && !canTransfer) ||
            (i==1 && payer->debt==0) || (i==3 && c->weeklyBudget<0);
        button(labels[i],b+(i%2)*(half+12),y+row(165.f+(i/2)*58),half,row(44),
               [this,i,verb=verbs[i]]{previewCommand(verb,"",i==3?-1:amount_);},
               i==0?Style::Primary:Style::Plain,icons[i],off);
    }
    const auto info=desk_.ownership<=50?"当前仅持有少数股权，不能直接支配这家公司的资金。":
        !canTransfer?"选择尚未并入总部的控股子公司后，可从总部拨款或向总部分红。":
        "拨款从总部转入当前公司。宣派分红后，总部按持股比例收款。";
    r.text(info,b,y+row(354),14,Muted,int(bw));
    finish(y+h+20);
}
} // namespace gui
