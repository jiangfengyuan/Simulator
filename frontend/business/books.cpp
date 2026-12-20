#include "desk.hpp"

#include <algorithm>
#include <stdexcept>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;

void WorldDesk::statement() {
    const auto& data=w();
    const auto& book=data.book;
    auto box=a.modal(1110,684,"经营报表  /  "+title(),Icon::Report,false);
    const float x=box.x+22,y=box.y,b=box.w-44;
    a.iconButton(Icon::Close,"关闭报表",box.x+box.w-61,y+15,41,[this]{popup(None);},Style::Ghost);
    choice({"每日结账","资产与损益","借贷流水","历史与市场"},statementTab,x,y+82,b,[this](int n){statementTab=n;ledgerPage=0;},40);
    const float top=y+140;
    const auto current=world::today(data);
    const int n=int(data.days.size());
    const auto& day=n?data.days.back():current;
    int rows=std::max(3,int((box.h-248)/33)),pages=1;
    const float bottom=y+box.h-67;
    if(statementTab==0) {
        const bool first=n==1 && day.time==data.now && guideRetail;
        label(n?"最近一次结账  ·  "+world::stamp(day.time):"当日实时数据  ·  尚未结账",x,top+14,b,17,Teal,true);
        const float cell=b/4;
        metric("营业收入",money(day.sales),x,top+43,cell-12);
        metric("利润",money(day.profit),x+cell,top+43,cell-12,day.profit<0?Warn:Pine);
        metric("现金变化",money(day.change),x+2*cell,top+43,cell-12,day.change<0?Brass:Pine);
        metric("结余现金",money(day.cash),x+3*cell,top+43,cell-12);
        if(first) {
            const auto inventory=book.get(world::Inventory),materials=book.get(world::Materials);
            const auto margin=day.sales-materials,payroll=book.get(world::Payroll),rent=book.get(world::Rent);
            const auto other=margin-payroll-rent-day.profit;
            const bool normal=day.sales>0 && materials>=0 && payroll>=0 && rent>=0 && other>=0 && day.profit>=0;
            const float bx=x+17,bw=b-34;
            r().round(x,top+107,b,181,6,Linen);
            label("营业收入怎么分？",bx,top+134,bw*.48f,18,Pine,true);
            label("毛利  "+money(margin)+"    /    净利润  "+money(day.profit),bx+bw*.48f,top+134,bw*.52f,
                  16,day.profit<0?Warn:Teal,true,Align::Right);
            if(normal) {
                struct Part {const char* name; Amount amount; Color color;};
                const Part parts[]={{"已售成本",materials,Navy},{"工资",payroll,Brass},{"租金",rent,Blue},
                                    {"其他费用",other,Muted},{"利润",day.profit,Teal}};
                const int count=other?5:4;
                const float revealed=bx+bw*a.animate(breakdown,1,470);
                r().rectangle(bx,top+161,bw,21,Line);
                float at=bx;
                int i=0;
                for(int j=0;j<5;++j) {
                    if(j==3 && !other) continue;
                    const auto& part=parts[j];
                    const float len=bw*float(double(part.amount)/double(day.sales));
                    if(len>0 && at<revealed) {
                        r().rectangle(at,top+161,std::min(len,revealed-at),21,part.color);
                        if(i && len>=2) r().rectangle(at,top+161,1.5f,21,Linen);
                    }
                    const float col=bx+bw*i/count;
                    r().dot(col+5,top+211,5,part.color);
                    label(part.name,col+19,top+211,bw/count-25,15,Ink,true);
                    label(money(part.amount),col+19,top+245,bw/count-25,19,part.color,true);
                    at+=len;++i;
                }
            } else {
                label("销售 "+money(day.sales)+"    −    已售成本 "+money(materials)+"    =    毛利 "+money(margin),
                      bx,top+187,bw,16,Ink,true);
                label("工资 "+money(payroll)+"    /    租金 "+money(rent)+"    /    其他净费用 "+money(other),
                      bx,top+236,bw,16,Ink,true);
            }
            // A world can also have loans, a second shop or late payments.
            // Only attribute the entire difference to stock when it reconciles.
            const bool stockOnly=data.sites.size()==1 && inventory>0 && day.profit-inventory==day.change;
            r().round(x,top+302,b,85,6,Foam);
            r().icon(Icon::Box,x+30,top+331,21,Teal);
            label(stockOnly?"利润 "+money(day.profit)+"    −    未售库存 "+money(inventory)+
                          "    =    现金变化 "+money(day.change):
                  "库存价值 "+money(inventory)+"    /    现金变化 "+money(day.change)+"    /    在「借贷流水」查看每一笔收付",
                  x+52,top+330,b-70,17,Pine,true);
            label(u().stock?"货架上还剩 "+to_string(u().stock)+" 件商品。明天可以先卖这批货，再决定补多少。":
                  "本店没有剩余库存。明天进货前，先核对顾客需要的数量。",x+52,top+362,b-70,15,Teal);
        } else {
            const float base=top+126;
            const float c=b/7;
            const char* names[]={"结账日","收入","利润","经营现金流","投资现金流","融资现金流","现金变化"};
            for(int i=0;i<7;++i) label(names[i],x+c*i,base,c-7,14,Teal,true,i?Align::Right:Align::Left);
            rows=std::max(1,int((bottom-base-21)/31));
            pages=std::max(1,(n+rows-1)/rows);
            ledgerPage=std::min(ledgerPage,pages-1);
            for(int i=0;i<rows && i+ledgerPage*rows<n;++i) {
                const auto& d=data.days[n-1-i-ledgerPage*rows];
                float cy=base+34+i*31;
                if(!(i%2)) r().rectangle(x,cy-14,b,28,Linen);
                label(world::stamp(d.time,false),x+3,cy,c-8,14,Muted);
                Amount values[]={d.sales,d.profit,d.operating,d.investing,d.financing,d.change};
                for(int f=0;f<6;++f) label(world::number(world::currentUnits(data,values[f])),x+(1+f)*c,cy,c-7,14,
                    values[f]<0?Warn:Ink,false,Align::Right);
            }
            if(n==0) label("每天 20:00 结算工资、房租等费用，保留最近 90 次日报。",x,base+61,b,15,Muted);
        }
    } else if(statementTab==1) {
        const float d=(b-20)/2;
        label("资产、负债与资本",x,top+9,d,16,Teal,true);
        label("累计收入与成本",x+d+20,top+9,d,16,Teal,true);
        const float gap=std::min(30.f,(bottom-top-32)/14);
        for(int i=0;i<world::AccountCount;++i) {
            const bool income=i>=world::Sales;
            const float left=x+(income?d+20:0),cy=top+32+(income?i-world::Sales:i)*gap;
            if(i%2==0) r().rectangle(left,cy-gap*.47f,d,gap*.94f,Linen);
            label(world::accountName(i),left+7,cy,d*.42f,14,Muted);
            const Amount value=(i>=world::Payables && i<world::Materials)?-book.get(i):book.get(i);
            label(money(value),left+d*.43f,cy,d*.57f-8,14,value<0?Warn:Ink,false,Align::Right);
        }
    } else if(statementTab==2) {
        const int nLines=int(data.ledger.size());
        const char* titles[]={"发生时间","网点 / 单号","借方","贷方","金额","说明"};
        const float widths[]={0,.174f,.288f,.422f,.556f,.716f,1};
        for(int i=0;i<6;++i) label(titles[i],x+b*widths[i],top+14,b*(widths[i+1]-widths[i])-4,14,Teal,true);
        pages=std::max(1,(nLines+rows-1)/rows);ledgerPage=std::min(ledgerPage,pages-1);
        for(int i=0;i<rows && i+ledgerPage*rows<nLines;++i) {
            const auto& e=data.ledger[nLines-1-i-ledgerPage*rows];
            const float cy=top+49+i*33;
            if(!(i%2)) r().rectangle(x,cy-15,b,30,Linen);
            const string values[]={world::stamp(e.time),to_string(e.site)+" / "+to_string(e.job),
                world::accountName(e.debit),world::accountName(e.credit),money(e.value),e.memo};
            for(int f=0;f<6;++f) label(values[f],x+b*widths[f]+3,cy,b*(widths[f+1]-widths[f])-9,14,f==4?Teal:Ink);
        }
    } else {
        const auto& path=world::pathAt(data,u().city);
        const auto base=world::market(u().city,data.now,u().kind).econ;
        const auto econ=world::market(u().city,data.now,u().kind,path).econ;
        label("当地市场  /  "+string(world::cityName(u().city,data.now))+"    "+world::stamp(data.now,false),x,top+12,b-160,17,Teal,true);
        button("历史档案",x+b-146,top-5,146,36,[this]{showHistory(u().city,u().kind,4);},Style::Selected,Icon::Book);
        label("历史或推算基准 → 当前世界    增长 "+world::pct(base.growth)+" → "+world::pct(econ.growth)+
              "    贷款 "+world::pct(base.lending)+" → "+world::pct(econ.lending)+
              "    每美元 "+world::number(base.spot,6)+" → "+world::number(econ.spot,6)+" "+econ.money.book,
              x,top+55,b,15,Ink);
        label(world::provenance(econ),x,top+92,b,14,Muted);
        label("就业 "+to_string(path.jobs)+" 人    进入市场 "+to_string(path.entrants)+" 次    企业退出 "+to_string(path.failures)+
            " 次    技术提前 "+to_string(path.techYears)+" 年    历史分岔 "+to_string(path.branches)+" 次",
            x,top+130,b,15,Brass,true);
        int nEvents=int(data.branches.size());
        rows=std::max(1,int((bottom-top-170)/38));pages=std::max(1,(nEvents+rows-1)/rows);
        ledgerPage=std::min(ledgerPage,pages-1);
        for(int i=0;i<rows && i+ledgerPage*rows<nEvents;++i) {
            const auto& event=data.branches[nEvents-1-i-ledgerPage*rows];
            label(world::stamp(event.time,false)+"     "+event.note,x,top+179+i*38,b,15,Ink);
        }
        if(!nEvents) label("世界仍沿基准路径演进。集团规模、负债、研发和客户信用会改变未来市场。",x,top+191,b,15,Muted);
        label("来源含世界银行、BIS、Maddison Project、GeoNames 与 Natural Earth。历史缺口、准入和未来路径含模拟。",x,bottom-19,b,13,Muted);
    }
    if(pages>1) {
        button("上一页",x,bottom,118,42,[this]{--ledgerPage;},Style::Plain,Icon::Left,!ledgerPage);
        label(to_string(ledgerPage+1)+" / "+to_string(pages),x+124,bottom+21,100,14,Ink,true,Align::Center);
        button("下一页",x+230,bottom,118,42,[this]{++ledgerPage;},Style::Plain,Icon::Right,ledgerPage+1>=pages);
    } else {
        label("记账货币  "+world::currency(data.spec.city,data.now).book+"     /     资产 "+money(book.assets())+
              "    =    负债 "+money(book.liabilities())+"    +    权益 "+money(book.equity()),x,bottom+20,b-187,14,Muted);
    }
    button("返回经营",x+b-156,bottom,156,43,[this]{popup(None);},Style::Primary,Icon::Check);
}

void WorldDesk::cashForecast() {
    const auto& data=w();
    const auto plan=world::forecast(data);
    const auto box=a.modal(978,610,"七日资金日历",Icon::Calendar,false);
    const float x=box.x+24,y=box.y,b=box.w-48,col=b/4;
    metric("账面现金",money(data.book.cash()),x,y+83,col-8);
    metric("合同和客户资金预留",money(plan.reserved),x+col,y+83,col-8);
    metric("测算起点",money(plan.opening),x+col*2,y+83,col-8,plan.opening<0?Warn:Pine);
    metric("七日内最大缺口",money(plan.gap),x+col*3,y+83,col-8,plan.gap?Warn:Teal);
    const char* columns[]={"截至","预计回款","日常开支","到期款和税费","期间最低","期末余额"};
    const auto width=(b-168)/5;
    label(columns[0],x+10,y+171,148,14,Muted,true);
    for(int i=1;i<6;++i) label(columns[i],x+158+(i-1)*width,y+171,width-5,14,Muted,true,Align::Right);
    r().rectangle(x,y+190,b,1,Line);
    for(std::size_t i=0;i<plan.days.size();++i) {
        const auto& d=plan.days[i];
        const float top=y+213+float(i)*37;
        if(d.lowest<0 || i%2==0) r().round(x,top-17,b,34,4,d.lowest<0?Peach:Linen);
        label(world::stamp(d.until),x+10,top,148,14,Ink);
        const Amount values[]={d.receipts,d.operations,d.obligations,d.lowest,d.balance};
        for(int j=0;j<5;++j) {
            const auto ink=values[j]<0?Warn:(j==0 && values[j]?Teal:Ink);
            label(money(values[j]),x+158+j*width,top,width-5,14,ink,j>=3,Align::Right);
        }
    }
    label("每行 24 小时。先扣履约预留、预付款与存款准备，再按到期日扣应付。已知回款按九成估入，未计新签与续费。",
        x,y+473,b,14,Muted);
    label(plan.gap?"最低余额为负时会断款，即使当晚能收钱。请先催收、减支或安排融资。":
        "预计能覆盖已知开支。客户延期、临时返工和新投入仍可能改变余额。",
        x,y+504,b,15,plan.gap?Warn:Teal,true);
    button("查看在办业务",x,y+539,176,46,[this]{open(Jobs);},Style::Plain,Icon::List);
    button("查看融资安排",x+188,y+539,176,46,[this]{open(Finance);},Style::Plain,Icon::Bank);
    button("返回",x+b-142,y+539,142,46,[this]{popup(None);},Style::Primary,Icon::Check);
}
void WorldDesk::period() {
    const auto box=a.modal(934,598,"经营复盘",Icon::Report,false);
    const float x=box.x+24,y=box.y,b=box.w-48,col=b/4;
    choice({"近 7 日","近 30 日"},reportDays==7?0:1,x,y+78,280,[this](int i){reportDays=i?30:7;});
    const auto group=world::reviewPeriod(w(),reportDays);
    const auto store=world::reviewOutlet(u(),reportDays);
    label("集团  ·  已结账 "+to_string(group.days)+" 天，交付 "+to_string(group.completed)+" 笔",
        x+300,y+95,b-300,15,Teal,true,Align::Right);
    metric("集团收入",money(group.sales),x,y+137,col-12);
    metric("集团利润",money(group.profit),x+col,y+137,col-12,group.profit<0?Warn:Pine);
    metric("经营现金流",money(group.operating),x+col*2,y+137,col-12,group.operating<0?Warn:Pine);
    const auto gap=world::sevenDayGap(w());
    metric("七日资金缺口",money(gap),x+col*3,y+137,col-12,gap?Warn:Pine);
    label("现金净变化 "+money(group.operating+group.investing+group.financing)+
        "    /    经营 "+money(group.operating)+"    投资 "+money(group.investing)+"    融资 "+money(group.financing),
        x,y+205,b,14,Ink);
    r().round(x,y+226,b,45,5,Foam);
    label(world::reviewAdvice(w(),reportDays),x+14,y+248,b-28,15,Pine,true);
    const auto& v=store.totals;
    label(locationName(selected)+"   /   已记录 "+to_string(store.days)+" 个结账日",x,y+296,b-20,17,Teal,true);
    metric("网点收入",money(v.sales),x,y+319,col-12);
    metric("网点成本与费用",money(v.costs),x+col,y+319,col-12);
    metric("实际回款",money(v.receipts),x+col*2,y+319,col-12);
    metric("回头客销量占比",v.shipped?world::pct(int(world::ratio(v.returning,10000,v.shipped))):"暂无交付",
        x+col*3,y+319,col-12);
    label("推广投入 "+money(v.marketing)+"    /    推广带来回款估算 "+money(v.attributed)+
        "    /    本店贡献 "+money(v.sales-v.costs),x,y+414,b,16,Ink,true);
    label("按到账日期统计推广回款，可能来自较早的投放。网点贡献未分摊集团统一核算的税款与融资费用。",
        x,y+454,b,14,Muted);
    r().rectangle(x,y+486,b,1,Line);
    button("比较网点",x,y+514,154,47,[this]{open(Group);},Style::Plain,Icon::Buildings);
    button("调整客群",x+167,y+514,154,47,[this]{open(Offers);},Style::Plain,Icon::Chart,w().bankrupt);
    button("调整授权",x+334,y+514,154,47,[this]{open(People);},Style::Plain,Icon::People,w().bankrupt);
    button("七日资金日历",x+501,y+514,154,47,[this]{popup(Forecast);},Style::Plain,Icon::Calendar,w().bankrupt);
    button("返回经营",x+b-191,y+514,191,47,[this]{popup(None);},Style::Primary,Icon::Check);
}
void WorldDesk::finance() {
    const auto& data=w();const auto& book=data.book;
    const auto& borrower=world::mainSite(data);
    const auto econ=world::market(borrower.city,data.now,borrower.kind,world::pathAt(data,borrower.city)).econ;
    const float x=a.margin(),b=a.W()-2*x,y=136,half=(b-16)/2,l=x+19,t=x+half+16,p=t+19,c=half-38;
    a.scrollArea(119,a.H(),a.scroll_);
    const auto gap=world::sevenDayGap(data),arrears=world::overdueBalance(data);
    const auto limit=world::liquidationDate(data);
    const bool realistic=data.spec.difficulty==world::Difficulty::Realistic;
    a.panel(x,y,b,191);
    const float cell=(b-34)/4;
    metric("现金",money(book.cash()),l,y+16,cell-12);
    metric("可用资金",money(world::availableCapital(data)),l+cell,y+16,cell-12);
    metric("累计收入",money(book.income()),l+2*cell,y+16,cell-12);
    metric("累计利润",money(book.profit()),l+3*cell,y+16,cell-12,book.profit()<0?Warn:Pine);
    label(string(realistic?"拟真经营":"默认经营")+"   ·   七日资金缺口 "+money(gap)+"    可扩张 "+money(world::freeForGrowth(data))+
          "    已逾期 "+money(arrears)+(limit?"    "+world::stamp(limit)+" 前需清偿，逾期将清算":""),l,y+93,b-38,15,arrears || gap?Warn:Teal,true);
    std::vector<Text> tabs={"每日结账","资产与损益","借贷流水","历史与市场"};
    if(!data.bankrupt) tabs.push_back("七日资金日历");
    choice(tabs,-1,l,y+124,b-38,[this](int n){
        if(n==4) {popup(Forecast);return;}
        statementTab=n;ledgerPage=0;popup(Statement);
    },46);
    const float row=y+206;
    a.panel(x,row,half,322);
    a.title("资产负债",l,row+28,c,Icon::Balance);
    a.valueLine("资产总计",money(book.assets()),l,row+73,c,Teal,true);
    a.valueLine("负债总计",money(book.liabilities()),l,row+109,c);
    a.valueLine("净资产",money(book.equity()),l,row+145,c,book.equity()<0?Warn:Teal,true);
    r().rectangle(l,row+174,c,1,Line);
    a.valueLine("待收客户款",money(book.get(world::Receivables)),l,row+198,c);
    a.valueLine("应付账款",money(-book.get(world::Payables)),l,row+231,c);
    a.valueLine("未还借款",money(-book.get(world::Borrowings)),l,row+265,c);
    label("可用资金已扣除应付账款、客户预付款和存款准备金。",l,row+298,c,13,Muted);
    a.panel(t,row,half,322);
    a.title("融资安排",p,row+28,c,Icon::Bank);
    a.valueLine("借款参考年利率",world::pct(econ.lending),p,row+72,c,Teal,true);
    a.valueLine("创办人持股",to_string(data.ownerShare)+"%",p,row+108,c);
    const auto outstanding=-book.get(world::Payables)-book.get(world::Borrowings);
    button("申请借款",p,row+139,c*.5f-4,46,[this]{amount("经营借款",Op::Loan,world::dailyCost(w())*5);},Style::Selected,Icon::In);
    button("偿还债务",p+c*.5f+4,row+139,c*.5f-4,46,[this,outstanding]{
        amount("先清应付账款，再偿还借款",Op::Repay,std::min(outstanding,w().book.cash()));},Style::Plain,Icon::Out,!outstanding);
    const bool shares=world::canIssueShares(data,u());
    button("引入股东",p,row+201,c,45,[this]{
        integer("增资扩股","单次出让 5% 至 49%，创办人需保留 51%。确认前会显示可筹金额。",10,5,49,
            [this](int n){propose(Op::Investor,n,0,0,"引入股东  ·  新增股份占 "+to_string(n)+"%");});
    },Style::Plain,Icon::People,!shares);
    label(!shares?"当前经营形式不支持出让股权。可查看经营借款。":
        "信用 "+to_string(data.credit)+"    /    "+(u().tradingDays<5?"本店已有 "+to_string(u().tradingDays)+" / 5 个回款日":
        "出让 10% 预计可筹 "+money(world::investmentQuote(data,selected,10))),p,row+282,c,14,Muted);
    float bottom=row+337;
    if(world::financial(u().kind) && (u().licensed || u().mandated)) {
        const auto& unit=u();
        const bool bank=unit.kind==world::Bank;
        const bool self=bank && unit.licensed;
        const auto& lender=unit.mandated?unit.institution:book;
        const float h=self?215.f:143.f;
        a.panel(x,bottom,b,h);
        a.title(unit.mandated?"合作机构分账  /  本金与利息归合作方":"专营业务  /  客户资金单独核算",l,bottom+28,b-38,Icon::Briefcase);
        Amount value=0;
        for(const auto& j:data.jobs) if(j.site==selected && !j.starter) value+=bank||j.kind==world::Fund?j.exposure:j.principal;
        metric(bank?"在贷本金":unit.kind==world::Fund?"客户受托规模":"有效保单保费",money(value),l,bottom+62,cell-12);
        metric("本店累计收入",money(unit.sales),l+cell,bottom+62,cell-12);
        metric("本店累计成本",money(unit.outlay),l+2*cell,bottom+62,cell-12);
        metric(bank?"贷款损失准备":"续约次数",bank?money(-lender.get(world::Allowance)):to_string(unit.repeated),
            l+3*cell,bottom+62,cell-12);
        if(self) {
            const auto deposits=-book.get(world::Deposits);
            label("客户存款 "+money(deposits)+"    付息年率 "+world::pct(std::max(0,std::min(2000,econ.policy))),l,bottom+167,b-426,15,Muted);
            button("吸收存款",x+b-387,bottom+145,174,43,[this]{amount("吸收存款",Op::Deposit);},Style::Selected);
            button("兑付存款",x+b-196,bottom+145,174,43,[this,deposits]{amount("兑付存款",Op::ReturnDeposit,deposits);},Style::Plain,Icon::None,!deposits);
        }
        bottom+=h+15;
    }
    a.panel(x,bottom,b,195);
    a.title("经营困难时",l,bottom+28,b-220,Icon::Alert);
    a.badge("经历记录  "+to_string(data.failures),x+b-169,bottom+28,150,Brass,Cream);
    label(limit?"最早欠款到 "+world::stamp(limit)+" 满 14 天。尽快催收、偿还债务或协商重组。":
        data.restrictedUntil>data.now?"扩张限制至 "+world::stamp(data.restrictedUntil,false):
        realistic?"拟真经营没有救助金。欠款逾期满 14 天会自动清算，可先融资、催款或重组。":
        "可用现金不足一周时可申请一次救助，不足两周且有债务时可申请重组。",
        l,bottom+70,b-38,15,limit?Warn:Muted);
    label(data.rescue?"剩余救助 "+money(data.rescue)+"    到期 "+world::stamp(data.rescueDue):
          "清算将终止业务，重新创业会保留记录。救助、重组与破产都有限制期。",l,bottom+105,b-38,14,Brass);
    const float buttonWidth=(b-54)/3;
    if(realistic) button("查看可催收业务",l,bottom+131,buttonWidth,44,[this]{open(Jobs);},Style::Selected,Icon::List,data.bankrupt);
    else act("申请救助",l,bottom+131,buttonWidth,44,Op::Rescue,0,0,0,Style::Plain,data.rescued || data.bankrupt);
    act("债务重组",l+buttonWidth+8,bottom+131,buttonWidth,44,Op::Restructure,0,0,0,Style::Plain,data.bankrupt);
    if(data.bankrupt) button("重新创业",l+buttonWidth*2+16,bottom+131,buttonWidth,44,[this]{popup(Routes);},Style::Gold);
    else act("自愿清算",l+buttonWidth*2+16,bottom+131,buttonWidth,44,Op::Liquidate,0,0,0,Style::Danger);
    bottom+=210;
    a.panel(x,bottom,b,231);
    a.title("经营复盘",l,bottom+29,b-40,Icon::Report);
    button("解读本期经营",x+b-169,bottom+10,150,36,[this]{popup(Period);},Style::Selected,Icon::Chart);
    label(data.spec.challenge?world::challengeStatus(data):
        "主营净利润 "+money(world::operatingProfit(data))+"    /    经营现金流反映实际收付，借款和股东投入单独列示。",
        l,bottom+64,b-40,14,Teal,true);
    const auto column=(b-38)/7;
    const char* headings[]={"已结账","交付","收入","利润","经营现金流","投资现金流","融资现金流"};
    for(int i=0;i<7;++i) label(headings[i],l+i*column,bottom+105,column-5,14,Muted);
    for(int i=0;i<2;++i) {
        const int window=i?30:7;
        const auto report=world::reviewPeriod(data,window);
        const auto line=bottom+147+i*43;
        label("近 "+to_string(window)+" 日 · "+to_string(report.days)+" 天",l,line,column-5,14,Pine,true);
        label(to_string(report.completed)+" 笔",l+column,line,column-5,14,Ink);
        const Amount values[]={report.sales,report.profit,report.operating,report.investing,report.financing};
        for(int j=0;j<5;++j) label(money(values[j]),l+(j+2)*column,line,column-5,14,values[j]<0?Warn:Pine,true);
    }
    bottom+=246;
    if(!data.bills.empty()) {
        a.title("待付明细",x,bottom+21,b,Icon::Bills);
        bottom+=49;
        for(const auto& bill:data.bills) {
            const auto* source=world::firm(data,bill.supplier);
            label((bill.arrears?"逾期自 "+world::stamp(bill.arrears):"付款日 "+world::stamp(bill.due))+
                "    "+locationName(bill.site)+"    "+(source?world::firmName(*source):"经营欠款")+
                "    "+money(bill.amount),l,bottom+16,b-38,14,bill.arrears?Warn:Ink);
            bottom+=34;
        }
    }
    end(bottom);
}
float WorldDesk::holdingsDetail(float x,float top,float b) {
    const auto& data=w();
    const float l=x+19;
    if(!data.ventures.empty()) {
        a.title("合营企业  /  我方持股 40%",x,top+24,b,Icon::Briefcase);
        top+=52;
        int n=0;
        for(const auto& v:data.ventures) {
            ++n;
            const auto gap=world::expansionBlock(data,v.city,v.kind,Op::Divest);
            const auto state=v.ended?world::stamp(v.ended,false)+" 已退出":v.ready>data.now?
                world::stamp(v.ready,false)+" 待开业":"由当地伙伴经营";
            const string title=string(world::cityName(v.city,data.now))+"  /  "+world::route(v.kind).business;
            a.panel(x,top,b,132);
            label("#"+to_string(n)+"  "+title+"    "+state,l,top+26,b-337,17,Pine,true);
            label("实投资本 "+money(v.cost)+"    合营净资产 "+money(v.book.equity())+
                  "    累计分配 "+money(v.paid),l,top+63,b-340,14,Ink);
            label(v.ended?"持股已经转让，保留原账。":gap.empty()?"利润按月分账，跨境收益单独核验汇回。":gap,
                  l,top+103,b-38,14,Muted);
            button("核对准入",x+b-310,top+26,136,43,[this,v]{showHistory(v.city,v.kind,2);},Style::Plain,Icon::Book);
            act(v.ended?"已退出":"转让合营股",x+b-163,top+26,144,43,Op::Divest,0,n,0,Style::Selected,
                v.ended || !gap.empty() || data.bankrupt || world::pendingDecision(data));
            top+=145;
        }
    }
    if(!data.earnings.empty()) {
        a.title("留存当地的收益  /  已计入应收款",x,top+24,b,Icon::Bank);
        top+=52;
        int n=0;
        for(const auto& e:data.earnings) {
            ++n;
            const auto remit=world::expansionBlock(data,e.city,e.kind,Op::Remit);
            const auto local=world::expansionBlock(data,e.city,e.kind,Op::Reinvest);
            const auto currency=world::currency(e.city,data.now);
            const auto nominal=world::ratio(e.local,currency.scale,e.scale);
            const auto title=string(world::cityName(e.city,data.now))+"  /  "+world::route(e.kind).business;
            a.panel(x,top,b,149);
            label("#"+to_string(n)+"  "+title+"    "+currency.book+" "+world::number(nominal),l,top+29,b-473,16,Pine,true);
            label("入账原值 "+money(e.due)+"    汇兑差额在办理时确认。",l,top+62,b-473,14,Ink);
            label(remit.empty()?"汇回时扣除模拟银行费用。":remit,l,top+96,b-38,14,remit.empty()?Muted:Brass);
            label(local.empty()?"再投资须有同城同业在营网点，留存金额须足够增配设备。":local,l,top+126,b-38,14,Muted);
            const bool block=data.bankrupt || world::pendingDecision(data);
            button("核对准入",x+b-445,top+23,136,45,[this,e]{showHistory(e.city,e.kind,2);},Style::Plain,Icon::Book);
            act("办理汇回",x+b-298,top+23,130,45,Op::Remit,0,n,0,Style::Selected,block || !remit.empty());
            act("当地再投资",x+b-156,top+23,137,45,Op::Reinvest,0,n,0,Style::Plain,block || !local.empty() || !world::trading(u()));
            top+=162;
        }
    }
    return top;
}

void WorldDesk::group() {
    const auto& data=w();
    const float x=a.margin(),b=a.W()-2*x,y=136,l=x+19;
    a.scrollArea(119,a.H(),a.scroll_);
    a.title("网点与投资  /  "+title(),x,y+22,b-465,Icon::Buildings);
    button("更名",x+b-440,y,106,42,[this]{
        edit("企业名称","最多 96 字节，不能留空。",title(),[this](const Text& value) {
            if(value.empty() || !world::readable(value,96)) return Text("请检查企业名称");
            world::Command cmd;cmd.op=Op::Rename;cmd.site=selected;cmd.text=value;preview(cmd,"确认更名");return Text{};
        });
    },Style::Plain,Icon::Pencil);
    button("另存世界",x+b-324,y,135,42,[this]{branchCopy();},Style::Plain,Icon::Save);
    button("设立新网点",x+b-179,y,179,42,[this]{open(Cities);},Style::Primary,Icon::Branch);
    label("预留合同与七日开支后，可扩张 "+money(world::freeForGrowth(data))+
        "    /    网点贡献为期间收入减成本与费用。",x,y+70,b-255,14,Muted);
    choice({"近 7 日","近 30 日"},reportDays==7?0:1,x+b-239,y+53,239,
           [this](int i){reportDays=i?30:7;},34);
    float top=y+95;
    const int pages=(int(data.sites.size())+4)/5;
    groupPage=std::min(groupPage,pages-1);
    if(pages>1) {
        label("网点  "+to_string(groupPage+1)+" / "+to_string(pages),x,top+19,b-260,15,Muted);
        button("上一页",x+b-221,top,105,38,[this]{--groupPage;},Style::Plain,Icon::Left,!groupPage);
        button("下一页",x+b-108,top,108,38,[this]{++groupPage;},Style::Plain,Icon::Right,groupPage+1>=pages);
        top+=52;
    }
    for(int n=groupPage*5;n<std::min(int(data.sites.size()),groupPage*5+5);++n) {
        const auto& unit=data.sites[n];const int id=unit.id;
        const bool active=id==selected;
        a.panel(x,top,b,133,active?Foam:Paper);
        label(locationName(id),l,top+28,b*.38f,17,Pine,true);
        label(to_string(unit.staff)+" 人    /    库存 "+to_string(unit.stock)+"    /    "+(!world::trading(unit)?world::standingName(unit.standing):unit.authorized?"员工协办":"亲自经营"),l,top+65,b*.37f,14,Muted);
        const auto report=world::reviewOutlet(unit,reportDays);
        const auto& v=report.totals;
        label(report.days?to_string(report.days)+" 日贡献 "+money(v.sales-v.costs):"等待日结",
            x+b*.42f,top+29,b*.26f,16,v.sales>=v.costs?Teal:Warn,true);
        label(!world::trading(unit)?world::standingName(unit.standing):unit.stopUntil>data.now?world::stamp(unit.stopUntil)+" 开业":world::nextStep(data,id),
            x+b*.42f,top+66,b*.26f,14,Muted);
        if(!active && world::trading(unit) && world::trading(u()) && u().kind==unit.kind && unit.stock>0) {
            button("调入库存",x+b-310,top+26,133,45,[this,id]{
                const auto* source=world::site(w(),id);
                integer("调拨至 "+locationName(selected),"按成本调拨，另付运费和关税。",source->stock,1,source->stock,
                    [this,id](int n){propose(Op::Transfer,n,id);});
            },Style::Plain);
        }
        button(active?"当前网点":"进入网点",x+b-164,top+26,144,45,[this,id]{select(id);},active?Style::Selected:Style::Primary,Icon::Arrow);
        label("交付 "+to_string(v.completed)+" 笔    回款 "+money(v.receipts)+"    复购销量 "+
              to_string(v.returning)+" / "+to_string(v.shipped)+"    推广投入 "+money(v.marketing)+
              "    推广回款估算 "+money(v.attributed),l,top+104,b-38,14,Muted);
        top+=146;
    }
    top+=7;
    if(holdings) {
        std::vector<int> owned;
        for(const auto& f:data.firms) if(f.equityShare) owned.push_back(f.id);
        const int holdingPages=std::max(1,(int(owned.size())+4)/5);
        holdingPage=std::min(holdingPage,holdingPages-1);
        a.title("集团持股  /  "+to_string(owned.size())+" 家    "+to_string(holdingPage+1)+" / "+to_string(holdingPages),
                x,top+19,b-404,Icon::Briefcase);
        button("上一组",x+b-393,top,112,39,[this]{--holdingPage;},Style::Plain,Icon::Left,!holdingPage);
        button("下一组",x+b-272,top,112,39,[this]{++holdingPage;},Style::Plain,Icon::Right,holdingPage+1>=holdingPages);
        button("返回市场",x+b-151,top,151,39,[this]{holdings=false;},Style::Primary,Icon::Globe);
        top+=54;
        if(owned.empty()) {
            label("集团暂未持股。选择一家市场企业，可以查看投资价格与风险。",l,top+26,b-38,16,Muted);
            top+=64;
        }
        for(int i=holdingPage*5;i<std::min(int(owned.size()),holdingPage*5+5);++i) {
            const auto& f=*world::firm(data,owned[i]);
            const int city=f.city;
            a.panel(x,top,b,94);
            label(string(world::cityName(city,data.now))+"    "+world::firmName(f)+"    持股 "+to_string(f.equityShare)+"%",
                  l,top+27,b-353,17,Pine,true);
            label("投资成本 "+money(f.stakeCost)+"    "+(f.equityShare==100?"已接管，收益计入网点":
                "被投企业上月利润 "+money(f.lastResult)),l,top+64,b-353,14,Muted);
            button("所在市场",x+b-309,top+25,143,44,[this,city]{destination=city;holdings=false;},Style::Selected,Icon::Globe);
            act(f.equityShare==100?"已接管":"转让股权",x+b-155,top+25,135,44,Op::Sell,0,f.id,0,
                Style::Plain,f.equityShare==100 || data.bankrupt || !world::expansionBlock(data,city,f.kind,Op::Sell).empty());
            top+=106;
        }
        end(holdingsDetail(x,top,b));
        return;
    }
    a.title("市场企业  /  "+string(world::cityName(destination,data.now)),x,top+19,b-404,Icon::Briefcase);
    button("本地",x+b-393,top,105,39,[this]{destination=u().city;},Style::Plain,Icon::Pin);
    button("切换城市",x+b-277,top,132,39,[this]{open(Cities);},Style::Plain,Icon::Globe);
    button("持股列表",x+b-135,top,135,39,[this]{holdings=true;holdingPage=0;},Style::Plain,Icon::List);
    top+=54;
    const char* names[]={"供应商","当地同行","企业客户"};
    for(int role=0;role<3;++role) {
        const int id=world::firmId(destination,role);
        const auto& firm=*world::firm(data,id);
        const bool blocked=firm.insolvent || !firm.employees || firm.equityShare==100 ||
                           !world::trading(u()) || data.bankrupt || world::pendingDecision(data);
        const auto invest=world::expansionBlock(data,firm.city,firm.kind,Op::Invest);
        const auto acquire=world::expansionBlock(data,firm.city,firm.kind,Op::Acquire);
        const auto exit=world::expansionBlock(data,firm.city,firm.kind,Op::Sell);
        a.panel(x,top,b,154);
        label(string(names[role])+"  /  "+world::firmName(firm),l,top+26,b*.54f,16,Teal,true);
        label(firm.equityShare==100?"已转入集团网点经营":firm.insolvent?"停业清算中":!firm.employees?"尚未开业":"员工 "+to_string(firm.employees)+" 人    净资产 "+money(firm.book.equity())+
            "    债务 "+money(firm.book.liabilities()),l,top+60,b-493,14,Ink);
        label("上月利润 "+money(firm.lastResult)+"    集团持股 "+to_string(firm.equityShare)+"%    在约 "+money(firm.contracted),
              l,top+91,b-493,14,Muted);
        act("投资 20%",x+b-446,top+37,138,43,Op::Invest,0,id,0,Style::Selected,blocked || firm.equityShare>=40 || !invest.empty());
        act("转让",x+b-296,top+37,121,43,Op::Sell,0,id,0,Style::Plain,!firm.equityShare || firm.equityShare==100 || !exit.empty());
        act("收购控股",x+b-163,top+37,143,43,Op::Acquire,0,id,0,Style::Plain,blocked || role!=1 || !acquire.empty());
        const auto reason=!invest.empty()?invest:!acquire.empty()?acquire:exit;
        label(reason.empty()?"持股与收购仍须满足出资、标的和经营条件。":reason,l,top+128,b-205,14,reason.empty()?Muted:Brass);
        button("核对准入",x+b-158,top+109,138,35,[this,k=firm.kind]{showHistory(destination,k,2);},Style::Plain,Icon::Book);
        top+=167;
    }
    end(top);
}
} // namespace gui
