// Run only in the isolated --world-check and --acceptance campaigns.
#import <AppKit/AppKit.h>
#include "../app.hpp"
#include "../business/desk.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace gui {
void MacDesktop::check() {
    @autoreleasepool {
        auto& a=app;
        auto require=[](bool pass,const char* message) {
            if(!pass) throw std::runtime_error(std::string("AppKit: ")+message);
        };
        auto pump=[&] {
            bool quit=false;
            a.events(quit);
            // A preceding pump may have left the end-of-batch sentinel before
            // the queued Cocoa intent. Consume the next batch as the game does.
            if(SDL_HasEvents(SDL_EVENT_USER,SDL_EVENT_LAST) ||
               SDL_HasEvents(SDL_EVENT_TEXT_EDITING,SDL_EVENT_TEXT_INPUT)) a.events(quit);
            require(!quit && !a.quitting_,"window closed");
        };
        auto draw=[&] {
            a.surface_->beforeInput();
            require(a.drawFrame(),"no rendered frame");
        };
        NSMenu* bar=NSApp.mainMenu;
        auto item=[&](Command command) -> NSMenuItem* {
            for(NSMenuItem* section in bar.itemArray)
                for(NSMenuItem* it in section.submenu.itemArray)
                    if(it.action==@selector(choose:) && it.tag==command) return it;
            throw std::runtime_error("AppKit: missing menu command "+std::to_string(command));
        };
        auto click=[&](Command command) {
            NSMenuItem* entry=item(command);
            [entry.menu update];
            require(entry.isEnabled,"click unexpectedly disabled");
            [entry.menu performActionForItemAtIndex:[entry.menu indexOfItem:entry]];
            pump();
        };
        // Exercise key equivalents on the installed NSMenu, including the
        // raw SDL event Cocoa sends before dispatching the same key.
        auto shortcut=[&](Command command,SDL_Scancode scancode) {
            NSMenuItem* entry=item(command);
            [entry.menu update];
            require(entry.isEnabled,"command unexpectedly disabled");
            SDL_Event raw{};
            raw.type=SDL_EVENT_KEY_DOWN;
            raw.key.windowID=SDL_GetWindowID(a.window_);
            raw.key.which=1;raw.key.down=true;raw.key.mod=SDL_KMOD_GUI;
            if(entry.keyEquivalentModifierMask&NSEventModifierFlagOption) raw.key.mod|=SDL_KMOD_ALT;
            if(entry.keyEquivalentModifierMask&NSEventModifierFlagShift) raw.key.mod|=SDL_KMOD_SHIFT;
            raw.key.scancode=scancode;
            require(SDL_PushEvent(&raw),"raw key not queued");
            // Cocoa's charactersIgnoringModifiers keeps the Shift modifier.
            NSString* characters=raw.key.mod&SDL_KMOD_SHIFT?
                entry.keyEquivalent.uppercaseString:entry.keyEquivalent;
            NSEvent* e=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                modifierFlags:entry.keyEquivalentModifierMask timestamp:NSProcessInfo.processInfo.systemUptime
                windowNumber:NSApp.mainWindow.windowNumber context:nil characters:characters
                charactersIgnoringModifiers:characters isARepeat:NO keyCode:0];
            if(![bar performKeyEquivalent:e])
                throw std::runtime_error(std::string("AppKit: key equivalent failed for ")+entry.title.UTF8String);
            pump();
        };
        pump();
        require([bar itemWithTitle:@"文件"] && [bar itemWithTitle:@"前往"] &&
                NSApp.helpMenu && NSApp.windowsMenu,"menu bar");
        if(!a.world_) {
            const auto revision=a.game_->state().revision;
            shortcut(Week,SDL_SCANCODE_9);
            require(a.dialog_==App::Dialog::Settle && !enabled(Week) && !enabled(Home),
                    "weekly settlement must open its preview exactly once");
            a.showDialog(App::Dialog::None);
            a.accept(enabled(Week) && a.game_->state().revision==revision,
                     "Mac 前往菜单与 Cmd + 9 打开周结算预览，取消后经营进度不变");
            return;
        }
        auto& desk=*a.world_;
        if(desk.screen==WorldDesk::Home) {
            require(!enabled(CopyWorld) && !enabled(FirstPage),"no active campaign");
            click(History);
            require(desk.pop==WorldDesk::Almanac && desk.subject==desk.opening().city,
                    "featured city archive");
            desk.popup(WorldDesk::None);
            shortcut(New,SDL_SCANCODE_N);
            require(desk.screen==WorldDesk::Setup && enabled(History),"new campaign setup");
            click(History);
            require(desk.pop==WorldDesk::Almanac && !enabled(Home),"history modal");
            desk.popup(WorldDesk::None);
            click(Home);
            shortcut(Open,SDL_SCANCODE_O);
            require(desk.screen==WorldDesk::Archives,"load campaign screen");
            click(Home);
            require(desk.screen==WorldDesk::Home && !desk.playing() && desk.slots.empty(),
                    "browsing created a world");
            return;
        }
        const auto initialScale=a.game_->textScale;
        shortcut(Settings,SDL_SCANCODE_COMMA);
        require(a.dialog_==App::Dialog::Settings,"settings did not open");
        require(!enabled(Find),"search crossed settings overlay");
        a.showDialog(App::Dialog::None);
        const bool before=a.stats_;
        for(int i=0;i<2;++i) {
            click(Stats);
            require(a.stats_==(i?before:!before) && checked(Stats)==a.stats_,"stats toggle");
        }
        shortcut(Find,SDL_SCANCODE_K);
        require(a.input_==App::Input::Find && SDL_TextInputActive(a.window_),"search toggled twice");
        NSWindow* window=(__bridge NSWindow*)SDL_GetPointerProperty(
            SDL_GetWindowProperties(a.window_),SDL_PROP_WINDOW_COCOA_WINDOW_POINTER,nullptr);
        NSView* view=window.contentView;
        const NSRect pixels=[view convertRectToBacking:view.bounds];
        int width=0,height=0;
        require(a.surface_->outputSize(&width,&height) && std::abs(width-NSWidth(pixels))<=1 &&
                std::abs(height-NSHeight(pixels))<=1,"Metal backing size differs from Cocoa");
        // Older AppKit SDKs don't declare NSObject methods on NSTextInputClient.
        NSResponder* responder=window.firstResponder;
        require([responder respondsToSelector:@selector(setMarkedText:selectedRange:replacementRange:)],
                "missing text input client");
        id<NSTextInputClient> client=(id<NSTextInputClient>)responder;
        [client setMarkedText:@"hui" selectedRange:NSMakeRange(3,0) replacementRange:NSMakeRange(NSNotFound,0)];
        a.capture("mac-composition");
        pump();draw();
        require(a.inputValue_.empty(),"preedit text committed early");
        require(a.editing_=="hui",window.isKeyWindow?"preedit text missing":"IME check interrupted by focus loss");
        require(!enabled(Find) && !enabled(FirstPage) && !enabled(Paste),"IME must own composition");
        [client insertText:@"回款" replacementRange:NSMakeRange(NSNotFound,0)];
        pump();draw();
        require(a.editing_.empty() && a.inputValue_=="回款","Chinese commit");
        const SDL_Rect caret=a.inputCaret_;
        const auto candidate=[client firstRectForCharacterRange:NSMakeRange(0,0) actualRange:nullptr];
        const NSRect rect=[window convertRectFromScreen:candidate];
        require(caret.w>0 && caret.h>0 && std::abs(NSMinX(rect)-caret.x)<3 &&
                std::abs(NSHeight(view.bounds)-NSMaxY(rect)-caret.y)<3,"IME candidate anchor");
        shortcut(All,SDL_SCANCODE_A);
        a.type("分店");
        require(a.inputValue_=="分店" && enabled(Undo),"replace selection");
        shortcut(Undo,SDL_SCANCODE_Z);
        require(a.inputValue_=="回款" && a.selectAll_,"undo must restore the original selection");
        shortcut(Redo,SDL_SCANCODE_Z);
        require(a.inputValue_=="分店" && !enabled(Redo),"redo text");
        shortcut(Undo,SDL_SCANCODE_Z);
        // Exercise menu editing without reading or replacing the user's pasteboard.
        std::string clipboard;
        const auto write=a.writeClipboard_;
        const auto read=a.readClipboard_;
        a.writeClipboard_=[&](const char* text) {clipboard=text;return true;};
        a.readClipboard_=[&] {return SDL_strdup(clipboard.c_str());};
        shortcut(Copy,SDL_SCANCODE_C);
        require(clipboard=="回款" && a.inputValue_==clipboard,"copy selection");
        shortcut(Cut,SDL_SCANCODE_X);
        require(clipboard=="回款" && a.inputValue_.empty() && !enabled(Redo),"cut selection");
        shortcut(Paste,SDL_SCANCODE_V);
        require(a.inputValue_=="回款","paste once");
        a.writeClipboard_=write;
        a.readClipboard_=read;
        shortcut(Find,SDL_SCANCODE_K);
        require(a.input_==App::Input::None && !enabled(Undo),"search did not close");
        shortcut(CopyWorld,SDL_SCANCODE_S);
        require(a.input_==App::Input::WorldText && a.undo_.empty(),"branch dialog");
        a.cancelInput();
        shortcut(Screenshot,SDL_SCANCODE_S);
        require(a.input_==App::Input::None && a.screenshotPath_.find("manual-screenshot-")!=std::string::npos,
                "Shift+Command+S must not create a world copy");
        draw();
        if(initialScale<=175) {
            shortcut(Larger,SDL_SCANCODE_EQUALS);
            require(a.game_->textScale==initialScale+25,"font zoom");
            shortcut(Smaller,SDL_SCANCODE_MINUS);
        } else {
            shortcut(Smaller,SDL_SCANCODE_MINUS);
            require(a.game_->textScale==initialScale-25,"font zoom");
            shortcut(Larger,SDL_SCANCODE_EQUALS);
        }
        require(a.game_->textScale==initialScale,"font restored");
        shortcut(Guide,SDL_SCANCODE_SLASH);
        require(desk.pop==WorldDesk::Help && !enabled(New),"help overlay");
        a.capture("mac-guide");draw();
        desk.popup(WorldDesk::None);
        for(int i=0;i<8;++i) {
            shortcut(Command(FirstPage+i),SDL_Scancode(SDL_SCANCODE_1+i));
            require(desk.screen==WorldDesk::Today+i && checked(Command(FirstPage+i)),"page selection");
            draw();
            if(desk.screen!=WorldDesk::Cities && desk.screen!=WorldDesk::Studio) continue;
            const auto& c=desk.screen==WorldDesk::Cities?desk.atlasCamera:desk.studioCamera;
            const auto b=c.bounds;
            const float cx=b.x+b.w/2,cy=b.y+b.h/2;
            float x=0,y=0,u=0,v=0;
            require(b.w>0 && b.h>0 && a.surface_->toWindow(cx,cy,&x,&y) &&
                    a.surface_->fromWindow(x,y,&u,&v) && std::abs(u-cx)<.1f && std::abs(v-cy)<.1f,
                    "Retina coordinate round trip");
            post({Magnify,x,y,1.5f});pump();draw();
            const auto previous=c.dx,top=c.dy;
            post({Scroll,x,y,18,4});pump();
            a.capture(desk.screen==WorldDesk::Cities?"mac-map":"mac-studio");draw();
            require(c.scale>1.4f && c.dx>previous && c.dy<top,"map pinch and scroll");
            post({Magnify,x,y,.25f});pump();draw();
            require(c.scale==1 && c.dx==0,"map reset");
            desk.key(SDL_SCANCODE_EQUALS);draw();
            require(c.scale>1,"keyboard map zoom");
            desk.key(SDL_SCANCODE_0);draw();
            require(c.scale==1 && c.dx==0,"keyboard map reset");
        }
        shortcut(FirstPage,SDL_SCANCODE_1);
        desk.play(4);require(desk.speed==4,"clock not running");
        post({Pause});pump();
        require(!desk.speed,"sleep or menu tracking advanced the clock");
        desk.resumeSpeed=1;
        std::cout<<"AppKit controls passed: menus, keyboard, NSTextInputClient, isolated clipboard, undo/redo, "
                    "8 pages, Retina mapping, injected pinch/scroll and pause, backing "
                 <<width<<"x"<<height<<" at "<<window.backingScaleFactor<<"x\n";
    }
}
} // namespace gui
