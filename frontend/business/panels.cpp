#include "desk.hpp"

#include <algorithm>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;

void WorldDesk::render() {
    r().gradient(0,0,a.W(),a.H(),rgb(238,232,212),rgb(228,216,192));
    switch(screen) {
        case Home: landing();return;
        case Setup: setup();return;
        case Archives: archives();return;
        case Today: today();break;
        case Offers: offers();break;
        case Jobs: jobs();break;
        case People: people();break;
        case Finance: finance();break;
        case Group: group();break;
        case Cities: cities();break;
        case Studio: studio();break;
    }
    nav();
}
void WorldDesk::landing() {
    const float W=a.W(),H=a.H(),panel=std::max(390.f,std::min(W*.365f,545.f)),x=panel*.105f,b=panel-2*x;
    scene({panel,0,W-panel,H},Place::City);
    r().gradient(0,0,panel,H,rgb(19,57,49),rgb(20,44,39));
    r().rectangle(panel-2,0,2,H,Gold);
    const float y=(H-584)/2;
    r().icon(Icon::Sail,x+18,y+28,34,Gold);
    r().heading("MimiEnterprise",x+48,y+29,b-48,std::min(23,2800/a.game_->textScale),Honey);
    label("经营世界",x,y+92,b,42,White,true);
    label("从街角小店到跨国企业",x,y+142,b,18,Mint);
    r().rectangle(x,y+178,b,1,alpha(Mint,100));
    const bool saved=!slots.empty();
    button(saved?"继续经营  ·  "+slots.front().name:"广州商店首日",x,y+202,b,57,
        [this,saved]{if(saved) load(slots.front().name);else start(true);},Style::Gold,Icon::Play);
    label(saved?"从最近的进度继续，离线期间时间暂停":"推荐新手，从进货、收银到看懂第一张日报",x,y+281,b,14,White);
    button("自选开局",x,y+316,b,49,[this]{open(Setup);},Style::Glass,Icon::Globe);
    if(saved) button("广州商店首日",x,y+375,b,47,[this]{start(true);},Style::Glass,Icon::Desk);
    else button("经营指南",x,y+375,b,47,[this]{popup(Help);},Style::Glass,Icon::Book);
    button("读取存档",x,y+432,b,47,[this]{scan();open(Archives);},Style::Glass,Icon::Archive,!saved);
    const float part=(b-12)/3;
    button("显示",x,y+504,part,41,[this]{a.showDialog(App::Dialog::Settings);},Style::Quiet,Icon::Gear);
    button("指南",x+part+6,y+504,part,41,[this]{popup(Help);},Style::Quiet,Icon::Book);
    button("退出",x+2*part+12,y+504,part,41,[this]{popup(Quit);},Style::Quiet,Icon::Exit);
    label("开发预览    /    独立世界存档    /    数据 v"+to_string(world::DataVersion),x,y+576,b,12,Dim);
    const float sx=panel+34,sw=std::min(690.f,W-panel-68);
    r().round(sx,H-107,sw,73,7,alpha(Pine,233));
    const char* names[]={"起始年代","首发地点","行业","经营路线"};
    static const string values[]={"1920 – 2010",to_string(world::search("首期").size())+" 个","22 类","24 条"};
    for(int i=0;i<4;++i) {
        const float cell=sw/4,l=sx+cell*i;
        if(i) r().rectangle(l,H-91,1,41,alpha(Mint,112));
        label(names[i],l+7,H-85,cell-14,13,Mint,false,Align::Center);
        label(values[i],l+7,H-58,cell-14,18,White,true,Align::Center);
    }
}
void WorldDesk::archives() {
    const float x=a.margin(),b=a.W()-2*x;
    a.title("经营世界  /  选择存档",x,44,b-174,Icon::Archive);
    button("主菜单",x+b-146,20,146,44,[this]{open(Home);},Style::Plain,Icon::Home);
    label("旧版世界存档会自动生成新副本，原档保留。周结算存档可通过 --legacy 打开。",x,93,b,15,Muted);
    const int n=std::max(1,int((a.H()-211)/64)),pages=std::max(1,(int(slots.size())+n-1)/n);
    archivePage=std::min(archivePage,pages-1);
    for(int i=0;i<n && i+n*archivePage<int(slots.size());++i) {
        const auto item=slots[i+n*archivePage];
        const float top=126+i*64.f;
        a.panel(x,top,b,56);
        label(item.name,x+22,top+28,b*.45f,17,Pine,true);
        SDL_DateTime d{};
        if(SDL_TimeToDateTime(item.modified,&d,true)) {
            string stamp=to_string(d.year)+" 年 "+to_string(d.month)+" 月 "+to_string(d.day)+" 日  "+
                to_string(d.hour)+":"+(d.minute<10?"0":"")+to_string(d.minute);
            label(stamp,x+b*.5f,top+28,b*.3f,14,Muted);
        }
        button("打开世界",x+b-143,top+8,130,40,[this,item]{load(item.name);},Style::Primary,Icon::Play);
    }
    label(to_string(archivePage+1)+" / "+to_string(pages),x,a.H()-48,b,16,Ink);
    button("上一页",x+b-216,a.H()-70,101,40,[this]{--archivePage;},Style::Plain,Icon::Left,!archivePage);
    button("下一页",x+b-106,a.H()-70,106,40,[this]{++archivePage;},Style::Plain,Icon::Right,archivePage+1>=pages);
}
void WorldDesk::nav() {
    const float W=a.W(),x=a.margin(),b=W-2*x,y=11;
    r().rectangle(0,0,W,64,Pine);
    r().rectangle(0,64,W,55,Paper);
    r().rectangle(0,118,W,1,Line);
    const float sx=x+b-720;
    a.iconButton(Icon::Home,"主菜单",x-6,y,42,[this]{open(Home);},Style::Quiet);
    label(title(),x+46,21,sx-x-105,17,White,true);
    label(locationName(selected),x+46,45,sx-x-105,13,Mint);
#ifdef __APPLE__
    const char* search="快速前往   Cmd + K";
#else
    const char* search="快速前往   Ctrl + K";
#endif
    a.iconButton(Icon::Search,search,sx-56,y,42,[this]{a.openFinder();},Style::Quiet);
    r().rectangle(sx-8,16,1,32,alpha(Mint,65));
    label(world::stamp(w().now),sx,21,178,16,White,true);
    label(speed?to_string(speed)+" 倍速  ·  空格暂停":"已暂停  ·  空格继续",sx,45,178,13,Honey);
    const bool stop=stopped();
    if(world::pendingDecision(w())) {
        button("处理历史限制",sx+181,y+2,168,38,[this]{review();},Style::Gold,Icon::Alert);
        button("查阅历史档案",sx+356,y+2,171,38,[this]{showHistory(u().city,u().kind);},Style::Glass,Icon::Book);
    } else {
    button(speed?"暂停":"开始",sx+181,y+2,75,38,[this]{play(speed?0:resumeSpeed);},Style::Glass,Icon::None,stop);
    for(int i=0;i<3;++i) {
        int rate=1<<(i*2);
        button(to_string(rate)+"×",sx+260+49*i,y+2,46,38,[this,rate]{play(rate);},
            rate==speed?Style::Gold:Style::Quiet,Icon::None,stop);
    }
    button("下一事件",sx+412,y+2,115,38,[this]{simulate(world::nextEvent(w()));},
           guideRetail && w().days.empty()?Style::Glass:Style::Gold,Icon::Fast,stop);
    }
    a.iconButton(Icon::Calendar,"推进到日期",sx+534,y,42,[this]{advanceDate();},Style::Quiet,stop);
    a.iconButton(Icon::Save,"另存世界",sx+582,y,42,[this]{branchCopy();},Style::Quiet);
    a.iconButton(Icon::Book,"经营指南",sx+630,y,42,[this]{popup(Help);},Style::Quiet);
    a.iconButton(Icon::Gear,"显示设置",sx+678,y,42,[this]{pause();a.showDialog(App::Dialog::Settings);},Style::Quiet);
    static const char* names[]={"今日经营","客户报价","业务交付","员工授权","财务报表","企业集团","城市市场","三维沙盘"};
    static const Icon icons[]={Icon::Desk,Icon::Briefcase,Icon::Box,Icon::People,Icon::Report,Icon::Buildings,Icon::Globe,Icon::Full};
    for(int i=0;i<8;++i) {
        const auto page=Screen(Today+i);
        const float left=x+b*i/8;
        button(names[i],left,71,b/8-3,40,[this,page]{open(page);},screen==page?Style::Selected:Style::Ghost,icons[i]);
    }
}
void WorldDesk::modal() {
    if(pop==Almanac) {almanac();return;}
    if(pop==Disposition) {resolution();return;}
    if(pop==Routes) {routes();return;}
    if(pop==Help || pop==Sources) {guide();return;}
    if(pop==Statement) {statement();return;}
    if(pop==Period) {period();return;}
    if(pop==Forecast) {cashForecast();return;}
    const bool confirm=pop==Confirm,yes=confirm && proposed.allowed,bad=pop==Error || (confirm && !yes);
    const bool liquidate=yes && proposed.command.op==Op::Liquidate;
    auto box=a.modal(730,yes?448.f:324.f,pop==Quit?"退出经营世界":heading,
        bad || liquidate?Icon::Alert:confirm?Icon::Briefcase:Icon::Info,false);
    const float x=box.x+28,y=box.y,b=box.w-56;
    const auto description=pop==Quit?Text("经营决定与时间进度已自动保存。退出后世界暂停。"):
        confirm?(yes?proposed.effect:proposed.reason):explanation;
    if(yes) {
        label(description,x,y+105,b,17,Pine,true);
        const auto delta=proposed.after-proposed.before;
        r().round(x,y+138,b,94,6,Linen);
        metric("当前现金",money(proposed.before),x+15,y+158,b/3-24);
        metric("执行后现金",money(proposed.after),x+b/3+8,y+158,b/3-16);
        metric("本次利润变化",money(proposed.profit),x+2*b/3+8,y+158,b/3-24,proposed.profit<0?Warn:Pine);
        const auto c=proposed.command;
        label("现金变化  "+money(delta),x,y+261,b,17,delta<0?Brass:Teal,true);
        bool risk=false;
        string note="确认后自动保存。下一步可在「今日经营」或「业务交付」查看。";
        if((c.op==Op::Reserve || c.op==Op::PositionWithReserve) && c.value<u().reserve) {
            note="调低保留资金会增加断款风险。若收款延迟，须及时催收或安排融资。";
            risk=true;
        }
        if(c.op==Op::Accept) {
            const auto q=world::quote(w(),c.site,int(c.value));
            risk=q.contribution<=0 || world::fundingGap(w(),q);
            note=risk?world::tradingAdvice(w(),c.site,q):
                q.work+"  →  "+q.handover+"  ·  预计贡献 "+money(q.contribution)+"，另扣日常开支。";
        }
        if(c.op==Op::Buy || c.op==Op::CreditBuy)
            note="购入时形成存货或在途资产，卖出后才计入销售成本。";
        if(c.op==Op::Start) note="点击「下一事件」推进时间。完工后按提示交付，在「业务交付」查看进度。";
        if(c.op==Op::Deliver) note="交付可能产生应收账款。请在「业务交付」跟进未结清的款项。";
        if(c.op==Op::Relocate || c.op==Op::Arrange || c.op==Op::Withdraw)
            note="决定将留档，原网点不再接新业务。存货、旧合同和债务仍在原账。";
        if(c.op==Op::Joint) note="集团以四成出资参与，按独立账册分配利润，未取得控制权。";
        if(c.op==Op::Restart) note="保留历史进程和破产次数。新企业使用新账本，原企业无法恢复。";
        if(liquidate) note="清算无法撤回。将终止所有业务、失去股权并记录一次失败，可先取消并另存副本。";
        if(c.op==Op::Loan || c.op==Op::Deposit) note="到账资金属于负债，需要偿还。融资成本会在每天结账时扣除。";
        label(note,x,y+303,b,15,liquidate || risk?Warn:Muted);
        if(c.op==Op::Accept) {
            const auto q=world::quote(w(),c.site,int(c.value));
            label("交付期限 "+world::stamp(q.deadline)+"    预计回款 "+world::stamp(q.receipt),x,y+343,b,14,Muted);
        } else label("决定时间  "+world::stamp(w().now)+"     /     "+locationName(c.site),x,y+343,b,14,Muted);
    } else {
        label(bad?"未改变现金或业务状态":"",x,y+106,b,15,Muted);
        const auto size=r().measure(description,16,int(b));
        if(size.height<112) r().text(description,x,y+133,16,bad?Warn:Ink,int(b));
        else label(description,x,y+162,b,16,bad?Warn:Ink);
    }
    const float bottom=box.y+box.h-72;
    if(pop==SkipDay) {
        button("跳过引导并推进",x,bottom,211,46,[this]{
            popup(None);guideRetail=false;simulate(skipTarget);
        },Style::Plain,Icon::Fast);
        button("回到这笔生意",x+b-204,bottom,204,46,[this]{open(Today);},Style::Primary,Icon::Arrow);
    } else if(yes || pop==Quit) {
        button("取消",x,bottom,130,46,[this]{popup(None);},Style::Plain);
        if(yes) button(liquidate?"确认清算":"确认执行",x+b-212,bottom,212,46,[this]{commit();},
                       liquidate?Style::Danger:Style::Primary,liquidate?Icon::Alert:Icon::Check);
        else button("退出",x+b-192,bottom,192,46,[this]{a.quitting_=true;},Style::Danger,Icon::Exit);
    } else button("知道了",x+b-158,bottom,158,46,[this]{popup(None);},Style::Primary);
}
void WorldDesk::guide() {
    if(pop==Sources) {
        auto box=a.modal(880,586,"资料与模型  /  开发预览",Icon::Globe,false);
        const auto x=box.x+27,y=box.y,b=box.w-54;
        const char* lines[]={
            "城市名录使用项目给出的 410 个地点，另补入 16 个城市。城市编号在各年代保持一致。",
            "坐标来自 GeoNames。人口按普查、联合国 WUP 和欧盟 JRC 的历史口径比较，地图取自 Natural Earth。",
            "产出、通胀、贷款利率、汇率等年度记录来自世界银行 WDI（CC BY 4.0）。",
            "历史收入参考 Bolt 与 Van Zanden 的 Maddison Project Database 2023（CC BY 4.0）。",
            "政策利率和月末汇率取自国际清算银行 BIS。中文为非官方翻译，使用数据不另收费。",
            "未核实的开业资格不开放。经营参数可估算，2024 年以后为模拟结果。",
            "客户与企业为虚构。市场、货币和准入规则作了简化，游戏不提供金融或法律建议。",
            "按 H 查阅城市档案、来源、事件和准入。在经营中可对照历史基准与本局变化。"
        };
        for(int i=0;i<8;++i) label(lines[i],x,y+104+i*45,b,16,i==4?Teal:Ink,i==4);
        label("docs/chronicle/README.md   ·   docs/chronicle/SOURCES.md",x,y+470,b,15,Muted);
        button("返回指南",x+b-175,y+508,175,46,[this]{popup(Help);},Style::Primary,Icon::Left);
        return;
    }
    auto box=a.modal(865,608,"第一次经营  /  常用操作",Icon::Book,false);
    float x=box.x+26,y=box.y,b=box.w-52;
    const char* names[]={"找客户","备货或开工","交付和回款","对账","交给同事","金融业务","扩张或重来","经营时钟","存档与快捷键"};
    const char* lines[]={
        "跟随「今日经营」的金色按钮，或去「客户报价」比较三套方案、调整价格和客群。",
        "用库存或直接成本完成业务。开工后点「下一事件」，到需要你处理的时刻会暂停。",
        "按亮起的交付按钮。「业务交付」列出签收时间、应收账款、催收和补救办法。",
        "每天 20:00 结账。没卖出的货仍是资产，赊销形成应收，现金和利润可能不同。",
        "执照允许时，亲自交付后可招聘。在「员工授权」分配岗位，设置预算、现金底线和接单条件。",
        "先做服务，再申请合作或独立资格。合作方的本金不计入你的收入，只收约定服务费。",
        "在「城市市场」设点。「财务报表」可融资或重组。拟真经营中欠款逾期满 14 天会清算。",
        "1 倍速下现实一分钟过一天，空格暂停，N 跳至事件。关闭游戏或切出窗口时暂停。",
        "每步自动保存，磁盘图标另存。Ctrl / Cmd + K 搜索，F1 到 F8 切页，Esc 返回。"};
    for(int i=0;i<9;++i) {
        float cy=y+102+i*44;
        if(i%2==0) r().round(x-7,cy-19,b+14,38,4,Linen);
        label(names[i],x+5,cy,113,15,Teal,true);
        label(lines[i],x+132,cy,b-138,15,Ink);
    }
    label("经营条件与准入规则为模拟，详见随附资料。",x,y+535,b-342,13,Muted);
    button("资料来源",x+b-323,y+513,156,46,[this]{popup(Sources);},Style::Plain,Icon::Globe);
    button("返回",x+b-155,y+513,155,46,[this]{popup(None);},Style::Primary,Icon::Check);
}
} // namespace gui
