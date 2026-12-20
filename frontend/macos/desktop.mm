#import <AppKit/AppKit.h>

#include "../app.hpp"
#include "../business/desk.hpp"
#include <algorithm>
#include <cmath>
#include <deque>
#include <stdexcept>

using gui::MacDesktop;

// SDL owns NSApplication, its delegate, the text input client and the Metal
// view. Keep those intact, including the system Services and Window menus.
@interface MimiActions : NSObject <NSMenuItemValidation>
@property(nonatomic,assign) MacDesktop* desktop;
@property(nonatomic,weak) NSWindow* window;
@end

@implementation MimiActions
- (BOOL)validateMenuItem:(NSMenuItem*)item {
    if(!_desktop) return NO;
    const auto command=static_cast<MacDesktop::Command>(item.tag);
    item.state=_desktop->checked(command)?NSControlStateValueOn:NSControlStateValueOff;
    return _desktop->enabled(command);
}
- (void)choose:(NSMenuItem*)item {
    NSEvent* event=NSApp.currentEvent;
    if(event.type==NSEventTypeKeyDown && event.isARepeat) return;
    if([self validateMenuItem:item]) _desktop->post({static_cast<MacDesktop::Command>(item.tag)});
}
- (void)pause:(NSNotification*)note {
    if(!NSThread.isMainThread) {
        [self performSelectorOnMainThread:_cmd withObject:note waitUntilDone:NO];
        return;
    }
    if(_desktop) _desktop->post({MacDesktop::Pause});
}
- (void)pinch:(NSMagnificationGestureRecognizer*)gesture {
    if(!_desktop || !gesture.magnification ||
        (gesture.state!=NSGestureRecognizerStateBegan && gesture.state!=NSGestureRecognizerStateChanged &&
         gesture.state!=NSGestureRecognizerStateEnded)) return;
    NSView* view=_window.contentView;
    NSPoint p=[gesture locationInView:view];
    if(!view.isFlipped) p.y=NSHeight(view.bounds)-p.y;
    float factor=1+gesture.magnification;
    gesture.magnification=0;
    _desktop->post({MacDesktop::Magnify,float(p.x),float(p.y),factor});
}
- (NSEvent*)scroll:(NSEvent*)event {
    if(!_desktop || !event.hasPreciseScrollingDeltas || event.window!=_window) return event;
    NSView* view=_window.contentView;
    NSPoint p=[view convertPoint:event.locationInWindow fromView:nil];
    if(!NSPointInRect(p,view.bounds)) return event;
    if(!view.isFlipped) p.y=NSHeight(view.bounds)-p.y;
    // AppKit already applies the user's natural scrolling preference.
    _desktop->post({MacDesktop::Scroll,float(p.x),float(p.y),
                    float(event.scrollingDeltaX),float(-event.scrollingDeltaY)});
    return nil; // Don't also deliver a discrete SDL wheel event.
}
@end

namespace gui {
struct MacDesktop::Impl {
    MimiActions* target=[MimiActions new];
    NSMagnificationGestureRecognizer* gesture=nil;
    id monitor=nil;
    Uint32 eventType=SDL_RegisterEvents(1);
    std::deque<Intent> actions;
    float remainder=0;
};

bool MacDesktop::reducedMotion() const {
    return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
}

MacDesktop::MacDesktop(App& a):app(a),native(new Impl) {
    @autoreleasepool {
        NSWindow* window=(__bridge NSWindow*)SDL_GetPointerProperty(
            SDL_GetWindowProperties(a.window_),SDL_PROP_WINDOW_COCOA_WINDOW_POINTER,nullptr);
        NSMenu* bar=NSApp.mainMenu;
        if(!window || !bar.numberOfItems || !native->eventType)
            throw std::runtime_error("无法连接 macOS 窗口与菜单栏");
        MimiActions* target=native->target;
        target.desktop=this;
        target.window=window;
        NSMenu* appMenu=[bar itemAtIndex:0].submenu;
        NSMenu* windows=NSApp.windowsMenu;
        auto rename=[](NSMenu* menu,SEL selector,NSString* name) {
            for(NSMenuItem* item in menu.itemArray)
                if(item.action==selector) item.title=name;
        };
        rename(appMenu,@selector(orderFrontStandardAboutPanel:),@"关于 MimiEnterprise");
        rename(appMenu,@selector(hide:),@"隐藏 MimiEnterprise");
        rename(appMenu,@selector(hideOtherApplications:),@"隐藏其他");
        rename(appMenu,@selector(unhideAllApplications:),@"全部显示");
        rename(appMenu,@selector(terminate:),@"退出 MimiEnterprise");
        for(NSMenuItem* item in appMenu.itemArray)
            if(item.submenu && item.submenu==NSApp.servicesMenu) item.title=@"服务";
        windows.title=@"窗口";
        NSInteger windowIndex=[bar indexOfItemWithSubmenu:windows];
        if(windowIndex>=0) [bar itemAtIndex:windowIndex].title=windows.title;
        rename(windows,@selector(performClose:),@"关闭窗口");
        rename(windows,@selector(performMiniaturize:),@"最小化");
        rename(windows,@selector(performZoom:),@"缩放");
        rename(windows,@selector(toggleFullScreen:),@"切换全屏幕");
        auto menu=[&](NSString* title) {
            NSMenu* m=[[NSMenu alloc] initWithTitle:title];
            NSInteger i=[bar indexOfItemWithSubmenu:windows];
            NSMenuItem* item=[bar insertItemWithTitle:title action:nil keyEquivalent:@""
                                             atIndex:i<0?bar.numberOfItems:i];
            item.submenu=m;
            return m;
        };
        auto add=[&](NSMenu* m,NSString* title,Command action,NSString* key,
                     NSEventModifierFlags flags=NSEventModifierFlagCommand) {
            // SDL installs a placeholder for Preferences. A duplicate Cmd+,
            // would be consumed by that item before our action can run.
            NSMenuItem* item=nil;
            if(m==appMenu) for(NSMenuItem* it in m.itemArray)
                if([it.keyEquivalent isEqualToString:key]) {item=it;break;}
            if(item) {
                item.title=title;
                item.action=@selector(choose:);
            } else item=[m insertItemWithTitle:title action:@selector(choose:) keyEquivalent:key
                                        atIndex:m==appMenu?1:m.numberOfItems];
            item.keyEquivalentModifierMask=flags;
            item.tag=action;item.target=target;
        };
        const bool world=bool(a.world_);
        add(appMenu,@"设置…",Settings,@",");
        NSMenu* file=menu(@"文件");
        add(file,@"新建经营…",New,@"n");
        add(file,@"读取存档…",Open,@"o");
        add(file,world?@"另存世界…":@"沙盒与分支…",CopyWorld,@"s",NSEventModifierFlagCommand|NSEventModifierFlagOption);
        [file addItem:NSMenuItem.separatorItem];
        add(file,@"返回主菜单",Home,@"");
        NSMenu* edit=menu(@"编辑");
        add(edit,@"撤销输入",Undo,@"z");
        // AppKit compares the shifted character, even with an explicit Shift mask.
        add(edit,@"重做输入",Redo,@"Z",NSEventModifierFlagCommand|NSEventModifierFlagShift);
        [edit addItem:NSMenuItem.separatorItem];
        add(edit,@"剪切",Cut,@"x");
        add(edit,@"复制",Copy,@"c");
        add(edit,@"粘贴",Paste,@"v");
        add(edit,@"全选",All,@"a");
        NSMenu* view=menu(@"显示");
        add(view,@"放大文字",Larger,@"=");
        add(view,@"缩小文字",Smaller,@"-");
        add(view,@"实际大小",Actual,@"0");
        [view addItem:NSMenuItem.separatorItem];
        add(view,@"画质与性能…",Settings,@"");
        add(view,@"切换性能图表",Stats,@"p",NSEventModifierFlagCommand|NSEventModifierFlagOption);
        add(view,@"保存截图",Screenshot,@"S",NSEventModifierFlagCommand|NSEventModifierFlagShift);
        NSMenu* go=menu(@"前往");
        add(go,@"快速前往…",Find,@"k");
        [go addItem:NSMenuItem.separatorItem];
        NSArray* pages=world?@[@"今日经营",@"客户报价",@"业务交付",@"员工授权",@"财务报表",@"企业集团",@"城市市场",@"三维沙盘"]:
                             @[@"企业园区",@"经营终端",@"经理授权",@"企业集团",@"经营周报",@"沙盒与分支",@"洽谈订单",@"筹资与预算"];
        for(int i=0;i<8;++i) add(go,pages[i],Command(FirstPage+i),@(i+1).stringValue);
        if(!world) add(go,@"结算本周…",Week,@"9");
        NSMenu* help=menu(@"帮助");
        NSMenuItem* helpItem=[bar itemAtIndex:[bar indexOfItemWithSubmenu:help]];
        [bar removeItem:helpItem];
        [bar addItem:helpItem];
        NSApp.helpMenu=help;
        add(help,@"经营指南与快捷键",Guide,@"?");
        if(world) add(help,@"查阅历史档案",History,@"");
        native->gesture=[[NSMagnificationGestureRecognizer alloc] initWithTarget:target action:@selector(pinch:)];
        [window.contentView addGestureRecognizer:native->gesture];
        native->monitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskScrollWheel
            handler:^NSEvent*(NSEvent* e) {return [target scroll:e];}];
        NSNotificationCenter* center=NSNotificationCenter.defaultCenter;
        [center addObserver:target selector:@selector(pause:) name:NSMenuDidBeginTrackingNotification object:nil];
        [center addObserver:target selector:@selector(pause:) name:NSApplicationDidResignActiveNotification object:nil];
        center=NSWorkspace.sharedWorkspace.notificationCenter;
        [center addObserver:target selector:@selector(pause:) name:NSWorkspaceWillSleepNotification object:nil];
        [center addObserver:target selector:@selector(pause:) name:NSWorkspaceScreensDidSleepNotification object:nil];
    }
}

MacDesktop::~MacDesktop() {
    MimiActions* target=native->target;
    target.desktop=nullptr;
    [NSNotificationCenter.defaultCenter removeObserver:target];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:target];
    [target.window.contentView removeGestureRecognizer:native->gesture];
    if(native->monitor) [NSEvent removeMonitor:native->monitor];
}

bool MacDesktop::enabled(Command command) const {
    auto& a=app;
    if(command==Pause) return true;
    if(a.selection_ || a.editor_.running() || a.quitting_) return false;
    if(command>=Undo && command<=All) {
        if(a.input_==App::Input::None || !a.editing_.empty()) return false;
        if(command==Undo) return !a.undo_.empty();
        if(command==Redo) return !a.redo_.empty();
        if(command==Cut || command==Copy) return a.selectAll_ && !a.inputValue_.empty();
        return true;
    }
    if(command==Scroll) return a.input_==App::Input::None ||
        (a.input_==App::Input::Find && a.editing_.empty());
    if(a.input_!=App::Input::None) return command==Find && a.input_==App::Input::Find && a.editing_.empty();
    if(command==Screenshot) return true;
    auto* world=a.world_.get();
    if(a.game_->pending() || a.dialog_!=App::Dialog::None || (world && world->overlay())) return false;
    const bool playing=world?world->playing():!a.home_ && a.game_->loaded() && a.game_->page!=Page::Industries;
    if(command==Week) return !world && playing;
    if(command==History) return world && (playing || world->screen==WorldDesk::Setup || world->screen==WorldDesk::Home);
    if(command==New || command==Open)
        return playing || (world?world->screen==WorldDesk::Home:a.home_);
    if(command==Home) return world?world->screen!=WorldDesk::Home:!a.home_;
    if(command==CopyWorld || command==Find || (command>=FirstPage && command<=LastPage)) return playing;
    if(command==Larger) return a.game_->textScale<200;
    if(command==Smaller) return a.game_->textScale>100;
    return true;
}

bool MacDesktop::checked(Command command) const {
    if(command==Stats) return app.stats_;
    if(command<FirstPage || command>LastPage) return false;
    const int page=command-FirstPage;
    if(app.world_) return app.world_->screen==WorldDesk::Today+page;
    if(app.home_ || !app.game_->loaded()) return false;
    if(page<2) return app.game_->page==Page::Dashboard &&
        app.game_->view==(page==0?View::Office:View::Terminal);
    constexpr Page pages[]={Page::Manager,Page::Group,Page::Reports,Page::Sandbox,Page::Orders,Page::Finance};
    return app.game_->page==pages[page-2];
}

void MacDesktop::post(Intent intent) {
    SDL_Event event{};
    event.type=native->eventType;
    event.user.windowID=SDL_GetWindowID(app.window_);
    native->actions.push_back(intent);
    if(!SDL_PushEvent(&event)) native->actions.pop_back();
}
bool MacDesktop::dispatch(const SDL_Event& e) {
    if(e.type!=native->eventType) return false;
    if(e.user.windowID==SDL_GetWindowID(app.window_) && !native->actions.empty()) {
        const auto intent=native->actions.front();
        native->actions.pop_front();
        if(enabled(intent.command)) perform(intent);
    }
    return true;
}

void App::rememberEdit() {
    redo_.clear();
    if(undo_.size()>=64) undo_.erase(undo_.begin());
    undo_.push_back({inputValue_,cursor_,selectAll_});
}
void App::restoreEdit(bool redo) {
    auto& source=redo?redo_:undo_;
    auto& destination=redo?undo_:redo_;
    if(source.empty()) return;
    destination.push_back({std::move(inputValue_),cursor_,selectAll_});
    inputValue_=std::move(source.back().text);
    cursor_=source.back().cursor;selectAll_=source.back().all;
    inputError_.clear();source.pop_back();
}

void MacDesktop::perform(Intent input) {
    auto& a=app;
    auto* world=a.world_.get();
    const auto command=input.command;
    a.cancelPointer();
    if(command==Pause) {
        native->remainder=0;
        if(world) world->pause();
        return;
    }
    if(command==Scroll || command==Magnify) {
        float x,y,x2,y2;
        if(!a.surface_->fromWindow(input.x,input.y,&x,&y) ||
           !a.surface_->fromWindow(input.x+input.dx,input.y+input.dy,&x2,&y2)) return;
        const bool pinch=command==Magnify;
        const float dx=x2-x,dy=y2-y;
        const Point point{x,y};
        if(pinch && (!std::isfinite(input.dx) || input.dx<=0)) return;
        if(a.onMap() && x<a.mapWidth() && y>=a.top() && y<a.bottom()) {
            if(pinch) a.zoom((input.dx-1)*a.zoom_,x,y);
            else a.shiftMap(dx,-dy);
            return;
        }
        if(world && !world->overlay() && a.dialog_==App::Dialog::None && a.input_==App::Input::None) {
            const bool studio=world->screen==WorldDesk::Studio;
            auto& c=studio?world->studioCamera:world->atlasCamera;
            const auto& b=c.bounds;
            if((studio || world->screen==WorldDesk::Setup || world->screen==WorldDesk::Cities) &&
               SDL_PointInRectFloat(&point,&b) && (pinch || c.scale>1)) {
                c.move(pinch?input.dx:1.f,point,pinch?Point{}:Point{dx,-dy},studio);
                a.hotspots_.clear();
                return;
            }
        }
        if(pinch) return;
        if(a.editor_.stage==gfx::DisplayEditor::Stage::Inspect) {
            a.changeZoom(std::clamp(std::exp(-dy*.006f),.7f,1.4f));return;
        }
        a.focus_=-1;
        const bool finding=a.input_==App::Input::Find;
        native->remainder+=dy/(finding?42.f:1.f);
        const int n=int(native->remainder);
        native->remainder-=n;
        if(finding) a.moveResult(n);
        else a.scroll(n);
        return;
    }
    native->remainder=0;
    a.hotspots_.clear();
    if(command>=Cut && command<=All) {
        const SDL_Scancode keys[]={SDL_SCANCODE_X,SDL_SCANCODE_C,SDL_SCANCODE_V,SDL_SCANCODE_A};
        SDL_KeyboardEvent e{};e.scancode=keys[command-Cut];e.mod=SDL_KMOD_GUI;
        a.editKey(e);return;
    }
    if(command>=FirstPage && command<=Week) {
        SDL_KeyboardEvent e{};e.scancode=SDL_Scancode(SDL_SCANCODE_F1+(command-FirstPage));
        a.key(e);return;
    }
    switch(command) {
        case Undo:case Redo:a.restoreEdit(command==Redo);break;
        case Settings:
            if(world) world->pause();
            a.showDialog(App::Dialog::Settings);break;
        case New:
        case Open:
            if(world) {
                world->open(WorldDesk::Home);
                world->open(command==New?WorldDesk::Setup:WorldDesk::Archives);
            } else if(command==New) a.newGame();
            else a.showDialog(App::Dialog::Slots);
            break;
        case Home:if(world) world->open(WorldDesk::Home);else a.goHome();break;
        case CopyWorld:if(world) world->branchCopy();else a.navigate(Page::Sandbox);break;
        case Guide:if(world) world->popup(WorldDesk::Help);else a.showDialog(App::Dialog::Help);break;
        case History:world->key(SDL_SCANCODE_H);break;
        case Find:if(a.input_==App::Input::Find) a.cancelInput();else a.openFinder();break;
        case Stats:a.stats_=!a.stats_;break;
        case Screenshot:a.capture("manual-screenshot");break;
        case Larger:case Smaller:case Actual:
            a.game_->setTextScale(command==Actual?100:a.game_->textScale+(command==Larger?25:-25));
            a.renderer_->setTextScale(a.game_->textScale);
            a.scroll_=a.modalScroll_=0;a.focus_=-1;
            break;
        default:break;
    }
}
} // namespace gui
