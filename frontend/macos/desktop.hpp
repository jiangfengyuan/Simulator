#pragma once

#include <SDL3/SDL.h>
#include <memory>

namespace gui {
class App;

// The AppKit callbacks enqueue UI intents. Only the SDL event loop may
// change a controller, including when Cocoa is tracking a menu or gesture.
class MacDesktop {
public:
    enum Command {
        Settings, New, Open, CopyWorld, Home, Undo, Redo, Cut, Copy, Paste, All,
        Smaller, Larger, Actual, Stats, Screenshot, Find, FirstPage,
        LastPage=FirstPage+7, Week, Guide, History, Pause, Scroll, Magnify
    };
    struct Intent {
        Command command;
        float x=0,y=0,dx=0,dy=0;
    };
    explicit MacDesktop(App&);
    ~MacDesktop();
    bool reducedMotion() const;
    bool enabled(Command command) const;
    bool checked(Command command) const;
    void post(Intent intent);
    bool dispatch(const SDL_Event&);
    void check();
private:
    void perform(Intent intent);
    App& app;
    struct Impl;
    std::unique_ptr<Impl> native;
};
} // namespace gui
