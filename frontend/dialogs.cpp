#include "app.hpp"
#include "business/desk.hpp"
#include <algorithm>

namespace gui {
using namespace theme;
using std::to_string;

App::Region App::modal(float width,float height,const std::string& name,Icon icon,bool close,float anchorHeight) {
    auto& r=*renderer_;
    float w=std::min(W()-48,width),h=std::min(H()-30,height),x=(W()-w)*.5f;
    const float y=(H()-std::max(h,std::min(anchorHeight,H()-30)))*.5f;
    r.shadow(x,y,w,h,18,92);
    r.round(x,y,w,h,12,Paper);
    r.round(x+1,y+1,w-2,h-2,11,alpha(White,210),1);
    r.round(x+20,y+17,38,38,8,Deep);
    r.icon(icon,x+39,y+36,22,Honey);
    r.heading(name,x+72,y+35,w-150,22,Pine);
    if(close) iconButton(Icon::Close,"关闭",x+w-60,y+17,38,[this]{showDialog(Dialog::None);},Style::Ghost);
    r.rectangle(x+20,y+70,w-40,1,Line);
    r.rectangle(x+20,y+69,38,3,Teal);
    return {x,y,w,h};
}

void App::dialog() {
    switch(dialog_) {
    case Dialog::None:break;
    case Dialog::Market:marketDialog();break;
    case Dialog::Settle:settleDialog();break;
    case Dialog::Compare:compareDialog();break;
    case Dialog::Help:helpDialog();break;
    case Dialog::Settings:settingsDialog();break;
    case Dialog::Journal:journal((W()-std::min(W()-48,480.f))*.5f,true);break;
    case Dialog::Slots:slotDialog();break;
    case Dialog::Result:resultDialog();break;
    case Dialog::Contract:contractDialog();break;
    case Dialog::Companies:case Dialog::Sectors:case Dialog::Sources:selectionDialog();break;
    case Dialog::Exit:{
        auto a=modal(504,243,"退出游戏",Icon::Exit);
        renderer_->label("已确认的操作都会自动保存。",a.x+22,a.y+115,a.w-44,15,Muted);
        button("返回",a.x+22,a.y+170,145,46,[this]{showDialog(Dialog::None);});
        button("退出游戏",a.x+a.w-216,a.y+170,194,46,[this]{quitting_=true;},Style::Dark,Icon::Exit);
        break;
    }
    case Dialog::Pause:{
        auto a=modal(520,532,"游戏菜单",Icon::Sail);
        auto& r=*renderer_;
        r.label(fileName(game_->savePath())+"    /    "+week(game_->state().week),a.x+24,a.y+106,a.w-48,14,Muted,Align::Left,false,true);
        const float x=a.x+24,w=a.w-48;
        button("返回经营",x,a.y+140,w,50,[this]{showDialog(Dialog::None);},Style::Primary,Icon::Play);
        button("经营指南",x,a.y+201,w,48,[this]{showDialog(Dialog::Help);},Style::Plain,Icon::Book);
        button("显示设置",x,a.y+260,w,48,[this]{showDialog(Dialog::Settings);},Style::Plain,Icon::Gear);
        button("读取其他存档",x,a.y+319,w,48,[this]{showDialog(Dialog::Slots);},Style::Plain,Icon::Archive);
        button("返回主菜单",x,a.y+378,w,48,[this]{goHome();},Style::Plain,Icon::Home);
        button("退出游戏",x,a.y+450,w,47,[this]{showDialog(Dialog::Exit);},Style::Ghost,Icon::Exit);
        break;
    }
    }
}

void App::helpDialog() {
    const auto a=modal(894,big()?694.f:613.f,"经营指南",Icon::Book);
    auto& r=*renderer_;
    const float x=a.x+26,w=a.w-52;
    r.label("26 周挑战",x,a.y+106,w,19,Teal,Align::Left,true);
    r.label("第 26 周末，集团至少有 18 万元现金、还清贷款，并收齐 10 单尾款。",x,a.y+146,w,15,Ink);
    r.label("任一受控钱包周末无法支付账款，挑战会提前结束。通关后可选两种沙盒。",x,a.y+row(34)+146,w,14,Muted);
#ifdef __APPLE__
    const char* keys[]={"Cmd + 1 / 2","Cmd + 3 / 4","Cmd + 5 / 6","Cmd + 7 / 8","Option + S / R","Option + C / X","Cmd + 9","Esc / Cmd + ?"};
#else
    const char* keys[]={"F1   /   F2","F3   /   F4","F5   /   F6","F7   /   F8","Alt + S   /   R","Alt + C   /   X","F9","Esc   /   F12"};
#endif
    const char* info[]={"返回场景 / 经营终端","经理 / 集团","周报 / 沙盒","订单 / 资金","普通单 / 加急单","确认 / 取消预览","预览本周结算","返回 / 经营指南"};
    const float cell=(w-20)/2;
    for(int i=0;i<8;++i) {
        const float base=big()?237.f:225.f;
        float left=x+(i%2)*(cell+20),cy=a.y+base+std::min(row(45),(a.h-base-230)/3)*(i/2);
        r.round(left,cy-17,140,34,8,Foam);
        r.label(keys[i],left+7,cy,126,13,Pine,Align::Center,true);
        r.label(info[i],left+155,cy,cell-155,14,Ink);
    }
    r.label("M 世界地图    C 城市    H 园区    O 办公桌    1–8 进入地标    右键或 Esc 返回",x,a.y+a.h-183,w,14,Teal);
#ifdef __APPLE__
    r.label("捏合或用加减键缩放，双指滑动平移，0 复位，V 切换地点名称。",x,a.y+a.h-147,w,14,Muted);
    r.label("Cmd + K 快速前往。Tab 选择，Return 确认。Cmd + 逗号打开设置。",x,a.y+a.h-111,w,14,Muted);
#else
    r.label("滚轮或加减键缩放，拖动或用方向键平移，0 复位，V 切换地点名称。",x,a.y+a.h-147,w,14,Muted);
    r.label("Ctrl / Cmd + K 快速前往。Tab 选择，Enter 确认，Home / End 跳到列表首尾。",x,a.y+a.h-111,w,14,Muted);
#endif
    button("知道了",x+w-179,a.y+a.h-70,179,46,[this]{showDialog(Dialog::None);},Style::Primary,Icon::Check);
}

void App::textField(float x,float y,float w,const std::string& placeholder) {
    auto& r=*renderer_;
    r.round(x,y,w,58,9,White);r.round(x,y,w,58,9,Teal,1.8f);
    const bool replacing=selectAll_ && !editing_.empty();
    const auto prefix=replacing?std::string{}:inputValue_.substr(0,cursor_);
    const auto suffix=replacing?std::string{}:inputValue_.substr(cursor_);
    size_t mark=0;
    if(compositionStart_<0) mark=editing_.size();
    for(int n=0;n<compositionStart_ && mark<editing_.size();++n) {
        ++mark;
        while(mark<editing_.size() && (editing_[mark]&0xc0)==0x80) ++mark;
    }
    const float cursor=float(r.measure(prefix+editing_.substr(0,mark),18).width);
    const auto line=prefix+editing_+suffix;
    const float full=float(r.measure(line,18).width),visible=w-32;
    // A click inside a long name must not pull the entire line to the right.
    // Follow the caret only after it passes either edge of the field.
    inputScroll_=std::min(std::max(0.f,full-visible),std::max(cursor-visible,std::min(inputScroll_,cursor)));
    const float start=x+14-inputScroll_;
    inputBox_={x,y,w,58}; inputOrigin_=start;
    r.clip({x+10,y+1,w-20,56});
    if(selectAll_ && editing_.empty()) r.rectangle(start,y+8,cursor+2,42,rgb(186,226,220));
    if(inputValue_.empty() && editing_.empty() && !placeholder.empty())
        r.label(placeholder,start+6,y+29,w-38,15,Muted,Align::Left,false,true);
    else {
        // Clip before rasterization too. At 200% on a HiDPI screen the full
        // name could be wider than the device's texture atlas.
        const size_t first=textOffset(line,inputScroll_-64);
        const float right=inputScroll_+visible+64;
        const size_t last=full>right?textOffset(line,right):line.size();
        const auto offset=first?r.measure(line.substr(0,first),18).width:0;
        r.text(line.substr(first,last-first),start+offset,y+29-r.measure("国",18).height/2,18,Ink);
    }
    if(!editing_.empty()) r.rectangle(start+float(r.measure(prefix,18).width),y+47,
                                     float(r.measure(editing_,18).width),2,Teal);
    if(!selectAll_ || replacing) r.rectangle(start+cursor,y+13,2,32,Teal);
    positionIME(start+cursor,y+11,y+49);
    r.clearClip();
}

void App::inputDialog() {
    auto& r=*renderer_;
    std::string caption,hint="请输入整数";
    switch(input_) {
    case Input::WorldText:caption=world_->caption;hint=world_->hint;break;
    case Input::Alias:case Input::Founder:caption="公司名称";hint="留空使用默认名称。名称保存在这份存档里。";break;
    case Input::Branch:caption="新分支存档名";hint="请用英文字母、数字、连字符或下划线。";break;
    case Input::Compare:caption="对照存档名";hint="填写同一目录下的存档名，省略 gui- 和扩展名。";break;
    case Input::NewSlot:caption="存档名称";hint="1 至 48 个英文字母、数字、连字符或下划线。";break;
    case Input::Amount:caption="操作金额（元）";break;
    case Input::PolicyLimit:caption="单笔支出上限（元）";break;
    case Input::PolicyReserve:caption="最低现金储备（元）";break;
    case Input::Units:caption="订单数量";hint="1 至 10 单位";break;
    case Input::Price:caption="报价比例";hint="60% 至 150%，填写数字即可";break;
    case Input::Advance:caption="客户预付";hint="0% 至 80%，填写数字即可";break;
    case Input::Delivery:caption="交付时间";hint="0 至 4 周，0 表示当周交付";break;
    case Input::Capacity:caption="产能授权比例";hint="0% 至 100%";break;
    case Input::Priority:caption="执行优先级";hint="0 至 100";break;
    case Input::Lots:caption="采购数量";hint="1 至 10,000 单位";break;
    default:break;
    }
    const auto a=modal(658,330,caption,Icon::Pencil,false);
    const float x=a.x+24,y=a.y,w=a.w-48;
    r.label(hint,x,y+105,w,14,Muted);
    textField(x,y+136,w);
    r.label(inputError_,x,y+218,w,14,Warn);
    if(input_==Input::Alias) {
        const auto old=game_->legacyAlias(game_->selectedCompany);
        if(!old.empty()) button("填入旧别名",x,y+256,147,46,[this,old]{
            inputValue_=old;cursor_=old.size();selectAll_=false;},Style::Plain);
    }
    button("取消",x+w-321,y+256,134,46,[this]{cancelInput();});
    button("确定",x+w-173,y+256,173,46,[this]{commitInput();},Style::Primary,Icon::Check);
}

void App::selectionDialog() {
    auto& r=*renderer_;
    const bool sectors=dialog_==Dialog::Sectors,source=dialog_==Dialog::Sources;
    const auto a=modal(sectors?895.f:682.f,610,sectors?"选择目标行业":source?"选择履约资源":"切换公司",sectors?Icon::Globe:source?Icon::Box:Icon::Buildings);
    const float x=a.x+24,w=a.w-48,topY=a.y+87,end=a.y+a.h-82;
    scrollArea(topY,end,modalScroll_);
    if(sectors) {
        const auto& list=sim::sectors();
        const int cols=big()?2:3;
        const float cw=(w+12)/cols,dy=row(66);
        for(int i=0;i<int(list.size());++i) {
            const auto& item=list[i];
            const float left=x+cw*(i%cols),yy=topY+4+dy*(i/cols);
            bool active=item.id==groupSector_;
            bool over=hot(item.name,{left,yy,cw-12,dy-9},[this,id=item.id]{
                groupSector_=id;showDialog(Dialog::None);
            });
            r.round(left,yy,cw-12,dy-9,8,active?Teal:over?Foam:Linen);
            r.sectorArt(sectorIndex(item.id),{left+6,yy+5,58,dy-19},6);
            r.label(item.name,left+77,yy+(dy-9)/2,cw-100,15,active?White:Ink);
        }
    } else {
        int index=0;
        for(const auto& c:game_->state().companies) {
            group::Quote q;
            if(source) {
                group::Command cmd;cmd.verb="order";cmd.arg="standard";cmd.company=game_->selectedCompany;cmd.resourceUnit=c.id;
                cmd.terms=game_->terms;
                q=group::quote(game_->state(),cmd);
                if(!q.needed) continue;
            }
            const float yy=topY+3+index++*row(80),cy=yy+row(35);
            bool active=c.id==(source && game_->resourceUnit?game_->resourceUnit:game_->selectedCompany);
            bool over=hot("选中公司 #"+to_string(c.id),{x,yy,w,row(70)},[this,source,id=c.id]{
                if(source) {game_->resourceUnit=id==game_->selectedCompany?0:id;showDialog(Dialog::None);}
                else selectCompany(id);
            });
            r.round(x,yy,w,row(70),10,over||active?Foam:Linen);
            r.sectorArt(sectorIndex(c.sector),{x+9,cy-26,75,52},8);
            r.label(game_->companyName(c.id),x+101,cy-row(13),w-158,16,Ink,Align::Left,true,true);
            std::string info=source?resourceName(q.resource)+"可用 "+to_string(q.available)+" 单位":
                orgName(c.org)+"    /    持股 "+to_string(group::stake(game_->state(),c.id))+"%    /    "+cash(c.cash);
            r.label(info,x+101,cy+row(14),w-148,13,Muted);
            if(active) r.icon(Icon::Check,x+w-28,cy,22,Teal);
        }
    }
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+10,topY,end-topY,modalScroll_,maxModalScroll_);
    if(!sectors&&!source) {
        button("公司更名",x,end+19,158,42,[this]{
            showDialog(Dialog::None);activateInput(Input::Alias,game_->company(game_->selectedCompany)->name);
        },Style::Plain,Icon::Pencil,desk_.ownership<=50 || game_->state().ended);
        button("集团管理",x+w-158,end+19,158,42,[this]{navigate(Page::Group);},Style::Primary,Icon::Buildings);
    } else r.label(source?"可借用同一法人或同资金池全资业务的同类资源。":"选择后可对比收购、投资和自建报价。",x,end+36,w,14,Muted);
}

namespace {
std::string referenceList(const std::vector<int>& ids) {
    if(ids.empty()) return "无";
    std::string list;
    for(int i:ids) list+="#"+to_string(i)+"   ";
    return list;
}
}
void App::pendingDialog() {
    auto& r=*renderer_;
    const auto& cmd=game_->pending()->command();
    const auto& e=game_->pending()->effects();
    const auto& v=cmd.verb;
    const bool order=v=="order",merge=v=="merge",ok=e.allowed;
    const bool failed=ok && game_->messageIsError();
    const auto a=modal(big()?816.f:744.f,big()?738.f:(merge?663.f:order?583.f:538.f),
                       verbName(cmd)+"   /   操作预览",order?Icon::Folder:merge?Icon::Link:Icon::Briefcase,false);
    const float x=a.x+26,w=a.w-52,by=a.y+a.h-76,sy=a.y+78;
    const bool term=game_->view==View::Terminal;
    const bool ready=ok && !failed;
    badge(failed?"未保存":ok?"可确认":"需调整",x+w-103,a.y+35,103,ready?Teal:Warn,ready?Foam:Peach,ready?Icon::Check:Icon::Alert);
    scrollArea(sy,by-15,modalScroll_);
    float y=sy+row(19);
    r.label(game_->companyName(cmd.company)+"    /    "+week(game_->state().week),x,y,w*.65f,15,Ink,Align::Left,true,true);
    r.label("确认前不会扣款",x+w*.65f,y,w*.35f,14,Muted,Align::Right);
    y+=row(25);
    if(failed || !ok) {
        const std::string why=failed?"未能保存，本次操作尚未生效。"+game_->message():e.reason;
        const std::string message=e.cashShortfall>0?"资金还差 "+cash(e.cashShortfall)+"。"+why:why;
        const float h=r.measure(message,15,int(w-64)).height+24.f;
        r.round(x,y,w,h,10,Peach);
        r.icon(Icon::Alert,x+23,y+h/2,23,Warn);
        r.text(message,x+45,y+12,15,Warn,int(w-64));
        y+=h+12;
        if(failed) {
            button("重新加载",x,y,164,row(39),[this]{
                std::string error;
                if(game_->reopen(error)) afterLoad();
            },Style::Plain,Icon::Refresh);
            r.label("读取最新存档并放弃当前预览",x+178,y+row(20),w-178,14,Muted);
            y+=row(49);
        }
    }
    if(ok) {
        const float cw=w/3;
        r.round(x,y,w,row(93),12,Navy);
        const std::string captions[]={"当前集团现金","确认后集团现金","预计本周期末"};
        const std::string values[]={cash(e.before),cash(e.after),
            e.endOfWeek.available?cash(e.endOfWeek.report.close):"暂无预计"};
        for(int j=0;j<3;++j) {
            r.label(captions[j],x+j*cw+18,y+row(26),cw-30,13,Dim);
            r.label(values[j],x+j*cw+18,y+row(60),cw-29,21,j==1?Honey:j==2?Mint:White,Align::Left,true);
            if(j) r.rectangle(x+j*cw,y+row(17),1,row(59),alpha(White,43));
        }
        y+=row(110);
    }
    auto item=[&](const std::string& name,const std::string& value,Color color=Ink) {
        valueLine(name,value,x+4,y+row(17),w-8,color);
        y+=row(35);
    };
    auto note=[&](const std::string& s,Color c=Muted) {
        const auto box=r.text(s,x+4,y+4,14,c,int(w-8));
        y+=box.height+13;
    };
    auto list=[&](const std::string& label,const std::vector<int>& ids) {
        if(ids.size()>5) note(label+"    "+referenceList(ids),Ink);
        else item(label,referenceList(ids));
    };
    if(ok && game_->previewRisk().company) {
        const auto risk=game_->previewRisk();
        note("按当前方案结算，业务 #"+to_string(risk.company)+" 预计缺少 "+cash(risk.shortfall)+"。请在周末前安排资金。",Warn);
    }
    if(order) {
        const auto& q=e.orderQuote;
        const auto& t=cmd.terms;
        item("数量与报价",to_string(t.units)+" 份    /    基准的 "+to_string(t.price)+"%");
        item("签约支出与客户预付","−"+cash(q.cost)+"    /    +"+cash(q.advance));
        item("合同总额",cash(q.gross),Teal);
        item(resourceName(q.resource)+"占用","#"+to_string(q.resourceUnit)+"    "+to_string(q.needed)+" / "+to_string(q.available)+" 单位");
        item("交付时间",week(q.deliverWeek));
        item("尾款到账",week(q.due)+"末     "+cash(q.gross-q.advance),Teal);
        y+=8;
        note(ok?"确认后立即锁定资源并保存合同。交付和收款在对应周末结算。":"可以返回调整条款、补充资源或检查周预算。");
    } else if(merge && e.handover.from) {
        const auto& h=e.handover;
        note("总部接管该公司的全部资产和义务。原业务继续保留历史编号，合并后不能直接撤销。",Warn);
        item("承接方",game_->companyName(h.to));
        item("转入现金与债务",cash(h.cash)+"   /   "+cash(h.debt));
        item("承接产能与库存",to_string(h.capacity)+" 单位    /    "+to_string(h.stock)+" 单位");
        list("应收合同",h.receivableContracts);
        list("占用产能的合同",h.resourceContracts);
        list("未付供应商账单",h.unpaidBills);
    } else if(v=="policy") {
        auto& p=cmd.policy;
        std::string scope=std::string(p.orders?"订单    ":"")+(p.resources?"补货    ":"")+(p.finance?"融资":"");
        item("受托范围",scope.empty()?"无":scope);
        item("执行方式",p.approval?"逐笔审批":"限额内在周末执行");
        item("单笔上限与现金储备",cash(p.limit)+"   /   "+cash(p.reserve));
        item("产能上限与优先级",to_string(p.capacity)+"%    /    "+to_string(p.priority));
        note("变更授权后，本周待办将重新生成。已签约的业务继续履约。");
    } else if(v=="sandbox" || v=="developer") {
        note("继续经营这家公司。合同、资产、债务、持股和决策记录会保留。",Ink);
        note(v=="developer"?"可改变资金和市场并建立对照分支。进入后不能回到本次挑战。":
             "沿用当前经营规则，解除挑战期限。进入后不能回到本次挑战。");
    } else if(v=="market") {
        item("市场景气度",cmd.arg=="low"?"低迷":cmd.arg=="high"?"旺盛":"正常");
        note("将影响后续报价，已签合同仍按原条件收付。");
    } else if(v=="takeover") {
        note("未执行的经理方案将立即停止。已签合同、已付资金和已预留的产能继续有效，决策历史可以随时查阅。",Ink);
    } else if(v=="approve" || v=="dismiss") {
        if(!desk_.proposals.empty()) {
            item("经理建议",verbName(desk_.proposals.front().command));
            item("预估现金影响",change(desk_.proposals.front().expected));
            note(desk_.proposals.front().reason);
        }
        note(v=="approve"?"结算时复核预算与产能。若先被其他业务占用，经理会在日志中解释未执行的原因。":
             "经理本周不会执行这项建议。");
    } else {
        if(v=="expand" || v=="invest" || v=="acquire")
            item("目标行业",sim::industryProfile(cmd.arg).name);
        if(v=="resource" || v=="credit-resource" || v=="upgrade") item("数量",to_string(cmd.amount)+" 单位");
        else if(v=="budget") item("每周可承诺支出",cmd.amount<0?"不设上限":cash(cmd.amount));
        else if(cmd.amount) item("本次金额",cash(cmd.amount));
        if(v=="pool" || v=="leave") note("合同和账务归属保持不变，集团总现金不会因资金池划拨而增加。");
        for(const auto& c:e.companies) {
            r.rectangle(x,y+5,w,1,Line);y+=11;
            const std::string name=c.created?"新业务 #"+to_string(c.company):game_->companyName(c.company);
            r.label(name,x+4,y+row(15),w-8,15,Teal,Align::Left,true,true);
            y+=row(33);
            if(c.created || c.before!=c.after) item("账面余额",cash(c.before)+"   →   "+cash(c.after));
            if(c.walletBefore!=c.walletAfter && (c.before!=c.walletBefore || c.after!=c.walletAfter))
                item("可用钱包",cash(c.walletBefore)+"   →   "+cash(c.walletAfter));
            if(c.stakeBefore!=c.stakeAfter) item("集团持股",to_string(c.stakeBefore)+"%   →   "+to_string(c.stakeAfter)+"%");
            if(c.orgBefore!=c.orgAfter) item("组织方式",orgName(c.orgBefore)+"   →   "+orgName(c.orgAfter));
            if(c.debtBefore!=c.debtAfter) item("贷款",cash(c.debtBefore)+"   →   "+cash(c.debtAfter));
            if(c.stockBefore!=c.stockAfter) item("库存",to_string(c.stockBefore)+"   →   "+to_string(c.stockAfter));
            if(c.created || c.capacityBefore!=c.capacityAfter) item("产能",to_string(c.capacityBefore)+"   →   "+to_string(c.capacityAfter));
        }
        for(const auto& b:e.newBills)
            item("供应商账单 #"+to_string(b.id),week(b.due)+"末支付 "+cash(b.amount),Brass);
    }
    finish(y+5);
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+10,sy,by-16-sy,modalScroll_,maxModalScroll_);
    r.rectangle(x,by-11,w,1,Line);
    button("取消",x,by+5,115,47,[this]{game_->cancel();},Style::Plain,Icon::Close);
    if(merge) {
        button("先建分支",x+130,by+5,159,47,[this]{game_->cancel();navigate(Page::Sandbox);},Style::Ghost,Icon::Branch);
    } else {
        button(term?"回到场景":"切到终端",x+130,by+5,167,47,[this,term]{setView(term?View::Office:View::Terminal);},
               Style::Ghost,term?Icon::Desk:Icon::Screen);
    }
    if(ok) {
        if(failed) button("重新报价",x+w-340,by+5,128,47,[this]{std::string err;game_->requote(err);},Style::Plain,Icon::Refresh);
        button(failed?"重试保存":order?"确认签约":merge?"确认并入":"确认执行",x+w-200,by+5,200,47,
               [this]{confirm();},merge?Style::Danger:Style::Primary,Icon::Check);
    } else {
        const bool finance=e.cashShortfall>0;
        button(finance?"查看筹资":order?"返回调整条款":"返回经营",x+w-210,by+5,210,47,[this,finance,order]{
            game_->cancel();
            if(finance) navigate(Page::Finance);
            else if(order) navigate(Page::Orders);
        },Style::Primary,Icon::Left);
    }
}

void App::settleDialog() {
    auto& r=*renderer_;
    const auto a=modal(675,big()?655.f:565.f,"结算本周   /   "+week(desk_.week),Icon::Calendar,false);
    const float x=a.x+26,w=a.w-52,by=a.y+a.h-78,sy=a.y+79;
    const auto& t=desk_.thisWeek.report;
    scrollArea(sy,by-12,modalScroll_);
    float y=sy+5;
    r.round(x,y,w,row(92),12,Navy);
    r.label("当前集团现金",x+21,y+row(24),w*.45f,14,Dim);
    r.label(cash(desk_.groupCash),x+21,y+row(59),w*.45f,23,White,Align::Left,true);
    r.icon(Icon::Arrow,x+w/2,y+row(46),24,Honey);
    r.label("预计集团期末",x+w*.58f,y+row(24),w*.38f,14,Dim);
    r.label(desk_.thisWeek.available?cash(t.close):"无法预计",x+w*.58f,y+row(59),w*.38f,23,t.close<0?Coral:Mint,Align::Left,true);
    y+=row(122);
    if(desk_.thisWeek.available) {
        valueLine("客户尾款",change(t.receipts),x,y,w,Teal);y+=row(39);
        valueLine("供应商账单",change(-t.payablesPaid),x,y,w);y+=row(39);
        valueLine("日常费用与利息",change(-t.expenses-t.interest),x,y,w);y+=row(39);
        valueLine("经理决策与其他净额",change(t.close-desk_.groupCash-t.receipts+t.payablesPaid+t.expenses+t.interest),x,y,w);
        y+=row(31);
    }
    int pending=0;
    for(const auto& c:game_->state().companies) {
        if(c.approved || c.dismissed) continue;
        const auto& proposals=game_->desk(c.id).proposals;
        if(!proposals.empty() && proposals.front().needsApproval) ++pending;
    }
    const bool distressed=risk_.company!=0;
    r.round(x,y,w,row(77),9,pending||distressed?Peach:Cream);
    r.icon(Icon::Alert,x+23,y+row(38),20,pending||distressed?Warn:Brass);
    r.label(distressed?"业务 #"+to_string(risk_.company)+" 周末预计缺少 "+cash(risk_.shortfall)+"，请先安排资金。":
            pending?to_string(pending)+" 项提案待批准，将跳过这些事项。":
            t.close<0?"集团预计现金不足，可能提前结束挑战。":"已授权的经理会在周末按优先级行动。",
            x+46,y+row(23),w-62,14,pending||distressed?Warn:Brass,Align::Left,true);
    r.label("确认后履约、收付并保存周报。本周未签的报价将失效。",x+46,y+row(53),w-62,13,Ink);
    finish(y+row(82));
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+9,sy,by-sy-13,modalScroll_,maxModalScroll_);
    button("返回经营",x,by,177,51,[this]{showDialog(Dialog::None);},Style::Plain,Icon::Left);
    button("结算本周",x+w-236,by,236,51,[this]{settle();},distressed?Style::Danger:Style::Gold,Icon::Calendar);
    if(distressed) button("安排资金",x+190,by,w-438,51,[this]{
        selectCompany(risk_.company);
        amount_=risk_.shortfall;
        navigate(Page::Finance);
    },Style::Primary,Icon::Wallet);
    else if(game_->messageIsError()) button("重新加载",x+190,by,w-438,51,[this]{
        std::string error;
        if(game_->reopen(error)) afterLoad();
    },Style::Plain,Icon::Refresh);
}

void App::resultDialog() {
    const bool win=game_->state().won;
    const auto a=modal(815,big()?695.f:598.f,win?"挑战达成":"挑战结束",win?Icon::Trophy:Icon::Flag);
    const float x=a.x+23,w=a.w-46,y=a.y+85,by=a.y+a.h-78;
    scrollArea(y,by-10,modalScroll_);
    challenge(x,y+2,w,row(305),true);
    renderer_->label(win?"保留这家公司和所有经营记录，选择下一阶段。":"可以查看周报复盘，或重新创办企业。",
                     x,y+row(346),w,16,Ink,Align::Center,true);
    finish(y+row(376));
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+9,y,by-y-10,modalScroll_,maxModalScroll_);
    button("查看周报",x,by,153,50,[this]{navigate(Page::Reports);},Style::Plain,Icon::Report);
    if(win) {
        button("普通沙盒",x+w-441,by,202,50,[this]{showDialog(Dialog::None);previewCommand("sandbox");},Style::Primary,Icon::Globe);
        button("开发沙盒",x+w-220,by,220,50,[this]{showDialog(Dialog::None);previewCommand("developer");},Style::Dark,Icon::Lab);
    } else button("创办企业",x+w-220,by,220,50,[this]{newGame();},Style::Primary,Icon::Briefcase);
}

void App::contractDialog() {
    auto& r=*renderer_;
    auto a=modal(672,big()?680.f:601.f,"合同 #"+to_string(selectedContract_),Icon::Book);
    std::string err;
    if(contractDetail_.id!=selectedContract_ && !game_->session().contract(selectedContract_,contractDetail_,err)) {
        r.label(err.empty()?"未找到这笔合同":err,a.x+26,a.y+130,a.w-52,15,Warn);
        return;
    }
    const auto& c=contractDetail_;
    const float x=a.x+25,w=a.w-50,y=a.y+85,by=a.y+a.h-72;
    scrollArea(y,by-12,modalScroll_);
    float v=y+row(24);
    auto detail=[&](const std::string& name,const std::string& value,Color color=Ink) {
        valueLine(name,value,x,v,w,color);v+=row(39);
    };
    const bool closed=std::none_of(game_->state().contracts.begin(),game_->state().contracts.end(),
                                   [&c](const group::Contract& item){return c.id==item.id;});
    detail("合同状态",closed?"尾款已到账":c.delivered?"已交付，等待收款":"已签约，待交付",Teal);
    if(!c.legacy) {
        detail("业务归属",game_->companyName(c.unit));
        detail("签约主体",c.signer?game_->companyName(c.signer):"历史来源未知");
        detail("签约时间",week(c.signedWeek)+(c.managerSigned?"    经理签约":"    亲自签约"));
        detail("合同条款",std::string(c.rush?"加急":"普通")+"    "+to_string(c.terms.units)+" 份    基准价 "+to_string(c.terms.price)+"%");
        detail("资源来源","业务 #"+to_string(c.resourceUnit)+"    预留 "+to_string(c.reserved)+" 单位");
        detail("垫付资金",cash(c.cost));
        detail("总额与预付",cash(c.total)+"   /   "+cash(c.advance));
        detail("约定交付",week(c.deliverWeek));
    } else detail("历史应收","历史来源未知");
    detail("约定尾款",week(c.due)+"末    "+cash(c.total-c.advance),Teal);
    finish(v);
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+10,y,by-y-12,modalScroll_,maxModalScroll_);
    button("返回",x+w-170,by,170,46,[this]{showDialog(Dialog::None);},Style::Primary,Icon::Left);
}
} // namespace gui
