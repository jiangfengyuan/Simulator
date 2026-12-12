#include "app.hpp"

#include "sim.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace gui {
namespace {
const SDL_Color Ink = rgb(31, 45, 57);
const SDL_Color Muted = rgb(92, 108, 116);
const SDL_Color Paper = rgb(249, 248, 243);
const SDL_Color White = rgb(255, 255, 255);
const SDL_Color Teal = rgb(25, 126, 119);
const SDL_Color TealDark = rgb(20, 91, 88);
const SDL_Color Gold = rgb(224, 166, 66);
const SDL_Color Line = rgb(205, 213, 211);
const SDL_Color Warn = rgb(172, 66, 53);
const SDL_Color Blue = rgb(54, 97, 139);

bool exists(const std::string& path) {
    std::ifstream input(path.c_str(), std::ios::binary);
    return input.good();
}

int number(const std::string& value, int fallback) {
    try {
        std::size_t used = 0;
        const int result = std::stoi(value, &used);
        return used == value.size() ? result : fallback;
    } catch (const std::exception&) {
        return fallback;
    }
}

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
    if (command.verb == "resource") return "现款补货";
    if (command.verb == "credit-resource") return "赊购资源";
    if (command.verb == "borrow") return "借款";
    if (command.verb == "repay") return "还款";
    if (command.verb == "fund") return "总部拨款";
    if (command.verb == "budget") return "业务周预算";
    if (command.verb == "dividend") return "子公司分红";
    return command.verb;
}
}

std::string formatMoney(group::Money value) {
    const bool negative = value < 0;
    unsigned long long number = negative ? static_cast<unsigned long long>(-(value + 1)) + 1 : static_cast<unsigned long long>(value);
    std::string digits = std::to_string(number);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
    return std::string(negative ? "-" : "") + digits + " 元";
}

std::string orgName(group::Org org) {
    if (org == group::Org::Pool) return "资金池成员 · 独立法人";
    if (org == group::Org::Division) return "已并入总部 · 事业部";
    return "独立经营";
}

std::string modeName(sim::Mode mode) {
    if (mode == sim::Mode::Developer) return "开发沙盒";
    if (mode == sim::Mode::Sandbox) return "普通沙盒";
    return "26 周挑战";
}

App::App() = default;

App::~App() {
    if (input_ != Input::None && window_) SDL_StopTextInput(window_);
    renderer_.reset();
    if (sdlRenderer_) SDL_DestroyRenderer(sdlRenderer_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
}

bool App::initialize(const Options& options, std::string& error) {
    options_ = options;
    width_ = options.width;
    height_ = options.height;
    if (options.demo) {
        error = "本构建没有演示适配器；请省略 --demo 使用真实经营存档。";
        return false;
    }
    SDL_SetAppMetadata("Simulator", SIMULATOR_VERSION, "com.jiangfengyuan.Simulator");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        error = std::string("SDL3 视频初始化失败：") + SDL_GetError();
        return false;
    }
    window_ = SDL_CreateWindow("Simulator · 企业经营", width_, height_, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window_) {
        error = std::string("创建原生窗口失败：") + SDL_GetError();
        return false;
    }
    SDL_SetWindowMinimumSize(window_, 720, 480);
#ifdef _WIN32
    const char* backend = "direct3d12";
#elif defined(__APPLE__)
    const char* backend = "metal";
#else
    const char* backend = nullptr;
#endif
    sdlRenderer_ = SDL_CreateRenderer(window_, backend);
    if (!sdlRenderer_) {
        error = std::string("创建渲染器失败（指定后端 ") + (backend ? backend : "默认") + "）：" + SDL_GetError();
        return false;
    }
    backend_ = SDL_GetRendererName(sdlRenderer_) ? SDL_GetRendererName(sdlRenderer_) : "未知";
    SDL_SetRenderVSync(sdlRenderer_, 1);
    SDL_SetRenderDrawBlendMode(sdlRenderer_, SDL_BLENDMODE_BLEND);
    const char* base = SDL_GetBasePath();
    const std::string assets = std::string(base ? base : "") + "assets";
    renderer_.reset(new Renderer(sdlRenderer_, assets, options.textScale));
    if (!renderer_->ready()) {
        error = renderer_->error();
        return false;
    }
    updateLayout(width_,height_);
    if (options.acceptance) SDL_CreateDirectory(options.outputDirectory.c_str());
    game_.reset(new Game(options));
    renderer_->setTextScale(game_->textScale);
    if (options.acceptance) {
        if(!game_->create(options.start,error)) return false; // exclusively create a disposable slot
    } else if (exists(game_->savePath())) {
        if(!game_->open(error)) return false;
    } else if (!options.start.empty()) {
        if(!game_->create(options.start, error)) return false;
    } else {
        game_->notify("选择行业并比较首周资金安排，然后创建新存档");
    }
    if (options.acceptance) {
        acceptance_ = true;
        buildAcceptance();
    }
    if(game_->loaded()) policy_=game_->company(1)->policy;
    std::cout << "Renderer: " << backend_ << "\nSave: " << game_->savePath() << "\n";
    return true;
}

void App::replaceGame(const Options& options) {
    game_.reset(new Game(options));
    policy_ = group::Policy();
    scroll_ = 0;
    focus_ = -1;
    dialog_ = Dialog::None;
    cancelInput();
}

void App::capture(const std::string& name) {
    SDL_CreateDirectory(options_.outputDirectory.c_str());
    screenshotPath_ = options_.outputDirectory + "/" + name + ".bmp";
}

void App::resize(int width, int height) {
    SDL_SetWindowSize(window_, width, height);
    updateLayout(width,height);
}

void App::updateLayout(int width,int height) {
    if(width<=0 || height<=0) return;
    const float factor=std::max(1.f,std::max(1100.f/width,640.f/height));
    width_=static_cast<int>(width*factor+0.5f);
    height_=static_cast<int>(height*factor+0.5f);
    SDL_SetRenderLogicalPresentation(sdlRenderer_,width_,height_,SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

void App::injectKey(SDL_Scancode key, SDL_Keymod modifiers) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID(window_);
    event.key.scancode = key;
    event.key.key = SDL_GetKeyFromScancode(key, modifiers, false);
    event.key.mod = modifiers;
    event.key.down = true;
    SDL_PushEvent(&event);
}

int App::run() {
    bool quit = false;
    int frames = 0;
    while (!quit) {
        events(quit);
        if (quit) break;
        if (acceptance_ && !acceptanceDone_) runAcceptanceStep();
        frame();
        if (!screenshotPath_.empty()) {
            std::string error;
            if (!renderer_->screenshot(screenshotPath_, error)) {
                std::cerr << "Screenshot failed: " << error << "\n";
                return 2;
            }
            std::cout << "Screenshot: " << screenshotPath_ << "\n";
            screenshotPath_.clear();
        }
        SDL_RenderPresent(sdlRenderer_);
        if (options_.quitAfterFrames > 0 && ++frames >= options_.quitAfterFrames) {
            if (options_.expectedWeek > 0 && (!game_->loaded() || game_->state().week != options_.expectedWeek)) throw std::runtime_error("进程重启后的周次不符合预期");
            if (options_.expectedCash >= 0 && (!game_->loaded() || game_->desk().cash != options_.expectedCash)) throw std::runtime_error("进程重启后的现金不符合预期");
            std::cout << "Resume check: week=" << (game_->loaded() ? game_->state().week : 0) << " cash=" << (game_->loaded() ? game_->desk().cash : 0) << "\n";
            quit = true;
        }
        if (acceptanceDone_) quit = true;
        SDL_Delay(16);
    }
    return 0;
}

void App::events(bool& quit) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) quit = true;
        else if (event.type == SDL_EVENT_WINDOW_RESIZED) {
            updateLayout(event.window.data1,event.window.data2);
        } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) key(event.key);
        else if (event.type == SDL_EVENT_TEXT_INPUT && input_ != Input::None) {
            if(inputValue_.size()+std::string(event.text.text).size()<=4096) inputValue_+=event.text.text;
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            SDL_ConvertEventToRenderCoordinates(sdlRenderer_,&event);
            mouseX_ = event.motion.x;
            mouseY_ = event.motion.y;
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
            SDL_ConvertEventToRenderCoordinates(sdlRenderer_,&event);
            mouseX_ = event.button.x;
            mouseY_ = event.button.y;
            if(input_!=Input::None && input_!=Input::Alias) {
                commitInput();
                continue;
            }
            for (int i = static_cast<int>(hotspots_.size()) - 1; i >= 0; --i) {
                if(lastLayer_==0 && i>=firstContent_ && (mouseY_<114 || mouseY_>=height_-40)) continue;
                const auto& hot = hotspots_[static_cast<std::size_t>(i)];
                if (!hot.disabled && mouseX_ >= hot.rect.x && mouseX_ <= hot.rect.x + hot.rect.w && mouseY_ >= hot.rect.y && mouseY_ <= hot.rect.y + hot.rect.h) {
                    focus_ = i;
                    auto action=hot.action;
                    action();
                    hotspots_.clear();
                    break;
                }
            }
        } else if (event.type == SDL_EVENT_MOUSE_WHEEL && lastLayer_==0) {
            scroll_ = std::min(maxScroll_,std::max(0, scroll_ - event.wheel.integer_y * 72));
        }
    }
}

void App::key(const SDL_KeyboardEvent& event) {
    if (input_ != Input::None) {
        if (event.scancode == SDL_SCANCODE_RETURN || event.scancode == SDL_SCANCODE_KP_ENTER) commitInput();
        else if (event.scancode == SDL_SCANCODE_ESCAPE) cancelInput();
        else if (event.scancode == SDL_SCANCODE_BACKSPACE && !inputValue_.empty()) {
            while (!inputValue_.empty() && (static_cast<unsigned char>(inputValue_.back()) & 0xc0) == 0x80) inputValue_.pop_back();
            if (!inputValue_.empty()) inputValue_.pop_back();
        }
        return;
    }
    if (event.scancode == SDL_SCANCODE_TAB && !hotspots_.empty()) {
        const int direction = (event.mod & SDL_KMOD_SHIFT) ? -1 : 1;
        for (int count = 0; count < static_cast<int>(hotspots_.size()); ++count) {
            focus_ = (focus_ + direction + static_cast<int>(hotspots_.size())) % static_cast<int>(hotspots_.size());
            if (!hotspots_[static_cast<std::size_t>(focus_)].disabled) break;
        }
        if(lastLayer_==0 && focus_>=firstContent_) {
            const auto& rect=hotspots_[static_cast<size_t>(focus_)].rect;
            if(rect.y<114) scroll_=std::max(0,scroll_+static_cast<int>(rect.y)-120);
            if(rect.y+rect.h>height_-40) scroll_=std::min(maxScroll_,scroll_+static_cast<int>(rect.y+rect.h)-height_+46);
        }
        return;
    }
    if ((event.scancode == SDL_SCANCODE_RETURN || event.scancode == SDL_SCANCODE_KP_ENTER || event.scancode == SDL_SCANCODE_SPACE) && focus_ >= 0 && focus_ < static_cast<int>(hotspots_.size()) && !hotspots_[static_cast<std::size_t>(focus_)].disabled) {
        auto action=hotspots_[static_cast<std::size_t>(focus_)].action;
        action();
        hotspots_.clear();
        return;
    }
    if(dialog_!=Dialog::None && event.scancode!=SDL_SCANCODE_ESCAPE) return;
    if(game_->pending() && event.scancode!=SDL_SCANCODE_F1 && event.scancode!=SDL_SCANCODE_F2 &&
       event.scancode!=SDL_SCANCODE_ESCAPE && event.scancode!=SDL_SCANCODE_F11 &&
       !((event.mod & SDL_KMOD_ALT) && (event.scancode==SDL_SCANCODE_C || event.scancode==SDL_SCANCODE_X || event.scancode==SDL_SCANCODE_Q))) return;
    if (event.scancode == SDL_SCANCODE_PAGEUP) scroll_ = std::max(0, scroll_ - 300);
    else if (event.scancode == SDL_SCANCODE_PAGEDOWN) scroll_=std::min(maxScroll_,scroll_+300);
    else if (event.scancode == SDL_SCANCODE_F1 && game_->loaded()) { game_->setView(View::Office); game_->page = Page::Dashboard; }
    else if (event.scancode == SDL_SCANCODE_F2 && game_->loaded()) { game_->setView(View::Terminal); game_->page = Page::Dashboard; }
    else if (event.scancode == SDL_SCANCODE_F3 && game_->loaded()) game_->page = Page::Manager;
    else if (event.scancode == SDL_SCANCODE_F4 && game_->loaded()) game_->page = Page::Group;
    else if (event.scancode == SDL_SCANCODE_F5 && game_->loaded()) game_->page = Page::Reports;
    else if (event.scancode == SDL_SCANCODE_F6 && game_->loaded()) game_->page = Page::Sandbox;
    else if (event.scancode == SDL_SCANCODE_F9 && game_->loaded()) dialog_ = Dialog::Settle;
    else if (event.scancode == SDL_SCANCODE_F10) { game_->setTextScale(game_->textScale == 100 ? 150 : 100); renderer_->setTextScale(game_->textScale); }
    else if (event.scancode == SDL_SCANCODE_F11) capture("manual-screenshot");
    else if (event.scancode == SDL_SCANCODE_F1 && !game_->loaded()) dialog_ = Dialog::Help;
    else if (event.scancode == SDL_SCANCODE_ESCAPE) {
        if (game_->pending()) game_->cancel();
        dialog_ = Dialog::None;
    } else if ((event.mod & SDL_KMOD_ALT) && event.scancode == SDL_SCANCODE_C && game_->pending()) {
        std::string error; game_->commit(error);
    } else if ((event.mod & SDL_KMOD_ALT) && event.scancode == SDL_SCANCODE_X && game_->pending()) game_->cancel();
    else if ((event.mod & SDL_KMOD_ALT) && event.scancode == SDL_SCANCODE_Q && game_->hasLastCommand()) {
        std::string error; game_->requote(error);
    } else if ((event.mod & SDL_KMOD_ALT) && event.scancode == SDL_SCANCODE_S && game_->loaded()) game_->previewOrder("standard");
    else if ((event.mod & SDL_KMOD_ALT) && event.scancode == SDL_SCANCODE_R && game_->loaded()) game_->previewOrder("rush");
}

void App::activateInput(Input input, const std::string& value) {
    input_ = input;
    inputValue_ = value;
    SDL_StartTextInput(window_);
}

void App::cancelInput() {
    if (input_ != Input::None && window_) SDL_StopTextInput(window_);
    input_ = Input::None;
    inputValue_.clear();
}

void App::commitInput() {
    const Input target = input_;
    const std::string value = inputValue_;
    if(target==Input::Alias) {
        if(game_->setCompanyName(game_->selectedCompany,value)) cancelInput();
        return;
    }
    cancelInput();
    try {
        if (target == Input::Branch) branchSlot_ = value;
        else if (target == Input::Compare) { comparisonSlot_ = value; comparisonPath_.clear(); }
        else if (target == Input::Amount) amount_ = std::stoll(value);
        else if (target == Input::PolicyLimit) policy_.limit = std::stoll(value);
        else if (target == Input::PolicyReserve) policy_.reserve = std::stoll(value);
        else {
            const int old = target == Input::Units ? game_->terms.units : target == Input::Price ? game_->terms.price : target == Input::Advance ? game_->terms.advance : game_->terms.delivery;
            const int delta = std::max(0,number(value, old)) - old;
            adjustTerm(target, delta);
        }
    } catch (const std::exception&) {
        game_->notify("输入不是有效的整数，未修改经营数据。", true);
    }
}

void App::adjustTerm(Input input, int delta) {
    if (input == Input::Units) game_->terms.units = std::max(1, std::min(10, game_->terms.units + delta));
    else if (input == Input::Price) game_->terms.price = std::max(60, std::min(150, game_->terms.price + delta));
    else if (input == Input::Advance) game_->terms.advance = std::max(0, std::min(80, game_->terms.advance + delta));
    else if (input == Input::Delivery) game_->terms.delivery = std::max(0, std::min(4, game_->terms.delivery + delta));
    if (game_->pending() && game_->pending()->command().verb == "order") game_->previewOrder(game_->orderKind);
}

void App::button(const std::string& label, float x, float y, float w, float h, std::function<void()> action, bool disabled, bool primary) {
    const int index = static_cast<int>(hotspots_.size());
    const float actualY = y + renderer_->offsetY();
    const bool hover = mouseX_ >= x && mouseX_ <= x + w && mouseY_ >= actualY && mouseY_ <= actualY + h;
    const bool focused = focus_ == index;
    SDL_Color fill = disabled ? rgb(220, 223, 220) : primary ? (hover ? TealDark : Teal) : (hover ? rgb(225, 235, 232) : White);
    renderer_->rectangle(x, y, w, h, fill);
    renderer_->rectangle(x, y, w, h, focused ? Gold : primary ? TealDark : Line, false);
    if (focused) renderer_->rectangle(x - 3, y - 3, w + 6, h + 6, Gold, false);
    const Size size = renderer_->measure(label, 15);
    const float textX = size.width > w - 8 ? x + 4 : x + (w - size.width) / 2;
    renderer_->textClipped(label, textX, y + (h - size.height) / 2 - 1, w - 8, h - 4, 15, disabled ? Muted : primary ? White : Ink);
    hotspots_.push_back({{x, actualY, w, h}, std::move(action), label, disabled});
}

void App::inputField(const std::string& label, Input input, const std::string& value, float x, float y, float w) {
    renderer_->text(label, x, y, 13, Muted);
    const bool active = input_ == input;
    renderer_->rectangle(x, y + 21, w, 38, White);
    renderer_->rectangle(x, y + 21, w, 38, active ? Gold : Line, false);
    renderer_->text(active ? inputValue_ + "|" : value, x + 9, y + 28, 15, Ink, static_cast<int>(w - 18));
    hotspots_.push_back({{x, y + 21 + renderer_->offsetY(), w, 38}, [this, input, value] { activateInput(input, value); }, label, false});
}

void App::panel(float x, float y, float w, float h, const std::string& title) {
    renderer_->rectangle(x + 3, y + 4, w, h, rgb(35, 48, 53, 25));
    renderer_->rectangle(x, y, w, h, Paper);
    renderer_->rectangle(x, y, w, h, Line, false);
    if (!title.empty()) renderer_->text(title, x + 16, y + 12, 17, TealDark);
}

void App::heading(const std::string& text, float x, float y, int size) {
    renderer_->text(text, x, y, size, Ink);
}

void App::money(const std::string& label, group::Money value, float x, float y, float w, bool strong) {
    renderer_->text(label, x, y, strong ? 16 : 14, Muted);
    const std::string formatted = formatMoney(value);
    const Size size = renderer_->measure(formatted, strong ? 22 : 17);
    const int gap = (strong ? 20 : 18) + (game_->textScale - 100) / 5;
    renderer_->textClipped(formatted,x+w-size.width,y+gap,w,static_cast<float>(size.height),strong?22:17,strong?TealDark:Ink);
}

void App::topBar() {
    renderer_->rectangle(0, 0, static_cast<float>(width_), 66, rgb(27, 46, 57));
    renderer_->text(game_->textScale == 100 ? "SIMULATOR" : "SIM", 22, 14, 23, White);
    if (game_->textScale == 100) renderer_->text("企业经营 · 本地离线", 23, 42, 12, rgb(182, 205, 203));
    if (game_->loaded()) {
        renderer_->textClipped(game_->companyName(game_->selectedCompany),205,game_->textScale>100?1.f:9.f,width_-400.f,38,18,White);
        renderer_->text("第 " + std::to_string(game_->state().week) + " 周 · " + modeName(game_->state().mode) + " · 修订 " + std::to_string(game_->state().revision), 205, 39, 12, rgb(190, 208, 211));
    }
    if (game_->loaded()) {
        button(game_->textScale == 100 ? "结算本周 · F9" : "结算 · F9", static_cast<float>(width_ - 164), 13, 140, 40, [this] { dialog_ = Dialog::Settle; }, false, true);
    }
}

void App::navigation() {
    renderer_->rectangle(0, 66, static_cast<float>(width_), 48, rgb(238, 241, 237));
    const float w = std::max(78.0f, std::min(126.0f, (width_ - 24.0f) / 7.0f));
    const std::pair<const char*, Page> pages[] = {{"办公桌 · F1", Page::Dashboard}, {"经营终端 · F2", Page::Dashboard}, {"订单", Page::Orders}, {"经理 · F3", Page::Manager}, {"集团 · F4", Page::Group}, {"周报 · F5", Page::Reports}, {"沙盒 · F6", Page::Sandbox}};
    const char* shortLabels[] = {"办公桌", "经营终端", "订单", "经理", "集团", "周报", "沙盒"};
    for (int i = 0; i < 7; ++i) {
        button(game_->textScale == 100 ? pages[i].first : shortLabels[i], 12 + i * w, 72, w - 6, 36, [this, i, pages] {
            if (i == 0) { game_->setView(View::Office); game_->page = Page::Dashboard; }
            else if (i == 1) { game_->setView(View::Terminal); game_->page = Page::Dashboard; }
            else game_->page = pages[i].second;
        });
    }
}

void App::statusBar() {
    const float y = static_cast<float>(height_ - 40);
    renderer_->rectangle(0, y, static_cast<float>(width_), 40, game_->messageIsError() ? rgb(252, 234, 229) : rgb(230, 239, 235));
    renderer_->text(game_->messageIsError() ? "[!] " + game_->message() : game_->message(), 16, y + 9, 13, game_->messageIsError() ? Warn : TealDark, width_ - 260);
    const Size backend = renderer_->measure(backend_, 11);
    renderer_->text(backend_, width_ - backend.width - 16, y + 13, 11, Muted);
}

void App::frame() {
    SDL_SetRenderDrawColor(sdlRenderer_, 235, 238, 233, 255);
    SDL_RenderClear(sdlRenderer_);
    hotspots_.clear();
    const int layer=input_==Input::Alias?3:game_->pending()?2:dialog_!=Dialog::None?1:0;
    if(lastLayer_!=layer || game_->page!=lastPage_ || game_->view!=lastView_) {
        focus_=-1; scroll_=0;
        lastPage_=game_->page; lastView_=game_->view; lastLayer_=layer;
    }
    topBar();
    if (game_->loaded()) navigation();
    firstContent_=static_cast<int>(hotspots_.size());
    renderer_->setOffsetY(-static_cast<float>(scroll_));
    const SDL_Rect contentClip = {0, 114, width_, height_ - 154};
    SDL_SetRenderClipRect(sdlRenderer_, &contentClip);
    if (!game_->loaded() || game_->page == Page::Industries) industryPage();
    else {
        switch (game_->page) {
            case Page::Dashboard: dashboard(); break;
            case Page::Orders: ordersPage(); break;
            case Page::Manager: managerPage(); break;
            case Page::Group: groupPage(); break;
            case Page::Reports: reportsPage(); break;
            case Page::Sandbox: sandboxPage(); break;
            default: break;
        }
    }
    renderer_->setOffsetY(0);
    SDL_SetRenderClipRect(sdlRenderer_, nullptr);
    maxScroll_=0;
    for(int i=firstContent_;i<static_cast<int>(hotspots_.size());++i) {
        const auto& rect=hotspots_[static_cast<size_t>(i)].rect;
        maxScroll_=std::max(maxScroll_,static_cast<int>(rect.y+rect.h)+scroll_+50-height_);
    }
    if(game_->page!=Page::Dashboard || game_->view==View::Terminal)
        maxScroll_=std::max(maxScroll_,800-height_);
    if(game_->page==Page::Orders || (game_->page==Page::Dashboard && game_->view==View::Terminal))
        maxScroll_=std::max(maxScroll_,(game_->page==Page::Orders?700:606)+36*static_cast<int>(game_->state().contracts.size())-height_);
    if (game_->page==Page::Group)
        maxScroll_=std::max(maxScroll_,300+84*static_cast<int>(game_->state().companies.size())-height_);
    scroll_=std::min(scroll_,maxScroll_);
    if(layer==0 && focus_>=firstContent_ && focus_<static_cast<int>(hotspots_.size())) {
        const auto& rect=hotspots_[static_cast<size_t>(focus_)].rect;
        renderer_->rectangle(rect.x,rect.y,rect.w,rect.h,Gold,false);
    }
    statusBar();
    if (input_==Input::Alias) nameDialog();
    else if (game_->pending()) pendingDialog();
    else if (dialog_ == Dialog::Settle) settleDialog();
    else if (dialog_ == Dialog::Help) helpDialog();
}

void App::industryPage() {
    const float top = 120;
    heading("选择你的第一家公司", 24, top, 27);
    renderer_->text("22 个行业均来自真实内核；点击比较最多三个候选。金额为普通单、无贷款、无其他持股。", 25, top + 40, 14, Muted);
    const int columns = width_ < 1000 ? 6 : 8;
    const float cellW = std::min(142.0f, (width_ - 40.0f) / columns);
    const float gridH = 72.f*((static_cast<int>(sim::sectors().size())+columns-1)/columns)+4;
    for (int i = 0; i < static_cast<int>(sim::sectors().size()); ++i) {
        const auto& sector = sim::sectors()[static_cast<std::size_t>(i)];
        const float x = 20 + (i % columns) * cellW;
        const float y = top + 76 + (i / columns) * 72;
        const bool selected = game_->selectedSector == sector.id;
        const bool compared = std::find(compared_.begin(), compared_.end(), i) != compared_.end();
        renderer_->rectangle(x, y, cellW - 8, 64, selected ? rgb(219, 237, 230) : Paper);
        renderer_->rectangle(x, y, cellW - 8, 64, selected ? Teal : compared ? Gold : Line, false);
        renderer_->icon(i, x + 6, y + 9, 45);
        renderer_->text(sector.name, x + 55, y + 13, 13, Ink, static_cast<int>(cellW - 66));
        hotspots_.push_back({{x, y + renderer_->offsetY(), cellW - 8, 64}, [this, sector] { game_->selectedSector = sector.id; }, sector.name, false});
        hotspots_.push_back({{x + cellW - 27, y + 45 + renderer_->offsetY(), 18, 16}, [this, i] {
            const auto found = std::find(compared_.begin(), compared_.end(), i);
            if (found != compared_.end()) compared_.erase(found);
            else if (compared_.size() < 3) compared_.push_back(i);
        }, "比较", false});
        renderer_->rectangle(x + cellW - 25, y + 47, 12, 12, compared ? Gold : White);
        renderer_->rectangle(x + cellW - 25, y + 47, 12, 12, Muted, false);
    }
    const auto profile = sim::industryProfile(game_->selectedSector);
    const auto quote = sim::firstWeekQuote(game_->selectedSector);
    const float detailY = top + 76 + gridH;
    panel(20, detailY, width_ - 40, height_ - detailY - 48);
    int selectedIndex = 0;
    for (int i = 0; i < static_cast<int>(sim::sectors().size()); ++i) if (sim::sectors()[static_cast<std::size_t>(i)].id == game_->selectedSector) selectedIndex = i;
    renderer_->icon(selectedIndex, 36, detailY + 18, 58);
    heading(profile.name + " · " + profile.contract, 106, detailY + 17, 21);
    renderer_->text("行业代号 " + profile.id + " · 初始产能/资源由内核配置", 107, detailY + 50, 13, Muted);
    const float cardW = (width_ - 414) / 4.0f;
    money("初始现金", quote.openingCash, 36, detailY + 91, cardW);
    money("签单垫付", quote.outlay, 52 + cardW, detailY + 91, cardW);
    money("签后现金", quote.cashAfterSigning, 68 + 2 * cardW, detailY + 91, cardW);
    money("第一周期末", quote.cashAfterSettlement, 84 + 3 * cardW, detailY + 91, cardW, true);
    renderer_->text("尾款 " + formatMoney(quote.receivable) + " 在第 " + std::to_string(quote.dueWeek) + " 周末到账；首周费用 " + formatMoney(quote.overhead), 38, detailY + 155, 14, Ink, width_ - 390);
    if (game_->selectedSector == "retail") renderer_->texture("retail-stockroom.bmp", width_ - 310, detailY + 22, 260, 146);
    else if (game_->selectedSector == "manufacturing") renderer_->texture("manufacturing-workshop.bmp", width_ - 310, detailY + 22, 260, 146);
    else if (game_->selectedSector == "software") renderer_->texture("software-project.bmp", width_ - 310, detailY + 22, 260, 146);
    if (!game_->loaded()) button("创建 " + profile.name + " 公司", width_ - 292, detailY + 180, 244, 42, [this] { std::string error; game_->create(game_->selectedSector, error); }, false, true);
    if (!compared_.empty()) {
        std::string comparison = "候选对比：";
        for (int index : compared_) {
            const auto& item = sim::sectors()[static_cast<std::size_t>(index)];
            const auto q = sim::firstWeekQuote(item.id);
            comparison += item.name + " 垫 " + formatMoney(q.outlay) + " / W" + std::to_string(q.dueWeek) + " 收 / 期末 " + formatMoney(q.cashAfterSettlement) + "；";
        }
        renderer_->text(comparison, 38, detailY + 184, 13, TealDark, width_ - 370);
    }
}

void App::dashboard() {
    if (game_->view == View::Office) office(false);
    else terminalDashboard();
}

void App::companySelector(float x, float y, float w) {
    button("‹", x, y, 38, 38, [this] {
        const auto& companies = game_->state().companies;
        for (std::size_t i = 1; i < companies.size(); ++i) if (companies[i].id == game_->selectedCompany) { game_->selectedCompany = companies[i - 1].id; break; }
        policy_ = game_->company(game_->selectedCompany) ? game_->company(game_->selectedCompany)->policy : group::Policy();
    });
    renderer_->textClipped(game_->companyName(game_->selectedCompany), x + 48, y + 7, w - 96, 31, 17, Ink);
    button("›", x + w - 38, y, 38, 38, [this] {
        const auto& companies = game_->state().companies;
        for (std::size_t i = 0; i + 1 < companies.size(); ++i) if (companies[i].id == game_->selectedCompany) { game_->selectedCompany = companies[i + 1].id; break; }
        policy_ = game_->company(game_->selectedCompany) ? game_->company(game_->selectedCompany)->policy : group::Policy();
    });
}

void App::office(bool orders) {
    const float y = 114;
    const float h = static_cast<float>(height_) - y - 40;
    renderer_->texture(game_->state().companies.size() > 1 ? "office-group.bmp" : "office-startup.bmp", 0, y, static_cast<float>(width_), h);
    companySelector(22, y + 12, std::min(440.0f, width_ - 48.0f));
    const float sx = width_ / 1280.0f;
    const float sy = h / 606.0f;
    button("订单文件夹 · 客户合同", 140 * sx, y + 250 * sy, 205 * sx, 76 * sy, [this] { game_->page = Page::Orders; });
    button("经理来信托盘 · 审批", 925 * sx, y + 250 * sy, 210 * sx, 76 * sy, [this] { game_->page = Page::Manager; });
    button("账单架 · 应收应付", 885 * sx, y + 54 * sy, 228 * sx, 75 * sy, [this] { game_->page = Page::Reports; });
    button("集团显示器 · 组织", 918 * sx, y + 135 * sy, 190 * sx, 62 * sy, [this] { game_->page = Page::Group; });
    const float fileH=game_->textScale>100?378.f:308.f;
    const float fileX=345*sx, fileY=y+(h-fileH)/2+16, fileW=525*sx;
    renderer_->rectangle(fileX, fileY, fileW, fileH, rgb(255, 253, 247, 245));
    renderer_->rectangle(fileX, fileY, fileW, fileH, rgb(178, 168, 145), false);
    const auto desk = game_->desk();
    renderer_->text(orders ? "客户合同 · 条款与预览" : "本周经营文件", fileX + 22, fileY + 17, 21, Ink);
    const float row=game_->textScale>100?75.f:54.f;
    renderer_->textClipped(game_->companyName(game_->selectedCompany),fileX+23,fileY+row,fileW-46,36,14,TealDark);
    money("现在账面现金",desk.cash,fileX+23,fileY+row+35,fileW-46,true);
    money("已承诺供应商款",desk.committed,fileX+23,fileY+2*row+39,fileW-46);
    money(desk.dueThisWeek?"本周到期尾款":"全部未收尾款",desk.dueThisWeek?desk.dueThisWeek:desk.receivable,fileX+23,fileY+3*row+39,fileW-46);
    button("普通单 · Alt+S", fileX + 22, fileY + fileH - 51, (fileW - 54) / 2, 38, [this] { game_->previewOrder("standard"); }, false, true);
    button("加急单 · Alt+R", fileX + 32 + (fileW - 54) / 2, fileY + fileH - 51, (fileW - 54) / 2, 38, [this] { game_->previewOrder("rush"); });
}

void App::terminalDashboard() {
    const float left = 18, top = 126;
    companySelector(left, top, std::min(410.0f, width_ * 0.45f));
    button("公司更名", width_ - 164, top, 146, 38, [this] {
        activateInput(Input::Alias,game_->company(game_->selectedCompany)->name);
    },game_->desk().ownership<=50 || game_->state().ended);
    const auto desk = game_->desk();
    const float gap = 10, cardW = (width_ - 36 - 3 * gap) / 4;
    panel(left, top + 52, cardW, 91); money("现在账面现金", desk.cash, left + 13, top + 63, cardW - 26, true);
    panel(left + cardW + gap, top + 52, cardW, 91); money("已承诺付款", desk.committed, left + cardW + gap + 13, top + 63, cardW - 26);
    panel(left + 2 * (cardW + gap), top + 52, cardW, 91); money("本周收尾款", desk.dueThisWeek, left + 2 * (cardW + gap) + 13, top + 63, cardW - 26);
    panel(left + 3 * (cardW + gap), top + 52, cardW, 91);
    if(desk.thisWeek.available) money("预计期末现金",desk.thisWeek.report.close,left+3*(cardW+gap)+13,top+63,cardW-26,true);
    else renderer_->text("本局已结束",left+3*(cardW+gap)+13,top+70,16,Muted);
    timeline(left, top + 157, width_ - 36, 151);
    contractTable(left, top + 322, width_ - 36, height_ - top - 370);
}

void App::timeline(float x, float y, float w, float h) {
    panel(x, y, w, h, "资金时间线 · 预测与实绩分开");
    const auto desk = game_->desk();
    const auto& state = game_->state();
    renderer_->text("可调用钱包 " + formatMoney(desk.wallet) + " · 扣除承诺与周预算后可安排 " + formatMoney(desk.spendable), x + 17, y + 43, 13, TealDark);
    const int startWeek = std::max(1, state.week - 1);
    const float colW = (w - 34) / 6;
    for (int i = 0; i < 6; ++i) {
        const int week = startWeek + i;
        const float cx = x + 17 + i * colW;
        renderer_->text(week < state.week ? "W" + std::to_string(week) + " 实绩" : week == state.week ? "W" + std::to_string(week) + " 当前" : "W" + std::to_string(week) + " 计划", cx, y + 72, 13, week == state.week ? TealDark : Muted);
        group::Money due = 0;
        for (const auto& contract : state.contracts) if (contract.due == week && (contract.unit == game_->selectedCompany || (contract.legacy && !contract.unit && game_->selectedCompany == 1))) due += contract.total - contract.advance;
        renderer_->text(due ? "尾款 +" + formatMoney(due) : "尾款 —", cx, y + 96, 13, due ? Blue : Muted);
        bool found = false;
        for (const auto& report : state.reports) if (report.week == week) {
            renderer_->text("期末 " + formatMoney(report.close), cx, y + 120, 13, Ink);
            found = true;
        }
        if (!found && week == state.week && desk.thisWeek.available) renderer_->text("预计 " + formatMoney(desk.thisWeek.report.close), cx, y + 120, 13, TealDark);
        else if (!found && week != state.week) renderer_->text(week < state.week ? "无记录" : "尚未结算", cx, y + 120, 12, Muted);
    }
}

void App::contractTable(float x, float y, float w, float h) {
    const float headerHeight=game_->textScale>100?50.f:39.f;
    h=std::max(h,headerHeight+54.f+36.f*game_->state().contracts.size());
    panel(x, y, w, h, "订单表 · 点击列名排序");
    const std::string headers[] = {"编号", "公司 / 行业", "签约周", "交付周", "尾款到期周", "合同总额", "状态"};
    const float widths[] = {0.07f, 0.25f, 0.10f, 0.10f, 0.14f, 0.18f, 0.16f};
    float cx = x + 12;
    for (int i = 0; i < 7; ++i) {
        const float cw = (w - 24) * widths[i];
        button(headers[i] + (sortColumn_ == i ? (sortAscending_ ? " ↑" : " ↓") : ""), cx, y + headerHeight, cw - 3, 34, [this, i] { if (sortColumn_ == i) sortAscending_ = !sortAscending_; else { sortColumn_ = i; sortAscending_ = true; } });
        cx += cw;
    }
    std::vector<group::Contract> contracts = game_->state().contracts;
    std::sort(contracts.begin(), contracts.end(), [this](const group::Contract& a, const group::Contract& b) {
        int result = 0;
        if (sortColumn_ == 0) result = a.id < b.id ? -1 : a.id > b.id;
        else if (sortColumn_ == 1) result = game_->companyName(a.unit).compare(game_->companyName(b.unit));
        else if (sortColumn_ == 2) result = a.signedWeek < b.signedWeek ? -1 : a.signedWeek > b.signedWeek;
        else if (sortColumn_ == 3) result = a.deliverWeek < b.deliverWeek ? -1 : a.deliverWeek > b.deliverWeek;
        else if (sortColumn_ == 4) result = a.due < b.due ? -1 : a.due > b.due;
        else if (sortColumn_ == 5) result = a.total < b.total ? -1 : a.total > b.total;
        else result = a.delivered < b.delivered ? -1 : a.delivered > b.delivered;
        return sortAscending_ ? result < 0 : result > 0;
    });
    if (contracts.empty()) {
        renderer_->text("尚无生效合同。草案只出现在预览中，不会混入此表。", x + 18, y + 88, 15, Muted);
        return;
    }
    float rowY = y + headerHeight+40;
    for (const auto& contract : contracts) {
        if (rowY + 36 > y + h) break;
        renderer_->rectangle(x + 10, rowY, w - 20, 34, contract.id % 2 ? rgb(241, 244, 239) : White);
        const std::string values[] = {"#" + std::to_string(contract.id), game_->companyName(contract.unit), "W" + std::to_string(contract.signedWeek), "W" + std::to_string(contract.deliverWeek), "W" + std::to_string(contract.due), formatMoney(contract.total), contract.delivered ? "已交付 · 待尾款" : "已签署 · 履约中"};
        cx = x + 12;
        for (int i = 0; i < 7; ++i) {
            const float cw = (w - 24) * widths[i];
            if (i == 5) {
                const Size size = renderer_->measure(values[i], 13);
                renderer_->text(values[i], cx + cw - size.width - 9, rowY + 7, 13, Ink);
            } else renderer_->textClipped(values[i],cx+5,rowY+4,cw-10,30,13,Ink);
            cx += cw;
        }
        rowY += 36;
    }
}

void App::ordersPage() {
    heading("客户合同", 22, 124, 24);
    renderer_->text("调整数量、报价、预付和交期；只有确认预览才签约。", 23, 157, 14, Muted);
    const float w = (width_ - 54) / 2;
    quoteCard("普通单", game_->quoteOrder("standard"), 22, 192, w, false);
    quoteCard("加急单", game_->quoteOrder("rush"), 32 + w, 192, w, true);
    panel(22, 385, width_ - 44, 143, "谈判条款 · 当前输入跨视图保留");
    const float fieldW = std::max(110.0f, (width_ - 100) / 4.0f);
    inputField("数量（1–10）", Input::Units, std::to_string(game_->terms.units), 38, 422, fieldW - 14);
    inputField("报价（60–150%）", Input::Price, std::to_string(game_->terms.price), 52 + fieldW, 422, fieldW - 14);
    inputField("预付（0–80%）", Input::Advance, std::to_string(game_->terms.advance), 66 + 2 * fieldW, 422, fieldW - 14);
    inputField("交付（0–4 周后）", Input::Delivery, std::to_string(game_->terms.delivery), 80 + 3 * fieldW, 422, fieldW - 14);
    contractTable(22, 542, width_ - 44, height_ - 590);
}

void App::quoteCard(const std::string& title, const group::Quote& quote, float x, float y, float w, bool rush) {
    panel(x, y, w, 179, title + (quote.accepted ? " · 可报价" : " · 当前不可签"));
    renderer_->text(resourceName(quote.resource) + " 需要 " + std::to_string(quote.needed) + " / 可用 " + std::to_string(quote.available), x + 16, y + 42, 13, quote.accepted ? TealDark : Warn);
    money("签约垫付", quote.cost, x + 16, y + 70, (w - 42) / 2);
    money("客户预付", quote.advance, x + 26 + (w - 42) / 2, y + 70, (w - 42) / 2);
    renderer_->text("合同总额 " + formatMoney(quote.gross) + " · 交付 W" + std::to_string(quote.deliverWeek) + " · 尾款 W" + std::to_string(quote.due), x + 16, y + 126, 13, Ink, static_cast<int>(w - 32));
    if (!quote.reason.empty()) renderer_->text(quote.reason, x + 16, y + 150, 12, Warn, static_cast<int>(w - 32));
    button(rush ? "按当前条款预览加急单" : "按当前条款预览普通单", x + w - 220, y + 38, 204, 36, [this, rush] { game_->previewOrder(rush ? "rush" : "standard"); }, false, !rush);
}

void App::previewCommand(const std::string& verb, const std::string& arg, group::Money amount) {
    group::Command command;
    command.verb = verb;
    command.arg = arg;
    command.amount = amount;
    command.company = game_->selectedCompany;
    game_->preview(command);
}

void App::nameDialog() {
    hotspots_.clear();
    renderer_->rectangle(0,0,width_,height_,rgb(18,28,33,145));
    const float x=(width_-720)/2.f, y=(height_-300)/2.f;
    panel(x,y,720,300,"公司更名 · 业务 #"+std::to_string(game_->selectedCompany));
    renderer_->text("名称跟随此存档和新分支。留空可恢复默认名称。",x+22,y+58,14,Muted);
    renderer_->rectangle(x+22,y+107,676,57,White);
    renderer_->rectangle(x+22,y+107,676,57,Teal,false);
    std::string display=inputValue_+"|";
    while(display.size()>1 && renderer_->measure(display,17).width>644) {
        size_t pos=1;
        while(pos<display.size() && (static_cast<unsigned char>(display[pos])&0xc0)==0x80) ++pos;
        display.erase(0,pos);
    }
    renderer_->text(display,x+35,y+116,17,Ink);
    if(game_->messageIsError()) renderer_->textClipped(game_->message(),x+22,y+171,676,36,13,Warn);
    const auto old=game_->legacyAlias(game_->selectedCompany);
    if(!old.empty()) button("填入旧别名",x+22,y+226,154,43,[this,old]{ inputValue_=old; });
    button("取消 · Esc",x+334,y+226,155,43,[this]{ cancelInput(); });
    button("保存 · Enter",x+503,y+226,195,43,[this]{ commitInput(); },false,true);
}

void App::pendingDialog() {
    hotspots_.clear();
    renderer_->rectangle(0, 0, static_cast<float>(width_), static_cast<float>(height_), rgb(18, 28, 33, 125));
    const float w = std::min(860.0f, width_ - 40.0f), h = std::min(570.0f, height_ - 40.0f);
    const float x = (width_ - w) / 2, y = (height_ - h) / 2;
    panel(x, y, w, h);
    const auto preview = game_->pending();
    const auto& effects = preview->effects();
    const auto& command = preview->command();
    heading("确认预览 · " + verbName(command), x + 24, y + 20, 23);
    button(game_->view==View::Office?"切到终端 · F2":"切到办公桌 · F1",x+w-233,y+14,208,38,[this] {
        game_->setView(game_->view==View::Office?View::Terminal:View::Office);
        game_->page=Page::Dashboard;
    });
    renderer_->textClipped("业务 #"+std::to_string(command.company)+" · 第 "+std::to_string(game_->state().week)+" 周 / 修订 "+std::to_string(preview->baseRevision())+" · "+game_->companyName(command.company),x+25,y+55,w-50,31,13,Muted);
    if (!effects.allowed) {
        renderer_->rectangle(x + 22, y + 87, w - 44, 74, rgb(253, 233, 226));
        renderer_->text("[!] " + effects.reason, x + 36, y + 99, 16, Warn, static_cast<int>(w - 72));
        if (effects.cashShortfall > 0) renderer_->text("资金缺口 " + formatMoney(effects.cashShortfall) + "：可返回修改条款，或通过真实借款、拨款等经营操作筹资。", x + 36, y + 129, 13, Warn, static_cast<int>(w - 72));
    } else {
        money("确认前集团现金", effects.before, x + 25, y + 91, (w - 60) / 2);
        money("确认后集团现金", effects.after, x + 35 + (w - 60) / 2, y + 91, (w - 60) / 2, true);
    }
    float lineY = y + 164;
    if(command.verb=="budget" || command.verb=="fund" || command.verb=="dividend" ||
       command.verb=="borrow" || command.verb=="repay" || command.verb=="grant") {
        renderer_->text(verbName(command)+" · "+(command.verb=="budget" && command.amount==-1?"不限额":formatMoney(command.amount)),x+25,lineY,15,Ink);
        lineY+=35;
    }
    if (command.verb == "order") {
        const auto& quote = effects.orderQuote;
        renderer_->text("数量 " + std::to_string(command.terms.units) + " · 报价 " + std::to_string(command.terms.price) + "% · 预付 " + std::to_string(command.terms.advance) + "% · " + std::to_string(command.terms.delivery) + " 周后交付", x + 25, lineY, 15, Ink);
        renderer_->text("签约垫付 " + formatMoney(quote.cost) + " · 签约预付 " + formatMoney(quote.advance) + " · 合同总额 " + formatMoney(quote.gross), x + 25, lineY + 31, 14, Ink, static_cast<int>(w - 50));
        renderer_->text("预计尾款 " + formatMoney(quote.gross - quote.advance) + " · 交付 W" + std::to_string(quote.deliverWeek) + " · 尾款 W" + std::to_string(quote.due) + " 周末到账一次", x + 25, lineY + 59, 14, Blue, static_cast<int>(w - 50));
        lineY += 91;
    }
    for (const auto& change : effects.companies) {
        if (lineY > y + h - 155) break;
        renderer_->text("业务 #" + std::to_string(change.company) + " · 持股 " + std::to_string(change.stakeBefore) + "% → " + std::to_string(change.stakeAfter) + "% · 现金 " + formatMoney(change.before) + " → " + formatMoney(change.after) + " · " + orgName(change.orgAfter), x + 25, lineY, 13, Ink, static_cast<int>(w - 50));
        lineY += 28;
    }
    for (const auto& contract : effects.signedContracts) {
        renderer_->text("将签合同 #" + std::to_string(contract.id) + " · 签约法人 #" + std::to_string(contract.signer) + " · 原业务 #" + std::to_string(contract.unit), x + 25, lineY, 13, TealDark);
        lineY += 27;
    }
    for (const auto& bill : effects.newBills) {
        renderer_->text("新供应商账单 #" + std::to_string(bill.id) + " · W" + std::to_string(bill.due) + " 到期 · " + formatMoney(bill.amount), x + 25, lineY, 13, Warn);
        lineY += 27;
    }
    if (effects.handover.from) {
        const auto& handover = effects.handover;
        renderer_->text("并入承接：现金 " + formatMoney(handover.cash) + " · 债务 " + formatMoney(handover.debt) + " · 产能 " + std::to_string(handover.capacity) + " · 库存 " + std::to_string(handover.stock), x + 25, lineY, 14, Ink, static_cast<int>(w - 50));
        renderer_->text("未收合同 " + std::to_string(handover.receivableContracts.size()) + " 份 · 占用产能合同 " + std::to_string(handover.resourceContracts.size()) + " 份 · 未付账单 " + std::to_string(handover.unpaidBills.size()) + " 笔；原编号继续追查。", x + 25, lineY + 29, 13, Ink, static_cast<int>(w - 50));
        lineY += 61;
    }
    if (effects.endOfWeek.available) renderer_->text("按当前安排预计本周期末集团现金 " + formatMoney(effects.endOfWeek.report.close) + "（不是已发生实绩）", x + 25, y + h - 123, 14, TealDark, static_cast<int>(w - 50));
    button("取消 · Alt+X", x + 24, y + h - 69, 150, 43, [this] { game_->cancel(); });
    button("重新报价 · Alt+Q", x + 187, y + h - 69, 170, 43, [this] { std::string error; game_->requote(error); }, !game_->hasLastCommand());
    button("确认并保存 · Alt+C", x + w - 235, y + h - 69, 210, 43, [this] { std::string error; game_->commit(error); }, !effects.allowed, true);
}

void App::settleDialog() {
    hotspots_.clear();
    renderer_->rectangle(0, 0, static_cast<float>(width_), static_cast<float>(height_), rgb(18, 28, 33, 125));
    const float w = std::min(600.0f, width_ - 40.0f), h = 280;
    const float x = (width_ - w) / 2, y = (height_ - h) / 2;
    panel(x, y, w, h);
    heading("结算本周？", x + 25, y + 22, 24);
    const auto desk = game_->desk();
    renderer_->text("只有这里会推进时间。经理将执行已授权方案，到期合同收款、供应商付款和费用随后结算。", x + 25, y + 70, 15, Ink, static_cast<int>(w - 50));
    renderer_->text(desk.thisWeek.available ? "预计期末集团现金 " + formatMoney(desk.thisWeek.report.close) + "；实际结果以周报为准。" : "当前无法生成周末预测，请查看经营警告。", x + 25, y + 139, 14, TealDark, static_cast<int>(w - 50));
    button("返回经营", x + 25, y + 207, 150, 43, [this] { dialog_ = Dialog::None; });
    button("结算本周", x + w - 205, y + 207, 180, 43, [this] { std::string error; if (game_->settle(error)) dialog_ = Dialog::None; }, false, true);
}

void App::helpDialog() {
    hotspots_.clear();
    panel(width_ / 2 - 300, height_ / 2 - 130, 600, 260, "键盘操作");
    renderer_->text("Tab / Shift+Tab 移动焦点，Enter 激活。F1 办公室，F2 终端，F3 经理，F4 集团，F5 周报，F6 沙盒。Alt+S 普通单，Alt+R 加急单，Alt+C 确认，Alt+X 取消，Alt+Q 重新报价。F9 打开结算确认，F10 切换 150% 文字。", width_ / 2 - 278, height_ / 2 - 85, 15, Ink, 556);
    button("关闭", width_ / 2 - 75, height_ / 2 + 76, 150, 38, [this] { dialog_ = Dialog::None; });
}

} // namespace gui
