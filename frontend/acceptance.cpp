#include "app.hpp"

#include "sqlite3.h"

#include <chrono>
#include <cmath>
#include "save.hpp"
#include <iostream>
#include <set>
#include <stdexcept>

namespace gui {

void App::accept(bool condition, const std::string& description) {
    if (!condition) throw std::runtime_error("验收失败：" + description);
    acceptanceReport_ += "[通过] " + description + "\n";
    std::cout << "[PASS] " << description << "\n";
}

void App::screenshotStep(const std::string& name) {
    if(!screenshotPath_.empty()) throw std::runtime_error("同一帧不能覆盖上一张验收截图");
    capture(name);
    acceptanceReport_ += "[截图] " + screenshotPath_ + "\n";
}

void App::buildAcceptance() {
    // A second independent Game and SDL window retain a real, stale quote.
    auto peer=std::make_shared<App>();
    acceptanceSteps_.push_back([this] {
        accept(game_->loaded() && game_->state().week == 1 && game_->desk().cash == 120000, "零售真实开局现金 120,000 元");
        place(Place::Desk);
        game_->previewOrder("standard");
        accept(game_->pending() && game_->pending()->effects().allowed, "办公室普通单预览由内核允许");
        screenshotStep("office-preview");
    });
    acceptanceSteps_.push_back([this,peer] {
        Options second=options_;
        second.acceptance=false;
        second.direct=true;
        second.start.clear();
        second.width=900;
        second.height=600;
        std::string error;
        if(!peer->initialize(second,error)) throw std::runtime_error(error);
        peer->game_->previewOrder("standard");
        accept(peer->window_!=window_ && peer->game_->pending() &&
               peer->game_->savePath()==game_->savePath() && peer->drawFrame(),
               "第二个原生窗口从同一存档取得独立预览");
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this] {
        accept(game_->view == View::Terminal && game_->pending() && game_->pending()->command().terms.units == game_->terms.units, "键盘切到终端后保留公司、条款与同一预览");
        accept(game_->pending()->effects().after == 112400 && game_->pending()->effects().endOfWeek.report.close == 125080, "零售预览签后 112,400 元、预计期末 125,080 元");
        screenshotStep("terminal-preview");
        injectKey(SDL_SCANCODE_C, SDL_KMOD_ALT);
    });
    acceptanceSteps_.push_back([this,peer] {
        accept(!game_->pending() && game_->desk().cash == 112400 && game_->state().week == 1, "终端键盘确认后签单现金 112,400 元且不推进周次");
        std::string error;
        const auto quote=peer->game_->pending();
        accept(!peer->game_->commit(error) && error.find("重新加载")!=std::string::npos &&
               peer->game_->pending()==quote && peer->game_->desk().cash==120000,
               "另一个窗口拒绝过期提交，提示重新加载并保留原预览");
        peer->capture("stale-window");
        peer->drawFrame();
        for(int i=0;i<int(peer->hotspots_.size());++i) {
            if(peer->hotspots_[i].label=="重新加载") { peer->press(i);break; }
        }
        accept(!peer->game_->pending() && peer->game_->desk().cash==112400,
               "重新加载后第二窗口只看见一次扣款");
#ifdef __APPLE__
        accept(SDL_HideWindow(peer->window_) && (SDL_GetWindowFlags(peer->window_)&SDL_WINDOW_HIDDEN)
               && !peer->drawFrame(), "隐藏第二窗口后停止绘制");
        accept(SDL_ShowWindow(peer->window_) && peer->drawFrame(), "再次显示第二窗口后恢复绘制");
#endif
        accept(!game_->commit(error) && game_->desk().cash == 112400 && game_->state().contracts.size() == 1, "重复确认被拒绝且不会重复扣款");
        dialog_ = Dialog::Settle;
        screenshotStep("settle-confirmation");
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->settle(error), "玩家明确选择后手动结算成功");
        dialog_ = Dialog::None;
        accept(game_->state().week == 2 && game_->state().reports.back().close == 125080 && game_->state().reports.back().receipts == 15080, "零售第一周收款 15,080 元、期末 125,080 元");
        screenshotStep("weekly-report");
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->reopen(error) && game_->state().week == 2 && game_->desk().cash == 125080, "退出式重开后恢复周次与现金");
        game_->previewOrder("standard");
        injectKey(SDL_SCANCODE_F1);
    });
    acceptanceSteps_.push_back([this] {
        const auto cash = game_->desk().cash;
        const auto revision = game_->state().revision;
        game_->cancel();
        accept(game_->view == View::Office && !game_->pending() && game_->desk().cash == cash && game_->state().revision == revision, "跨视图取消不扣款、不改变修订号");
        place(Place::Desk);
        screenshotStep("office-cancel");
    });
    acceptanceSteps_.push_back([this] {
        group::Command policy;
        policy.verb = "policy";
        policy.company = 1;
        policy.policy.resources = true;
        policy.policy.orders = false;
        policy.policy.finance = false;
        policy.policy.approval = false;
        policy.policy.limit = 10000;
        policy.policy.reserve = 20000;
        game_->selectedCompany = 1;
        game_->preview(policy);
        std::string error;
        accept(game_->commit(error), "只授权零售补货并保存");
        game_->page = Page::Manager;
        policy_=game_->company(1)->policy;
        screenshotStep("manager-proposals");
    });
    acceptanceSteps_.push_back([this] {
        previewCommand("approve");
        std::string error;
        accept(game_->commit(error), "批准本周补货提案");
        accept(game_->settle(error), "经理在手动结算时执行补货");
        dialog_ = Dialog::None;
        game_->page = Page::Manager;
        std::vector<group::Audit> audit;
        accept(game_->session().auditPage(0, 1000, audit, error) && !audit.empty(), "经理日志可从结构化审计接口读取");
        managerTab_=1;
        screenshotStep("manager-log");
    });
    acceptanceSteps_.push_back([this] {
        group::Command expand;
        expand.verb = "expand";
        expand.arg = "software";
        expand.company = 1;
        game_->selectedCompany = 1;
        game_->preview(expand);
        std::string error;
        accept(game_->commit(error), "真实自建软件子公司");
        game_->selectedCompany = 2;
        game_->page = Page::Group;
        previewCommand("merge");
        accept(game_->pending() && game_->pending()->effects().handover.from == 2, "并入预览包含承接公司、现金、债务、合同和产能");
        screenshotStep("org-change-preview");
    });
    acceptanceSteps_.push_back([this] {
        game_->cancel();
        game_->selectedCompany = 1;
        game_->previewOrder("standard");
        const auto revision = game_->state().revision;
        const auto cash = game_->desk().cash;
        sqlite3* database = nullptr;
        accept(sqlite3_open(game_->savePath().c_str(), &database) == SQLITE_OK, "打开验收存档以制造真实写锁");
        accept(sqlite3_exec(database, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK, "取得 SQLite 独占写锁");
        std::string error;
        const bool committed = game_->commit(error);
        accept(!committed && game_->state().revision == revision && game_->desk().cash == cash && game_->pending(), "锁库保存失败保留原进度、现金和待确认预览");
        sqlite3_exec(database, "ROLLBACK", nullptr, nullptr, nullptr);
        sqlite3_close(database);
        screenshotStep("save-failure");
    });
    acceptanceSteps_.push_back([this] {
        game_->cancel();
        game_->setView(View::Terminal);
        game_->page = Page::Dashboard;
        resize(900, 600);
        screenshotStep("terminal-narrow-900x600");
    });
    acceptanceSteps_.push_back([this] {
        game_->setTextScale(150);
        renderer_->setTextScale(150);
        activateInput(Input::Founder,"旧名");
        SDL_Event e{};
        e.type=SDL_EVENT_TEXT_EDITING;
        e.edit.windowID=SDL_GetWindowID(window_);
        e.edit.text="pin";e.edit.start=2;
        SDL_PushEvent(&e);
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this] {
        accept(editing_=="pin" && input_==Input::Founder && inputValue_=="旧名",
               "模拟拼音组合时回车交给输入法，未提交名称");
        screenshotStep("ime-composition");
        SDL_Event e{};
        e.type=SDL_EVENT_TEXT_INPUT;
        e.text.windowID=SDL_GetWindowID(window_);
        e.text.text="拼音 港";
        SDL_PushEvent(&e);
        injectKey(SDL_SCANCODE_LEFT);
    });
    acceptanceSteps_.push_back([this] {
        accept(inputValue_=="拼音 港" && cursor_==std::string("拼音 ").size() && editing_.empty(),
               "模拟中文上屏替换选区，左移按 UTF-8 字符边界定位");
        screenshotStep("ime-committed");
    });
    acceptanceSteps_.push_back([this] {
        // Check the area after the new text has actually been laid out and drawn.
        SDL_Rect area{};int cursor=0;
        float x=0,y=0;
        const bool positioned=SDL_GetTextInputArea(window_,&area,&cursor) &&
            surface_->fromWindow(float(area.x+cursor),float(area.y),&x,&y);
        const auto expected=W()/2-329+24+14+renderer_->measure("拼音 ",18).width;
        accept(positioned && area.h>0 && std::abs(x-expected)<2 && std::abs(y-(H()/2-18))<2,
               "900×600，150% 字号下输入法矩形与可见光标坐标一致");
        injectKey(SDL_SCANCODE_A,SDL_KMOD_GUI);
    });
    // Dispatch normal SDL shortcut events with an isolated in-memory clipboard.
    const auto clipboard=std::make_shared<std::string>();
    acceptanceSteps_.push_back([this,clipboard] {
        accept(selectAll_ && inputValue_=="拼音 港","Command+A 保留并选中中文文本");
        writeClipboard_=[clipboard](const char* text) { *clipboard=text; return true; };
        readClipboard_=[clipboard] { return SDL_strdup(clipboard->c_str()); };
        injectKey(SDL_SCANCODE_C,SDL_KMOD_GUI);
    });
    acceptanceSteps_.push_back([this,clipboard] {
        accept(*clipboard=="拼音 港" && inputValue_==*clipboard,"Command+C 复制中文选区到隔离剪贴板");
        injectKey(SDL_SCANCODE_X,SDL_KMOD_GUI);
    });
    acceptanceSteps_.push_back([this,clipboard] {
        accept(*clipboard=="拼音 港" && inputValue_.empty() && cursor_==0,"Command+X 剪切选区并重置光标");
        injectKey(SDL_SCANCODE_V,SDL_KMOD_GUI);
        injectKey(SDL_SCANCODE_V,SDL_KMOD_GUI,true);
    });
    acceptanceSteps_.push_back([this,clipboard] {
        accept(inputValue_==*clipboard && cursor_==clipboard->size(),"Command+V 仅粘贴一次，忽略长按重复事件");
        *clipboard="多行\n文本";
        injectKey(SDL_SCANCODE_A,SDL_KMOD_GUI);
        injectKey(SDL_SCANCODE_V,SDL_KMOD_GUI);
    });
    acceptanceSteps_.push_back([this] {
        accept(selectAll_ && inputValue_=="拼音 港" && !inputError_.empty(),"拒绝多行粘贴，保留原选区");
        writeClipboard_=SDL_SetClipboardText;
        readClipboard_=SDL_GetClipboardText;
        SDL_Event e{};
        e.type=SDL_EVENT_TEXT_EDITING;
        e.edit.windowID=SDL_GetWindowID(window_);
        e.edit.text="shang";e.edit.start=5;
        SDL_PushEvent(&e);
        e={}; e.window.windowID=SDL_GetWindowID(window_);
        e.type=SDL_EVENT_WINDOW_FOCUS_LOST;
        SDL_PushEvent(&e);
        e.type=SDL_EVENT_WINDOW_FOCUS_GAINED;
        SDL_PushEvent(&e);
    });
    acceptanceSteps_.push_back([this] {
        accept(editing_.empty() && inputValue_=="拼音 港" && SDL_TextInputActive(window_),
               "模拟焦点切换后取消未完成的拼音，保留已提交文字并恢复输入");
        cancelInput();
        activateInput(Input::Alias,"岚岫城市生活服务与跨境供应链控股集团有限公司总部");
        screenshotStep("company-rename");
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->reopen(error) && game_->companyName(1)=="岚岫城市生活服务与跨境供应链控股集团有限公司总部",
               "中文名称写入 SQLite，重新打开后仍使用该名称");
        screenshotStep("long-company-name-150-percent");
    });
    acceptanceSteps_.push_back([this] {
        game_->setTextScale(100);
        renderer_->setTextScale(100);
        game_->setCompanyName(1, "");
        resize(1280, 720);
        injectKey(SDL_SCANCODE_S, SDL_KMOD_ALT);
    });
    acceptanceSteps_.push_back([this] {
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this] {
        injectKey(SDL_SCANCODE_C, SDL_KMOD_ALT);
    });
    acceptanceSteps_.push_back([this] {
        accept(!game_->pending() && game_->state().companies.front().ordered, "纯键盘普通单预览、视图切换与确认完成");
        screenshotStep("keyboard-flow");
        injectKey(SDL_SCANCODE_F9);
    });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::Settle && game_->state().week==3,"F9 只打开结算确认，时间保持不变");
        screenshotStep("wallet-risk");
        injectKey(SDL_SCANCODE_TAB);
    });
    acceptanceSteps_.push_back([this] {
        accept(focus_==0 && hotspots_[0].label=="返回经营","键盘焦点在重绘之后仍可用");
        injectKey(SDL_SCANCODE_TAB);
    });
    acceptanceSteps_.push_back([this] {
        accept(focus_==1 && hotspots_[1].label=="结算本周","第二次 Tab 到达结算按钮");
        injectKey(SDL_SCANCODE_RETURN);
        injectKey(SDL_SCANCODE_RETURN,SDL_KMOD_NONE,true);
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this] {
        accept(game_->state().week==4 && game_->state().reports.size()==3,"Enter 确认只结算一周");
        accept(game_->state().ended && !game_->state().won && dialog_==Dialog::Result &&
               risk_.company==2 && risk_.shortfall==3500 && game_->company(2)->cash==-3500,
               "未注资的软件子公司导致提前结束，钱包预警与实际缺口一致");
        screenshotStep("challenge-insolvent");
    });
    acceptanceSteps_.push_back([this] {
        Options factory = options_;
        factory.start = "manufacturing";
        const auto tag = std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        factory.savePath = options_.outputDirectory + "/manufacturing-" + tag + ".sqlite3";
        replaceGame(factory);
        std::string error;
        accept(game_->create("manufacturing", error) && game_->desk().cash == 120000, "制造真实开局现金 120,000 元");
        game_->terms.units = 10;
        game_->previewOrder("standard");
        accept(game_->pending() && !game_->pending()->effects().allowed && game_->pending()->effects().cashShortfall > 0, "资金不足显示真实缺额且预览不可确认");
        screenshotStep("insufficient-funds");
    });
    acceptanceSteps_.push_back([this] {
        game_->terms = group::Terms();
        game_->previewOrder("standard");
        accept(game_->pending()->effects().after == 105000 && game_->pending()->effects().endOfWeek.report.close == 100700, "制造预览签后 105,000 元、第一周期末 100,700 元");
        std::string error;
        accept(game_->commit(error) && game_->desk().cash == 105000, "制造签单现金 105,000 元");
        accept(game_->settle(error) && game_->state().reports.back().close == 100700 && game_->state().reports.back().receipts == 0, "制造第一周没有提前收到尾款");
        dialog_ = Dialog::None;
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->settle(error) && game_->state().reports.back().receipts == 0, "制造第二周仍无尾款");
        accept(game_->settle(error) && game_->state().reports.back().receipts == 25608, "制造第三周末尾款 25,608 元到账一次");
        dialog_ = Dialog::None;
        game_->page = Page::Reports;
        screenshotStep("manufacturing-week3-report");
    });
    acceptanceSteps_.push_back([this] {
        const std::string branch = "factory-branch-" + std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        std::string error;
        comparisonPath_ = game_->branchPath(branch);
        accept(game_->forkTo(branch, error), "从同一周创建隔离的沙盒对照分支");
        comparisonSlot_ = branch;
        game_->page = Page::Sandbox;
        screenshotStep("sandbox-comparison");
    });
    acceptanceSteps_.push_back([this] {
        accept(comparisonHistory_.error.empty() && !comparisonHistory_.recent.empty() &&
               !comparisonHistory_.divergence.week,"同周新分支显示相同周报");
        Options startup = options_;
        startup.start.clear();
        startup.savePath = options_.outputDirectory + "/startup-no-save.sqlite3";
        replaceGame(startup);
        compared_ = {2, 7, 11};
        game_->selectedSector = "manufacturing";
        accept(!game_->loaded() && sim::sectors().size() == 22, "开局页列出全部 22 个真实行业");
        screenshotStep("industry-comparison");
    });
    acceptanceSteps_.push_back([this] {
        showDialog(Dialog::Compare);
        screenshotStep("industry-compare-three");
    });
    acceptanceSteps_.push_back([this] {
        showDialog(Dialog::None);
        home_=true;slots_.clear();
        screenshotStep("main-menu");
    });
    acceptanceSteps_.push_back([this] {
        newGame();
        newSlot_="park-"+std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        founder_="鹭湾百货";
        screenshotStep("founding");
    });
    acceptanceSteps_.push_back([this] {
        createCompany();
        accept(game_->loaded() && game_->state().week==1 && game_->state().revision==0 && game_->companyName(1)==founder_,
            "从创办页建立独立零售存档并保存中文公司名");
        place(Place::Campus);
        screenshotStep("campus");
    });
    auto click=[this](const std::string& name,bool object=false) {
        for(const auto& spot:hotspots_) if(spot.label==name && !spot.disabled) {
            const auto& a=object?spot.linked:spot.rect;
            if(a.w<=0 || a.h<=0) throw std::runtime_error("缺少可点击的场景对象 "+name);
            float x=0,y=0;
            surface_->toWindow(a.x+a.w/2,a.y+a.h/2,&x,&y);
            for(auto type:{SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_EVENT_MOUSE_BUTTON_UP}) {
                SDL_Event e{};
                e.type=type;e.button.windowID=SDL_GetWindowID(window_);
                e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;
                e.button.down=type==SDL_EVENT_MOUSE_BUTTON_DOWN;
                SDL_PushEvent(&e);
            }
            return;
        }
        throw std::runtime_error("验收找不到可点击控件 "+name);
    };
    // Verify the actual event queue and window-coordinate conversion. These
    // checks all run on a fresh slot and must leave the first week untouched.
    auto pointer=[this](Uint32 type,float x,float y,Uint8 clicks=1) {
        SDL_Event event{};
        event.type=type;
        if(type==SDL_EVENT_MOUSE_MOTION) {
            event.motion.windowID=SDL_GetWindowID(window_);
            event.motion.state=SDL_BUTTON_LMASK;
            surface_->toWindow(x,y,&event.motion.x,&event.motion.y);
        } else {
            event.button.windowID=SDL_GetWindowID(window_);
            event.button.button=SDL_BUTTON_LEFT;
            event.button.down=type==SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.clicks=clicks;
            surface_->toWindow(x,y,&event.button.x,&event.button.y);
        }
        SDL_PushEvent(&event);
    };
    auto enterText=[this](const char* value) {
        SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;
        e.text.windowID=SDL_GetWindowID(window_);e.text.text=value;SDL_PushEvent(&e);
    };
    auto finderKey=[this] {
#ifdef __APPLE__
        injectKey(SDL_SCANCODE_K,SDL_KMOD_GUI);
#else
        injectKey(SDL_SCANCODE_K,SDL_KMOD_CTRL);
#endif
    };
    acceptanceSteps_.push_back([this,pointer]{
        const auto a=renderer_->measure("¥111,111",20,0,true);
        const auto b=renderer_->measure("¥888,888",20,0,true);
        accept(a.height>0 && a.width>55 && std::abs(a.width-b.width)<=2,
            "西文财务数字使用等宽字距，不同金额不会使列宽跳动");
        for(const auto& item:hotspots_) if(item.label=="结算本周") {
            const auto& q=item.rect;
            pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,q.x+q.w/2,q.y+q.h/2);return;
        }
        throw std::runtime_error("找不到结算按钮");
    });
    acceptanceSteps_.push_back([this,pointer]{
        accept(pressedControl_>=0 && dialog_==Dialog::None,"按下按钮尚未执行操作");
        pointer(SDL_EVENT_MOUSE_MOTION,5,5);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP,5,5);
    });
    acceptanceSteps_.push_back([this,finderKey]{
        accept(dialog_==Dialog::None && pressedControl_<0,"移出按钮后松开可取消点击");
        finderKey();
    });
    acceptanceSteps_.push_back([this]{
        accept(input_==Input::Find && SDL_TextInputActive(window_),"快捷键打开页面搜索并激活输入法");
        screenshotStep("quick-navigation");
        SDL_Event e{};e.type=SDL_EVENT_TEXT_EDITING;e.edit.windowID=SDL_GetWindowID(window_);
        e.edit.text="huikuan";e.edit.start=7;SDL_PushEvent(&e);
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this,enterText]{
        accept(input_==Input::Find && editing_=="huikuan","输入法选词时回车不会打开搜索结果");
        enterText("回款");injectKey(SDL_SCANCODE_DOWN);
    });
    acceptanceSteps_.push_back([this]{
        accept(inputValue_=="回款" && resultIndex_==1 && editing_.empty(),"已上屏的中文可以筛选页面并用方向键选择");
        screenshotStep("find-receivables");
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this,finderKey]{
        accept(input_==Input::None && !SDL_TextInputActive(window_) && game_->page==Page::Finance && financeTab_==1,
               "搜索回款直接到往来账单并释放输入法");
        finderKey();
    });
    acceptanceSteps_.push_back([this,enterText]{
        enterText("xxxxx");injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this]{
        accept(input_==Input::Find && game_->page==Page::Finance,"空结果按回车不会误跳转");
        screenshotStep("find-empty");
    });
    acceptanceSteps_.push_back([click]{click("清空搜索");});
    acceptanceSteps_.push_back([this,enterText]{
        accept(inputValue_.empty(),"清空无结果的搜索");
        enterText("订A单");
    });
    acceptanceSteps_.push_back([this,pointer]{
        const float x=inputOrigin_+renderer_->measure("订A",18).width,y=inputBox_.y+24;
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP,x,y);
        injectKey(SDL_SCANCODE_BACKSPACE);
    });
    acceptanceSteps_.push_back([this,pointer]{
        accept(inputValue_=="订单" && cursor_==std::string("订").size(),
            "点击中西文之间可以精确定位并删除单个字母");
        const float x=inputBox_.x+20,y=inputBox_.y+25;
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,x,y,2);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP,x,y,2);
    });
    acceptanceSteps_.push_back([this,enterText]{
        accept(selectAll_ && cursor_==inputValue_.size(),"双击输入框选中全文");
        enterText("F2");injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->page==Page::Dashboard && game_->view==View::Terminal,"输入快捷键名称前往终端");
        injectKey(SDL_SCANCODE_TAB);
    });
    acceptanceSteps_.push_back([this]{
        accept(focus_>=0 && hotspots_[focus_].label=="公司更名","首个焦点为当前业务更名");
        injectKey(SDL_SCANCODE_RIGHT);
    });
    acceptanceSteps_.push_back([this]{
        accept(focus_>=0 && hotspots_[focus_].label=="现金与预算","方向键可在同排操作间移动焦点");
        injectKey(SDL_SCANCODE_LEFT);injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this]{
        accept(input_==Input::Alias,"键盘打开公司名称输入框");injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this] {
        accept(input_==Input::None,"取消键盘输入");
    });
    acceptanceSteps_.push_back([this,click]{
        accept(focus_>=0 && hotspots_[focus_].label=="公司更名","关闭输入框后焦点回到原控件");
        game_->terms.price=116;game_->terms.units=2;
        click("终端预览普通单");
    });
    acceptanceSteps_.push_back([this,finderKey]{
        const auto plan=game_->pending();
        accept(plan && plan->command().terms.price==100 && plan->effects().after==112400 &&
               plan->effects().endOfWeek.report.close==125080,
               "终端基准报价对应默认条款及真实周末余额");
        finderKey();
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->pending() && input_==Input::None,"搜索快捷键不会穿透签约预览");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(!game_->pending() && game_->terms.price==116 && game_->terms.units==2 &&
               game_->state().revision==0,"取消基准报价保留谈判草稿和经营进度");
        game_->terms={};
        game_->setTextScale(200);renderer_->setTextScale(200);
        resize(900,600);navigate(Page::Orders);
    });
    acceptanceSteps_.push_back([this]{
        accept(track_.max>0 && maxScroll_>0,"大字号订单页提供可操作的滚动条");
        screenshotStep("order-large-type");
        injectKey(SDL_SCANCODE_END);
    });
    acceptanceSteps_.push_back([this]{
        accept(scroll_==maxScroll_ && scroll_>0,"End 滚动到最后一行");
        screenshotStep("order-large-end");
        injectKey(SDL_SCANCODE_HOME);
    });
    acceptanceSteps_.push_back([this,pointer]{
        accept(scroll_==0,"Home 返回页首");
        const auto a=track_.hit;
        const float x=a.x+a.w/2;
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,x,a.y+5);
        pointer(SDL_EVENT_MOUSE_MOTION,x,a.y+a.h-2);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP,x,a.y+a.h-2);
    });
    acceptanceSteps_.push_back([this,finderKey]{
        accept(!track_.dragging && scroll_==maxScroll_ && scroll_>0,"拖动滚动条到页底不会点中旁边的订单");
        finderKey();
    });
    acceptanceSteps_.push_back([this]{
        screenshotStep("find-large-type");
        type("总办"+std::string(344,'W')+"上海分公司");
    });
    acceptanceSteps_.push_back([this,pointer]{
        accept(inputScroll_>0 && inputOrigin_<inputBox_.x,"200% 混排长文本显示末尾");
        screenshotStep("long-field-end");
        const float x=inputBox_.x+inputBox_.w*.5f,y=inputBox_.y+26;
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP,x,y);
    });
    // Coordinate checks use the layout produced by the frame after each event.
    acceptanceSteps_.push_back([this]{screenshotStep("long-field-mid");});
    acceptanceSteps_.push_back([this]{
        const float x=inputOrigin_+renderer_->measure(inputValue_.substr(0,cursor_),18).width;
        accept(inputScroll_>0 && std::abs(x-inputBox_.x-inputBox_.w*.5f)<24,
            "在长文本中点选不会改变当前显示位置");
        injectKey(SDL_SCANCODE_HOME);
    });
    acceptanceSteps_.push_back([this]{screenshotStep("long-field-start");});
    acceptanceSteps_.push_back([this]{
        accept(!inputScroll_ && !cursor_ && scroll_==maxScroll_,"输入框 Home 回到开头，不滚动下层页面");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(input_==Input::None && game_->page==Page::Orders && !game_->pending() &&
               game_->state().week==1 && game_->state().revision==0 && game_->desk().cash==120000,
               "搜索、输入和滚动均未修改首周余额或推进经营");
        resize(1280,720);place(Place::Campus);
    });
    acceptanceSteps_.push_back([this]{
        screenshotStep("journal-large-type");
    });
    acceptanceSteps_.push_back([this]{
        game_->setTextScale(100);renderer_->setTextScale(100);
        place(Place::Campus);
    });
    // The book, the terminal and the rooms share a single live game session.
    // Exercise window coordinates instead of calling the button callbacks.
    acceptanceSteps_.push_back([this,click]{
        accept(bookWidth()>318 && haveSpace_,"宽屏中管理簿与沙盘并排");
        click("比较普通单");
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->pending() && game_->pending()->effects().after==112400 &&
               game_->state().revision==0,"管理簿使用经营内核预览普通单，不扣款");
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->view==View::Terminal && game_->pending() &&
               game_->pending()->effects().endOfWeek.report.close==125080,
               "终端保留管理簿中的同一份期末预测");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(!game_->pending() && game_->desk().cash==120000,"跨视图取消不改变资金");
        injectKey(SDL_SCANCODE_F1);
    });
    acceptanceSteps_.push_back([this]{
        accept(onMap() && bookWidth()>0,"切回园区时恢复管理簿");
        injectKey(SDL_SCANCODE_B);
    });
    acceptanceSteps_.push_back([this]{
        accept(bookWidth()==0 && mapWidth()==W(),"B 收起管理簿并释放画幅");
        injectKey(SDL_SCANCODE_B);
    });
    auto resizeLedger=[this](float fraction){
        float x=0,y=0,tx=0,ty=0;
        const float h=(top()+bottom())*.5f;
        surface_->toWindow(mapWidth(),h,&x,&y);
        surface_->toWindow((1-fraction)*W(),h,&tx,&ty);
        SDL_Event press{},move{};
        press.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        press.button.windowID=SDL_GetWindowID(window_);press.button.button=SDL_BUTTON_LEFT;
        press.button.x=x;press.button.y=y;press.button.down=true;SDL_PushEvent(&press);
        move.type=SDL_EVENT_MOUSE_MOTION;
        move.motion.windowID=SDL_GetWindowID(window_);move.motion.x=tx;move.motion.y=ty;
        move.motion.state=SDL_BUTTON_LMASK;SDL_PushEvent(&move);
        press.type=SDL_EVENT_MOUSE_BUTTON_UP;
        press.button.x=tx;press.button.y=ty;press.button.down=false;SDL_PushEvent(&press);
    };
    acceptanceSteps_.push_back([this,resizeLedger]{
        accept(bookWidth()>0,"B 重新展开管理簿");resizeLedger(.52f);
    });
    acceptanceSteps_.push_back([this,resizeLedger]{
        accept(game_->graphics.book==42 && !resizingBook_,"拖动装订线受宽度上限约束");
        resizeLedger(.30f);
    });
    acceptanceSteps_.push_back([this]{
        // Dragging invalidates the previous frame's hit rectangles.
        accept(game_->graphics.book==30 && game_->state().revision==0,"装订线可拖回初始宽度，经营状态不变");
    });
    acceptanceSteps_.push_back([click]{click("显示设置");});
    acceptanceSteps_.push_back([this]{
        accept(dialog_==Dialog::Settings,"仪表栏进入显示与性能设置");
    });
    acceptanceSteps_.push_back([click]{click("环境");});
    acceptanceSteps_.push_back([this]{accept(graphicTab_==1,"切换到环境页");});
    acceptanceSteps_.push_back([click]{click("夜晚");});
    acceptanceSteps_.push_back([this]{accept(sunHour()==22,"环境设置可固定夜晚");});
    acceptanceSteps_.push_back([click]{click("降雪");});
    acceptanceSteps_.push_back([this]{
        accept(sunHour()==22 && game_->graphics.weather==4,"切换天气保留固定时段");
    });
    acceptanceSteps_.push_back([click]{click("完成");});
    acceptanceSteps_.push_back([this]{
        accept(onMap() && game_->state().week==1 && game_->state().revision==0 &&
               game_->desk().cash==120000,"环境和镜头不结算经营周");
        screenshotStep("campus-winter-night");
        injectKey(SDL_SCANCODE_F11,SDL_KMOD_CTRL);
    });
    acceptanceSteps_.push_back([this]{
        accept(stats_,"性能图表可用 Ctrl+F11 唤出");
        screenshotStep("render-timing");
        injectKey(SDL_SCANCODE_F11,SDL_KMOD_CTRL);
    });
    acceptanceSteps_.push_back([this]{
        game_->graphics.clock=game_->graphics.weather=0;
        graphicTab_=0;
        game_->storeDisplay();
        accept(!stats_ && game_->graphics.panels,"关闭图表后保留常驻管理簿");
    });
    acceptanceSteps_.push_back([click]{click("总部大楼");});
    acceptanceSteps_.push_back([this,click]{
        accept(map_.where==Place::Building && map_.building==Facility::Headquarters,"鼠标进入总部楼层");
        screenshotStep("headquarters");
        injectKey(SDL_SCANCODE_1);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Department && map_.room==Room::Director,"数字键进入总经理室");
        screenshotStep("director-room");
    });
    acceptanceSteps_.push_back([click]{click("坐到办公桌前");});
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Desk,"从部门进入可操作的办公桌");
        screenshotStep("office");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Department,"Esc 从办公桌逐级返回");
        injectKey(SDL_SCANCODE_M);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::World,"M 打开世界地图");
        screenshotStep("world");
    });
    acceptanceSteps_.push_back([click]{click("鹭湾市");});
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::City && map_.region==0,"世界地图进入总部城市");
        screenshotStep("city");
        injectKey(SDL_SCANCODE_6);
    });
    acceptanceSteps_.push_back([this]{
        accept(dialog_==Dialog::Market,"城市科技园提供行业考察入口");
        screenshotStep("market");
    });
    acceptanceSteps_.push_back([click]{click("比较报价");});
    acceptanceSteps_.push_back([this]{
        accept(game_->page==Page::Group && groupSector_=="retail","从城市选行业进入真实集团报价");
        screenshotStep("expansion");
        injectKey(SDL_SCANCODE_H);
    });
    auto wheel=[this](SDL_MouseWheelDirection direction) {
        SDL_Event event{};
        event.type=SDL_EVENT_MOUSE_WHEEL;
        event.wheel.windowID=SDL_GetWindowID(window_);
        event.wheel.y=1;
        event.wheel.direction=direction;
        surface_->toWindow(W()/2,(top()+bottom())/2,
                                      &event.wheel.mouse_x,&event.wheel.mouse_y);
        SDL_PushEvent(&event);
    };
    acceptanceSteps_.push_back([wheel]{wheel(SDL_MOUSEWHEEL_NORMAL);});
    acceptanceSteps_.push_back([this,wheel]{
        accept(onMap() && std::abs(zoom_-1.15f)<.001f,"滚轮向上在指针处放大园区");
        wheel(SDL_MOUSEWHEEL_FLIPPED);
    });
    acceptanceSteps_.push_back([this]{
        accept(std::abs(zoom_-1)<.001f,"反向滚动按 SDL 标志反转一次");
        centerMap();
        injectKey(SDL_SCANCODE_EQUALS);
    });
    acceptanceSteps_.push_back([this]{
        accept(onMap() && map_.where==Place::Campus && zoom_>1,"园区镜头已放大");
        const auto& q=hotspots_.front();
        const auto& body=q.linked;
        const Point start{body.x+body.w/2,body.y+body.h/2};
        accept(q.overObject(start) && !q.overObject({body.x+1,body.y+1}) &&
               q.overObject({start.x,body.y+3}),"园区楼顶和墙面可选，菱形轮廓外的空白处不可选");
        float x=0,y=0,tx=0,ty=0;
        surface_->toWindow(start.x,start.y,&x,&y);
        surface_->toWindow(start.x+42,start.y-28,&tx,&ty);
        SDL_Event e{};
        e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.windowID=SDL_GetWindowID(window_);
        e.button.down=true;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;
        SDL_PushEvent(&e);
        e={};e.type=SDL_EVENT_MOUSE_MOTION;e.motion.windowID=SDL_GetWindowID(window_);
        e.motion.x=tx;e.motion.y=ty;e.motion.state=SDL_BUTTON_LMASK;
        SDL_PushEvent(&e);
        e={};e.type=SDL_EVENT_MOUSE_BUTTON_UP;e.button.windowID=SDL_GetWindowID(window_);
        e.button.button=SDL_BUTTON_LEFT;e.button.x=tx;e.button.y=ty;
        SDL_PushEvent(&e);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Campus && std::abs(panX_-42)<.01f && std::abs(panY_+28)<.01f,
               "从大楼屋顶拖动镜头不会误入建筑");
        screenshotStep("campus-zoom");
    });
    acceptanceSteps_.push_back([click]{click("运营中心");});
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Building && zoom_==1,"进入室内使用独立镜头");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Campus && zoom_>1 && std::abs(panX_-42)<.01f && std::abs(panY_+28)<.01f,
            "从运营中心返回时恢复园区的缩放与平移");
        injectKey(SDL_SCANCODE_V);
    });
    acceptanceSteps_.push_back([this]{
        accept(!game_->labels,"V 收起地图标签");
        centerMap();mouseX_=-1;mouseY_=-1;
        screenshotStep("campus-unlabeled");
    });
    acceptanceSteps_.push_back([click]{click("运营中心",true);});
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Building && map_.building==Facility::Works,
            "收起标签后仍能直接点击运营中心");
        injectKey(SDL_SCANCODE_2);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Department && map_.room==Room::Warehouse,
            "收起标签后仍能用数字键进入仓储部");
        SDL_Event e{};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.windowID=SDL_GetWindowID(window_);e.button.button=SDL_BUTTON_RIGHT;e.button.down=true;
        SDL_PushEvent(&e);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.where==Place::Building && !game_->labels,"右键返回上一层且保留地点名称偏好");
        injectKey(SDL_SCANCODE_V);
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.building==Facility::Works && map_.where==Place::Building && zoom_==1,"缩放平移后仍能点进运营中心");
        screenshotStep("operations");
        injectKey(SDL_SCANCODE_1);
    });
    acceptanceSteps_.push_back([this]{
        screenshotStep("warehouse");
        injectKey(SDL_SCANCODE_1);
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->page==Page::Orders && orderTab_==2 && game_->desk().cash==120000 && game_->state().week==1,
               "从仓储场景打开采购，浏览地图与楼层没有改动现金或推进时间");
        screenshotStep("procurement");
        injectKey(SDL_SCANCODE_F7);
    });
    acceptanceSteps_.push_back([this]{
        screenshotStep("orders");
        injectKey(SDL_SCANCODE_F8);
    });
    acceptanceSteps_.push_back([this]{
        screenshotStep("finance");
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this]{
        screenshotStep("terminal");
        injectKey(SDL_SCANCODE_H);
    });
    acceptanceSteps_.push_back([this]{
        game_->terms.price=150;
        accept(game_->counterPrice("standard")==110,"通过内核取得可接受的最高还价");
        game_->terms={};
        game_->previewOrder("standard");
        screenshotStep("park-preview");
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->pending() && game_->view==View::Terminal && game_->pending()->effects().after==112400,
               "场景切到终端仍保留同一预览");
        injectKey(SDL_SCANCODE_F1);
    });
    acceptanceSteps_.push_back([this]{
        accept(game_->pending() && game_->view==View::Office && map_.where==Place::Campus,
               "切回空间场景保留原位置");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(!game_->pending() && game_->desk().cash==120000,"取消预览后现金仍为 120,000 元");
        goHome();screenshotStep("main-resume");
    });
    acceptanceSteps_.push_back([this]{
        showDialog(Dialog::Slots);screenshotStep("slots");
    });
    acceptanceSteps_.push_back([this]{
        const auto file=game_->savePath();pickSlot(file);
        accept(!home_ && game_->loaded() && game_->companyName(1)=="鹭湾百货","读取刚创办的存档并恢复公司");
        place(Place::Campus);
        std::set<std::string> covered;
        for(int n=0;n<8;++n) {
            place(Place::World);visit(n);
            accept(map_.where==Place::City && map_.region==n,"进入城市 "+std::string(markets()[n].city));
            for(auto id:markets()[n].sectors) {
                if(sectorIndex(id)<0) throw std::runtime_error("地图引用无效行业 "+std::string(id));
                covered.insert(id);
            }
        }
        accept(covered.size()==sim::sectors().size(),"八座城市的行业入口覆盖全部开局行业");
        for(int n=0;n<4;++n) for(int j=0;j<3;++j) {
            place(Place::Campus);visit(n);visit(j);
            accept(map_.where==Place::Department && int(map_.room)==n*3+j,
                "进入部门 "+std::string(roomName(map_.room,map_.workshop)));
        }
        screenshotStep("archive-room");
    });
    // Visit the visible controls of every department. Re-enter from the campus
    // each time, then verify both routes against the expected page and tab.
    struct Route {Page page;int tab;};
    const Route routes[][2]={
        {{Page::Dashboard,0},{Page::Dashboard,1}},
        {{Page::Manager,0},{Page::Manager,1}},
        {{Page::Group,0},{Page::Group,1}},
        {{Page::Orders,0},{Page::Orders,1}},
        {{Page::Orders,1},{Page::Reports,0}},
        {{Page::Dashboard,2},{Page::Group,0}},
        {{Page::Orders,2},{Page::Orders,1}},
        {{Page::Orders,2},{Page::Finance,1}},
        {{Page::Orders,1},{Page::Reports,0}},
        {{Page::Finance,0},{Page::Finance,2}},
        {{Page::Finance,1},{Page::Reports,0}},
        {{Page::Reports,2},{Page::Finance,2}}
    };
    for(int n=0;n<12;++n) for(int k=0;k<2;++k) {
        const Route dest=routes[n][k];
        acceptanceSteps_.push_back([this,n,k] {
            place(Place::Campus);visit(n/3);visit(n%3);
            if(!k && n!=0 && n!=11 && n!=6)
                screenshotStep("department-"+std::to_string(n));
        });
        acceptanceSteps_.push_back([this,click,k] {
            if(hotspots_.size()<2) throw std::runtime_error("部门缺少工作台");
            click(hotspots_[k].label);
        });
        acceptanceSteps_.push_back([this,dest,k,n] {
            int tab=0;
            if(dest.page==Page::Manager) tab=managerTab_;
            if(dest.page==Page::Orders) tab=orderTab_;
            if(dest.page==Page::Group) tab=groupTab_;
            if(dest.page==Page::Finance) tab=financeTab_;
            if(dest.page==Page::Reports) tab=reportTab_;
            if(dest.page==Page::Dashboard)
                tab=game_->view==View::Terminal?1:map_.where==Place::World?2:map_.where==Place::Desk?0:-1;
            accept(game_->page==dest.page && tab==dest.tab && game_->state().week==1 && game_->desk().cash==120000,
                std::string(roomName(Room(n),Workshop::Stock))+"的工作台 "+std::to_string(k+1)+" 正确打开业务且未改账");
        });
    }
    acceptanceSteps_.push_back([this] {
        place(Place::World);visit(3);screenshotStep("northern-city");
    });
    acceptanceSteps_.push_back([this] {
        leavePlace();screenshotStep("world-region");
    });
    acceptanceSteps_.push_back([this] {
        place(Place::Campus);
    });
    // Each click is delivered on the next pump. Let its new scene render
    // before querying the following control's on-screen coordinates.
    acceptanceSteps_.push_back([click] { click("交易中心",true); });
    acceptanceSteps_.push_back([this] {
        accept(map_.where==Place::Building && map_.building==Facility::Trade,"直接点建筑外墙进入交易中心");
        screenshotStep("trade-center");
    });
    acceptanceSteps_.push_back([click] { click("销售部",true); });
    acceptanceSteps_.push_back([this] {
        accept(map_.where==Place::Department && map_.room==Room::Sales,"直接点房间进入销售部");
    });
    acceptanceSteps_.push_back([click] { click("洽谈新订单"); });
    acceptanceSteps_.push_back([this] {
        accept(game_->page==Page::Orders && orderTab_==0,"销售部打开洽谈条款");
    });
    acceptanceSteps_.push_back([click] { click("预览普通单"); });
    acceptanceSteps_.push_back([this] {
        accept(game_->pending() && game_->pending()->effects().after==112400,"鼠标从园区进入销售部并取得真实普通单预览");
    });
    acceptanceSteps_.push_back([click] { click("确认签约"); });
    acceptanceSteps_.push_back([this] {
        accept(game_->desk().cash==112400 && orderTab_==1 && game_->state().contracts.size()==1,"通过销售部签单并转到履约进度");
    });
    acceptanceSteps_.push_back([click] { click("排序所属业务"); });
    acceptanceSteps_.push_back([this] {
        accept(sortColumn_==1 && contractOrder_.empty(),"切换排序条件后丢弃旧行序");
    });
    acceptanceSteps_.push_back([this,click] {
        accept(sortColumn_==1 && contractOrder_.size()==1,"按业务排序后保留履约合同");
        click("查看合同 #1");
    });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::Contract && selectedContract_==1,"点击合同打开详情窗口");
    });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::Contract && contractDetail_.id==1 && contractDetail_.unit==1,
               "打开排序后的合同显示对应签约业务");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::None && orderTab_==1,"关闭详情回到履约合同列表");
    });
    acceptanceSteps_.push_back([click] { click("结算本周"); });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::Settle && game_->state().week==1,"点击一次结算只打开确认框");
    });
    acceptanceSteps_.push_back([click] { click("结算本周");click("结算本周"); });
    acceptanceSteps_.push_back([this] {
        settle(); // Simulate a delayed callback after the confirmation dialog has closed.
        accept(game_->state().reports.size()==1,"双击及延迟到达的确认事件不能再次结算");
        accept(game_->state().week==2 && game_->desk().cash==125080,"园区鼠标操作完整结算零售首周");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this] {
        accept(contractOrder_.empty() && !contractDetail_.id,"结算后清除上一周的合同排序和详情");
        accept(onMap() && map_.where==Place::Department && map_.room==Room::Sales,
               "离开周报仍停留在原销售部");
        std::string err;
        for(int n=2;n<=26;++n) {
            game_->terms={};
            game_->previewOrder("standard");
            if(!game_->commit(err) || !game_->settle(err)) throw std::runtime_error("零售挑战未能完成 "+err);
        }
        accept(game_->state().won && game_->state().ended && game_->state().week==27,
               "按真实经营规则完成 26 周挑战");
        showDialog(Dialog::Result);
        screenshotStep("challenge-win");
    });
    acceptanceSteps_.push_back([this]{
        std::string err;
        const auto path=game_->branchPath("regular-"+game_->slot());
        accept(game_->session().forkTo(path,err),"通关后复制普通沙盒分支");
        play::Session regular;
        group::Command cmd;cmd.verb="sandbox";
        accept(regular.open(path,err)&&regular.commit(regular.preview(cmd),err)&&regular.query().mode==sim::Mode::Sandbox,
            "普通沙盒分支保留经营历史");
        showDialog(Dialog::None);
        previewCommand("developer");confirm();
        accept(game_->state().mode==sim::Mode::Developer && game_->state().week==27,"开发沙盒沿用原公司与周次");
        branchSlot_="control-"+game_->slot();
        branch();
        previewCommand("grant","",30000);confirm();
        previewCommand("market","high");confirm();
        accept(game_->state().market==1 && game_->settle(err),"经营实验调整市场与资金后继续结算");
        play::Session control;
        accept(control.open(comparisonPath_,err) && control.query().market==0 &&
            control.query().week==27 && control.settleWeek(control.query().revision,err) &&
            game_->state().reports.back().close-control.query().reports.back().close==30000,
            "对照分支独立结算且差异符合调资金额");
        navigate(Page::Sandbox);
        screenshotStep("developer");
    });
    acceptanceSteps_.push_back([this]{
        const auto& diff=comparisonHistory_.divergence;
        accept(diff.week==27 && diff.left.close-diff.right.close==30000,
               "切换存档后对照页刷新到当前分支的周报差额");
        navigate(Page::Finance,2);screenshotStep("ledger");
    });
    acceptanceSteps_.push_back([this]{
        navigate(Page::Reports);screenshotStep("cash-trend");
    });
    acceptanceSteps_.push_back([this]{
        navigate(Page::Reports,2);screenshotStep("history");
    });
    acceptanceSteps_.push_back([this]{
        previewCommand("expand","manufacturing");confirm();
        accept(game_->state().companies.size()==2 && game_->selectedCompany==2,"新公司资金不足时定位到该公司的资金安排");
        previewCommand("fund","",15000);confirm();
        accept(game_->company(2)->cash==15000 && !game_->cashRisk().company,"拨款后独立公司的预计资金缺口消失");
        navigate(Page::Group,1);screenshotStep("group");
    });
    acceptanceSteps_.push_back([this]{
        place(Place::Desk);screenshotStep("executive-office");
    });
    acceptanceSteps_.push_back([this]{
        place(Place::Campus);screenshotStep("manufacturing-campus");
    });
    acceptanceSteps_.push_back([this]{
        visit(2);visit(0);
        screenshotStep("factory");
    });
    acceptanceSteps_.push_back([this]{
        selectCompany(1);
        previewCommand("expand","software");confirm();
        accept(game_->state().companies.size()==3 && game_->selectedCompany==3,"在同一存档增设软件业务");
        previewCommand("fund","",18000);confirm();
        place(Place::Campus);visit(2);visit(0);
        screenshotStep("software-team");
    });
    acceptanceSteps_.push_back([this]{
        accept(map_.workshop==Workshop::Hours && map_.room==Room::Production,
               "软件业务的运营中心展示项目组与工时");
    });
    acceptanceSteps_.push_back([this]{
        resize(900,600);setScale();
        place(Place::Campus);
        screenshotStep("campus-small");
    });
    acceptanceSteps_.push_back([this]{
        place(Place::World);screenshotStep("world-small");
    });
    acceptanceSteps_.push_back([this]{
        place(Place::Desk);screenshotStep("office-small");
    });
    acceptanceSteps_.push_back([this]{
        leavePlace();screenshotStep("room-small");
    });
    acceptanceSteps_.push_back([this]{
        resize(1152,520);
        showDialog(Dialog::Help);screenshotStep("help-small");
    });
    acceptanceSteps_.push_back([this]{
        showDialog(Dialog::None);resize(900,600);
        navigate(Page::Manager);screenshotStep("manager-small");
    });
    for(auto size:std::vector<std::pair<int,int>>{{720,480},{720,880},{1440,540}}) {
        acceptanceSteps_.push_back([this,size]{
            resize(size.first,size.second);
            place(Place::World);
        });
        acceptanceSteps_.push_back([this,size]{
            // Native resize and pixel-density events can clear stale controls
            // during the next pump. Capture after the new layout is installed.
            screenshotStep("map-"+std::to_string(size.first)+"x"+std::to_string(size.second));
        });
        acceptanceSteps_.push_back([this,size]{
            bool reachable=onMap() && hotspots_.size()>=8;
            if(!reachable) std::cerr<<"Map controls after resize: "<<hotspots_.size()<<"\n";
            for(int j=0;j<8 && reachable;++j) {
                const auto& pin=hotspots_[j].rect;
                Point middle{pin.x+pin.w/2,pin.y+pin.h/2};
                reachable=pin.x>=0 && pin.x+pin.w<=W() && pin.y>=top() && pin.y+pin.h<=bottom();
                for(size_t k=j+1;k<hotspots_.size();++k) {
                    if(SDL_PointInRectFloat(&middle,&hotspots_[k].rect)) {
                        std::cerr<<hotspots_[j].label<<" blocked by "<<hotspots_[k].label<<"\n";
                        reachable=false;
                    }
                }
            }
            accept(reachable,"150% 字号下 "+std::to_string(size.first)+"×"+std::to_string(size.second)+" 八座城市入口可见可点");
        });
    }
    acceptanceSteps_.push_back([this]{
        resize(720,480);
        place(Place::Campus);
        injectKey(SDL_SCANCODE_B);
    });
    acceptanceSteps_.push_back([this]{
        accept(!haveSpace_ && dialog_==Dialog::Journal && bookWidth()==0,
               "窄窗口通过 B 临时翻开管理簿");
        screenshotStep("narrow-journal");
        injectKey(SDL_SCANCODE_ESCAPE);
    });
    acceptanceSteps_.push_back([this]{
        accept(dialog_==Dialog::None && onMap(),"窄窗口关闭管理簿后回到沙盘");
        resize(1280,720);showDialog(Dialog::Settings);screenshotStep("display-options");
    });
#ifdef __APPLE__
    acceptanceSteps_.push_back([this]{
        showDialog(Dialog::None);
        injectKey(SDL_SCANCODE_COMMA,SDL_KMOD_GUI);
    });
    acceptanceSteps_.push_back([this]{
        accept(dialog_==Dialog::Settings,"Command+逗号打开设置");
        injectKey(SDL_SCANCODE_S,SDL_Keymod(SDL_KMOD_GUI|SDL_KMOD_SHIFT));
    });
    acceptanceSteps_.push_back([this]{
        injectKey(SDL_SCANCODE_F11);
    });
    acceptanceSteps_.push_back([this]{
        accept(!screenshotPath_.empty(),"F11 已请求保存当前帧");
    });
    acceptanceSteps_.push_back([this]{
        int count=0;
        auto files=SDL_GlobDirectory(options_.outputDirectory.c_str(),"manual-screenshot-*.bmp",0,&count);
        SDL_free(files);
        accept(count==2,"Command+Shift+S 与 F11 输出两个独立截图");
    });
#endif
    acceptanceSteps_.push_back([this]{
        setScale();resize(1280,720);
        showDialog(Dialog::Help);screenshotStep("help");
    });
    acceptanceSteps_.push_back([this] {
        acceptanceReport_ += "渲染后端：" + backend_ + "\n零售与制造均使用 play::Session 真实存档。\n";
        std::string error;
        if(!storage::writeNewFile(joinPath(options_.outputDirectory,"acceptance.txt"),acceptanceReport_,error))
            throw std::runtime_error(error);
        acceptanceDone_ = true;
    });
}

void App::runAcceptanceStep() {
    if (options_.acceptanceLimit > 0 && acceptanceStep_ >= options_.acceptanceLimit) {
        std::string error;
        if(!storage::writeNewFile(joinPath(options_.outputDirectory,"acceptance-partial.txt"),acceptanceReport_,error))
            throw std::runtime_error(error);
        acceptanceDone_ = true;
        return;
    }
    if (acceptanceStep_ >= static_cast<int>(acceptanceSteps_.size())) {
        acceptanceDone_ = true;
        return;
    }
    // Release any resources held by completed steps, including the second window.
    auto step=std::move(acceptanceSteps_[static_cast<std::size_t>(acceptanceStep_++)]);
    step();
}

} // namespace gui
