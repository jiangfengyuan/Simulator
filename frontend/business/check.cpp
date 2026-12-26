#include "desk.hpp"

#include <algorithm>
#include <stdexcept>
#include <iostream>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;

// Exercise the actual controls rather than issuing game commands from a
// separate automation model. This path can only write to a new directory.
int WorldDesk::check() {
    auto require=[](bool ok,const Text& detail) {if(!ok) throw std::runtime_error("World UI: "+detail);};
    a.acceptance_=a.acceptanceDone_=true;
    auto draw=[&](const Text& capture=Text{}) {
        a.surface_->beforeInput();
        SDL_PumpEvents();
        if(!capture.empty()) a.capture(capture);
        require(a.drawFrame(),"无画面");
        if(offscreen && a.surface_->native())
            require(!a.perf_.presented && (SDL_GetWindowFlags(a.window_)&SDL_WINDOW_HIDDEN),
                    "离屏检查不能显示窗口或提交屏幕帧");
        for(const auto& h:a.hotspots_) {
            require(h.rect.x>=-1 && h.rect.x+h.rect.w<=a.W()+1 && h.rect.h>0,"水平越界 "+h.label);
            require(h.scrollable || (h.rect.y>=-1 && h.rect.y+h.rect.h<=a.H()+1),"垂直越界 "+h.label);
        }
    };
    // A separate 30 Hz presentation clock for optional offscreen recordings.
    // Each sequence uses the actual controller and render path. Taking more
    // samples cannot progress a job or post an extra ledger entry.
    int frames=0;
    if(motionPreview) a.previewTime_=1;
    auto record=[&](int count) {
        if(!motionPreview || !count) return;
        const auto before=playing()?world::digest(w()):0;
        for(int i=0;i<count;++i) {
            a.previewTime_=1+Uint64(frames)*1000/30;
            draw("motion-"+to_string(frames++));
        }
        require(!playing() || before==world::digest(w()),"动效采样改变了经营进度");
    };
    auto press=[&](const Text& label) {
        for(int step=0;step<2;++step) {
            int index=-1;
            for(int i=0;i<int(a.hotspots_.size());++i)
                if(!a.hotspots_[i].disabled && a.hotspots_[i].label==label) {index=i;break;}
            require(index>=0,"缺少控件 "+label+" "+proposed.reason+" "+a.inputError_);
            const auto& hit=a.hotspots_[index];
            if(hit.scrollable && (hit.rect.y<a.clipTop_ || hit.rect.y+hit.rect.h>a.clipBottom_)) {
                a.scroll(int(hit.rect.y-a.clipTop_-8));draw();continue;
            }
            a.press(index);return;
        }
        require(false,"无法滚动至 "+label);
    };
    auto text=[&](const Text& content) {
        require(a.input_==App::Input::WorldText,"输入框未打开");
        a.type(content);draw();press("确定");
        require(a.input_==App::Input::None,"输入失败 "+a.inputError_);
    };
    auto decide=[&](const Text& command,int hold=0) {
        press(command);draw();require(proposed.allowed && pop==Confirm,command+" "+proposed.reason);press("确认执行");
        require(pop==None,command+" "+explanation);record(hold);draw();
    };
    draw("01-home");
    record(54);
    for(int i=0;i<OpeningCount;++i) {
        require(featured==i,"开局顺序");
        if(i) draw("01-opening-"+to_string(i));
        const auto& entry=opening();
        if(i==OpeningCount-1) {
            press("城市档案");draw("01-archive-preview");
            require(pop==Almanac && screen==Home && subject==entry.city && subjectKind==entry.kind,
                    "城市档案与开局不符");
            press("返回");draw();
        }
        press("查看开局");draw();
        require(screen==Setup && !session && slots.empty() && spec.city==entry.city &&
                spec.kind==entry.kind && spec.year==entry.year && world::validateScenario(spec).empty(),
                "开局预览 "+to_string(i)+" "+world::validateScenario(spec));
        press("返回主菜单");draw();press("下个开局");
        if(i+1<OpeningCount) record(45);
        draw();
    }
    require(featured==0 && slots.empty(),"浏览开局不应创建存档");
    auto homeKey=[&](SDL_Scancode code) {
        SDL_KeyboardEvent e{};e.scancode=code;a.key(e);draw();
    };
    homeKey(SDL_SCANCODE_LEFT);require(featured==OpeningCount-1,"向左浏览");
    homeKey(SDL_SCANCODE_H);require(pop==Almanac && subject==opening().city,"键盘查看城市");
    homeKey(SDL_SCANCODE_ESCAPE);
    homeKey(SDL_SCANCODE_RETURN);
    require(screen==Setup && spec.city==opening().city && spec.kind==opening().kind && slots.empty(),
            "回车只预览高亮开局");
    homeKey(SDL_SCANCODE_ESCAPE);
    homeKey(SDL_SCANCODE_RIGHT);require(featured==0 && screen==Home,"向右浏览");
    open(Archives);draw("01-empty");press("主菜单");draw();
#ifdef __APPLE__
    if(a.desktop_) {a.desktop_->check();draw();}
#endif
    press("自选开局");draw("02-start");
    press("拟真经营");draw();press("26 周挑战");draw("02-realistic");
    require(spec.difficulty==world::Difficulty::Realistic && spec.challenge &&
        world::openingCapital(spec)<450000,"难度、挑战或开局资金无效");
    press("自由经营");draw();
    require(spec.difficulty==world::Difficulty::Realistic && !spec.challenge,"自由经营错误重置了难度");
    press("默认经营");draw();
    auto offered=[&](const Text& prefix) {
        return std::any_of(a.hotspots_.begin(),a.hotspots_.end(),[&](const auto& hot) {
            return hot.label.compare(0,prefix.size(),prefix)==0;
        });
    };
    require(!archiveOnly && offered("预留档案") && !offered("天津"),"首发列表混入预留城市");
    press("预留档案");draw("history-reserved");
    require(archiveOnly && offered("天津") && !offered("北京"),"预留档案筛选失败");
    press("天津 · 预留");draw();
    require(!offered("开业  ·") && !offered("经营路线  ·") && offered("查看预留城市档案"),"预留城市出现开业入口");
    press("查看预留城市档案");draw();press("返回");draw();press("返回首发");draw();
    press("搜索城市、国家或编号");text("青岛");draw();
    require(archiveOnly && spec.city==13 && !offered("开业  ·"),"点名搜索预留城市失败");
    press("清除筛选");draw();press("广州");draw();
    press("只看可选");draw();require(unlockedOnly && !archiveOnly,"只看可选");
    press("清除筛选");draw();
    press("内地创业");draw();press("1970");draw("history-closed");
    require(!offered("开业  ·") && !offered("经营路线  ·"),"内地限制仍提供创业选项");
    press("查阅当期限制");draw("history-six");
    press("事件年表");draw("history-timeline");
    press("经营准入");draw("history-policy");
    press("资料出处");draw("history-sources");
    press("下翻");draw();
    require(a.modalScroll_>0 && offered("复制链接"),"来源未完整展示");
    press("返回");draw();press("中国香港");draw("history-hk");
    require(spec.city==28 && spec.mode==world::Mode::Local && offered("开业  ·"),"地区切换错误");
    press("内地创业");draw();press("中国澳门");draw();
    require(spec.city==29 && world::validateScenario(spec).empty(),"澳门入口");
    press("内地创业");draw();press("中国台北");draw();
    require(spec.city==30 && world::validateScenario(spec).empty(),"台北入口");
    press("当地创业");draw();press("1920");draw();
    press("搜索城市、国家或编号");text("深圳");draw();
    require(spec.city==4 && world::validateScenario(spec).empty() && offered("开业  ·  深圳墟"),"早期街市识别失败");
    press("跨境创业");draw();press("范例  ·  纽约购入横滨生丝");draw("history-trade");
    record(54);
    require(spec.partner==36 && spec.city==257 && world::validateScenario(spec).empty(),"贸易方向错误");
    press("当地创业");draw();
    press("清除筛选");draw();press("搜索城市、国家或编号");text("纽约");draw("03-history");
    require(spec.city==world::findCity("纽约") && world::validateScenario(spec).empty(),"国际城市搜索失败");
    press("经营路线  ·  社区商店");draw("04-routes");press("13 – 24");draw();
    require(!offered("信贷与银行"),"缺证路线仍可开局");
    press("返回");draw();
    press("返回主菜单");draw();press("广州商店首日");draw("05-shop");
    record(50);
    require(screen==Today && !speed,"开局应当暂停");
    const auto initial=world::digest(w());
#ifdef __APPLE__
    if(a.desktop_) {
        a.desktop_->check();
        require(screen==Today && world::digest(w())==initial && !speed,"Mac 菜单改变了经营进度");
        draw();
    }
#endif
    SDL_KeyboardEvent find{};
    find.scancode=SDL_SCANCODE_K;
#ifdef __APPLE__
    find.mod=SDL_KMOD_GUI;
#else
    find.mod=SDL_KMOD_CTRL;
#endif
    a.key(find);draw();a.type("回款");draw("05-find");
    require(a.input_==App::Input::Find && offered("业务交付"),"世界模式搜索未匹配回款");
    a.commitInput();draw();
    require(screen==Jobs && !speed && a.input_==App::Input::None,"世界模式搜索未打开交付");
    press("今日经营");draw();
    require(world::digest(w())==initial,"导航改变了经营进度");
    press("下一事件");draw();
    require(pop==SkipDay && world::digest(w())==initial,"开局误按快进丢失营业日");
    press("回到这笔生意");draw();
    if(motionPreview) {
        const auto x=a.mouseX_,y=a.mouseY_;
        auto it=std::find_if(a.hotspots_.begin(),a.hotspots_.end(),[](const auto& h){return h.label=="采购 100 件";});
        require(it!=a.hotspots_.end(),"缺少采购入口");
        const int index=int(it-a.hotspots_.begin());
        const auto rect=it->rect;
        a.mouseX_=rect.x+rect.w*.5f;a.mouseY_=rect.y+rect.h*.5f;
        a.pressedControl_=index;a.pressedName_=it->label;a.pressedRect_=rect;
        record(5);
        require(a.hover_==index && SDL_RectsEqualFloat(&rect,&a.hotspots_[index].rect),
                "按下时按钮热区漂移");
        a.cancelPointer();record(5);
        require(a.hover_==index && SDL_RectsEqualFloat(&rect,&a.hotspots_[index].rect),
                "回弹时按钮热区漂移");
        a.mouseX_=x;a.mouseY_=y;
    }
    press("采购 100 件");draw("06-preview");
    record(36);
#ifdef __APPLE__
    if(a.desktop_) require(!a.desktop_->enabled(MacDesktop::New) && !a.desktop_->enabled(MacDesktop::Open) &&
        !a.desktop_->enabled(MacDesktop::Find) && !a.desktop_->enabled(MacDesktop::Settings) &&
        !a.desktop_->enabled(MacDesktop::Home),"Mac 菜单穿透经营确认");
#endif
    a.key(find);require(pop==Confirm && a.input_==App::Input::None,"搜索穿透业务预览");
    press("取消");draw();
    require(world::digest(w())==initial,"取消预览改变了世界");
    decide("采购 100 件",32);
    draw("06-stocked");
    require(u().stock==100,"采购数量");
    decide("确认需求 · 60 件",30);
    decide("陈列与营业",30);
    require(w().jobs.size()==1 && w().jobs[0].stage==world::Stage::Working,"开工失败");
    press("业务交付");draw("07-jobs");press("下一事件");draw("08-ready");
    require(!speed && w().jobs.front().stage==world::Stage::Ready,"交付前应暂停");
    press("下一事件");draw();
    require(pop==SkipDay && w().now==world::at(2010,1,1,16),"未交付时没有提醒");
    press("回到这笔生意");draw("08-checkout");
    record(43);
    decide("收银交货",45);
    draw("08-afternoon");
    require(w().completed==1 && u().stock==40,"收银失败或重复交付");
    press("结算首日");draw("09-first-day");
    record(66);
    require(pop==Statement && w().days.size()==1 && w().days.front().profit==14000 &&
        w().days.front().change==-10000 && w().book.cash()==440000 &&
        w().book.get(world::Inventory)==24000,"首日账目错误");
    press("借贷流水");draw("10-ledger");press("返回经营");draw("10-evening");
    record(45);
    if(motionPreview) {
        std::cout<<"Offscreen motion: "<<frames<<" frames at 30 fps, unchanged game state.\n";
        a.previewTime_=0;
    }
    press("客户报价");draw("11-offer");
    press("推进至营业时间");draw();
    require(w().now%world::Day==32 && screen==Offers,"营业时间跳转失败");
    const auto beforePlan=world::digest(w());
    const auto premium=world::compareOffer(w(),selected,2);
    press("比较三套方案");draw("11-compare");
    press("采用"+premium.customer+"方案");draw();press("取消");draw();
    require(beforePlan==world::digest(w()),"取消客群调整仍影响经营");
    decide("采用"+premium.customer+"方案");
    require(u().segment==2 && world::quote(w(),selected).contribution==premium.quote.contribution &&
        !world::usableStock(u(),2),"客群预览或存货品质被篡改");
    press("比较三套方案");draw();decide("采用"+world::compareOffer(w(),selected,0).customer+"方案");
    const auto basePrice=world::quote(w(),selected).price;
    press("100%");text("110");draw();press("确认执行");draw();
    require(world::quote(w(),selected).price>basePrice,"定价没有生效");
    const auto audience=world::quote(w(),selected).audience;
    press("投放推广");text("100");draw();press("确认执行");draw();
    require(u().ads==10000 && world::quote(w(),selected).audience>audience,"推广没有扩大触达");
    press("员工授权");draw("12-people");
    decide("招聘");decide("全程委托");
    require(u().authorized==world::ManageAll,"未能授权");
    press("最低贡献率  "+world::pct(u().minMargin));text("1250");draw();press("确认执行");draw();
    press("逾期上限  "+world::pct(u().riskLimit));text("150");draw();press("确认执行");draw("12-limits");
    require(u().minMargin==1250 && u().riskLimit==150,"授权底线未生效");
    press("财务报表");draw("13-finance");press("七日资金日历");draw("13-forecast");
    const auto schedule=world::forecast(w());
    require(pop==Forecast && schedule.days.back().until==w().now+7*world::Day &&
        schedule.gap==world::sevenDayGap(w()) && !schedule.gap,"未来七日资金复核失败");
    press("返回");draw();a.scroll(2000);draw("13-periods");
    press("解读本期经营");draw("13-week");press("近 30 日");draw("13-month");
    require(pop==Period && reportDays==30 && world::reviewOutlet(u(),30).totals.receipts==60000,"首日回款复盘");
    press("返回经营");draw();
    // Exercise a real staff stop. A rejected preview must not spend or
    // loosen anything. Keeping the policy lets the clock continue.
    press("员工授权");draw();
    const auto originalBudget=u().budget;
    press("每日预算    "+money(originalBudget));text("1");draw();press("确认执行");draw();
    press("今日经营");draw();press("员工经营至日结");draw("13-paused");
    require(world::attentionSite(w())==selected && u().spent==0 && u().notified==w().now &&
            world::adjustment(w(),selected).proposal.op==world::Op::Budget,"员工未按预算暂停");
    const auto frozen=world::digest(w());
    press("复核单日预算");draw("13-revise");press("取消");draw();
    require(frozen==world::digest(w()),"预览调整时预算已被更改");
    press("保持原策略");draw();
    require(u().budget==100 && u().spent==0 && !offered("复核单日预算"),"忽略后仍自动更改预算或重复提醒");
    press("员工授权");draw();
    press("每日预算    "+money(u().budget));text("2");draw();press("确认执行");draw();
    press("今日经营");draw();press("员工经营至日结");draw();
    const auto approved=world::adjustment(w(),selected).proposal.value;
    decide("复核单日预算");
    require(approved>200 && u().budget==approved && w().attention.empty(),"批准后的下次排班仍被旧提示阻断");
    press("企业集团");draw("14-group");
    press("城市市场");draw("15-cities");
    press("历史档案");draw();press("本局分岔");draw("history-local");
    require(pop==Almanac && historyTab==4,"本局记录缺失");
    press("返回");draw();press("三维沙盘");draw("16-campus");
    press(buildingName(Facility::Trade));draw("17-building");
    press(roomName(Room::Sales,Workshop::Stock));draw("18-room");
    press("客户报价");draw();
    const auto saved=world::digest(w());
    press("另存世界");text("independent");draw();press("知道了");draw();
    press("主菜单");draw();press("读取存档");draw("19-archives");
    press("打开世界");draw();
    require(world::digest(w())==saved,"重开或副本与原世界不一致");
    press("城市市场");draw();decide("在深圳设点");
    require(w().sites.size()==2 && u().city==4 && u().stopUntil>w().now,"新设网点筹备失效");
    press("企业集团");draw();press("进入网点");draw();
    require(selected==1,"总部与网点切换失败");
    press("主菜单");draw();press("指南");draw();press("资料来源");draw("data-sources");
    press("返回指南");draw();press("返回");draw();press("自选开局");draw();press("经营路线  ·  社区商店");
    draw();press("13 – 24");draw();press("信贷与银行");draw();press("开业  ·  广州");
    draw("20-finance-start");
    require(u().kind==world::Bank && !u().licensed && world::quote(w(),selected).starter,"金融业务准入失效");
    press("客户报价");draw("21-service");
    press("员工授权");draw();a.scroll(500);draw("22-eligibility");
    press("今日经营");draw();
    auto untilOpen=[&]{
        for(int i=0;i<6 && !world::quote(w(),selected).reason.empty();++i) {
            press("推进至 "+world::stamp(world::nextDecision(w(),selected)));draw();
        }
        require(world::quote(w(),selected).reason.empty(),"没有营业机会 "+world::quote(w(),selected).reason);
    };
    for(int i=0;i<5;++i) {
        untilOpen();
        decide("承接企业账务整理");decide("开始服务");
        press("推进至 "+world::stamp(w().jobs.back().due));draw();
        decide("提交记录并收款");
        require(u().delivered==i+1,"起步服务交付失败");
    }
    press("招聘与培训");draw();decide("招聘");decide("招聘");decide("培训");decide("培训");
    require(world::permit(w(),selected).mandateGap.empty() && !world::permit(w(),selected).gap.empty(),"合作与自营门槛混淆");
    press("今日经营");draw("22-ready");decide("申请持牌合作");untilOpen();draw("23-mandate");
    press("客户报价");draw("24-bank-pricing");
    const auto firstRequest=world::quote(w(),selected);
    require(!offered("100%") && offered("婉拒并看下一份"),"贷款申请仍可按售价改金额");
    press("婉拒并看下一份");draw();press("取消");draw();
    require(world::quote(w(),selected).buyer==firstRequest.buyer,"取消婉拒后仍丢失客户");
    const auto credit=world::quote(w(),selected);
    const auto income=w().book.income();
    require(credit.mandated && credit.available>1 && credit.service>credit.cost,"无可行授信业务");
    press("今日经营");draw();decide("受理贷款申请");decide("核对授信材料");
    press("推进至 "+world::stamp(w().jobs.back().due));draw("25-review");
    decide("递交银行复核");
    require(u().specialistDone && w().book.income()-income==credit.service &&
            !w().book.get(world::LoanBook) && u().institution.get(world::LoanBook)==credit.principal,
            "贷款本金误计入服务企业");
    press("业务交付");draw("26-repayment");
    press("员工授权");draw();decide("全程委托");
    press("今日经营");draw("27-delegated");
    const auto closed=world::nextClose(w().now);
    const auto signedCount=w().nextJob;
    press("员工经营至日结");draw("27-day-end");
    require(w().now==closed && w().nextJob>signedCount && !w().days.empty() && w().days.back().time==closed,
            "全程委托没有推进员工经营");
    press("经营一周");draw("27-week");
    require((pop==Period && w().now==closed+7*world::Day) || (!w().attention.empty() && w().now<=closed+7*world::Day),
            "周经营未结账或漏过异常");
    require(world::reviewOutlet(u(),7).totals.returning==0,"首周贷款未到期就记为回头客");
    if(pop==Period) {
        press("七日资金日历");draw("27-forecast");
        const auto forecast=world::forecast(w());
        for(const auto& day:forecast.days) require(!day.receipts,"误将合作机构的贷款本息计入回款");
        press("返回");draw();
    }
    press("主菜单");draw();press("自选开局");draw();press("种子 7");text("5");draw();
    press("经营路线  ·  社区商店");draw();press("城际配送");draw();press("开业  ·  广州");draw();
    decide("确认需求 · 6 托");decide("拼车与在途运输");
    const auto scheduled=w().jobs.front().due;
    press("推进至 "+world::stamp(scheduled));draw("28-delay");
    require(w().attentionJob==1 && w().jobs.front().due==scheduled+16 && !speed,"延误需暂停并更新交付时间");
    press("推进至 "+world::stamp(scheduled+16));draw();decide("交付签收单");
    require(w().book.get(world::Receivables)>0 && w().completed==1,"交付和账期混淆");
    const auto maturity=w().jobs.front().due;
    press("业务交付");draw();press("推进至 "+world::stamp(maturity));draw("29-collected");
    require(w().jobs.empty() && !w().book.get(world::Receivables),"未能按账期回款");
    const auto& receipt=w().ledger.back();
    require(receipt.time==maturity && receipt.debit==world::Cash && receipt.credit==world::Receivables &&
            receipt.job==1 && receipt.value==96000,"配送收款凭证错误");
    press("查看财务流水");draw();require(statementTab==2 && pop==Statement,"未打开收款流水");
    press("返回经营");draw();
    press("财务报表");draw();press("自愿清算");draw();press("确认清算");draw("30-liquidation");
    require(w().bankrupt,"清算未生效");
    press("选择经营路线重新创业");draw();press("社区商店");draw();press("确认执行");draw("31-restart");
    require(!w().bankrupt && w().failures==1 && u().kind==world::Retail && w().restrictedUntil>w().now,
            "再创业未保留历史");
    press("主菜单");draw();press("自选开局");draw();
    press("搜索城市、国家或编号");text("卢本巴希");draw();
    require(spec.city==377 && spec.kind==world::Retail,"未能选择业主亲营的市集");
    press("开业  ·  卢本巴希");draw();press("员工授权");draw("32-owner");
    const auto disabled=[&](const Text& label) {
        return std::any_of(a.hotspots_.begin(),a.hotspots_.end(),[&](const auto& hot) {
            return hot.label==label && hot.disabled;
        });
    };
    require(disabled("招聘") && disabled("全程委托") && disabled(world::route(u().kind).lever),
            "本人摆摊仍可招聘、授权或扩建");
    press("财务报表");draw("33-owner-finance");
    require(disabled("引入股东"),"本人摆摊仍可出让股权");
    // Exercise the same editable openings after several existing saves.
    // Check the created world, not just the values visible in setup.
    for(int i=1;i<OpeningCount;++i) {
        press("主菜单");draw();
        press("下个开局");draw();
        const auto& s=opening();
        press("查看开局");draw();
        const auto name=archiveName;
        press("开业  ·  "+string(world::cityName(s.city,world::at(s.year))));
        draw("34-opening-"+to_string(i));
        require(playing() && !speed && pop==None && w().now==world::at(s.year,1,1,8) &&
                u().city==s.city && u().kind==s.kind && slot==name,"推荐开局没有按预览开业");
        const auto digest=world::digest(w());
        press("三维沙盘");draw();
        press("城市");draw("35-city-"+to_string(i));
        require(where==Place::City && screen==Studio && world::digest(w())==digest,
                "查看开局街区改变了经营状态");
        press("主菜单");draw();
        press("继续经营  ·  "+name);draw();
        require(playing() && slot==name && world::digest(w())==digest,"继续经营丢失开局状态");
    }
    // Use a second connection without opening another window. An outdated
    // purchase must never be replayed on reload.
    {
        start(true);draw();
        const auto original=world::digest(w());
        world::Session writer;
        string error;
        require(writer.open(session->activePath(),error),"打开第二个会话");
        auto advanceWriter=[&] {
            require(writer.advanceTo(writer.query().now+1,writer.query().revision,error),"推进第二个会话");
        };
        press("采购 100 件");draw();
        require(pop==Confirm && proposed.allowed,"缺少采购预览");
        advanceWriter();
        press("确认执行");draw("36-conflict");
        require(pop==Conflict && !speed && world::digest(w())==original,"过期订单改变了经营进度");
        press("继续查阅");draw("37-readonly");
        require(pop==None && offered("重新读取存档") && !offered("下一事件") && !offered("采购 100 件"),
                "过期账簿仍可推进或下单");
        press("查看财务明细");draw();
        require(screen==Finance && world::digest(w())==original,"查账改变了旧进度");
        press("重新读取存档");draw();
        require(pop==None && !speed && world::digest(w())==world::digest(writer.query()),"重新读取时重放了采购");
        advanceWriter();
        simulate(w().now+1);draw();
        require(pop==Conflict && !speed,"过期时钟没有暂停");
        press("重新读取");draw();
        require(pop==None && !speed && world::digest(w())==world::digest(writer.query()),"冲突后时钟恢复错误");
    }
    std::cout<<"World GUI passed: 426-city catalogue, era, 24 routes, owner-only limits, purchase, delivery, accounts, "
               "pricing, promotion, delegation, diorama, copy, resume, branch, bank partnership, delay, collection, restart and conflict recovery.\n";
    return 0;
}
} // namespace gui
