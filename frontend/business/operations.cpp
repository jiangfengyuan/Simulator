#include "desk.hpp"

#include <algorithm>
#include <stdexcept>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;

namespace {
string duration(world::Tick ticks) {
    const auto d=ticks/world::Day,h=ticks%world::Day/4,m=ticks%4*15;
    return (d?to_string(d)+" 天 ":"")+(h?to_string(h)+" 小时 ":"")+(m?to_string(m)+" 分钟":"");
}
string settlement(const world::Unit& unit,const world::Quote& q) {
    if(q.starter) return "提交服务记录后收款";
    if(unit.kind==world::Bank) return q.mandated?"通过复核即收服务费，银行收本息":to_string(q.term)+" 天后收回本金和利息";
    if(unit.kind==world::Fund) return "按每 30 天的组合表现计费";
    if(unit.kind==world::Broker) return "承保后 "+to_string(q.term)+" 天结佣，退保可冲回";
    return q.term?"验收后 "+to_string(q.term)+" 天回款":"交付验收后收款";
}
}
string WorldDesk::quoteLine(const world::Quote& q) const {
    if(!q.reason.empty()) return q.reason;
    return q.buyer+"    /    "+q.product+" × "+to_string(q.units)+" "+q.unit;
}
void WorldDesk::today() {
    const auto& data=w();
    const auto& unit=u();
    const auto& route=world::route(unit.kind);
    const float x=a.margin(),b=a.W()-2*x,y=137,wide=b*.625f-8,left=x+wide+16,narrow=b-wide-16;
    if(session->needsReload()) {
        a.scrollArea(119,a.H(),a.scroll_);
        a.panel(x,y,b,222,Pine);
        const auto date=world::date(data.now);
        const float picture=std::min(470.f,b*.43f);
        cityscape({x+b-picture-1,y+1,picture,220},unit.city,date.year,unit.kind,
                  date.hour+date.minute/60.f,unit.stock,false,Pine);
        const float width=b-picture-42;
        label("只读账簿    /    "+slot,x+24,y+31,width,15,Mint,true);
        label("账目截至 "+world::stamp(data.now),x+24,y+79,width,28,White,true);
        label("存档已有变化。重新读取后才能继续经营。",x+24,y+120,width,16,Honey);
        button("查看财务明细",x+24,y+153,192,46,[this]{open(Finance);},Style::Gold,Icon::Report);
        button("查看在办业务",x+228,y+153,188,46,[this]{open(Jobs);},Style::Glass,Icon::List);
        const auto day=world::today(data);
        const float col=(b-40)/4;
        a.panel(x,y+237,b,90);
        metric("账面现金",money(data.book.cash()),x+20,y+254,col-12);
        metric("本日收入",money(day.sales),x+20+col,y+254,col-12);
        metric("本日利润",money(day.profit),x+20+2*col,y+254,col-12);
        metric("现金净变化",money(day.change),x+20+3*col,y+254,col-12);
        recentActivity(x,y+342,b);
        return;
    }
    if(!data.bankrupt && (world::pendingDecision(data) || !world::trading(unit))) {
        const bool pending=world::pendingDecision(data);
        a.scrollArea(119,a.H(),a.scroll_);
        a.panel(x,y,b,288,Pine);
        label(pending?"历史条件发生变化，时钟已暂停":world::standingName(unit.standing),x+24,y+39,b-48,23,White,true);
        const auto reason=pending?world::decisionMessage(data):unit.ruling;
        const int font=std::min(16,21*100/a.game_->textScale);
        r().text(reason,x+24,y+75,font,Honey,int(b-48));
        label("库存、账款及已签合同保留在原网点。可从企业集团切换至仍在经营的网点。",x+24,y+184,b-48,15,Mint);
        if(pending) button("查看处置选项",x+24,y+211,235,50,[this]{review();},Style::Gold,Icon::Alert);
        else button("处理原合同",x+24,y+211,235,50,[this]{open(Jobs);},Style::Gold,Icon::List);
        button("查看历史依据",x+276,y+211,235,50,[this]{showHistory(u().city,u().kind,2);},Style::Glass,Icon::Book);
        button("查看资产与债务",x+528,y+211,235,50,[this]{open(Finance);},Style::Glass,Icon::Bank);
        end(y+310);
        return;
    }
    const auto q=world::feasibleOffer(data,selected,staffRunning());
    const auto cmd=world::recommended(data,selected);
    const auto due=world::nextDecision(data,selected);
    const auto* next=cmd.target?world::job(data,cmd.target):nullptr;
    if(cmd.op==Op::Acknowledge) {
        for(const auto& j:data.jobs)
            if(j.site==selected && j.due==due) {next=&j;break;}
    }
    auto day=world::today(data);
    const bool closed=!data.days.empty() && data.days.back().time==data.now &&
                      !day.sales && !day.profit && !day.change && !day.completed;
    if(closed) day=data.days.back();
    const bool delegated=staffRunning();
    const auto cost=world::dailyCost(data),free=world::availableCapital(data);
    const bool bankrupt=data.bankrupt;
    const bool first=guideRetail && selected==1 && data.days.empty() && !bankrupt;
    const bool wait=cmd.op==Op::Acknowledge && !bankrupt;
    const bool eligible=!bankrupt && !unit.licensed && world::highBarrier(unit.kind);
    const auto permit=eligible?world::permit(data,selected):world::Permit{};
    const bool partnership=eligible && permit.mandateGap.empty();
    const bool ready=eligible && unit.stopUntil<=data.now && (partnership || permit.gap.empty());
    const auto gap=world::sevenDayGap(data);
    const bool blocked=wait && !next && !delegated && q.reason.empty() && !q.used;
    const bool loanBlocked=wait && !next && !delegated && unit.kind==world::Bank && q.principal && !q.reason.empty();
    const auto change=world::adjustment(data,selected);
    const bool repricing=(blocked && q.contribution<=0) || loanBlocked;
    const bool remedy=!bankrupt && !repricing && !delegated && !next &&
        ((blocked && world::fundingGap(data,q)) || (world::overdueBalance(data) && wait));
    a.scrollArea(119,a.H(),a.scroll_);
    a.panel(x,y,wide,288,Pine);
    const float l=x+22,c=wide-44;
    const auto date=world::date(data.now);
    const float hour=date.hour+date.minute/60.f;
    if(lightDay!=data.now/world::Day) {lightDay=data.now/world::Day;daylight.reset();}
    const float light=a.animate(daylight,hour,660);
    const float sceneWidth=std::min(376.f,wide*.445f);
    const float copy=c-sceneWidth*.66f;
    cityscape({x+wide-sceneWidth-1,y+1,sceneWidth,193},unit.city,date.year,unit.kind,light,unit.stock,
              !bankrupt && hour>=8 && hour<20 && unit.stopUntil<=data.now,Pine);
    r().icon(Icon::Flag,l+9,y+30,19,Gold);
    label("第 "+to_string(week())+" 周   /   "+(first?"广州商店的第一天":world::milestone(data)),
          l+29,y+30,copy-29,15,Mint,true);
    string name=world::nextStep(data,selected);
    if(first && data.completed && wait) name="结账，看看今天赚了多少";
    if(remedy) name="检查账款并安排资金";
    if(repricing) name=loanBlocked?"当前授信条件无法通过":"这笔报价无法覆盖直接成本";
    string headline=name,details=quoteLine(q);
    if(!remedy && !bankrupt && !next && (cmd.op==Op::Accept || cmd.op==Op::Buy)) {
        if(q.starter) headline="先靠"+q.product+"赚服务费";
        else if(unit.kind==world::Retail) headline="附近居民想买 "+to_string(q.units)+" 件日用品";
        else if(unit.kind==world::Bank) headline=unit.mandated?"为合作银行核验贷款申请":"企业申请 "+money(q.principal)+" 周转款";
        else if(unit.kind==world::Broker) headline="帮客户比较保险方案";
        else if(unit.kind==world::Fund) headline="为客户管理受托资产";
        else headline=string(route.customer)+"需要"+q.product;
        if(world::financial(unit.kind) && !q.starter)
            details=q.buyer+"   /   "+(unit.kind==world::Bank?"本金 ":unit.kind==world::Fund?"受托 ":"保费 ")+money(q.principal)+
                (q.mandated?"    我方服务费 ":unit.kind==world::Bank?"    预计利息 ":unit.kind==world::Fund?"    首期管理费 ":"    预计佣金 ")+
                money(q.mandated?q.service:q.total);
        else details=q.buyer+"   /   "+to_string(q.units)+" "+q.unit+" × "+money(q.price)+"    预计收入 "+money(q.total);
    }
    if(next) {
        details=world::describe(data,*next);
        if(!remedy && cmd.op==Op::Start) headline=next->starter?"客户已确认，开始整理资料":"客户已确认，可以开工";
        else if(!remedy && cmd.op==Op::Deliver) {
            if(next->mandated && next->kind==world::Bank) headline="银行复核后可收 "+money(next->service);
            else if(next->starter || (!next->term && !next->partner))
                headline="交付后可收 "+money(next->gross-next->advance);
            else headline="已完工，交付后进入结算";
        }
    }
    if(delegated) {
        if(closed) {
            headline=q.used?"已结账，还有 "+to_string(q.used)+" 笔业务在办":"已结账，员工下一营业日继续工作";
            details="集团今日交付 "+to_string(day.completed)+" 笔    /    本店 "+to_string(unit.staff)+
                    " 人    /    次日预算 "+money(unit.budget);
        } else {
            headline="全程委托中，员工负责接洽与交付";
            details=to_string(unit.staff)+" 人    /    在办 "+to_string(q.used)+" 笔    /    已用预算 "+money(unit.spent)+
                    "，每日上限 "+money(unit.budget);
        }
    }
    if(!change.title.empty()) {
        headline="团队暂缓接单，需要你决定";
        details=change.reason;
    }
    label(headline,l,y+80,copy,28,White,true);
    if(bankrupt) details="历史与失败记录已保留，选择新的经营路线后重新开业。";
    label(details,l,y+122,copy,16,Honey,true);
    string help;
    if(bankrupt) help="限制扩张至 "+world::stamp(data.restrictedUntil,false);
    else if(next && cmd.op==Op::Start) help="预计用时 "+duration(next->duration)+"    ·    完成后点击「"+(next->starter?string("提交记录并收款"):
            next->mandated?q.handover:string(route.handover))+"」";
    else if(next) help=world::status(data,*next);
    else if(cmd.op==Op::Buy) help="购入 "+to_string(cmd.value)+" "+route.unit+" 需付 "+money(world::stockPrice(data,selected,cmd.option!=0)*cmd.value)+
        "，售出后计入成本。";
    else if(cmd.op==Op::Accept) help="扣除直接成本等，预计剩 "+money(q.contribution)+"    ·    "+duration(q.duration)+"    ·    "+settlement(unit,q);
    else help="下一事件  "+world::stamp(due)+"    /    可同时经营其他网点";
    if(first && data.completed && wait) help="20:00 支付工资和房租。营业有利润，现金也可能减少。";
    if(delegated) help="下次结账 "+world::stamp(world::nextClose(data.now))+"。遇到异常、超预算或现金不足会暂停。";
    if(remedy || repricing) help=world::overdueBalance(data)?"催收应收款、偿付欠款或申请重组。":world::tradingAdvice(data,selected,q);
    if(delegated && closed && q.used && next && next->stage==world::Stage::Working)
        help="最近一笔预计 "+world::stamp(next->due)+" 完工，员工会继续办理。";
    if(!change.title.empty()) help="可先预览再确认，也可以到「员工授权」或「客户报价」自行调整。";
    label(help,l,y+161,copy,15,White);
    r().rectangle(l,y+191,c,1,alpha(Mint,76));
    string action=wait?"推进至 "+world::stamp(due):name;
    if(first && data.completed && wait) action="结算首日";
    if(remedy) action="查看财务";
    if(repricing) action="比较报价与客群";
    if(delegated) action="员工经营至日结";
    if(!change.title.empty()) action=change.title;
    button(action,l,y+212,c*.65f,53,[this,remedy,repricing,change]{
        if(!change.title.empty()) preview(change.proposal,change.title);
        else if(remedy) open(Finance);
        else if(repricing) open(Offers);
        else recommend();
    },Style::Gold,(wait || delegated) && !remedy && !repricing?Icon::Fast:Icon::Arrow);
    if(!change.title.empty()) button("保持原策略",l+c*.65f+12,y+212,c*.35f-12,53,[this]{
        simulate(w().now+1);
    },Style::Glass,Icon::Calendar);
    else if(delegated) button("经营一周",l+c*.65f+12,y+212,c*.35f-12,53,[this]{
        const auto target=world::nextClose(w().now)+6*world::Day;
        simulate(target);
        if(pop==None && w().now==target && w().attention.empty()) {reportDays=7;popup(Period);}
    },Style::Glass,Icon::Calendar);
    else button("全部业务",l+c*.65f+12,y+212,c*.35f-12,53,[this]{open(Jobs);},Style::Glass,Icon::List);
    a.panel(left,y,narrow,288);
    const float p=left+18,e=narrow-36;
    a.title("现金与利润",p,y+30,e-100,Icon::Wallet);
    button("查账",p+e-85,y+13,85,34,[this]{open(Finance);},Style::Ghost,Icon::Report);
    const int samples=std::min(7,int(data.days.size()));
    const auto cash=money(data.book.cash());
    const bool trend=samples>=2 && r().measure(cash,26,0,true).width<e-122;
    label(cash,p,y+77,trend?e-122:e,28,gap?Warn:Pine,true);
    if(trend) {
        const auto firstDay=data.days.end()-samples;
        auto low=firstDay->cash,high=low;
        for(auto day=firstDay;day!=data.days.end();++day) {
            low=std::min(low,day->cash);high=std::max(high,day->cash);
        }
        const auto tint=firstDay->cash<=data.days.back().cash?Teal:Brass;
        label("近 "+to_string(samples)+" 日结余",p+e-112,y+56,112,12,Muted,false,Align::Right);
        Point last{};
        for(int i=0;i<samples;++i) {
            const auto value=(firstDay+i)->cash;
            const float t=low==high?.5f:float(double(value-low)/double(high-low));
            const Point pt{p+e-103+100.f*i/(samples-1),y+93-21*t};
            if(i) r().line(last.x,last.y,pt.x,pt.y,tint,2);
            r().dot(pt.x,pt.y,i==samples-1?3.f:2.f,tint);last=pt;
        }
    }
    label("可用 "+money(free)+"    /    日支出 "+money(cost),p,y+108,e,14,Muted);
    label(gap?"七日资金缺口 "+money(gap):"七日内预计无缺口  ·  可扩张 "+money(world::freeForGrowth(data)),
          p,y+131,e,14,gap?Warn:Teal,true);
    r().rectangle(p,y+143,e,1,Line);
    a.valueLine(closed?"结账收入":"本日收入",money(day.sales),p,y+171,e);
    a.valueLine(closed?"结账利润":"本日利润",money(day.profit),p,y+207,e,day.profit<0?Warn:Teal,true);
    a.valueLine("现金净变化",money(day.change),p,y+247,e,day.change<0?Brass:Teal,true);
    const float strip=y+303;
    const bool urgent=!data.attention.empty();
    const bool latest=feedbackAt==data.now && !feedback.empty();
    string activity=urgent?data.attention:latest?feedback:world::message(data);
    if(!urgent && ready)
        activity=string(partnership?"已达到合作条件，申请后由持牌机构出资":"已达到自营条件，申请后由集团承担经营风险")+
                 "    /    审核费 "+money(permit.cost)+"，1 天后启用";
    else if(!urgent && !latest && !data.spec.challenge && !bankrupt) {
        if(closed && data.book.get(world::Work)>0)
            activity="集团在办业务和在途商品占用 "+money(data.book.get(world::Work))+"，这部分资金已付或应付，交付时才结转成本。";
        else if(next) activity=next->stage==world::Stage::Working?
            "这笔业务正在办理。可直接推进到完成时刻，也可利用空余工位接待其他客户。":
            "在「业务交付」查看每笔业务的状态、截止时间和收款进度。";
        else if(eligible && !unit.mandated && unit.paidBatches>=permit.completed)
            activity="起步服务已达标。"+permit.gap+"，在「员工授权」查看条件。";
        else if(first && !data.completed)
            activity="按金色按钮查看这笔生意对现金的影响。确认后才会扣款或收款。";
        else if(q.reason.empty() && q.contribution>0) {
            activity="每笔预计贡献 "+money(q.contribution)+"    /    "+world::breakEven(data,selected,q);
        } else if(!data.days.empty()) {
            const auto& report=data.days.back();
            activity="上次结账    利润 "+money(report.profit)+"    /    现金变化 "+money(report.change)+"    /    「财务报表」查看明细";
        }
    }
    r().round(x,strip,b,51,5,urgent?Peach:Foam);
    r().icon(urgent?Icon::Alert:Icon::Check,x+24,strip+26,19,urgent?Warn:Teal);
    label(activity,x+46,strip+26,b-208,15,urgent?Warn:Pine,true);
    if(urgent && !bankrupt) button("知道了",x+b-147,strip+7,135,37,[this]{
        world::Command cmd;cmd.op=Op::Acknowledge;cmd.site=selected;
        proposed=session->preview(cmd);
        commit();
    },Style::Ghost);
    else if(ready) act(partnership?"申请持牌合作":"申请自营资格",x+b-147,strip+7,135,37,
                       partnership?Op::Mandate:Op::Licence,0,0,0,Style::Primary);
    else if(eligible) button(unit.delivered && (unit.staff<permit.staff || unit.skill<permit.skill)?"招聘与培训":"资格条件",
                             x+b-147,strip+7,135,37,[this]{open(People);},Style::Ghost,Icon::Flag);
    else button("经营指南",x+b-147,strip+7,135,37,[this]{popup(Help);},Style::Ghost,Icon::Book);
    float flow=strip+66;
    if(!bankrupt) workflow(x,flow,b,first,q,next,cmd.op);
    if(!first) {
        if(!bankrupt) flow=priorities(x,flow+132,b);
        a.panel(x,flow,b,116);
        const float col=(b-38)*.25f;
        metric(q.reason.empty()?"剩余需求":"潜在需求",to_string(bankrupt?0:q.available)+" "+q.unit,x+19,flow+15,col-12);
        metric("工位占用",to_string(q.used)+" / "+to_string(q.capacity),x+19+col,flow+15,col-12);
        metric(world::stockBased(unit.kind)?"现货":"团队",world::stockBased(unit.kind)?to_string(unit.stock)+" "+route.unit:
               to_string(unit.staff)+" 人",x+19+col*2,flow+15,col-12);
        metric("本店交付",to_string(unit.delivered)+" 笔",x+19+col*3,flow+15,col-12);
        label((q.starter?string("先靠服务收费积累客户和信用，满足条件后")+(world::financial(unit.kind)?"可与持牌机构合作":"可申请自营"):string(route.risk))+
              "    /    "+(unit.entry==world::Establishment::Local?world::form(unit.city,data.now,unit.kind,unit.licensed):
                string(unit.entry==world::Establishment::Acquired?"收购网点":"新设网点")+" · "+
                world::chronicle::evaluate(data.spec.city,unit.city,data.now,unit.kind,
                    unit.entry==world::Establishment::Acquired?world::chronicle::Action::Acquire:world::chronicle::Action::Branch).form)+
              (unit.mandated?"  ·  已与持牌机构合作":""),x+19,flow+90,b-38,14,Muted);
    }
    float bottom=flow+132;
    if(eligible) {
        a.panel(x,bottom,b,129);
        label(unit.mandated?"持牌机构合作中  /  可继续筹备自营资格":"起步业务  /  "+string(route.starter),x+19,bottom+27,b-256,17,Teal,true);
        label((unit.paidBatches>=permit.completed?"回款已达标":"已回款 "+to_string(unit.paidBatches)+" / "+to_string(permit.completed)+" 批")+
            "    员工 "+to_string(unit.staff)+" / "+to_string(permit.staff)+
            " 人    技能 "+to_string(unit.skill)+" / "+to_string(permit.skill)+"    信用 "+to_string(data.credit)+" / "+to_string(permit.credit),
            x+19,bottom+63,b-248,15,Ink);
        label("自营条件  "+(permit.gap.empty()?"已满足":permit.gap),x+19,bottom+99,b-248,14,Muted);
        button("团队与资格",x+b-211,bottom+40,189,48,[this]{open(People);},Style::Selected,Icon::People);
        bottom+=144;
    }
    recentActivity(x,bottom,b);
}
void WorldDesk::recentActivity(float x,float bottom,float b) {
    const auto& data=w();
    a.panel(x,bottom,b,156);
    a.title("最近动态",x+20,bottom+27,b-232,Icon::Clock);
    button("查看日报",x+b-174,bottom+10,155,37,[this]{statementTab=0;popup(Statement);},Style::Ghost,Icon::Report,data.days.empty());
    for(int i=0;i<3 && i<int(data.events.size());++i) {
        const auto& event=data.events[data.events.size()-1-i];
        label(world::stamp(event.time),x+20,bottom+65+i*32,170,14,Muted);
        label(event.note,x+205,bottom+65+i*32,b-224,14,Ink);
    }
    end(bottom+156);
}
float WorldDesk::priorities(float x,float y,float width) {
    using P=world::Priority;
    const auto tasks=world::priorities(w(),selected);
    if(tasks.empty()) return y;
    const float height=55+float(tasks.size())*54;
    a.panel(x,y,width,height);
    a.title("需要你决定",x+19,y+27,width-38,Icon::Flag);
    for(std::size_t i=0;i<tasks.size();++i) {
        const auto item=tasks[i];
        const float row=y+49+i*54;
        r().rectangle(x+19,row-4,width-38,1,Line);
        label(item.title,x+20,row+21,width*.29f-26,15,Pine,true);
        label(item.detail,x+width*.29f,row+21,width*.71f-172,14,Muted);
        const auto dest=item.destination;
        button(dest==P::Work?"查看业务":dest==P::Cashflow?"安排资金":dest==P::Team?"管理团队":
               dest==P::Pricing?"调整报价":"查看处置",x+width-150,row+2,130,39,[this,item] {
            if(item.destination==P::Policy) {review();return;}
            if(item.destination==P::Cashflow) {open(Finance);return;}
            if(item.site!=selected) select(item.site);
            if(item.destination==P::Work) {open(Jobs);pinnedJob=item.job;jobPage=0;}
            else open(item.destination==P::Team?People:Offers);
        },Style::Selected,Icon::Arrow);
    }
    return y+height+15;
}
void WorldDesk::workflow(float x,float y,float width,bool first,const world::Quote& q,const world::Job* job,Op op) {
    using world::Stage;
    const auto& data=w();
    const bool starter=job?job->starter:q.starter;
    const bool financial=world::financial(u().kind) && !starter;
    const bool bank=financial && u().kind==world::Bank;
    const bool mandate=job?job->mandated:q.mandated;
    const char* shop[]={"进货","确认顾客需求","陈列营业","收银交货","结算首日"};
    const bool buying=op==Op::Buy || op==Op::CreditBuy;
    const char* work[]={buying?"采购备货":"确认需求","备料或开工","等待完工","交付验收","跟进回款"};
    const char* service[]={"确认委托","开始服务","等待完成","提交记录","收服务费"};
    const char* finance[]={"受理申请","核对资料","等待完成",mandate?"递交复核":bank?"审批放款":"合同生效",
                            mandate && bank?"收服务费":bank?"收回本息":u().kind==world::Fund?"按期收费":"结算佣金"};
    const bool settled=guideRetail && selected==1 && data.days.size()==1 &&
        data.days.front().time==data.now && data.days.front().completed && u().delivered && !job;
    const auto task=(first || settled)?shop:starter?service:financial?finance:work;
    int step=0;
    if(settled) step=5;
    else if(first) {
        step=data.completed?4:u().stock?1:0;
        if(job && job->stage!=Stage::Inbound)
            step=(job->stage==Stage::Accepted || job->stage==Stage::Working)?2:3;
    } else if(job) {
        switch(job->stage) {
            case Stage::Accepted:case Stage::Inbound:step=1;break;
            case Stage::Working:case Stage::Review:step=2;break;
            case Stage::Ready:case Stage::Transit:step=3;break;
            default:step=4;break;
        }
    } else if(op==Op::Acknowledge && u().delivered && data.dailyJobs) step=5;
    a.panel(x,y,width,116);
    const float cell=(width-32)/5;
    const int routeId=first || settled?-1:starter?-2:u().kind;
    if(markUnit!=selected || markRoute!=routeId) {
        markUnit=selected;markRoute=routeId;workMark.reset();
    }
    const float position=a.animate(workMark,float(step),395);
    const float start=x+33,track=4*cell,nodeX=start+std::min(4.f,position)*cell;
    r().rectangle(start,y+55,track,2,Line);
    if(nodeX>start) r().rectangle(start,y+55,nodeX-start,2,Teal);
    for(int i=0;i<5;++i) r().dot(start+cell*i,y+56,3,i<step?Teal:Line);
    r().dot(nodeX,y+56,6,Paper);
    r().dot(nodeX,y+56,5,Teal);
    r().dot(nodeX,y+56,2.6f,Gold);
    for(int i=0;i<5;++i) {
        const float left=x+16+i*cell;
        const auto color=i==step?Teal:i<step?Pine:Muted;
        r().dot(left+17,y+27,14,i==step?Teal:i<step?Foam:Linen);
        if(i<step) r().icon(Icon::Check,left+17,y+27,14,Teal);
        else label(to_string(i+1),left+3,y+27,28,14,i==step?White:Muted,true,Align::Center);
        label(task[i],left+40,y+27,cell-47,15,color,true);
    }
    const char* tips[]={"先为附近的居民备货。进货会占用现金，剩下的商品可以留到明天。","有了库存，确认今天愿意购买的数量。此时顾客还没有付款。",
        "准备好商品后开始营业，时间暂停时点击「下一事件」即可完成营业。","到营业结束时，点击「收银交货」。商品卖出后才会确认收入。","对照工资、房租、剩余库存，看看利润和现金相差在哪里。"};
    string tip;
    if(settled) tip="首日已结账。还剩 "+to_string(u().stock)+" 件商品，明天开门前可以先看看「客户报价」。";
    else if(first && job && job->stage==Stage::Working)
        tip="正在营业。点击「下一事件」前往 "+world::stamp(job->due)+"，再收银交货。";
    else if(first) tip=tips[step];
    else if(staffRunning()) tip="「经营一周」推进七次日结，遇到异常会暂停，结束后查看经营复盘。可随时在「业务交付」亲自接手。";
    else if(job && job->stage==Stage::Review) tip="验收未通过。可以支付补救成本重新处理，也可以取消并承担损失。";
    else if(job && job->stage==Stage::Overdue) tip="到期未收款。打开「业务交付」选择催收、展期或核销。";
    else if(step==2) tip="点击金色按钮推进时间。遇到需要你处理的业务，游戏会自动暂停。";
    else if(starter) {
        const auto permit=world::permit(data,selected);
        if(u().paidBatches<permit.completed)
            tip="已回款 "+to_string(u().paidBatches)+" / "+to_string(permit.completed)+" 次起步服务。"+
                (u().delivered && !u().authorized?"可以招聘同事并全程委托。达到交付条件时会自动暂停。":
                 world::financial(u().kind)?"在「员工授权」组建团队、培训后申请持牌合作。":"在「员工授权」查看自营所需团队、信用和资本。");
        else if(permit.mandateGap.empty()) tip="可申请持牌合作，也可继续做起步服务。签约后需先亲自完成一笔新业务。";
        else if(permit.gap.empty()) tip="可申请自营资格。取得资格后，先亲自完成一笔新业务。";
        else tip="起步服务已达标。下一步，"+permit.gap+"。在「员工授权」查看详细条件。";
    } else if(bank) tip=mandate?"你为银行整理材料，复核通过就收服务费。本金、利息和贷款损失均归银行。":
        "放款时现金转成贷款资产。只有收到的利息才算收入，坏账和筹资会降低利润。";
    else if(financial) tip=u().kind==world::Broker?"保费归承保公司。保单生效后收取佣金，退保可能冲回。":
        "客户资产单独核算。每 30 天按组合规模收费，回撤可能引起赎回。";
    else if(buying) tip=world::perishables(u().kind)?"按今天的需求备料。用不完的原料会损耗，不能全部留到明天。":
        "采购先占用资金。用料或商品交给客户后，才转为已售成本。";
    else if(job && job->term) tip="交付确认收入，"+to_string(job->term)+" 天后收款。在「业务交付」跟进账期。";
    else if(op==Op::Acknowledge) tip="营业时间为 08:00 至 20:00。等候期间可以查看客户报价、备货或调整经营计划。";
    else tip="在「客户报价」调整价格和批量。确认需求后再开工，完工后记得交付。";
    label(tip,x+19,y+87,width-38,15,Teal);
}

void WorldDesk::offers() {
    const auto& data=w();
    const auto& unit=u();
    const int id=unit.id,k=unit.kind;
    const auto m=world::localMarket(data,unit);
    const auto q=world::quote(data,id,count);
    const bool financial=world::financial(k) && !q.starter;
    const bool bank=financial && k==world::Bank;
    const bool stockBased=world::stockBased(k) && !q.starter;
    const bool ready=q.reason.empty();
    const float x=a.margin(),b=a.W()-2*x,y=136,left=b*.58f-8,right=b-left-16,l=x+19,c=left-38,t=x+left+16,p=t+17,e=right-34;
    a.scrollArea(119,a.H(),a.scroll_);
    const float h=bank?513.f:458.f;
    a.panel(x,y,left,h);
    a.title("客户与单笔测算",l,y+29,c-272,Icon::Briefcase);
    button("比较三套方案",l+c-266,y+12,129,35,[this]{a.scroll_=a.maxScroll_;},Style::Selected,Icon::Chart);
    a.badge(q.starter?"起步服务":unit.mandated?"持牌合作":"自营业务",l+c-124,y+29,124);
    label(q.buyer,l,y+71,c,18,Pine,true);
    label(q.product+"  ·  "+q.work+"  →  "+q.handover,l,y+103,c,15,Muted);
    r().rectangle(l,y+125,c,1,Line);
    if(ready) {
        metric(financial?(bank?"贷款本金":k==world::Broker?"客户保费":"受托资产"):"单价 / "+q.unit,
            money(financial?q.principal:q.price),l,y+141,c/3-10);
        metric(q.mandated?"我方服务费":bank?"合同利息":financial?(k==world::Broker?"预计佣金":"首期管理费"):"预计收入",
            money(q.mandated?q.service:q.total),l+c/3,y+141,c/3-10);
        metric("预计贡献",money(q.contribution),l+2*c/3,y+141,c/3,q.contribution>0?Pine:Warn);
        label("直接成本 "+money(q.cost)+"    渠道及交易费 "+money(q.fee)+(q.mandated && bank?"    银行风险预估 ":"    风险预估 ")+money(q.riskLoss),l,y+220,c,14,Ink);
        if(bank) {
            label((q.mandated?"合作方":"本行")+string("利息 ")+money(q.total)+"    预计资金成本 "+money(q.funding)+
                "    年化 "+world::pct(unit.rate),l,y+250,c,14,Ink);
            label(string(q.mandated?"银行承担":"本行承担")+" · 逾期概率 "+world::pct(q.defaultBps)+
                "    违约损失率 "+world::pct(q.lgd)+"    风险本金 "+money(q.principal),l,y+279,c,14,Muted);
        }
        const auto gap=world::fundingGap(data,q);
        label("预计完工 "+world::stamp(q.ready)+"    回款 "+world::stamp(q.receipt),l,y+h-207,c,14,Teal,true);
        label("先垫 "+money(q.upfront)+"    周转预留 "+money(q.bridge)+
              (gap?"    缺口 "+money(gap):"    "+settlement(unit,q)),l,y+h-175,c,14,gap?Warn:Ink);
        label(world::breakEven(data,id,q),l,y+h-141,c,14,q.contribution>0?Brass:Warn);
    } else {
        r().round(l,y+150,c,80,5,Peach);
        label(q.reason,l+12,y+190,c-24,16,Warn,true);
        label("检查客群、价格、批量或开业时间。已有业务仍可在交付页处理。",l,y+262,c,14,Muted);
    }
    label("剩余需求 "+to_string(q.available)+" "+q.unit+"    工位 "+to_string(q.used)+" / "+to_string(q.capacity)+
          (q.clientLimit?"    服务容量 "+to_string(q.clients)+" / "+to_string(q.clientLimit):""),l,y+h-96,c,15,Muted);
    const float share=(c-18)/4;
    if(bank) {
        act("婉拒并看下一份",l,y+h-69,share*1.75f+6,47,Op::Pass,0,0,0,Style::Plain,
            !q.available || data.now%world::Day<32 || data.now%world::Day>=80);
    } else {
        button("批量  "+to_string(q.units),l,y+h-69,share,47,[this,q]{
            integer("本次数量","0 表示按当前需求与单批容量自动选择。",q.units,0,10000,[this](int n){count=n;});
        },Style::Plain,Icon::Pencil);
        button("自动",l+share+6,y+h-69,share*.75f,47,[this]{count=0;},Style::Plain,Icon::Refresh);
    }
    if(!ready && !data.bankrupt && (data.now%world::Day<32 || data.now%world::Day>=80)) {
        button("推进至营业时间",l+share*1.75f+12,y+h-69,c-share*1.75f-12,47,[this]{
            const auto day=w().now/world::Day+(w().now%world::Day>=80?1:0);
            simulate(day*world::Day+32);
        },Style::Primary,Icon::Fast);
    } else {
        const bool risk=ready && (q.contribution<=0 || world::fundingGap(data,q));
        const auto action=risk?"查看风险并确认":bank?"受理这份申请":"确认需求  ·  "+to_string(q.units)+" "+q.unit;
        act(action,l+share*1.75f+12,y+h-69,c-share*1.75f-12,47,Op::Accept,q.units,0,0,risk?Style::Danger:Style::Primary,!ready);
    }
    a.panel(t,y,right,465);
    a.title("定价与获客",p,y+28,e,Icon::Chart);
    label("触达 "+to_string(q.audience)+"    转化 "+world::pct(q.conversion)+"    复购倾向 "+world::pct(q.repeat),p,y+69,e,14,Teal,true);
    if(bank) {
        label("金额由客户提出，向下滚动可改利率、期限和筛选标准。",p,y+112,e,14,Brass);
    } else {
        const string pricing=financial?(k==world::Broker?"保障规模":"管理费率"):"销售单价";
        label(pricing+"  /  市场基准",p,y+112,e*.52f,14,Muted);
        button(to_string(unit.price)+"%",p+e*.54f,y+94,e*.46f,37,[this,pricing]{
            integer(pricing,"相对市场参照值的比例，填写 50 至 180。仅影响以后业务。",u().price,50,180,
                    [this,pricing](int n){propose(Op::Price,n,0,0,pricing);});
        },Style::Selected,Icon::Pencil);
    }
    label("目标客群",p,y+158,e,14,Muted);
    choice(q.starter?std::vector<Text>{"常规服务","基础服务","深度服务"}:
        std::vector<Text>{world::audienceName(k,0),world::audienceName(k,1),world::audienceName(k,2)},
        unit.segment,p,y+178,e,[this](int n){propose(Op::Segment,n);});
    label("服务与采购等级",p,y+243,e,14,Muted);
    choice({"经济","标准","精选"},unit.quality,p,y+262,e,[this](int n){propose(Op::Quality,n);});
    choice({"线下","拓展线上"},unit.channel,p,y+318,e,[this](int n){propose(Op::Channel,n);});
    world::Amount spend=0;
    world::Tick expires=0;
    for(const auto& ad:unit.campaigns) if(ad.segment==unit.segment && ad.end>data.now) {
        spend+=ad.cost;
        if(!expires || ad.end<expires) expires=ad.end;
    }
    label(spend?"本客群 "+money(spend)+" · 最近到期 "+world::stamp(expires):
          "本客群暂无推广。投放后持续 7 天，效果逐日减弱。",p,y+384,e,14,Muted);
    button("投放推广",p,y+403,e,43,[this,m]{amount("七日推广投入",Op::Promote,m.wage);},Style::Plain,Icon::Chart);
    float bottom=y+h+15;
    if(stockBased) {
        const auto cost=world::stockPrice(data,id);
        const auto alt=world::stockPrice(data,id,true);
        const int city=unit.partner && k==world::Retail?unit.partner:unit.city;
        const auto* supplier=world::firm(data,world::firmId(city,0));
        a.panel(x,bottom,left,270);
        a.title("供应与库存",l,bottom+27,c,Icon::Box);
        const int standard=world::usableStock(unit,1),premium=world::usableStock(unit,2);
        label("经济 "+to_string(unit.stock-standard)+"    标准 "+to_string(standard-premium)+"    精选 "+to_string(premium)+
              "    可用 "+to_string(world::usableStock(unit,unit.quality))+" "+q.unit+"    账面 "+money(unit.stockCost),l,bottom+69,c,14,Muted);
        label(world::firmName(*supplier)+"   /   "+(supplier->insolvent?"停业":to_string(supplier->lots)+" "+q.unit+" 可供")+
              "   /   单价 "+money(cost)+"   备选 "+money(alt),l,bottom+105,c,14,Pine,true);
        button("采购 "+to_string(stock)+" "+q.unit,l,bottom+135,c*.42f,41,[this]{
            integer("采购数量","可采购 1 至 10,000 单位，赊购在 14 天后到期。",stock,1,10000,[this](int n){stock=n;});
        },Style::Selected,Icon::Pencil);
        label("合计 "+money(cost*stock),l+c*.45f,bottom+157,c*.55f,17,Teal,true);
        const float cell=(c+6)/3;
        act("现购入库",l,bottom+202,cell-6,46,Op::Buy,stock,0,0,Style::Primary);
        act("赊购 14 天",l+cell,bottom+202,cell-6,46,Op::CreditBuy,stock);
        act("备选现购",l+2*cell,bottom+202,cell-6,46,Op::Buy,stock,0,1);
        bottom+=285;
    }
    if(financial) {
        a.panel(x,bottom,left,bank?245.f:118.f);
        a.title("风险策略  /  "+string(world::route(k).business),l,bottom+28,c,Icon::Balance);
        choice({"审慎","均衡","进取"},unit.risk,l,bottom+58,c,[this](int n){propose(Op::Risk,n);});
        if(bank) {
            label("年利率",l,bottom+134,c*.25f,15,Muted);
            button(world::pct(unit.rate),l+c*.25f,bottom+113,c*.28f,41,[this]{
                integer("贷款年利率","以基点填写，730 表示 7.30%。可选范围为 50 至 3,600 基点。",u().rate,50,3600,
                        [this](int n){propose(Op::Terms,n,0,u().term);});
            },Style::Selected,Icon::Pencil);
            label("当地参考 "+world::pct(m.econ.lending),l+c*.55f,bottom+134,c*.45f,14,Muted,false,Align::Right);
            const auto term=unit.term==15?0:unit.term==30?1:unit.term==90?2:3;
            choice({"15 天","30 天","90 天","180 天"},term,l,bottom+178,c,[this](int n){
                const int terms[]={15,30,90,180};propose(Op::Terms,u().rate,0,terms[n]);});
        }
        bottom+=bank?260:133;
    }
    const auto* rival=world::firm(data,world::firmId(unit.city,1));
    a.panel(t,y+480,right,194);
    a.title("同业参照",p,y+510,e,Icon::Buildings);
    label(world::firmName(*rival),p,y+550,e,16,Pine,true);
    label("竞争强度 "+to_string(q.rivals)+"    参照价 "+to_string(rival->price)+"%    口碑 "+to_string(unit.loyalty),p,y+586,e,14,Muted);
    button("查看市场",p,y+611,e,42,[this]{destination=u().city;open(Cities);},Style::Plain,Icon::Globe);
    if(q.starter) {
        a.panel(x,bottom,left,145);
        label("先靠 "+q.product+" 积累客户与信用。",l,bottom+29,c,16,Teal,true);
        label(world::financial(k)?"满足团队条件后，可与持牌机构合作，按服务收费。":"达到资本、团队和信用条件后，申请独立经营。",l,bottom+61,c,14,Muted);
        button("查看升级条件",l,bottom+86,c,42,[this]{open(People);},Style::Selected,Icon::Flag);
        bottom+=161;
    }
    end(alternatives(x,std::max(bottom,y+689),b));
}
float WorldDesk::alternatives(float x,float y,float width) {
    a.panel(x,y,width,110);
    label(world::operatingTip(u()),x+19,y+24,width-182,16,Pine,true);
    button("返回当前报价",x+width-153,y+10,135,34,[this]{a.scroll_=0;},Style::Ghost,Icon::Left);
    const auto live=world::quote(w(),selected,count);
    label(live.feedback,x+19,y+56,width-38,14,Brass);
    label(world::customerReport(w(),selected),x+19,y+86,width-38,14,Muted);
    y+=123;
    const float step=(width+12)/3,b=step-12;
    for(int i=0;i<3;++i) {
        const float left=x+step*i,l=left+16,c=b-32;
        const auto offer=world::compareOffer(w(),selected,i);
        const auto& q=offer.quote;
        a.panel(left,y,b,292);
        label(offer.customer,l,y+28,c,19,Pine,true);
        label(offer.terms,l,y+61,c,14,Muted);
        r().rectangle(l,y+82,c,1,Line);
        if(q.reason.empty()) {
            metric("预计每批贡献",money(q.contribution),l,y+94,c*.56f,q.contribution>0?Teal:Warn);
            metric("本批数量",to_string(q.units)+" "+q.unit,l+c*.58f,y+94,c*.42f);
            label("垫付 "+money(q.upfront)+"    预留 "+money(q.bridge),l,y+168,c,14,Muted);
            label("预计回款 "+world::stamp(q.receipt),l,y+197,c,14,Pine);
            const auto shortfall=world::fundingGap(w(),q);
            label(shortfall?"资金缺口 "+money(shortfall):"可接 "+to_string(q.available)+q.unit+
                (q.lapseBps?"    退保风险 "+world::pct(q.lapseBps):q.defaultBps?"    预计逾期 "+world::pct(q.defaultBps):
                 "    回头客 "+to_string(q.returning)+q.unit),l,y+221,c,13,shortfall?Warn:Teal);
        } else {
            label("暂时无法接单",l,y+117,c,17,Brass,true);
            label(q.reason,l,y+159,c,14,Muted);
            label("调整只影响今后的业务。",l,y+199,c,14,Muted);
        }
        act("采用"+offer.customer+"方案",l,y+241,c,37,Op::Position,i,0,0,Style::Selected);
    }
    return y+292;
}

void WorldDesk::jobs() {
    using world::Stage;
    const auto& data=w();
    const auto& unit=u();
    const float x=a.margin(),b=a.W()-x*2,y=136;
    const auto list=world::workQueue(data,selected,pinnedJob);
    const int pages=std::max(1,(int(list.size())+11)/12);
    jobPage=std::min(jobPage,pages-1);
    a.scrollArea(119,a.H(),a.scroll_);
    r().icon(Icon::Box,x+12,y+23,20,Teal);
    label("业务交付   /   "+locationName(selected),x+32,y+23,b-498,20,Ink,true);
    label("未结清 "+to_string(list.size())+" 笔    第 "+to_string(jobPage+1)+" / "+to_string(pages)+" 页",
        x+b-446,y+23,219,15,Muted);
    button("上一页",x+b-212,y+4,102,39,[this]{--jobPage;a.scroll_=0;},Style::Plain,Icon::Left,!jobPage);
    button("下一页",x+b-103,y+4,103,39,[this]{++jobPage;a.scroll_=0;},Style::Plain,Icon::Right,jobPage+1>=pages);
    float pos=y+61;
    if(list.empty()) {
        a.panel(x,pos,b,203);
        const auto received=std::find_if(data.ledger.rbegin(),data.ledger.rend(),[this](const world::Entry& row) {
            return row.site==selected && row.job && row.debit==world::Cash && row.value>0 &&
                   (row.credit==world::Receivables || row.credit==world::Sales ||
                    row.credit==world::Fees || row.credit==world::InterestIncome);
        });
        if(received!=data.ledger.rend()) {
            label("业务已结清    /    最近收款 "+money(received->value),x+23,pos+42,b-46,20,Pine,true);
            label(world::stamp(received->time)+"    业务 #"+to_string(received->job)+"    "+received->memo+
                  "。点击「查看财务流水」核对明细。",x+23,pos+85,b-46,15,Teal);
        } else {
            label("当前网点没有待处理业务",x+23,pos+42,b-46,20,Pine,true);
            label("先查看客户需求，确认数量与报价。在这里开工、交付并追踪回款。已结清的业务可在财务流水查看。",
                x+23,pos+85,b-46,15,Muted);
        }
        button("查看客户报价",x+23,pos+122,226,52,[this]{open(Offers);},Style::Gold,Icon::Briefcase);
        button("查看财务流水",x+261,pos+122,209,52,[this]{statementTab=2;ledgerPage=0;popup(Statement);},Style::Plain,Icon::Book);
        pos+=220;
    }
    for(int i=jobPage*12;i<std::min(int(list.size()),(jobPage+1)*12);++i) {
        const auto& j=*list[i];const int id=j.id;
        const auto stage=j.stage;
        const bool overdue=stage==Stage::Overdue;
        const bool held=!world::contractBlock(data,j).empty();
        const bool cancel=stage==Stage::Accepted || stage==Stage::Ready || stage==Stage::Review || stage==Stage::Working ||
            (held && j.due<=data.now && (stage==Stage::Transit || stage==Stage::Inbound));
        const auto* client=world::firm(data,j.client);
        const int have=world::usableStock(unit,j.legacy?0:j.quality);
        const bool low=stage==Stage::Accepted && world::stockBased(j.kind) && have<j.units;
        const bool expiring=j.deadline && (stage==Stage::Accepted || stage==Stage::Working ||
            stage==Stage::Ready || stage==Stage::Review);
        const float l=x+18,wide=b-332,side=x+b-284;
        a.panel(x,pos,b,152);
        const bool urgent=held || overdue || stage==Stage::Review || (expiring && j.deadline<=data.now+world::Day);
        a.badge(held?"原合同受限":world::stageName(stage),l,pos+27,100,urgent?Warn:Pine,urgent?Peach:Foam);
        label((client?world::firmName(*client):stage==Stage::Inbound?"供应与调拨":world::route(j.kind).customer)+
              string("  /  ")+(j.delegated?"员工经办":"本人经办")+" #"+to_string(j.id),l+115,pos+27,wide-(expiring?353:115),15,Pine,true);
        if(expiring) label("交付期限 "+world::stamp(j.deadline),l+wide-232,pos+27,232,14,urgent?Warn:Muted,true,Align::Right);
        label(world::describe(data,j),l,pos+65,wide,16,Ink,true);
        label(world::status(data,j),l,pos+101,wide,15,urgent?Warn:Teal);
        if(stage==Stage::Working && j.due>j.started) {
            a.meter(l,pos+128,wide,float(data.now-j.started)/float(j.due-j.started),Teal);
        } else {
            const auto received=j.stage==Stage::Active?j.received:j.received+j.advance;
            label("登记 "+world::stamp(j.signedAt)+"   /   成本 "+money(j.cost)+"   /   已收到 "+money(received),
                  l,pos+131,wide,13,Muted);
        }
        const auto action=world::actionName(data,j);
        if(held) {
            button("核查原交易条件",side,pos+22,264,47,
                   [this,partner=j.partner,kind=j.kind]{showHistory(partner,kind,2);},Style::Selected,Icon::Book);
            if((stage==Stage::Invoiced || overdue) && j.due<=data.now)
                act("核销应收损失",side,pos+84,264,42,Op::WriteOff,0,id,0,Style::Danger);
        } else if(stage==Stage::Accepted) {
            if(low && !j.legacy && unit.quality<j.quality) act(action,side,pos+22,264,47,Op::Quality,j.quality,0,0,Style::Primary);
            else if(low) act(action,side,pos+22,264,47,Op::Buy,j.units-have,0,0,Style::Primary);
            else act(action,side,pos+22,264,47,Op::Start,0,id,0,Style::Primary);
        } else if(stage==Stage::Ready) act(action,side,pos+22,264,47,Op::Deliver,0,id,0,Style::Gold);
        else if(stage==Stage::Review) act(action,side,pos+22,264,47,Op::Fix,0,id,0,Style::Primary);
        else if(overdue) {
            act(action,side,pos+22,264,47,Op::Collect,0,id,0,Style::Primary);
            act("展期",side,pos+83,127,43,Op::Extend,0,id);
            act("核销损失",side+137,pos+83,127,43,Op::WriteOff,0,id,0,Style::Danger);
        } else if(j.due>data.now) {
            const auto due=j.due;
            button("推进至 "+world::stamp(due),side,pos+22,264,47,[this,due]{simulate(due);},Style::Selected,Icon::Fast);
            if(!cancel) label("途中遇到重要事件会暂停",side,pos+106,264,14,Muted,false,Align::Center);
        }
        if(cancel) act("取消并处理损失",side,pos+84,264,42,Op::Cancel,0,id,0,Style::Danger);
        pos+=165;
    }
    end(pos);
}
void WorldDesk::people() {
    const auto& data=w();
    const auto& unit=u();
    const auto limits=world::operatingLimits(data,unit);
    const auto& route=world::route(unit.kind);
    const auto m=world::localMarket(data,unit);
    const auto q=world::quote(data,selected);
    const float x=a.margin(),b=a.W()-2*x,y=136,left=(b-16)*.5f,right=x+left+16,L=x+18,R=right+18,B=left-36;
    a.scrollArea(119,a.H(),a.scroll_);
    a.panel(x,y,left,399);
    a.title("团队与产能",L,y+29,B,Icon::People);
    const float cell=(B+6)/3;
    metric("员工",to_string(unit.staff)+" 人",L,y+58,cell-10);
    metric("技能等级",to_string(unit.skill)+" / 8",L+cell,y+58,cell-10);
    metric("工位占用",to_string(q.used)+" / "+to_string(q.capacity),L+2*cell,y+58,cell-10);
    a.valueLine("每人每日工资",money(m.wage),L,y+142,B);
    a.valueLine("今日应付工资（含已排加班）",money(world::payroll(data,unit)),L,y+176,B,Teal,true);
    act(limits.maxStaff==3 && unit.staff>=3?"人数已满":"招聘",L,y+205,cell-6,42,Op::Hire,0,0,0,Style::Primary,unit.staff>=limits.maxStaff);
    act("培训",L+cell,y+205,cell-6,42,Op::Train);
    act("裁减岗位",L+cell*2,y+205,cell-6,42,Op::Release,0,0,0,Style::Danger,unit.staff==1);
    act(unit.shift?"恢复正常工时":"加班  +25% 日薪",L,y+263,B*.46f-4,41,Op::Shift,1-unit.shift);
    if(unit.kind==world::Mine) {
        act("勘探 120 吨",L+B*.46f+4,y+263,B*.27f-6,41,Op::Equipment,0,0,0,Style::Plain,!unit.licensed);
        act("增加采掘线",L+B*.73f+4,y+263,B*.27f-4,41,Op::MineLine,0,0,0,Style::Plain,!unit.licensed);
    } else act(route.lever,L+B*.46f+4,y+263,B*.54f-4,41,Op::Equipment,0,0,0,Style::Plain,limits.ownerOnly());
    label("设备等级 "+to_string(unit.equipment)+(unit.kind==world::Mine?"   /   剩余矿藏 "+to_string(unit.resource):"   /   "+string(route.risk)),
          L,y+339,B,14,Muted);
    label("日常设备与场地开支 "+money(m.rent+world::siteOverhead(data,unit))+"，设备另计折旧。",L,y+370,B,14,Muted);
    a.panel(right,y,left,399);
    a.title("本店授权",R,y+29,B,Icon::Hand);
    const bool valid=!limits.ownerOnly() && unit.staff>=2 && unit.delivered>0 && (!world::highBarrier(unit.kind) || q.starter || unit.specialistDone);
    label(limits.ownerOnly()?"执照限本人摆摊，不可招聘、授权或扩建。":
          !unit.delivered?"先亲自完成一笔业务。":unit.staff<2?"再招聘一名员工即可授权。":
          !valid?"取得资格后，请先亲自完成一笔专营业务。":"授权后按营业时间处理正贡献业务，超出预算会暂停。",R,y+70,B,14,valid?Teal:Brass);
    const char* duties[]={"采购","接洽客户","开工交付","逾期催收"};
    for(int i=0;i<4;++i) {
        const int mask=1<<i;
        const float step=(B+6)/4;
        act(duties[i],R+i*step,y+100,step-6,42,Op::Delegate,unit.authorized^mask,0,0,
            (unit.authorized&mask)?Style::Selected:Style::Plain,!valid || (!i && !world::stockBased(unit.kind)));
    }
    act("全程委托",R,y+156,B*.5f-4,41,Op::Delegate,world::ManageAll,0,0,Style::Primary,!valid || unit.authorized==world::ManageAll);
    act("收回授权",R+B*.5f+4,y+156,B*.5f-4,41,Op::Delegate,0,0,0,Style::Plain,!unit.authorized);
    button("每日预算    "+money(unit.budget),R,y+218,B,44,[this]{amount("员工每日预算",Op::Budget,u().budget);},Style::Plain,Icon::Pencil);
    button("现金底线    "+money(unit.reserve),R,y+272,B,44,[this]{amount("集团现金保留额",Op::Reserve,u().reserve);},Style::Plain,Icon::Pencil);
    const auto held=world::authorizedCommitments(data,selected);
    label("已用 "+money(unit.spent)+"    已签待付 "+money(held)+"    剩余 "+
        money(std::max<Amount>(0,unit.budget-held-unit.spent)),R,y+344,B,14,Muted);
    a.meter(R,y+370,B,unit.budget?std::min(1.f,float(unit.spent+held)/unit.budget):0,Teal);
    a.panel(x,y+414,b,110);
    label("接单底线",L,y+444,B,17,Pine,true);
    label("贡献率按本店收入计算。超过风险上限或低于贡献底线时暂停签约。",L,y+488,B,14,Muted);
    button("最低贡献率  "+world::pct(unit.minMargin),R,y+446,B*.5f-4,45,[this]{
        integer("最低贡献率","以基点填写，1500 表示 15%。即使填写 0，员工也只签正贡献业务。",u().minMargin,0,10000,
                [this](int n){propose(Op::MinimumMargin,n);});
    },Style::Selected,Icon::Pencil);
    button("逾期上限  "+world::pct(unit.riskLimit),R+B*.5f+4,y+446,B*.5f-4,45,[this]{
        integer("预计逾期概率上限","以基点填写，250 表示 2.5%。仅约束未来由员工新签的业务。",u().riskLimit,0,10000,
                [this](int n){propose(Op::RiskLimit,n);});
    },Style::Selected,Icon::Pencil);
    float bottom=y+539;
    if(world::highBarrier(unit.kind)) {
        const auto p=world::permit(data,selected);
        const bool finance=world::financial(unit.kind);
        const float h=unit.licensed?98.f:(finance?259.f:202.f);
        a.panel(x,bottom,b,h);
        a.title(string(route.business)+"  /  "+(unit.licensed?"已取得自营资格":unit.mandated?"与持牌机构合作":"资格与进阶"),L,bottom+27,b-36,Icon::Flag);
        if(unit.licensed) {
            label("自营业务由集团承担经营风险，资本占用 "+money(unit.allocatedCapital),L,bottom+66,b-36,15,Teal);
        } else {
            label("回款 "+to_string(unit.paidBatches)+" / "+to_string(p.completed)+" 批    员工 "+to_string(unit.staff)+" / "+to_string(p.staff)+
                " 人    技能 "+to_string(unit.skill)+" / "+to_string(p.skill)+"    信用 "+to_string(data.credit)+" / "+to_string(p.credit)+
                "    审核成本 "+money(p.cost),L,bottom+67,b-36,15,Ink);
            label(string(p.historical?"历史门槛参考":"模拟资本要求")+"    "+money(p.capital)+"    /    "+(p.gap.empty()?"可以申请":p.gap),
                L,bottom+105,b-36,15,Muted);
            act("申请自营资格",L,bottom+137,188,44,Op::Licence,0,0,0,Style::Selected,!p.gap.empty());
            if(finance) {
                act(unit.mandated?"已签约合作":"申请持牌合作",L+200,bottom+137,192,44,Op::Mandate,0,0,0,Style::Primary,!p.mandateGap.empty());
                label(unit.mandated?"合作资金独立核算。":p.mandateGap.empty()?"已达到合作条件":p.mandateGap,L+412,bottom+160,b-460,14,Brass);
                label("合作业务使用机构的资本。你负责客户服务和材料核验，按合同收取服务费。",L,bottom+218,b-36,15,Pine);
            }
        }
        bottom+=h+14;
    }
    end(bottom);
}
} // namespace gui
