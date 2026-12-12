#include "app.hpp"
#include <algorithm>

namespace gui {
using namespace theme;
using std::to_string;
namespace {
std::string proposalName(const group::Proposal& proposal) {
    if (proposal.command.verb == "order") return std::string(proposal.command.arg == "rush" ? "加急签单" : "普通签单") + " · 数量 " + std::to_string(proposal.command.terms.units);
    if (proposal.command.verb == "resource") return "采购补货 " + std::to_string(proposal.command.amount) + " 单位";
    if (proposal.command.verb == "borrow") return "借款 " + formatMoney(proposal.command.amount);
    if (proposal.command.verb == "hold") return "保留现金 · 本周不行动";
    return proposal.command.verb;
}

std::string actionTitle(const group::Audit& a) {
    if(a.action=="order") return "签订合同";
    if(a.action=="resource") return "补充资源";
    if(a.action=="approve") return "批准提案";
    if(a.action=="hold") return "暂缓行动";
    group::Command c;c.verb=a.action;
    return verbName(c);
}
std::string statusTitle(const group::Audit& a) {
    if(a.status=="skipped") return "未执行";
    if(a.status=="dismissed") return "已驳回";
    if(a.status=="approved") return "已批准";
    if(a.status=="executed") return "已执行";
    if(a.status=="collected") return "已到账";
    return "已记录";
}
} // namespace

void App::ManagerHistory::append(const std::vector<group::Audit>& entries) {
    for(auto it=entries.rbegin();it!=entries.rend();++it)
        if(it->unit==unit) matches.push_back(*it);
}
void App::ManagerHistory::refresh(const Game& game) {
    if(file!=game.savePath() || revision!=game.state().revision || unit!=game.selectedCompany) {
        file=game.savePath();revision=game.state().revision;unit=game.selectedCompany;
        matches.clear();error.clear();page=0;end=game.state().auditBase;
        append(game.state().audit);
    }
    if(!error.empty() || end<=0 || int(matches.size())>(page+1)*pageSize) return;
    const auto start=std::max(0LL,end-256);
    std::vector<group::Audit> entries;
    if(game.session().auditPage(start,std::size_t(end-start),entries,error)) {
        append(entries);end=start;
    }
}

void App::managerPage() {
    auto& r=*renderer_;
    auto& s=game_->state();
    const auto* c=game_->company(game_->selectedCompany);
    const auto& p=c->policy;
    const bool active=p.orders||p.resources||p.finance;
    const bool locked=s.ended||desk_.ownership<=50;
    const float x=margin(),y=body(),w=W()-2*x;
    pageTitle("经理办公室",game_->companyName(c->id));
    pageTabs({"提案与授权","决策日志"},managerTab_,325);
    if(managerTab_==1) {
        auto& history=managerHistory_;
        history.refresh(*game_);
        const int begin=history.page*history.pageSize;
        const int end=std::min(int(history.matches.size()),begin+history.pageSize);
        panel(x,y,w,row(68));
        title("决策记录",x+21,y+row(34),w*.25f,Icon::Archive);
        r.label("第 "+to_string(history.page+1)+" 页    /    最近的决定在前",x+w*.21f,y+row(34),w*.4f,14,Muted);
        button("较新",x+w-250,y+row(14),105,row(40),[this]{--managerHistory_.page;scroll_=0;},Style::Plain,Icon::Left,!history.page);
        button("较早",x+w-132,y+row(14),111,row(40),[this]{++managerHistory_.page;scroll_=0;},Style::Plain,Icon::Right,end>=int(history.matches.size()));
        float v=y+row(84);
        if(end<=begin) {
            panel(x,v,w,row(270));
            r.icon(Icon::Mail,x+w/2,v+row(84),48,Teal);
            r.label(history.error.empty()?history.end?"正在查找往期决定":"这家公司还没有决策记录":history.error,
                    x+24,v+row(147),w-48,16,history.error.empty()?Muted:Warn,Align::Center);
            button("查看授权",x+w/2-92,v+row(190),184,row(44),[this]{managerTab_=0;scroll_=0;},Style::Primary,Icon::People);
            finish(v+row(290));return;
        }
        for(int i=begin;i<end;++i) {
            const auto& a=history.matches[i];
            const bool manager=a.actor=="manager",warn=a.status=="skipped"||a.status=="dismissed";
            const bool alt=manager && !a.alternative.empty();
            const float pad=w*.20f,inner=w-pad-246;
            const auto why=a.reason.empty()?"已由经营者确认":a.reason;
            const float whyH=float(r.measure(why,14,int(inner)).height);
            const float altH=alt?r.measure("备选方案    "+a.alternative,13,int(inner)).height+8.f:0;
            const float h=std::max(row(123),row(61)+whyH+altH+15);
            panel(x,v,w,h);
            r.round(x+21,v+row(21),41,41,11,manager?Foam:Cream);
            r.icon(manager?Icon::Person:Icon::Hand,x+41,v+row(21)+20,24,manager?Teal:Brass);
            r.label(manager?"业务经理":"亲自处理",x+74,v+row(33),pad-82,15,Ink,Align::Left,true);
            r.label(week(a.week),x+74,v+row(57),pad-82,13,Muted);
            badge(statusTitle(a),x+22,v+h-row(27),111,warn?Warn:Teal,warn?Peach:Foam);
            r.rectangle(x+pad-21,v+19,1,h-38,Line);
            r.label(actionTitle(a),x+pad,v+row(32),inner-167,17,Ink,Align::Left,true);
            if(a.contract) button("合同 #"+to_string(a.contract),x+pad+inner-167,v+row(12),167,row(37),
                [this,id=a.contract]{selectedContract_=id;showDialog(Dialog::Contract);},Style::Ghost,Icon::Link);
            r.text(why,x+pad,v+row(56),14,Ink,int(inner));
            if(alt) r.text("备选方案    "+a.alternative,x+pad,v+row(59)+whyH+5,13,Muted,int(inner));
            valueLine("预计",change(a.expected),x+w-207,v+row(40),183);
            valueLine("实际",change(a.actual),x+w-207,v+row(80),183,a.actual<0?Brass:Teal,true);
            v+=h+13;
        }
        if(!history.error.empty()) r.label(history.error,x,v+16,w,14,Warn);
        finish(v+40);return;
    }
    const float lw=(w-18)*.48f,rw=w-18-lw,xr=x+lw+18;
    const float a=x+21,inner=lw-42;
    panel(x,y,lw,row(118),Navy);
    r.dot(a+32,y+row(57),33,rgb(44,83,91));
    r.icon(Icon::Person,a+32,y+row(57),37,Honey);
    r.label(active?"经理已受托":"亲自管理",a+82,y+row(35),inner-90,20,White,Align::Left,true);
    const std::string scope=std::string(p.orders?"签单    ":"")+(p.resources?"采购    ":"")+(p.finance?"融资":"");
    r.label(locked?s.ended?"本局挑战已结束":"持股未过半，暂无经营权":active?"授权范围    "+scope:"你可以按事项授权，随时收回。",
            a+82,y+row(66),inner-83,14,Dim);
    r.label(active?(p.approval?"每项提案都需批准":"限额内可在周末执行"):"未委托事项由你亲自决定",a+82,y+row(91),inner-83,13,Mint);
    const float py=y+row(118)+14;
    const bool idle=desk_.proposals.empty() || desk_.proposals.front().command.verb=="hold";
    const bool needs=!idle && desk_.proposals.front().needsApproval;
    const std::string state=!active?"未委托":c->dismissed?"已驳回":idle?"暂无行动":c->approved?"已批准":needs?"待审批":"待执行";
    const bool alert=needs&&!c->approved&&!c->dismissed;
    float v=py+row(65);
    float height=row(86);
    for(const auto& q:desk_.proposals) {
        height+=row(58)+r.measure(q.reason,14,int(inner)).height;
        if(!q.alternative.empty()) height+=r.measure("备选    "+q.alternative,13,int(inner)).height+10;
    }
    height=std::max(row(222),height)+(!idle?row(67):0);
    panel(x,py,lw,height);
    title("本周提案",a,py+row(34),inner*.59f,Icon::Mail);
    badge(state,a+inner-112,py+row(34),112,alert?Warn:Teal,alert?Peach:Foam);
    if(desk_.proposals.empty()) {
        r.icon(Icon::Briefcase,x+lw/2,v+row(34),37,Teal);
        r.label(active?"当前没有待执行的方案":"先在右侧选择要委托的事项",a,v+row(86),inner,16,Ink,Align::Center,true);
        r.label("结算前可以检查理由、资金占用和备选方案。",a,v+row(119),inner,13,Muted,Align::Center);
    }
    for(const auto& q:desk_.proposals) {
        r.rectangle(a,v,inner,1,Line);
        r.label(proposalName(q),a,v+row(24),inner*.68f,15,Ink,Align::Left,true);
        r.label(change(q.expected),a+inner*.68f,v+row(24),inner*.32f,15,q.expected>=0?Teal:Brass,Align::Right,true);
        v+=row(43);
        v+=r.text(q.reason,a,v,14,Ink,int(inner)).height+8;
        if(!q.alternative.empty()) v+=r.text("备选    "+q.alternative,a,v,13,Muted,int(inner)).height+10;
        v+=row(10);
    }
    if(!idle) {
        button("驳回本周提案",a,py+height-row(65),inner*.47f,row(44),[this]{previewCommand("dismiss");},Style::Plain,Icon::Close,locked||c->dismissed);
        button(c->approved?"已批准":"批准本周提案",a+inner*.51f,py+height-row(65),inner*.49f,row(44),[this]{previewCommand("approve");},
               Style::Primary,Icon::Check,locked||c->approved);
    }
    button("收回管理权",x,py+height+14,lw,row(47),[this]{previewCommand("takeover");},Style::Plain,Icon::Hand,!active||locked);
    r.label("接管仅停止尚未执行的方案。已签合同继续履约。",x+6,py+height+14+row(72),lw-12,13,Muted,Align::Center);

    panel(xr,y,rw,row(468));
    const float b=xr+23,bw=rw-46,cw=(bw-24)/2;
    title("授权设置",b,y+row(35),cw,Icon::Sliders);
    button("恢复现有授权",b+bw-174,y+row(15),174,row(39),[this]{policy_=game_->company(game_->selectedCompany)->policy;},
           Style::Ghost,Icon::Refresh,locked,14);
    r.rectangle(b,y+row(65),bw,1,Line);
    toggle("谈判与签单",policy_.orders,b,y+row(99),cw,[this]{policy_.orders=!policy_.orders;},locked);
    toggle("采购与补货",policy_.resources,b+cw+24,y+row(99),cw,[this]{policy_.resources=!policy_.resources;},locked);
    toggle("允许经理借款",policy_.finance,b,y+row(147),cw,[this]{policy_.finance=!policy_.finance;},locked);
    toggle("逐笔审批",policy_.approval,b+cw+24,y+row(147),cw,[this]{policy_.approval=!policy_.approval;},locked);
    field("单笔上限（元）",Input::PolicyLimit,to_string(policy_.limit),b,y+row(185),cw);
    field("最低现金储备（元）",Input::PolicyReserve,to_string(policy_.reserve),b+cw+24,y+row(185),cw);
    stepper("可用产能",Input::Capacity,policy_.capacity,0,100,5,b,y+row(270),cw,"%",[this](int n){policy_.capacity=n;});
    stepper("优先级（小值优先）",Input::Priority,policy_.priority,0,100,1,b+cw+24,y+row(270),cw,"",[this](int n){policy_.priority=n;});
    r.label("超出单笔上限需批准。并购和组织变更由你亲自决定。",b,y+row(364),bw,13,Muted);
    button("仅补货",b,y+row(398),bw*.31f,row(47),[this]{
        policy_.resources=true;policy_.orders=policy_.finance=false;
    },Style::Plain,Icon::Box,locked);
    button("预览授权",b+bw*.34f,y+row(398),bw*.66f,row(47),[this]{
        group::Command cmd;cmd.company=game_->selectedCompany;cmd.verb="policy";cmd.policy=policy_;game_->preview(cmd);
    },Style::Primary,Icon::People,locked);
    finish(std::max(y+row(468),py+height+14+row(90))+25);
}

void App::groupPage() {
    auto& r=*renderer_;
    const auto& s=game_->state();
    const auto* c=game_->company(game_->selectedCompany);
    const float x=margin(),w=W()-2*x,y=body(),left=std::min(385.f,w*.31f);
    const float right=x+left+18,rw=w-left-18,a=right+21,iw=rw-42;
    pageTitle("集团管理",to_string(s.companies.size())+" 项业务");
    pageTabs({"扩张与投资","组织与资金池"},groupTab_,347);
    const float itemH=row(96),treeH=std::max(row(473),row(153)+itemH*s.companies.size());
    panel(x,y,left,treeH);
    r.round(x+9,y+9,left-18,row(94),10,Navy);
    r.label("集团现金  /  消除内部往来",x+26,y+row(35),left-51,13,Dim);
    r.label(cash(desk_.groupCash),x+26,y+row(70),left-52,23,Honey,Align::Left,true);
    float v=y+row(120);
    const float lineX=x+24;
    for(const auto& item:s.companies) {
        const bool root=item.id==1,selected=item.id==c->id;
        const float nx=x+(root?13.f:39.f),nw=x+left-nx-14;
        const bool over=hot("管理"+game_->companyName(item.id),{nx,v,nw,itemH-8},[this,id=item.id]{selectCompany(id);});
        if(!root) {
            r.rectangle(lineX,v-9,1,item.id==s.companies.back().id?itemH/2+9:itemH+9,Dim);
            r.rectangle(lineX,v+itemH/2,15,1,Dim);
            r.dot(lineX,v+itemH/2,3,selected?Teal:Dim);
        }
        r.round(nx,v,nw,itemH-8,10,selected?Foam:over?Cream:Linen);
        if(selected) r.round(nx,v,nw,itemH-8,10,Teal,1.6f);
        r.sectorArt(sectorIndex(item.sector),{nx+11,v+row(15),34,34},7);
        std::string name=game_->companyName(item.id);
        if(root) name="总部  /  "+name;
        r.label(name,nx+54,v+row(21),nw-65,15,Ink,Align::Left,true,true);
        r.label(orgName(item.org)+"   ·   "+to_string(group::stake(s,item.id))+"%",nx+54,v+row(47),nw-65,13,Muted);
        r.label("钱包 "+cash(group::usable(s,item.id)),nx+13,v+row(70),nw-24,13,Teal);
        v+=itemH;
    }
    finish(y+treeH+22);
    if(groupTab_==0) {
        if(offers_.empty() || offers_[0].baseRevision()!=s.revision || offerSector_!=groupSector_ || offerCompany_!=c->id) {
            offers_.clear();offerSector_=groupSector_;offerCompany_=c->id;
            for(const auto* verb:{"expand","invest","acquire","upgrade"}) {
                group::Command cmd;cmd.verb=verb;cmd.arg=groupSector_;
                if(cmd.verb=="upgrade") {cmd.company=c->id;cmd.amount=1;cmd.arg.clear();}
                else if(cmd.verb!="expand" && c->sector==groupSector_ && desk_.ownership<100) cmd.company=c->id;
                offers_.push_back(game_->session().preview(cmd));
            }
        }
        panel(right,y,rw,row(106));
        r.sectorArt(sectorIndex(groupSector_),{a,y+row(19),78,row(68)},9);
        r.label("目标行业",a+94,y+row(34),iw-279,14,Muted);
        r.label(sim::industryProfile(groupSector_).name,a+94,y+row(68),iw-279,20,Ink,Align::Left,true);
        button("更换行业",a+iw-170,y+row(31),170,row(45),[this]{showDialog(Dialog::Sectors);},Style::Plain,Icon::Globe);
        const float topY=y+row(106)+14,h=row(359);
        panel(right,topY,rw,h);
        const char* names[]={"自建全资","少数股权投资","收购剩余股权","当前业务扩容"};
        const Icon icons[]={Icon::Buildings,Icon::Coin,Icon::Briefcase,Icon::Box};
        const char* labels[]={"进入方式","现金支出","交易后集团现金","获得权益"};
        const float cells[]={0.f,.219f,.381f,.624f,.806f,1.f};
        for(int i=0;i<4;++i)
            r.label(labels[i],a+iw*cells[i],topY+row(30),iw*(cells[i+1]-cells[i])-8,13,Muted,
                    i==1||i==2?Align::Right:i==3?Align::Center:Align::Left);
        for(int j=0;j<4;++j) {
            const auto& offer=offers_[j];
            const auto& e=offer.effects();
            const float yy=topY+row(54+66.f*j),cy=yy+row(33);
            r.rectangle(a,yy,iw,1,Line);
            r.icon(icons[j],a+12,cy,21,j==3?Brass:Teal);
            r.label(names[j],a+31,cy,iw*cells[1]-34,14,Ink,Align::Left,true);
            if(e.allowed) {
                int stake=0;
                for(auto& dc:e.companies) if(dc.created || dc.stakeBefore!=dc.stakeAfter) stake=dc.stakeAfter;
                r.label(cash(e.before-e.after),a+iw*cells[1],cy,iw*(cells[2]-cells[1])-8,15,Brass,Align::Right,true);
                r.label(cash(e.after),a+iw*cells[2],cy,iw*(cells[3]-cells[2])-8,15,Ink,Align::Right,true);
                r.label(j==3?"产能 +1":to_string(stake)+"%",a+iw*cells[3],cy,iw*(cells[4]-cells[3]),14,Teal,Align::Center,true);
            } else r.label(e.reason,a+iw*cells[1],cy,iw*(cells[4]-cells[1])-10,13,Warn,Align::Center,false,true);
            button(e.allowed?"预览":"查看原因",a+iw*cells[4],yy+row(13),iw*(1-cells[4]),row(40),
                   [this,cmd=offer.command()]{game_->preview(cmd);},j==0&&e.allowed?Style::Primary:Style::Plain,Icon::Right,false,14);
        }
        r.label("投资每次增持至多 20%。持股过半可经营，全资后可入池或并入总部。",a,topY+row(335),iw,13,Muted);
        finish(topY+h+23);
        return;
    }
    const bool pool=c->org==group::Org::Pool,merged=c->org==group::Org::Division;
    const bool restricted=desk_.ownership!=100||merged||s.ended;
    panel(right,y,rw,row(126));
    r.label(game_->companyName(c->id),a,y+row(33),iw-153,18,Ink,Align::Left,true,true);
    badge(orgName(c->org),a+iw-145,y+row(32),145);
    r.label("账面余额    "+cash(c->cash)+"        钱包    "+cash(desk_.wallet)+"        债务    "+cash(c->debt),a,y+row(73),iw,15,Ink);
    r.label(merged?"原公司的业务已由总部承接。":pool?"钱包汇总池内成员资金，账面余额仍表示这家公司的份额。":
        "独立经营时，合同、债务和可用资金均独立核算。",a,y+row(103),iw,13,Muted);
    const float ty=y+row(126)+14,ch=row(203),cw=(rw-14)/2;
    panel(right,ty,cw,ch);panel(right+cw+14,ty,cw,ch);
    for(int j=0;j<2;++j) {
        const float b=a+j*(cw+14),aw=cw-42;
        title(j?"并入总部":pool?"退出资金池":"集中管理",b,ty+row(34),aw,j?Icon::Link:Icon::Bank);
        r.text(j?"将现金、债务和合同交给总部。保留原业务编号，不能直接撤销。":pool?
            "先结清内部往来，退出后按自己的现金份额独立经营。":"保留公司身份和合同，共用可调度的资金及同类资源。",
            b,ty+row(60),14,j?Brass:Muted,int(aw));
        const bool disabled=restricted||(j&&c->id==1);
        button(j?"查看并入清单":pool?"预览退出":"预览加入",b,ty+row(142),aw,row(44),
               [this,j,pool]{previewCommand(j?"merge":pool?"leave":"pool");},
               j?Style::Plain:Style::Primary,j?Icon::List:Icon::Wallet,disabled);
    }
    const float z=ty+ch+14;
    panel(right,z,rw,row(125));
    branchControls(a,z+row(13),iw*.69f);
    button("资金与预算",a+iw*.72f,z+row(40),iw*.28f,row(42),[this]{navigate(Page::Finance);},Style::Dark,Icon::Wallet);
    r.label("并入前可以先创建存档分支。原进度会保留在当前槽位。",a,z+row(103),iw,13,Muted);
    finish(z+row(125)+22);
}
} // namespace gui
