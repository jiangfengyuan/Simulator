#include "app.hpp"
#include "business/desk.hpp"
#include "paths.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace gui {
bool exists(const std::string& path) {
    SDL_PathInfo info{};
    return SDL_GetPathInfo(path.c_str(),&info);
}
int sectorIndex(const std::string& id) {
    // Business marks are stable, independent of the catalogue display order.
    static const char* ids[]={"agriculture","mining","manufacturing","energy","environment","construction",
        "wholesale","retail","logistics","food","hospitality","software","telecom","finance","property",
        "rental","research","personal","education","health","media","sport"};
    for(int i=0;i<22;++i) if(ids[i]==id) return i;
    return -1;
}
std::string formatMoney(Money n) {return digits(n)+" 元";}
std::string cash(Money n) {return "¥"+digits(n);}
std::string change(Money n) {return (n>0?"+":"")+digits(n);}
std::string week(int n) {return "第 "+std::to_string(n)+" 周";}

std::string resourceName(group::Resource resource) {
    if (resource == group::Resource::Stock) return "库存";
    if (resource == group::Resource::Equipment) return "设备";
    return "工时";
}

std::string verbName(const group::Command& command) {
    if (command.verb == "order") return command.arg == "rush" ? "加急客户合同" : "普通客户合同";
    if (command.verb == "policy") return "经理授权";
    if (command.verb == "expand") return "自建公司";
    if (command.verb == "invest") return "少数股权投资";
    if (command.verb == "acquire") return "收购股权";
    if (command.verb == "upgrade") return "扩容";
    if (command.verb == "merge") return "并入总部";
    if (command.verb == "pool") return "加入资金池";
    if (command.verb == "leave") return "退出资金池";
    if (command.verb == "approve") return "批准经理提案";
    if (command.verb == "dismiss") return "驳回本周提案";
    if (command.verb == "takeover") return "收回管理权";
    if (command.verb == "sandbox") return "进入普通沙盒";
    if (command.verb == "developer") return "进入开发沙盒";
    if (command.verb == "market") return "调整实验市场";
    if (command.verb == "grant") return "调整实验资金";
    if (command.verb == "resource") return "现款采购";
    if (command.verb == "credit-resource") return "赊购资源";
    if (command.verb == "borrow") return "借款";
    if (command.verb == "repay") return "还款";
    if (command.verb == "fund") return "总部拨款";
    if (command.verb == "budget") return "业务周预算";
    if (command.verb == "dividend") return "子公司分红";
    if(command.verb=="hold") return "暂缓行动";
    if(command.verb=="rename") return "公司更名";
    if(command.verb=="receivable") return "尾款到账";
    return "经营操作";
}

std::string digits(group::Money value) {
    const bool negative = value < 0;
    unsigned long long number = negative ? static_cast<unsigned long long>(-(value + 1)) + 1 : static_cast<unsigned long long>(value);
    std::string digits = std::to_string(number);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
    return std::string(negative ? "-" : "") + digits;
}

std::string orgName(group::Org org) {
    if (org == group::Org::Pool) return "集中管理";
    if (org == group::Org::Division) return "已并入总部";
    return "独立经营";
}

std::string modeName(sim::Mode mode) {
    if (mode == sim::Mode::Developer) return "开发沙盒";
    if (mode == sim::Mode::Sandbox) return "普通沙盒";
    return "26 周挑战";
}

App::App() = default;

App::~App() {
#ifdef __APPLE__
    desktop_.reset();
#endif
    if (input_ != Input::None && window_) SDL_StopTextInput(window_);
    if(pointer_ || beam_) SDL_SetCursor(SDL_GetDefaultCursor());
    if(pointer_) SDL_DestroyCursor(pointer_);
    if(beam_) SDL_DestroyCursor(beam_);
    renderer_.reset();
    surface_.reset();
    if (window_) SDL_DestroyWindow(window_);
}

bool App::initialize(const Options& options, std::string& error) {
    options_ = options;
    width_ = options.width;
    height_ = options.height;
#ifdef __APPLE__
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI,"composition"); // Cocoa owns the candidate list.
    // A sequence of save probes must never cycle through foreground windows.
    // The opt-in desktop check still uses Cocoa for the real menu and IME.
    const bool offscreen=world_ && world_->offscreen;
    const bool probe=options.quitAfterFrames && (!world_ || !world_->checking || offscreen);
    if(probe) {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP,"1");
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN,"0");
    }
    if(offscreen && !SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE)) {
        error="无法启用无窗口验收";return false;
    }
#endif
    SDL_SetAppMetadata("MimiEnterprise", SIMULATOR_VERSION, SIMULATOR_IDENTIFIER);
    if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_Init(SDL_INIT_VIDEO)) {
        error = std::string("SDL3 视频初始化失败：") + SDL_GetError();
        return false;
    }
    if(!resolvePaths(options_,error)) return false;
    if(world_ && !world_->prepare(error)) return false;
    const bool headless=(options.quitAfterFrames || (world_ && world_->checking)) &&
        SDL_GetCurrentVideoDriver() && SDL_strcmp(SDL_GetCurrentVideoDriver(),"dummy")==0;
    SDL_WindowFlags flags=SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef __APPLE__
    if(offscreen && !headless) {error="离屏验收需要 SDL dummy 驱动";return false;}
    if(probe) flags|=SDL_WINDOW_HIDDEN;
    else if(!headless) flags|=SDL_WINDOW_METAL;
#endif
    window_ = SDL_CreateWindow("MimiEnterprise   ·   企业经营模拟", width_, height_, flags);
    if (!window_) {
        error = std::string("创建原生窗口失败：") + SDL_GetError();
        return false;
    }
#ifdef __APPLE__
    if(probe && (!(SDL_GetWindowFlags(window_)&SDL_WINDOW_HIDDEN) ||
                 !SDL_SetBooleanProperty(SDL_GetWindowProperties(window_),gfx::BackgroundProbe,true))) {
        error="后台验收无法保证窗口隐藏";return false;
    }
#endif
    SDL_SetWindowMinimumSize(window_, 720, 480);
    pointer_=SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    beam_=SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
#ifdef _WIN32
    const char* backend = "direct3d12";
#elif defined(__APPLE__)
    const char* backend = "metal";
#else
    const char* backend = nullptr;
#endif
    if(headless && options.compatibility) backend="software";
    surface_.reset(new gfx::Canvas());
    if(!surface_->open(window_,backend,options.compatibility,perf_,error)) return false;
#ifdef __APPLE__
    if(offscreen && !options.compatibility && !surface_->native()) {
        error="离屏验收未能使用 Metal";return false;
    }
    if(probe) std::cout<<"Background probe: "<<SDL_GetCurrentVideoDriver()<<", hidden, no presentation\n";
#endif
    backend_=surface_->name();
    const char* base = SDL_GetBasePath();
    if(!base || !*base) {
        error=std::string("无法定位应用资源：")+SDL_GetError();
        return false;
    }
    const std::string assets = joinPath(base,"assets");
    renderer_.reset(new Renderer(surface_.get(), assets, options.textScale));
    if (!renderer_->ready()) {
        error = renderer_->error();
        return false;
    }
    updateLayout(width_,height_);
    game_.reset(new Game(options_));
    renderer_->setTextScale(game_->textScale);
    home_=!(options.direct || options.acceptance);
    newSlot_=options.slot;
    if(world_) {
        home_=false;
        if(!world_->initialize(error)) return false;
    } else if(home_) {
        scanSlots();
        if(options_.rememberSlot && game_->hasLastSlot() && exists(game_->savePath())) pickSlot(game_->savePath());
        else if(!slots_.empty()) pickSlot(game_->branchPath(slots_.front().name));
        home_=true;
    } else if (options.acceptance || options.benchmarkSeconds || options.graphicsCheck) {
        if(!game_->create(options_.start,error)) return false; // exclusively create a disposable slot
    } else if(!options_.importPath.empty()) {
        if(!game_->importTo(options_.importPath,options_.slot,error)) return false;
    } else if (exists(game_->savePath())) {
        if(!game_->open(error)) return false;
    } else if (options.expectedWeek || options.checkCash) {
        error = "重启检查找不到存档 " + game_->savePath();
        return false;
    } else if (!options.start.empty()) {
        if(!game_->create(options.start, error)) return false;
    }
    if(!options.acceptance && !options.graphicsCheck && !options.benchmarkSeconds && !options.quitAfterFrames &&
       !options.compatibility && (game_->graphics.screen || game_->graphics.windowMode || game_->graphics.resolution)) {
        if(!setWindowMode(game_->graphics)) game_->notify("已跳过不可用的显示模式。",true);
    }
    if (options.acceptance) {
        acceptance_ = true;
        buildAcceptance();
    }
    if(game_->loaded()) afterLoad();
    std::cout << "Renderer: " << backend_ << "\nDevice: " << perf_.caps.api << " " << perf_.caps.gpu
              << " DXR/RT=" << perf_.caps.ray << " " << perf_.caps.reason << "\nSave: " << (world_?world_->directory:game_->savePath())
              << "\nPreferences: " << game_->options().preferencePath << "\nAssets: " << assets << std::endl;
    return true;
}


void App::replaceGame(const Options& options) {
    game_.reset(new Game(options));
    policy_={}; deskFile_.clear(); home_=false;
    map_={};parents_.clear();centerMap();managerHistory_={};offers_.clear();
    scroll_=modalScroll_=0; focus_=-1; dialog_=Dialog::None;
    cancelInput();
}

void App::afterLoad() {
    deskFile_.clear();
    managerHistory_={};offers_.clear();
    map_={};parents_.clear();centerMap();
    desk_={}; focus_=-1; scroll_=modalScroll_=0;
    renderer_->setTextScale(game_->textScale);
    policy_=game_->company(game_->selectedCompany)->policy;
    comparisonPath_.clear(); comparisonSlot_.clear();
    orderTab_=managerTab_=groupTab_=financeTab_=reportTab_=0;
    selectedContract_=0; amount_=10000; lots_=1;
    noticeId_=game_->notification(); noticeTime_=0; slotError_.clear();
    dialog_=Dialog::None;
    if(game_->state().ended && !home_) dialog_=Dialog::Result;
}

void App::capture(const std::string& name) {
    if(!SDL_CreateDirectory(options_.outputDirectory.c_str())) {
        const auto issue=std::string("无法创建截图目录：")+SDL_GetError();
        if(acceptance_) throw std::runtime_error(issue);
        game_->notify(issue,true);
        return;
    }
    screenshotPath_ = joinPath(options_.outputDirectory, name + (name=="manual-screenshot" ? "-"+uniqueTag() : "") + ".bmp");
}

void App::resize(int width,int height) {
    SDL_SetWindowSize(window_,width,height);
    updateLayout(width,height);
}

void App::updateLayout(int width,int height) {
    if(width<=0 || height<=0) return;
    haveSpace_=width>=1190 && height>=640;
    const float shrink=std::min(1.f,std::max(1640.f/width,930.f/height));
    const float factor=std::max(shrink,std::max(1056.f/width,646.f/height));
    width_=int(std::round(width*factor)); height_=int(std::round(height*factor));
    int w=width,h=height;
    surface_->outputSize(&w,&h);
#ifdef __APPLE__
    // Cocoa constrains oversized windows to the desktop. For fixed graphics
    // studies render the complete requested drawable and let the compositor
    // fit its preview. Interactive windows always use their real backing.
    if(options_.graphicsCheck && surface_->native() &&
       (options_.graphicsSmoke || options_.studyFrames || options_.qualityMatrix)) {
        const float density=SDL_GetWindowPixelDensity(window_);
        const int tw=int(std::round(width*density)),th=int(std::round(height*density));
        if(tw>16384 || th>16384)
            throw std::runtime_error("Retina 缩放后的测试画幅超过 Metal 纹理尺寸上限 16384。");
        if(tw>w || th>h) {
            std::cout<<"Metal test drawable "<<tw<<"x"<<th<<", window backing "<<w<<"x"<<h<<std::endl;
            w=tw;h=th;
        }
    }
#endif
    surface_->resize(width_,height_,w,h);
    if(w>0 && h>0) renderer_->setDensity(std::min(w/W(),h/H()));
    perf_.outputW=w; perf_.outputH=h;
    inputCaret_={}; inputBox_={};
    // The first resize is issued before the save session and HUD exist.
    if(game_) shiftMap(0,0);
    cancelPointer();
    hotspots_.clear();
}

void App::injectKey(SDL_Scancode key, SDL_Keymod modifiers,bool repeat) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(window_);
    event.key.scancode = key;
    event.key.key = SDL_GetKeyFromScancode(key, modifiers, false);
    event.key.mod = modifiers;
    event.key.down = true;
    event.key.repeat = repeat;
    SDL_PushEvent(&event);
}

void App::waitForInput() const {
    if(editor_.running()) return;
    if(editor_.expires) {SDL_WaitEventTimeout(nullptr,100);return;}
    // A null event leaves the queue intact for events(). Keep advancing
    // animations and incremental archive searches even without user input.
    const bool animated=world_?world_->animated():motionEnabled() && !lastLayer_ &&
        (home_ || game_->page==Page::Industries ||
         (game_->page==Page::Dashboard && game_->view==View::Office));
    int timeout=(refreshSoon_ || selection_) ? 12 : 1000;
    const bool focused=SDL_GetWindowFlags(window_)&SDL_WINDOW_INPUT_FOCUS;
    if((animated || perf_.warming) && timeout>12) timeout=focused ? 12 : 250;
    if(noticeTime_) {
        const Uint64 elapsed=SDL_GetTicks()-noticeTime_;
        const Uint64 duration=game_->messageIsError()?6000:2400;
        if(elapsed<=duration) timeout=std::min(timeout,int(duration-elapsed+1));
    }
    if(focused && (animated || perf_.warming) && timeout==12 && frameStart_) {
        if(!game_->graphics.target()) return;
        const auto dt=double(SDL_GetTicksNS()-frameStart_)/1e6;
        timeout=std::max(0,int(1000.0/game_->graphics.target()-dt+.45));
    }
    if(world_) timeout=std::min(timeout,world_->nextUpdateMs());
    if(timeout) SDL_WaitEventTimeout(nullptr,timeout);
}

bool App::drawFrame() {
    if(!acceptance_ && !options_.quitAfterFrames &&
       (SDL_GetWindowFlags(window_)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN))) {
        SDL_WaitEventTimeout(nullptr,150);
        return false;
    }
    if(editor_.expires && SDL_GetTicks()>=editor_.expires) restoreWindow();
    if(editor_.running()) return inspectionFrame();
    if(selection_) finishImport();
    if (acceptance_ && !acceptanceDone_) runAcceptanceStep();
#ifdef __APPLE__
    const auto start=options_.benchmarkSeconds?SDL_GetTicksNS():0;
#endif
    frameStart_=SDL_GetTicksNS();
    if(world_) world_->update();
    frame();
    const Uint64 built=SDL_GetTicksNS();
    if (!screenshotPath_.empty()) {
        std::string error;
        if (!renderer_->screenshot(screenshotPath_, error)) {
            std::cerr << "Screenshot failed: " << error << "\n";
            if(acceptance_ || options_.benchmarkSeconds) throw std::runtime_error(error);
            game_->notify("截图失败："+error,true);
        } else {
            std::cout << "Screenshot: " << screenshotPath_ << "\n";
            if(!acceptance_ && !options_.benchmarkSeconds) game_->notify("截图已保存到 "+screenshotPath_);
        }
        screenshotPath_.clear();
    }
    surface_->present();
    const auto submitted=SDL_GetTicksNS();
    perf_.submitTime=float(submitted-built)/1e6f;
    trackFrame((built-frameStart_)/1e6);
#ifdef __APPLE__
    if(options_.benchmarkSeconds) renderTimeNS_=SDL_GetTicksNS()-start;
#endif
    return true;
}

int App::run() {
#ifdef __APPLE__
    // Secondary windows in the stale-save test do not own the menu bar.
    if(!options_.graphicsCheck && !options_.benchmarkSeconds &&
       !SDL_GetBooleanProperty(SDL_GetWindowProperties(window_),gfx::BackgroundProbe,false) &&
       SDL_GetCurrentVideoDriver() &&
       SDL_strcmp(SDL_GetCurrentVideoDriver(),"cocoa")==0)
        desktop_.reset(new MacDesktop(*this));
    if(acceptance_ && desktop_) desktop_->check();
#endif
    if(world_ && world_->checking) return world_->check();
    if(options_.graphicsCheck) return graphicsCheck();
#ifdef __APPLE__
    if(options_.benchmarkSeconds) return benchmark();
#endif
    bool quit = false;
    int frames = 0;
    while (!quit) {
        if(!(SDL_GetWindowFlags(window_)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN)))
            surface_->beforeInput();
        events(quit);
        if (quit || quitting_) break;
        if(!drawFrame()) continue;
        if (options_.quitAfterFrames > 0 && ++frames >= options_.quitAfterFrames) {
            if (options_.expectedWeek > 0 && (!game_->loaded() || game_->state().week != options_.expectedWeek)) throw std::runtime_error("进程重启后的周次不符合预期");
            if (options_.checkCash && (!game_->loaded() || game_->desk().cash != options_.expectedCash)) throw std::runtime_error("进程重启后的现金不符合预期");
            if(world_) std::cout << world_->resumeStatus() << "\n";
            else std::cout << "Resume check: week=" << (game_->loaded() ? game_->state().week : 0) << " cash=" << (game_->loaded() ? game_->desk().cash : 0) << "\n";
            quit = true;
        }
        if (acceptanceDone_) quit = true;
        // Only the interactive loop owns the event queue. A second window
        // drawn during acceptance must not wait on the first window's input.
        if(!quit && !acceptance_ && !options_.quitAfterFrames) waitForInput();
    }
    if(acceptance_ && !acceptanceDone_) throw std::runtime_error("验收在完成前中断");
    if(frames<options_.quitAfterFrames) throw std::runtime_error("重启检查在完成前中断");
    return 0;
}

void App::selectCompany(int id) {
    const auto* c=game_->company(id);
    if(!c) return;
    game_->selectedCompany=id;
    policy_=c->policy;
    game_->resourceUnit=0;
    if(group::stake(game_->state(),id)<100) groupSector_=c->sector;
    scroll_=0; focus_=-1;
    dialog_=Dialog::None;
}

void App::navigate(Page page,int tab) {
    game_->page=page;
    if(page==Page::Orders) orderTab_=tab;
    if(page==Page::Manager) managerTab_=tab;
    if(page==Page::Group) groupTab_=tab;
    if(page==Page::Finance) financeTab_=tab;
    if(page==Page::Reports) reportTab_=tab;
    dialog_=Dialog::None;
    focus_=-1; scroll_=0;
}
void App::setView(View view) {
    if(game_->view!=view) game_->setView(view);
    navigate(Page::Dashboard);
}
void App::setScale() {
    game_->setTextScale(big()?100:150);
    renderer_->setTextScale(game_->textScale);
    scroll_=modalScroll_=0; focus_=-1;
}
void App::showDialog(Dialog which) {
    if(dialog_==Dialog::Settings && which!=Dialog::Settings) {
        if(editor_.expires) restoreWindow();
        editor_.end();
    }
    if(which==Dialog::Settings && dialog_!=which) {
        editor_={};editor_.draft=game_->graphics;
    }
    dialog_=which; modalScroll_=0; focus_=-1;
    if(which==Dialog::Slots) scanSlots();
}

void App::previewCommand(const std::string& verb,const std::string& arg,Money amount) {
    group::Command command;
    command.verb=verb; command.arg=arg; command.amount=amount;
    command.company=game_->selectedCompany;
    game_->preview(command);
}
void App::confirm() {
    if(!game_->pending() || !game_->pending()->effects().allowed) return;
    const auto cmd=game_->pending()->command();
    const auto risk=game_->previewRisk();
    const auto title=verbName(cmd);
    const auto id=game_->state().nextContract;
    std::string err;
    if(!game_->commit(err)) return;
    policy_=game_->company(game_->selectedCompany)->policy;
    if(cmd.verb=="order") {
        selectedContract_=id;
        game_->notify("已签合同 #"+std::to_string(id)+"    ·    已自动保存");
        if(game_->page==Page::Orders) navigate(Page::Orders,1);
    } else if((cmd.verb=="expand" || cmd.verb=="acquire" || cmd.verb=="invest") && risk.company) {
        selectCompany(risk.company);
        amount_=risk.shortfall;
        navigate(Page::Finance);
        game_->notify("已完成交易，请在结算前补足 "+cash(amount_)+" 的预计资金缺口",true);
    } else if(cmd.verb=="sandbox" || cmd.verb=="developer") {
        navigate(Page::Sandbox);
        game_->notify("已进入"+modeName(game_->state().mode)+"，保留全部经营记录");
    } else {
        game_->notify(title+"已完成    ·    已自动保存");
    }
}
void App::settle() {
    // A callback retained from a previous frame cannot confirm a second week.
    if(dialog_!=Dialog::Settle || game_->pending() || input_!=Input::None) return;
    std::string error;
    if(!game_->settle(error)) return;
    navigate(Page::Reports);
    if(game_->state().ended) showDialog(Dialog::Result);
}
void App::scroll(int delta) {
    if(lastLayer_>0) modalScroll_=std::max(0,std::min(maxModalScroll_,modalScroll_+delta));
    else scroll_=std::max(0,std::min(maxScroll_,scroll_+delta));
}
void App::cancelPointer() {
    pressedControl_=-1;
    pressedName_.clear();
    resizingBook_=panning_=dragged_=track_.dragging=false;
}

void App::trackScroll(float y) {
    if(track_.max<=0 || track_.thumb>=track_.hit.h) return;
    const float fraction=(y-track_.hit.y-track_.grab)/(track_.hit.h-track_.thumb);
    const int next=int(std::lround(std::max(0.f,std::min(1.f,fraction))*track_.max));
    scroll(next-(lastLayer_>0?modalScroll_:scroll_));
}

void App::focusControl(int index) {
    focus_=index;
    if(index<0 || index>=int(hotspots_.size()) || !hotspots_[index].scrollable) return;
    const auto& rect=hotspots_[index].rect;
    if(rect.y<clipTop_) scroll(int(std::floor(rect.y-clipTop_-8)));
    else if(rect.y+rect.h>clipBottom_) scroll(int(std::ceil(rect.y+rect.h-clipBottom_+8)));
}

void App::stepFocus(int direction) {
    const int count=int(hotspots_.size());
    int index=focus_<0 && direction<0?0:focus_;
    for(int n=0;n<count;++n) {
        index=(index+count+direction)%count;
        if(!hotspots_[index].disabled) { focusControl(index);return; }
    }
    focus_=-1;
}

bool App::focusNeighbor(SDL_Scancode key) {
    if(focus_<0 || focus_>=int(hotspots_.size())) return false;
    const bool horizontal=key==SDL_SCANCODE_LEFT || key==SDL_SCANCODE_RIGHT;
    if(!horizontal && key!=SDL_SCANCODE_UP && key!=SDL_SCANCODE_DOWN) return false;
    const int sign=key==SDL_SCANCODE_UP || key==SDL_SCANCODE_LEFT?-1:1;
    const auto& origin=hotspots_[focus_].rect;
    float best=1e9f;
    int next=-1;
    for(int i=0;i<int(hotspots_.size());++i) {
        const auto& item=hotspots_[i];
        if(i==focus_ || item.disabled) continue;
        const auto& r=item.rect;
        const float dx=r.x-origin.x+(r.w-origin.w)*.5f,dy=r.y-origin.y+(r.h-origin.h)*.5f;
        const float forward=sign*(horizontal?dx:dy);
        if(forward<2) continue;
        // Favor adjacent cells of the same row/column, even for unequal widths.
        const float distance=std::abs(horizontal?dy:dx);
        const float extents=(horizontal?r.h+origin.h:r.w+origin.w)*.5f;
        const bool aligned=distance<extents-1;
        const float score=(aligned?0.f:W()+H())+forward+distance*.5f+3*std::max(0.f,distance-extents);
        if(score<best) {best=score;next=i;}
    }
    if(next>=0) focusControl(next);
    return true;
}

void App::press(int index) {
    if(index<0 || index>=int(hotspots_.size()) || hotspots_[index].disabled) return;
    auto action=hotspots_[index].action;
    const bool remember=index==focus_ && lastLayer_==0;
    if(remember) returnFocus_={index,hotspots_[index].label,game_->page,game_->view,home_};
    hotspots_.clear();
    cancelPointer();
    focus_=-1;
    if(action) action();
    if(remember && dialog_==Dialog::None && input_==Input::None && !game_->pending())
        returnFocus_={};
}

void App::events(bool& quit) {
    auto controlAtMouse=[this] {
        const Point p{mouseX_,mouseY_};
        int object=-1;
        for(int i=int(hotspots_.size())-1;i>=0;--i) {
            const auto& h=hotspots_[i];
            if(h.scrollable && (mouseY_<clipTop_ || mouseY_>=clipBottom_)) continue;
            // All drawn buttons and labels sit above the scenery. Among
            // buildings use the nearest visible facade in draw order.
            if(SDL_PointInRectFloat(&p,&h.rect)) return i;
            if(object<0 && mouseX_<mapWidth() && mouseY_>=top() && mouseY_<bottom() && h.overObject(p)) object=i;
        }
        return object;
    };
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
#ifdef __APPLE__
        if(desktop_ && desktop_->dispatch(e)) continue;
#endif
        // Acceptance may have a second window on the same save.
        auto* target=SDL_GetWindowFromEvent(&e);
        if(target && target!=window_) continue;
        if(e.type==SDL_EVENT_QUIT || e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) { quit=true; return; }
        else if(e.type==SDL_EVENT_RENDER_DEVICE_RESET) renderer_->resetTextures();
        else if(e.type==SDL_EVENT_RENDER_DEVICE_LOST) throw std::runtime_error("图形设备已失去连接，请重新启动。");
        else if(e.type==SDL_EVENT_WINDOW_RESIZED || e.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                e.type==SDL_EVENT_WINDOW_DISPLAY_CHANGED || e.type==SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
                e.type==SDL_EVENT_WINDOW_RESTORED || e.type==SDL_EVENT_DID_ENTER_FOREGROUND) {
            int w=0,h=0;
            SDL_GetWindowSize(window_,&w,&h);
            updateLayout(w,h);
            if(editor_.running()) {editor_.end();editor_.message="窗口尺寸有变，请重新采样。";}
        } else if(editor_.running()) {
            if(e.type==SDL_EVENT_KEY_DOWN && e.key.scancode==SDL_SCANCODE_ESCAPE) cancelEditorStep();
        } else if(options_.benchmarkSeconds) {
            if(e.type==SDL_EVENT_KEY_DOWN && e.key.scancode==SDL_SCANCODE_ESCAPE) quit=true;
        } else if(e.type==SDL_EVENT_KEY_DOWN && (!e.key.repeat || input_!=Input::None)) {
#ifdef __APPLE__
            // Cocoa sends SDL the raw key before dispatching its menu equivalent.
            // Keep command-arrows in the text editor and allow synthetic test keys.
            if(desktop_ && (e.key.mod&SDL_KMOD_GUI) && !(acceptance_ && !e.key.which) &&
               e.key.scancode!=SDL_SCANCODE_LEFT && e.key.scancode!=SDL_SCANCODE_RIGHT) continue;
#endif
            const auto oldPage=game_->page;
            const auto oldView=game_->view;
            const auto oldPlace=map_.where;
            const auto oldDialog=dialog_;
            const auto oldInput=input_;
            const bool pending=bool(game_->pending());
            cancelPointer();
            key(e.key);
            // A following mouse event in the same pump must not activate a
            // control behind a new modal, or a room that has just closed.
            if(oldPage!=game_->page || oldView!=game_->view || oldPlace!=map_.where ||
               oldDialog!=dialog_ || oldInput!=input_ || pending!=bool(game_->pending())) {
                hotspots_.clear();panning_=false;focus_=-1;
            }
        }
        else if(e.type==SDL_EVENT_TEXT_INPUT && input_!=Input::None) {
            editing_.clear();
            type(e.text.text);
        } else if(e.type==SDL_EVENT_TEXT_EDITING && input_!=Input::None) {
            editing_=e.edit.text?e.edit.text:"";
            compositionStart_=e.edit.start;
        } else if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST || e.type==SDL_EVENT_WINDOW_MINIMIZED ||
                  e.type==SDL_EVENT_WINDOW_HIDDEN || e.type==SDL_EVENT_WINDOW_OCCLUDED ||
                  e.type==SDL_EVENT_WILL_ENTER_BACKGROUND) {
            editor_.drag=false;
            if(world_) world_->pause();
            cancelPointer();
            focus_=-1;
            if(input_!=Input::None) {
                SDL_ClearComposition(window_);
                editing_.clear();
                inputCaret_={};
            }
        } else if(e.type==SDL_EVENT_WINDOW_FOCUS_GAINED && input_!=Input::None) {
            inputCaret_={};
            if(!SDL_TextInputActive(window_) && !SDL_StartTextInput(window_)) inputError_=SDL_GetError();
        } else if(e.type==SDL_EVENT_MOUSE_MOTION) {
            if(!surface_->convert(&e)) continue;
            if(track_.dragging) {
                mouseX_=e.motion.x; mouseY_=e.motion.y;
                trackScroll(mouseY_);
                continue;
            }
            if(editor_.drag) {
                const auto box=editor_.image;
                editor_.split=std::max(.01f,std::min(.99f,(e.motion.x-box.x)/box.w));
                mouseX_=e.motion.x;mouseY_=e.motion.y;continue;
            }
            if(resizingBook_ && onMap()) {resizeBook(e.motion.x);continue;}
            if(panning_ && onMap()) {
                if(std::hypot(e.motion.x-downX_,e.motion.y-downY_)>5) dragged_=true;
                if(dragged_) shiftMap(e.motion.x-mouseX_,e.motion.y-mouseY_);
            }
            mouseX_=e.motion.x; mouseY_=e.motion.y;
        } else if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT) {
            if(!surface_->convert(&e)) continue;
            mouseX_=e.button.x; mouseY_=e.button.y;
            focus_=-1;
            cancelPointer();
            const Point pointer{mouseX_,mouseY_};
            if(input_!=Input::None && SDL_PointInRectFloat(&pointer,&inputBox_)) {
                if(editing_.empty()) placeCaret(mouseX_,e.button.clicks>=2);
                continue;
            }
            if(track_.max>0 && SDL_PointInRectFloat(&pointer,&track_.hit)) {
                track_.dragging=true;
                const float offset=mouseY_-track_.top;
                track_.grab=offset>=0 && offset<track_.thumb?offset:track_.thumb*.5f;
                trackScroll(mouseY_);
                continue;
            }
            if(editor_.stage==gfx::DisplayEditor::Stage::Inspect) {
                const Point p{mouseX_,mouseY_};
                if(SDL_PointInRectFloat(&p,&editor_.image)) {
                    editor_.drag=true;
                    editor_.split=std::max(.01f,std::min(.99f,(mouseX_-editor_.image.x)/editor_.image.w));
                    continue;
                }
            }
            int hit=controlAtMouse();
            if(onMap() && bookWidth() && std::abs(mouseX_-mapWidth())<8 && mouseY_>=top() && mouseY_<bottom()) {
                resizingBook_=true;
                continue;
            }
            if(onMap() && mouseX_<mapWidth() && mouseY_>=top() && mouseY_<bottom()) {
                downX_=mouseX_;downY_=mouseY_;panning_=true;dragged_=false;
                pressedName_=hit<0?std::string{}:hotspots_[hit].label;
            } else if(hit>=0 && !hotspots_[hit].disabled) {
                // Never commit on pointer-down. Recheck identity AND geometry
                // after any redraw. Dragging off a control cancels the action.
                pressedControl_=hit;
                pressedName_=hotspots_[hit].label;
                pressedRect_=hotspots_[hit].rect;
            }
        } else if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT && editor_.drag) {
            editor_.drag=false;
        } else if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT && track_.dragging) {
            if(surface_->convert(&e)) trackScroll(e.button.y);
            cancelPointer();
        } else if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT && pressedControl_>=0) {
            int hit=-1;
            if(surface_->convert(&e)) {
                mouseX_=e.button.x; mouseY_=e.button.y;
                hit=controlAtMouse();
            }
            const bool valid=hit==pressedControl_ && hotspots_[hit].label==pressedName_ &&
                SDL_RectsEqualFloat(&pressedRect_,&hotspots_[hit].rect);
            cancelPointer();
            if(valid) press(hit);
        } else if(e.type==SDL_EVENT_MOUSE_BUTTON_UP && e.button.button==SDL_BUTTON_LEFT && (panning_ || resizingBook_)) {
            if(resizingBook_) {resizingBook_=false;game_->storeDisplay();continue;}
            panning_=false;
            if(!surface_->convert(&e)) continue;
            mouseX_=e.button.x; mouseY_=e.button.y;
            int hit=controlAtMouse();
            if(!dragged_ && hit>=0 && onMap() && pressedName_==hotspots_[hit].label) press(hit);
        } else if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_RIGHT && onMap()) {
            leavePlace();hotspots_.clear();
        } else if(e.type==SDL_EVENT_MOUSE_WHEEL) {
            cancelPointer();
            focus_=-1;
            const float delta=e.wheel.y*(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1);
            if(input_==Input::Find) {
                if(delta && editing_.empty()) moveResult(delta<0?1:-1);
                continue;
            }
            if(editor_.stage==gfx::DisplayEditor::Stage::Inspect) {
                changeZoom(delta>0?1.5f:1.f/1.5f);continue;
            }
            if(onMap()) {
                float x=0,y=0;
                if(!surface_->fromWindow(e.wheel.mouse_x,e.wheel.mouse_y,&x,&y)) continue;
                if(x>mapWidth()) continue;
                if(y<top() || y>=bottom()) {x=mapWidth()/2; y=(top()+bottom())/2;}
                zoom(delta*.15f,x,y);
            } else scroll(int(std::round(-delta*64)));
        }
    }
}

void App::key(const SDL_KeyboardEvent& e) {
    const auto k=e.scancode;
    const bool alt=(e.mod&SDL_KMOD_ALT)!=0;
    if(k==SDL_SCANCODE_K && !alt && (e.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))) {
        if(input_==Input::Find && editing_.empty()) cancelInput();
        else openFinder();
        return;
    }
#ifdef __APPLE__
    if(input_==Input::None && (e.mod&SDL_KMOD_GUI)) {
        if(k==SDL_SCANCODE_COMMA && !game_->pending() && dialog_==Dialog::None) showDialog(Dialog::Settings);
        else if(k==SDL_SCANCODE_S && (e.mod&SDL_KMOD_SHIFT)) capture("manual-screenshot");
        else if(k==SDL_SCANCODE_W || k==SDL_SCANCODE_Q) quitting_=true;
        return; // System shortcuts must not type into the game or activate map keys.
    }
#endif
    if(k==SDL_SCANCODE_F11 && (e.mod&SDL_KMOD_CTRL)) {stats_=!stats_;return;}
    if(k==SDL_SCANCODE_F11) {capture("manual-screenshot");return;}
    if(dialog_==Dialog::Settings) {
        if(k==SDL_SCANCODE_ESCAPE && (editor_.stage!=gfx::DisplayEditor::Stage::Idle ||
           editor_.warn || editor_.replacing || editor_.expires)) {cancelEditorStep();return;}
        if(editor_.stage==gfx::DisplayEditor::Stage::Inspect) {
            if(k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT) {
                editor_.split=std::min(.99f,std::max(.01f,editor_.split+(k==SDL_SCANCODE_LEFT?-.05f:.05f)));return;
            }
            if(k==SDL_SCANCODE_MINUS || k==SDL_SCANCODE_EQUALS) {changeZoom(k==SDL_SCANCODE_MINUS?.5f:2);return;}
        }
        if(editor_.expires && alt) return;
    }
    if(alt && k==SDL_SCANCODE_RETURN) {
        SDL_SetWindowFullscreen(window_,!(SDL_GetWindowFlags(window_)&SDL_WINDOW_FULLSCREEN));return;
    }
    if(input_!=Input::None) {editKey(e);return;}
    if(k==SDL_SCANCODE_F10) {setScale();return;}
    if(k==SDL_SCANCODE_TAB) { stepFocus((e.mod&SDL_KMOD_SHIFT)?-1:1);return; }
    if(!onMap() && !alt && !(e.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))) {
        if(world_ && dialog_==Dialog::None && world_->overlay() &&
           (k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT)) {world_->key(k);return;}
        if(focusNeighbor(k)) return;
        if(k==SDL_SCANCODE_HOME || k==SDL_SCANCODE_END ||
           k==SDL_SCANCODE_PAGEUP || k==SDL_SCANCODE_PAGEDOWN) {
            const int page=std::max(64,int(clipBottom_-clipTop_)-36);
            const int limit=lastLayer_>0?maxModalScroll_:maxScroll_;
            scroll(k==SDL_SCANCODE_HOME?-limit:k==SDL_SCANCODE_END?limit:k==SDL_SCANCODE_PAGEUP?-page:page);
            focus_=-1;
            return;
        }
    }
    if((k==SDL_SCANCODE_RETURN || k==SDL_SCANCODE_KP_ENTER || k==SDL_SCANCODE_SPACE) && focus_>=0) {
        press(focus_);return;
    }
    if(world_ && dialog_==Dialog::None) {world_->key(k);return;}
    if(k==SDL_SCANCODE_ESCAPE) {
        if(game_->pending()) game_->cancel();
        else if(dialog_!=Dialog::None) showDialog(Dialog::None);
        else if(home_) showDialog(Dialog::Exit);
        else if(game_->page==Page::Industries) goHome();
        else if(game_->page!=Page::Dashboard) navigate(Page::Dashboard);
        else if(game_->view==View::Office) leavePlace();
        else showDialog(Dialog::Pause);
        return;
    }
    if(dialog_!=Dialog::None) return;
    if(k==SDL_SCANCODE_F12 && !game_->pending()) {showDialog(Dialog::Help);return;}
    if(home_ || game_->page==Page::Industries || !game_->loaded()) {
        if(k==SDL_SCANCODE_F1) showDialog(Dialog::Help);
        return;
    }
    if(k==SDL_SCANCODE_F1 || k==SDL_SCANCODE_F2) {
        if(k==SDL_SCANCODE_F1 && !game_->pending() && game_->view==View::Office && game_->page==Page::Dashboard) place(Place::Campus);
        else setView(k==SDL_SCANCODE_F1?View::Office:View::Terminal);
        return;
    }
    if(alt && k==SDL_SCANCODE_C && game_->pending()) {confirm();return;}
    if(alt && k==SDL_SCANCODE_X && game_->pending()) {game_->cancel();return;}
    if(alt && k==SDL_SCANCODE_Q && game_->hasLastCommand()) {
        std::string error; game_->requote(error);return;
    }
    if(game_->pending()) return;
    if(k==SDL_SCANCODE_B && onMap()) { if(haveSpace_) { game_->graphics.panels=!game_->graphics.panels;game_->storeDisplay();centerMap(); } else showDialog(Dialog::Journal);return; }
    if(!alt && !(e.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI))) {
        if(k==SDL_SCANCODE_M) {place(Place::World);return;}
        if(k==SDL_SCANCODE_C) {place(Place::City);return;}
        if(k==SDL_SCANCODE_O) {place(Place::Desk);return;}
        if(k==SDL_SCANCODE_H) {place(Place::Campus);return;}
        if(onMap()) {
            if(k==SDL_SCANCODE_V) {game_->setLabels(!game_->labels);return;}
            if(k>=SDL_SCANCODE_1 && k<=SDL_SCANCODE_8) {visit(int(k)-int(SDL_SCANCODE_1));return;}
            if(k==SDL_SCANCODE_0) centerMap();
            if(k==SDL_SCANCODE_EQUALS || k==SDL_SCANCODE_KP_PLUS) zoom(.22f,mapWidth()/2,(top()+bottom())/2);
            if(k==SDL_SCANCODE_MINUS || k==SDL_SCANCODE_KP_MINUS) zoom(-.22f,mapWidth()/2,(top()+bottom())/2);
            if(k==SDL_SCANCODE_LEFT) shiftMap(98,0);
            if(k==SDL_SCANCODE_RIGHT) shiftMap(-98,0);
            if(k==SDL_SCANCODE_UP) shiftMap(0,90);
            if(k==SDL_SCANCODE_DOWN) shiftMap(0,-90);
        }
    }
    if(k==SDL_SCANCODE_F3) navigate(Page::Manager);
    else if(k==SDL_SCANCODE_F4) navigate(Page::Group);
    else if(k==SDL_SCANCODE_F5) navigate(Page::Reports);
    else if(k==SDL_SCANCODE_F6) navigate(Page::Sandbox);
    else if(k==SDL_SCANCODE_F7) navigate(Page::Orders);
    else if(k==SDL_SCANCODE_F8) navigate(Page::Finance);
    else if(k==SDL_SCANCODE_F9) showDialog(game_->state().ended?Dialog::Result:Dialog::Settle);
    else if(alt && k==SDL_SCANCODE_S) game_->previewOrder("standard");
    else if(alt && k==SDL_SCANCODE_R) game_->previewOrder("rush");
}

void App::activateInput(Input target,const std::string& value) {
#ifdef __APPLE__
    undo_.clear();redo_.clear();
#endif
    input_=target; inputValue_=value; cursor_=value.size();
    inputError_.clear(); editing_.clear(); selectAll_=!value.empty(); focus_=-1;
    inputCaret_={}; inputBox_={}; inputScroll_=0;
    if(!SDL_StartTextInput(window_)) inputError_=SDL_GetError();
}

void App::positionIME(float x,float top,float bottom) {
    // SDL 3.2 Cocoa positions candidates from the rectangle itself. A caret-sized
    // rectangle also works on backends that add the cursor offset to rect.x.
    float left=0,y=0,right=0,end=0;
    if(!surface_->toWindow(x,top,&left,&y) ||
       !surface_->toWindow(x+2,bottom,&right,&end)) {
        inputError_=SDL_GetError();
        return;
    }
    const SDL_Rect rect={int(std::round(left)),int(std::round(y)),
                         std::max(1,int(std::round(right-left))),std::max(1,int(std::round(end-y)))};
    if(SDL_RectsEqual(&inputCaret_,&rect)) return;
    if(SDL_SetTextInputArea(window_,&rect,0)) inputCaret_=rect;
    else inputError_=SDL_GetError();
}

void App::cancelInput() {
#ifdef __APPLE__
    undo_.clear();redo_.clear();
#endif
    if(input_!=Input::None && window_) SDL_StopTextInput(window_);
    input_=Input::None; inputValue_.clear(); inputError_.clear(); editing_.clear();
    cursor_=0; selectAll_=false; focus_=-1; inputBox_={};
}

size_t App::textOffset(const std::string& line,float x) const {
    if(x<=0 || line.empty()) return 0;
    // Keep positions as UTF-8 byte offsets. Compare shaped prefix widths,
    // including proportional Latin, rather than assuming a fixed cell size.
    std::vector<size_t> stops{0};
    for(size_t i=1;i<line.size();++i)
        if((line[i]&0xc0)!=0x80) stops.push_back(i);
    stops.push_back(line.size());
    const auto width=[&](size_t i) {
        return renderer_->measure(line.substr(0,stops[i]),18).width;
    };
    size_t lo=0,hi=stops.size()-1;
    while(hi-lo>1) {
        const size_t mid=(lo+hi)/2;
        if(width(mid)<=x) lo=mid;
        else hi=mid;
    }
    return stops[x*2<width(lo)+width(hi)?lo:hi];
}

void App::placeCaret(float x,bool all) {
    selectAll_=all && !inputValue_.empty();
    cursor_=all?inputValue_.size():textOffset(inputValue_,x-inputOrigin_);
}

void App::type(const std::string& str) {
    if(str.empty()) return;
    if(str.find_first_of("\r\n\t")!=std::string::npos || (selectAll_?0:inputValue_.size())+str.size()>512) {
        inputError_="请使用较短的单行文本";
        return;
    }
#ifdef __APPLE__
    rememberEdit();
#endif
    if(selectAll_) { cursor_=0; inputValue_.clear(); selectAll_=false; }
    inputValue_.insert(cursor_,str);
    cursor_+=str.size();
    inputError_.clear();
}

void App::editKey(const SDL_KeyboardEvent& e) {
    if(!editing_.empty()) return; // IME owns its candidate selection.
    auto k=e.scancode;
    if(input_==Input::Find) {
        if(k==SDL_SCANCODE_UP || k==SDL_SCANCODE_DOWN || k==SDL_SCANCODE_TAB ||
           k==SDL_SCANCODE_PAGEUP || k==SDL_SCANCODE_PAGEDOWN) {
            moveResult(k==SDL_SCANCODE_PAGEUP?-5:k==SDL_SCANCODE_PAGEDOWN?5:
                       k==SDL_SCANCODE_UP || (k==SDL_SCANCODE_TAB && (e.mod&SDL_KMOD_SHIFT))?-1:1);
            return;
        }
    }
    if(e.repeat && k!=SDL_SCANCODE_LEFT && k!=SDL_SCANCODE_RIGHT &&
       k!=SDL_SCANCODE_BACKSPACE && k!=SDL_SCANCODE_DELETE) return;
    if(k==SDL_SCANCODE_ESCAPE) {cancelInput();return;}
    if(k==SDL_SCANCODE_RETURN || k==SDL_SCANCODE_KP_ENTER) {commitInput();return;}
    if(e.mod&(SDL_KMOD_CTRL|SDL_KMOD_GUI)) {
        if(k==SDL_SCANCODE_A) { selectAll_=true; cursor_=inputValue_.size(); }
        if((k==SDL_SCANCODE_C || k==SDL_SCANCODE_X) && selectAll_) {
            if(!writeClipboard_(inputValue_.c_str())) inputError_=SDL_GetError();
            else if(k==SDL_SCANCODE_X) {
#ifdef __APPLE__
                rememberEdit();
#endif
                inputValue_.clear(); cursor_=0; selectAll_=false;
            }
        }
        if(k==SDL_SCANCODE_LEFT || k==SDL_SCANCODE_RIGHT) {
            cursor_=k==SDL_SCANCODE_LEFT?0:inputValue_.size();selectAll_=false;
        }
        if(k==SDL_SCANCODE_V) {
            std::unique_ptr<char,decltype(&SDL_free)> data(readClipboard_(),SDL_free);
            if(data) type(data.get());
            else inputError_=SDL_GetError();
        }
        return;
    }
    size_t left=cursor_,right=cursor_;
    if(left) { --left; while(left && (inputValue_[left]&0xc0)==0x80) --left; }
    if(right<inputValue_.size()) {
        ++right;
        while(right<inputValue_.size() && (inputValue_[right]&0xc0)==0x80) ++right;
    }
    if(k==SDL_SCANCODE_LEFT) cursor_=selectAll_?0:left;
    else if(k==SDL_SCANCODE_RIGHT) cursor_=selectAll_?inputValue_.size():right;
    else if(k==SDL_SCANCODE_HOME) cursor_=0;
    else if(k==SDL_SCANCODE_END) cursor_=inputValue_.size();
    else if(k==SDL_SCANCODE_BACKSPACE || k==SDL_SCANCODE_DELETE) {
#ifdef __APPLE__
        if(selectAll_ || (k==SDL_SCANCODE_BACKSPACE?left<cursor_:right>cursor_)) rememberEdit();
#endif
        if(selectAll_) {inputValue_.clear();cursor_=0;}
        else if(k==SDL_SCANCODE_BACKSPACE) {inputValue_.erase(left,cursor_-left);cursor_=left;}
        else inputValue_.erase(cursor_,right-cursor_);
    } else return;
    selectAll_=false; inputError_.clear();
}

void App::commitInput() {
    if(!editing_.empty()) return;
    if(input_==Input::WorldText && world_) {world_->finishInput();return;}
    if(input_==Input::Find) {visitResult(resultIndex_);return;}
    const auto& v=inputValue_;
    if(input_==Input::Alias) {
        if(!game_->setCompanyName(game_->selectedCompany,v)) {inputError_=game_->message();return;}
    } else if(input_==Input::Founder) {
        if(!group::validCompanyName(v)) {inputError_="请使用单行名称，最长 384 个 UTF-8 字节";return;}
        founder_=v;
    } else if(input_==Input::Branch || input_==Input::Compare || input_==Input::NewSlot) {
        if(!validSlot(v)) {inputError_="存档名限 1 至 48 个英文字母、数字、连字符或下划线";return;}
        if(input_==Input::Branch) branchSlot_=v;
        if(input_==Input::Compare) {comparisonSlot_=v;comparisonPath_.clear();}
        if(input_==Input::NewSlot) {
            if(exists(game_->branchPath(v))) {inputError_="此存档已存在，请换一个名称";return;}
            newSlot_=v;
        }
    } else {
        Money number=0;
        if(!parseInteger(v,number)) {inputError_="请填写有效整数";return;}
        auto bounded=[&](int& dst,int lo,int hi) {
            if(number<lo || number>hi) inputError_="可填范围为 "+std::to_string(lo)+" 至 "+std::to_string(hi);
            else dst=int(number);
        };
        inputError_.clear();
        switch(input_) {
        case Input::Price: bounded(game_->terms.price,60,150);break;
        case Input::Advance: bounded(game_->terms.advance,0,80);break;
        case Input::Delivery: bounded(game_->terms.delivery,0,4);break;
        case Input::Units: bounded(game_->terms.units,1,10);break;
        case Input::Priority: bounded(policy_.priority,0,100);break;
        case Input::Capacity: bounded(policy_.capacity,0,100);break;
        case Input::Lots: bounded(lots_,1,10000);break;
        case Input::Amount: amount_=number;break;
        default:
            if(number<0) inputError_="金额不能小于零";
            else if(input_==Input::PolicyLimit) policy_.limit=number;
            else if(input_==Input::PolicyReserve) policy_.reserve=number;
            break;
        }
        if(!inputError_.empty()) return;
    }
    cancelInput();
}

} // namespace gui
