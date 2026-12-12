#include "app.hpp"

#include <algorithm>
#include <map>

namespace gui {
using namespace theme;
using std::to_string;
namespace {
std::string guiSlot(const std::string& name) {
    if (name.size() <= 12 || name.compare(0, 4, "gui-") || name.compare(name.size()-8, 8, ".sqlite3")) return {};
    const auto slot = name.substr(4, name.size()-12);
    return validSlot(slot) ? slot : std::string{};
}

bool different(const play::Comparison& row) {
    if (!row.hasLeft || !row.hasRight) return false;
    const auto& a = row.left;
    const auto& b = row.right;
    return a.close != b.close || a.receipts != b.receipts || a.open != b.open ||
           a.collected != b.collected || a.expenses != b.expenses ||
           a.interest != b.interest || a.payablesPaid != b.payablesPaid;
}
std::string differenceText(const play::Comparison& row) {
    const auto& a=row.left;
    const auto& b=row.right;
    if (a.close!=b.close) return "期末现金差 "+formatMoney(a.close-b.close);
    if (a.receipts!=b.receipts) return "尾款差 "+formatMoney(a.receipts-b.receipts);
    if (a.expenses!=b.expenses) return "运营费差 "+formatMoney(a.expenses-b.expenses);
    if (a.interest!=b.interest) return "利息差 "+formatMoney(a.interest-b.interest);
    if (a.payablesPaid!=b.payablesPaid) return "供应商付款差 "+formatMoney(a.payablesPaid-b.payablesPaid);
    if (a.collected!=b.collected) return "到账订单差 "+std::to_string(a.collected-b.collected)+" 单";
    return "期初现金差 "+formatMoney(a.open-b.open);
}

// The last 104 reports in memory can cover different periods on two branches.
// Read the same week interval from both archives before labelling a side missing.
struct ComparisonHistory {
    std::string current, comparison, error;
    long long revision = -1;
    SDL_Time modified = -1;
    std::unique_ptr<play::Session> other;
    std::vector<play::Comparison> recent;
    play::Comparison divergence;
    int searchEnd = 0, page = 0;

    std::vector<play::Comparison> read(const play::Session& left, int start, int end) {
        group::State a, b;
        const auto count = static_cast<std::size_t>(end - start + 1);
        if (!left.reports(start, count, a.reports, error) || !other->reports(start, count, b.reports, error)) return {};
        auto rows = play::compareWeeks(a, b);
        while (!rows.empty() && rows.back().week > end) rows.pop_back();
        return rows;
    }

    void refresh(const Game& game, const std::string& path) {
        SDL_PathInfo info{};
        const auto stamp = SDL_GetPathInfo(path.c_str(), &info) ? info.modify_time : SDL_Time(-1);
        if (current != game.savePath() || comparison != path || revision != game.state().revision || modified != stamp) {
            current = game.savePath(); comparison = path; revision = game.state().revision; modified = stamp;
            other.reset(new play::Session); recent.clear(); divergence = {}; searchEnd = 0; page = 0; error.clear();
            if (!other->open(path, error)) return;
            const auto& theirs = other->query();
            const int end = std::max(game.state().week, theirs.week) - 1;
            if (end > 0) recent = read(game.session(), std::max(1, end-11), end);
            searchEnd = std::min(game.state().week, theirs.week)-1;
        }
        if (searchEnd < 1 || !error.empty()) return;
        const int start = std::max({1, searchEnd-127, game.state().historyStart, other->query().historyStart});
        if (start > searchEnd) { searchEnd = 0; return; }
        const auto rows = read(game.session(), start, searchEnd);
        searchEnd = start-1;
        for (auto row = rows.rbegin(); row != rows.rend(); ++row) {
            if (different(*row)) { divergence = *row; searchEnd = 0; break; }
        }
    }
};

std::string ledgerName(const std::string& kind) {
    static const std::map<std::string,std::string> labels={
        {"order_cost","合同垫付"},{"customer_advance","客户预付款"},{"delivered","合同交付"},
        {"receivable","尾款到账"},{"supplier_payment","支付供应商"},{"supplier_invoice","供应商开票"},
        {"overhead","运营费用"},{"interest","利息"},{"loan","借款到账"},{"repayment","偿还贷款"},
        {"establish","自建公司"},{"buy_equity","股权交易"},{"resource","补货与扩容"},
        {"merge_transfer","合并承接"},{"fund","总部拨款"},{"dividend_declared","宣派分红"},
        {"dividend_received","取得分红"},{"outside_operating_profit","参股公司经营收益"},
        {"outside_dividend_declared","参股公司分红"},{"developer_capital","实验调资"}
    };
    auto it=labels.find(kind);return it!=labels.end()?it->second:kind;
}
} // namespace

void App::challenge(float x,float y,float w,float h,bool dark) {
    auto& r=*renderer_;
    const auto& p=desk_.challenge;
    const auto& s=game_->state();
    const Color primary=dark?White:Ink,minor=dark?Dim:Muted;
    const Color accent=dark?Mint:Teal,highlight=dark?Honey:Brass;
    panel(x,y,w,h,dark?Navy:Paper);
    const float a=x+24,iw=w-48;
    const auto left=std::max(0,p.deadline-s.week+1);
    const bool sandbox=s.mode!=sim::Mode::Challenge;
    r.icon(s.won?Icon::Trophy:Icon::Flag,a+13,y+h*.122f,25,highlight);
    r.label(sandbox?modeName(s.mode):"创办企业   /   26 周挑战",a+38,y+h*.122f,iw*.67f-38,17,primary,Align::Left,true);
    r.label(sandbox?week(s.week):s.ended?s.won?"挑战成功":"挑战失败":"还剩 "+to_string(left)+" 周",
            a+iw*.67f,y+h*.122f,iw*.33f,15,highlight,Align::Right,true);
    r.rectangle(a,y+h*.23f,iw,1,dark?alpha(White,49):Line);
    const std::string names[]={"集团现金","已收尾款","偿还贷款"};
    const std::string nums[]={cash(p.cash)+"  /  "+cash(p.requiredCash),to_string(p.completed)+"  /  "+to_string(p.requiredOrders)+" 单",
                            p.debt?"尚欠 "+cash(p.debt):"已还清"};
    const float pct[]={float(p.cash)/p.requiredCash,float(p.completed)/p.requiredOrders,p.debt?0.f:1.f};
    for(int j=0;j<3;++j) {
        const float cy=y+h*(.334f+.168f*j);
        r.label(names[j],a,cy,iw*.29f,14,minor);
        r.label(nums[j],a+iw*.29f,cy,iw*.71f,15,pct[j]>=1?accent:primary,Align::Right,true);
        meter(a,cy+.071f*h,iw,pct[j],pct[j]>=1?accent:highlight,dark?rgb(49,78,85):Line,5);
    }
    std::string msg;
    if(sandbox) msg="挑战已通过，当前经营没有期限。";
    else if(p.distressedUnit) msg="业务 #"+to_string(p.distressedUnit)+" 的钱包无法结清本周账款。";
    else if(s.ended) {
        if(s.won) msg="第 26 周末，三项经营目标全部达成。";
        else {
            msg="未达成";
            if(p.cash<p.requiredCash) msg+="   现金差 "+cash(p.requiredCash-p.cash);
            if(p.completed<p.requiredOrders) msg+="   还差 "+to_string(p.requiredOrders-p.completed)+" 单";
            if(p.debt) msg+="   贷款未清";
        }
    } else msg=p.targetsMet()?"保持到第 26 周末即可通关。":"第 26 周末考核，任一受控钱包欠款会提前结束。";
    r.label(msg,a,y+h*.891f,iw,14,(p.distressedUnit||(s.ended&&!s.won))?(dark?Coral:Warn):minor);
}

void App::cashChart(float x,float y,float w,float h,const std::vector<group::Report>& data) {
    auto& r=*renderer_;
    panel(x,y,w,h,Navy);
    r.icon(Icon::Chart,x+30,y+row(31),21,Honey);
    r.label("集团现金走势",x+53,y+row(31),w*.53f,16,White,Align::Left,true);
    if(data.empty()) {
        r.label("完成首次周结算后显示实际收支",x+12,y+h*.6f,w-24,15,Dim,Align::Center);
        return;
    }
    const int start=std::max(0,int(data.size())-12);
    Money lo=data[start].open,hi=lo;
    for(int j=start;j<int(data.size());++j) {
        hi=std::max(hi,data[j].close);lo=std::min(lo,data[j].close);
    }
    const float a=x+23,b=x+w-24,base=y+h-row(41),height=base-(y+row(75));
    const int n=int(data.size())-start;
    const float step=(b-a)/n;
    r.label(change(data.back().close-data[start].open),x+w*.55f,y+row(31),w*.45f-24,16,Mint,Align::Right,true);
    for(int j=0;j<3;++j) r.rectangle(a,base-height*j*.5f,b-a,1,alpha(White,42));
    Point prev{};
    for(int i=0;i<=n;++i) {
        const auto value=i?data[start+i-1].close:data[start].open;
        float px=a+step*i,py=base-height*(hi==lo?.5f:float(value-lo)/float(hi-lo));
        if(i) {
            const bool consecutive=i<2||data[start+i-1].week==data[start+i-2].week+1;
            if(consecutive) {
                const int lines=std::max(1,int(step/3));
                for(int k=0;k<lines;++k) {
                    const float t=float(k)/lines;
                    const float v=prev.y+(py-prev.y)*t;
                    r.gradient(prev.x+t*step,v,step/lines+1,base-v,alpha(Mint,69),alpha(Mint,1));
                }
                r.line(prev.x,prev.y,px,py,Mint,2.7f);
            }
        }
        r.dot(px,py,i==n?5.6f:3.4f,i==n?Honey:Mint);
        if(!i || i==n || (n>2 && i==n/2))
            r.label(i?"第 "+to_string(data[start+i-1].week)+" 周":"期初",
                i==n?px-106:!i?px:px-48,base+row(21),i==n?110.f:96.f,12,Dim,
                i==n?Align::Right:!i?Align::Left:Align::Center);
        prev={px,py};
    }
}

void App::reportsPage() {
    auto& r=*renderer_;
    const auto& s=game_->state();
    const float x=margin(),w=W()-2*x,y=body(),lw=(w-18)*.51f,b=x+lw+18,rw=w-lw-18;
    pageTitle("经营周报",modeName(s.mode));
    pageTabs({"周结算","经营挑战","历史周报"},reportTab_,372);
    if(reportTab_==1 || (s.reports.empty() && reportTab_==0)) {
        challenge(x,y,lw,row(319),true);
        panel(b,y,rw,row(319));
        title("考核与续玩",b+22,y+row(34),rw-48,Icon::Trophy);
        r.text("挑战从 12 万元起步。第 26 周结束时，集团需要 18 万元现金，收齐 10 单尾款并还清贷款。",
               b+22,y+row(67),15,Ink,int(rw-44));
        r.text("通关后沿用所有业务和负债。普通沙盒保留经营规则，开发沙盒可调整资金与市场并对照不同方案。",
               b+22,y+row(155),14,Muted,int(rw-44));
        button(s.ended?"查看挑战结果":"沙盒与存档分支",b+22,y+row(249),rw-44,row(48),[this]{
            if(game_->state().ended) showDialog(Dialog::Result);else navigate(Page::Sandbox);
        },Style::Primary,s.ended?Icon::Trophy:Icon::Branch);
        panel(x,y+row(319)+14,w,row(107));
        const std::string info=s.reports.empty()?"尚无已结算周报":"累计 "+to_string(s.reportBase+s.reports.size())+" 份真实周报";
        title(info,x+22,y+row(356)+14,w*.55f,Icon::Report);
        r.label("供应商未结账款    "+cash(desk_.challenge.unpaidSuppliers)+"     /     仅展示有历史记录的周次",
                x+22,y+row(392)+14,w-303,14,Muted);
        button("查看资金流水",x+w-216,y+row(349)+14,194,row(46),[this]{navigate(Page::Finance,2);},Style::Plain,Icon::Book);
        finish(y+row(426)+42);return;
    }
    if(reportTab_==2) {
        if(fetchedReport_!=reportPage_) {
            reports_.clear();reportError_.clear();
            const int end=s.week-1-12*reportPage_,start=std::max(s.historyStart,end-11);
            if(end>=start) game_->session().reports(start,std::size_t(end-start+1),reports_,reportError_);
            fetchedReport_=reportPage_;
        }
        const float py=y+row(93);
        panel(x,y,w,row(143)+row(52)*std::max(1,int(reports_.size())));
        title("按周归档  /  元",x+22,y+row(37),w*.32f,Icon::Archive);
        r.label("第 "+to_string(reportPage_+1)+" 页",x+w-390,y+row(37),122,14,Muted,Align::Right);
        button("较新",x+w-242,y+row(16),103,row(41),[this]{--reportPage_;scroll_=0;},Style::Plain,Icon::Left,!reportPage_);
        button("较早",x+w-125,y+row(16),103,row(41),[this]{++reportPage_;scroll_=0;},Style::Plain,Icon::Right,s.week-12*(reportPage_+1)<=s.historyStart);
        const std::string labels[]={"周次","期初","尾款","供应商","运营费","利息","期末","净变化"};
        const float cell=(w-40)/8;
        r.round(x+13,py-row(20),w-26,row(40),8,Linen);
        auto line=[&](const std::string* labels,float cy,bool head) {
            for(int i=0;i<8;++i) r.label(labels[i],x+22+cell*i,cy,cell-7,head?13:15,head?Muted:i==6?Teal:Ink,
                i==0?Align::Left:Align::Right,!head&&i==6);
        };
        line(labels,py,true);
        float cy=py+row(48);
        for(auto it=reports_.rbegin();it!=reports_.rend();++it) {
            const auto& t=*it;
            const std::string values[]={week(t.week),digits(t.open),digits(t.receipts),digits(t.payablesPaid),digits(t.expenses),
                digits(t.interest),digits(t.close),change(t.close-t.open)};
            line(values,cy,false);r.rectangle(x+21,cy+row(26),w-42,1,Line);cy+=row(52);
        }
        if(reports_.empty()) r.label(reportError_.empty()?"此段时间没有历史周报":reportError_,x,cy,w,15,Muted,Align::Center);
        finish(cy+row(55));return;
    }
    const auto& t=s.reports.back();
    panel(x,y,lw,row(465));
    title(week(t.week)+"   /   实际收支",x+23,y+row(35),lw-192,Icon::Report);
    badge("已结算",x+lw-132,y+row(35),108,Teal,Foam,Icon::Check);
    const float a=x+24,inner=lw-48;
    r.rectangle(a,y+row(67),inner,1,Line);
    const Money other=t.close-t.open-t.receipts+t.expenses+t.interest+t.payablesPaid;
    valueLine("期初集团现金",cash(t.open),a,y+row(97),inner,Ink,true);
    valueLine("客户尾款   ·   "+to_string(t.collected)+" 单",change(t.receipts),a,y+row(140),inner,Teal);
    valueLine("签约与其他净额",change(other),a,y+row(181),inner,other<0?Brass:Teal);
    valueLine("供应商账款",change(-t.payablesPaid),a,y+row(222),inner);
    valueLine("运营费用",change(-t.expenses),a,y+row(263),inner);
    valueLine("贷款利息",change(-t.interest),a,y+row(304),inner);
    r.round(a-5,y+row(333),inner+10,row(62),10,Foam);
    r.label("实际期末现金",a+11,y+row(364),inner*.42f,16,Pine,Align::Left,true);
    r.label(cash(t.close),a+inner*.40f,y+row(364),inner*.6f-13,23,Teal,Align::Right,true);
    r.label("本周净变化    "+change(t.close-t.open),a,y+row(429),inner-172,15,Ink);
    button("查看流水",x+lw-168,y+row(408),148,row(42),[this]{navigate(Page::Finance,2);},Style::Plain,Icon::Book);
    cashChart(b,y,rw,row(213),s.reports);
    float z=y+row(213)+14;
    panel(b,z,rw,std::max(row(238),row(135+56.f*s.lastClosed.size())));
    title("尾款与合同",b+21,z+row(35),rw-204,Icon::Folder);
    button("查看全部合同",b+rw-184,z+row(14),166,row(40),[this]{navigate(Page::Orders,1);},Style::Ghost,Icon::Right);
    r.rectangle(b+22,z+row(66),rw-44,1,Line);
    float cy=z+row(101);
    if(s.lastClosed.empty()) {
        r.label("本周没有尾款到账",b+22,cy,rw-44,15,Ink,Align::Center);
        r.label("未到期款项保留在履约合同中。",b+22,cy+row(35),rw-44,14,Muted,Align::Center);
        cy+=row(73);
    }
    for(const auto& contract:s.lastClosed) {
        button("合同 #"+to_string(contract.id),b+19,cy-row(20),155,row(40),
            [this,id=contract.id]{selectedContract_=id;showDialog(Dialog::Contract);},Style::Plain,Icon::Link);
        r.label(contract.legacy?"历史来源未知":game_->companyName(contract.unit),b+185,cy,rw-339,14,Muted,Align::Left,false,true);
        r.label(change(contract.total-contract.advance),b+rw-150,cy,126,16,Teal,Align::Right,true);cy+=row(56);
    }
    if(s.lastClosed.size()<2) cy=z+row(191);
    button(s.ended?"挑战结果":"返回经营",b+22,cy-row(17),rw-44,row(45),[this]{
        if(game_->state().ended) showDialog(Dialog::Result);else navigate(Page::Dashboard);
    },Style::Primary,s.ended?Icon::Trophy:Icon::Right);
    finish(std::max(cy+row(74),y+row(488)));
}

void App::ledgerPage(float x,float y,float w) {
    const auto& s=game_->state();auto& r=*renderer_;
    constexpr int limit=14;
    const long long total=s.ledgerBase+s.ledger.size();
    const long long end=std::max(0LL,total-ledgerPage_*limit),start=std::max(0LL,end-limit);
    if(fetchedLedger_!=ledgerPage_) {
        entries_.clear();ledgerError_.clear();
        if(end>start) game_->session().ledgerPage(start,std::size_t(end-start),entries_,ledgerError_);
        fetchedLedger_=ledgerPage_;
    }
    const float h=row(143)+std::max(1,int(entries_.size()))*row(54);
    panel(x,y,w,h);
    title("资金流水  /  元",x+20,y+row(36),w*.23f,Icon::List);
    r.label("按业务列示，内部往来保留双方记录。",x+w*.23f,y+row(36),w*.39f,13,Muted);
    r.label("第 "+to_string(ledgerPage_+1)+" 页",x+w-358,y+row(36),104,14,Muted,Align::Right);
    button("较新",x+w-235,y+row(16),101,row(40),[this]{--ledgerPage_;scroll_=0;},Style::Plain,Icon::Left,!ledgerPage_);
    button("较早",x+w-119,y+row(16),101,row(40),[this]{++ledgerPage_;scroll_=0;},Style::Plain,Icon::Right,!start);
    const float a=x+24,iw=w-48;
    r.round(x+13,y+row(71),w-26,row(42),7,Linen);
    const std::string labels[]={"周次","公司","事项","相关单据或业务","现金变化"};
    const float col[]={0,.115f,.38f,.585f,.82f,1};
    for(int i=0;i<5;++i)
        r.label(labels[i],a+iw*col[i],y+row(92),iw*(col[i+1]-col[i])-7,13,Muted,i==4?Align::Right:Align::Left);
    float cy=y+row(140);
    for(auto it=entries_.rbegin();it!=entries_.rend();++it) {
        auto& e=*it;
        r.label(week(e.week),a,cy,iw*.11f,14,Muted);
        r.label(game_->companyName(e.unit),a+iw*col[1],cy,iw*.25f,14,Ink,Align::Left,false,true);
        r.label(ledgerName(e.kind),a+iw*col[2],cy,iw*.198f,14,Ink);
        if(e.contract) button("合同 #"+to_string(e.contract),a+iw*col[3],cy-row(20),iw*.169f,row(40),
            [this,id=e.contract]{selectedContract_=id;showDialog(Dialog::Contract);},Style::Plain,Icon::Link,false,14);
        else r.label(e.payable?"供应商账单 #"+to_string(e.payable):e.other?"业务 #"+to_string(e.other):"—",a+iw*col[3],cy,iw*.225f,14,Muted);
        r.label(change(e.amount),a+iw*col[4],cy,iw*.18f-7,15,e.amount>0?Teal:e.amount<0?Brass:Muted,Align::Right,true);
        r.rectangle(a,cy+row(26),iw,1,Line);cy+=row(54);
    }
    if(entries_.empty()) r.label(ledgerError_.empty()?"确认第一项经营操作后，相关流水会记录在这里。":ledgerError_,x,cy,w,15,Muted,Align::Center);
    finish(y+h+25);
}

void App::branchControls(float x,float y,float w) {
    const float buttonW=w*.43f;
    field("新分支槽名",Input::Branch,branchSlot_,x,y,w-buttonW-11);
    button("创建分支",x+w-buttonW,y+row(26),buttonW,row(41),[this]{branch();},Style::Primary,Icon::Branch,!validSlot(branchSlot_));
}

void App::branch() {
    if(!validSlot(branchSlot_)) {game_->notify("请先填写有效的槽名",true);return;}
    std::string error;
    const auto path=slotDir_+slotPath(branchSlot_);
    if(!game_->session().forkTo(path,error)) {
        game_->notify(error.empty()?"该槽名已使用，原档未改变":error,true);return;
    }
    comparisonSlot_=branchSlot_;comparisonPath_=path;
    game_->notify("分支 "+branchSlot_+" 已保存，仍在经营原档");
    for(int i=2;exists(slotDir_+slotPath(branchSlot_));++i) branchSlot_="branch-"+to_string(i);
}

void App::sandboxPage() {
    auto& r=*renderer_;
    const auto& s=game_->state();
    const bool dev=s.mode==sim::Mode::Developer,win=s.mode==sim::Mode::Challenge&&s.ended&&s.won;
    const float x=margin(),y=body(),w=W()-2*x,left=(w-16)*.42f,a=x+22,lw=left-44;
    const float b=x+left+16,rw=w-left-16,iw=rw-44,bx=b+22;
    pageTitle("沙盒与分支",modeName(s.mode));
    const float bh=row(42),by=(top()+body()-bh)/2;
    button("读取其他存档",x+w-196,by,196,bh,[this]{showDialog(Dialog::Slots);},Style::Plain,Icon::Archive);
    panel(x,y,left,row(206),Navy);
    r.icon(Icon::Save,a+10,y+row(33),21,Honey);
    r.label("经营中的存档",a+30,y+row(33),lw*.6f,16,White,Align::Left,true);
    r.label(week(s.week),a+lw*.67f,y+row(33),lw*.33f,15,Honey,Align::Right);
    r.label(fileName(game_->savePath()),a,y+row(72),lw,16,Mint,Align::Left,true,true);
    const auto parent=origin_.known?guiSlot(fileName(origin_.sourceName)):std::string{};
    r.label(!originError_.empty()?originError_:origin_.known?
            "分支来源    "+fileName(origin_.sourceName)+"    /    "+week(origin_.week):"初始存档",
            a,y+row(108),lw,13,Dim,Align::Left,false,true);
    if(!parent.empty()) button("对照原档",a,y+row(141),lw,row(44),[this,parent]{
        comparisonSlot_=parent;comparisonPath_.clear();
    },Style::Glass,Icon::Link);
    else r.label("创建分支会复制同一周进度，原档仍然保留。",a,y+row(158),lw,14,White);
    const float z=y+row(206)+14;
    panel(x,z,left,row(248));
    title(dev?"实验参数":"沙盒模式",a,z+row(32),lw,Icon::Lab);
    if(dev) {
        field("调整资金（元，可为负）",Input::Amount,to_string(amount_),a,z+row(59),lw*.53f);
        button("预览调资",a+lw*.56f,z+row(85),lw*.44f,row(40),[this]{previewCommand("grant","",amount_);},Style::Plain,Icon::Wallet,!amount_);
        r.label("市场景气度",a,z+row(155),lw,14,Muted);
        const char* markets[]={"low","normal","high"};
        const char* names[]={"低迷","正常","旺盛"};
        for(int j=0;j<3;++j) button(names[j],a+(lw+9)*j/3,z+row(180),(lw-18)/3,row(45),
            [this,id=markets[j]]{previewCommand("market",id);},j==s.market+1?Style::Selected:Style::Plain);
    } else {
        r.text(win?"挑战已达标。选择一种模式继续，或先创建分支保留结局。":
               s.mode==sim::Mode::Sandbox?"普通沙盒沿用现有经营规则。资金和市场实验仅在开发沙盒可用。":
               "通过 26 周挑战后可以选择普通沙盒或开发沙盒。任何时候都可以先建立存档分支。",
               a,z+row(64),15,Ink,int(lw));
        button("普通沙盒",a,z+row(172),lw*.48f,row(47),[this]{previewCommand("sandbox");},Style::Primary,Icon::Globe,!win);
        button("开发沙盒",a+lw*.52f,z+row(172),lw*.48f,row(47),[this]{previewCommand("developer");},Style::Dark,Icon::Lab,!win);
    }
    const std::string path=!comparisonPath_.empty()?comparisonPath_:
            validSlot(comparisonSlot_)?slotDir_+slotPath(comparisonSlot_):std::string{};
    const bool available=!path.empty()&&exists(path)&&path!=game_->savePath();
    panel(b,y,rw,row(196));
    branchControls(bx,y+row(17),iw);
    r.rectangle(bx,y+row(98),iw,1,Line);
    field("对照槽名",Input::Compare,comparisonSlot_,bx,y+row(110),iw*.57f-11);
    button("打开对照分支",bx+iw*.57f,y+row(136),iw*.43f,row(41),[this,path]{pickSlot(path);},Style::Plain,Icon::Right,!available);
    static ComparisonHistory history;
    if(available) history.refresh(*game_,path);
    const float topY=y+row(196)+14;
    const int count=available?int(history.recent.size()):0;
    const float hh=std::max(row(258),row(142+43.f*count));
    panel(b,topY,rw,hh);
    title("周报对照",bx,topY+row(33),iw*.28f,Icon::Balance);
    if(!available || !history.error.empty() || count==0) {
        r.icon(Icon::Branch,bx+iw/2,topY+row(107),37,Teal);
        r.label(path.empty()?"创建或填写同一目录下的对照存档":!available?
            (path==game_->savePath()?"请选择另一个存档":"未找到对照存档"):!history.error.empty()?history.error:"还没有可供对照的已结算周报",
            bx,topY+row(164),iw,15,Ink,Align::Center);
        r.label("两边分别结算后，比较相同周次的实际结果。",bx,topY+row(204),iw,13,Muted,Align::Center);
    } else {
        const auto& diff=history.divergence;
        r.label(diff.week?"最近差异    "+week(diff.week)+"   "+differenceText(diff):
                history.searchEnd?"正在复查更早的周报":"已共同结算的周次结果相同",
                bx+iw*.31f,topY+row(34),iw*.69f,13,Teal,Align::Right);
        float cy=topY+row(82);
        r.round(bx-7,cy-row(19),iw+14,row(38),6,Linen);
        r.label("周次",bx,cy,iw*.2f,13,Muted);
        for(int i=0;i<3;++i) r.label(i==0?"本档期末":i==1?"对照期末":"本档减对照",
            bx+iw*(.19f+i*.27f),cy,iw*.27f,13,Muted,Align::Right);
        for(auto it=history.recent.rbegin();it!=history.recent.rend();++it) {
            cy+=row(43);const auto& t=*it;
            r.label(week(t.week),bx,cy,iw*.2f,14,Muted);
            const auto delta=t.left.close-t.right.close;
            r.label(t.hasLeft?cash(t.left.close):"未记录",bx+iw*.19f,cy,iw*.27f,14,Ink,Align::Right,true);
            r.label(t.hasRight?cash(t.right.close):"未记录",bx+iw*.46f,cy,iw*.27f,14,Ink,Align::Right);
            r.label(t.hasLeft&&t.hasRight?change(delta):"—",bx+iw*.73f,cy,iw*.27f,14,delta>=0?Teal:Brass,Align::Right,true);
        }
    }
    finish(std::max(z+row(248),topY+hh)+25);
}
} // namespace gui
