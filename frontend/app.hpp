#pragma once

#include "game.hpp"
#include "ui_motion.hpp"
#include "renderer.hpp"
#include "graphics/lab.hpp"
#ifdef __APPLE__
#include "macos/desktop.hpp"
#endif

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gui {
class WorldDesk;
struct FileSelection;
using Money = group::Money;
using Action = std::function<void()>;
enum class Style { Plain, Primary, Dark, Gold, Ghost, Danger, Glass, Selected, Quiet };

std::string digits(Money value);
std::string cash(Money value);
std::string formatMoney(Money value);
std::string change(Money value);
std::string orgName(group::Org org);
std::string modeName(sim::Mode mode);
std::string verbName(const group::Command& command);
std::string resourceName(group::Resource resource);
std::string week(int number);
int sectorIndex(const std::string& id);
bool exists(const std::string& path);

class App {
public:
    App();
    ~App();
    bool initialize(const Options& options,std::string& error);
    int run();

private:
    friend class WorldDesk;
    std::shared_ptr<WorldDesk> world_;
    struct Hotspot {
        Rect rect;
        Action action;
        std::string label;
        bool disabled=false, scrollable=false;
        Rect linked{}; // a map pin and its building are one keyboard stop
        bool tooltip=false;
        float cap=0;
        bool overObject(Point p) const;
    };
    enum class Input { None, Find, Units, Price, Advance, Delivery, Alias, Branch, Compare, Amount,
                       PolicyLimit, PolicyReserve, Capacity, Priority, Lots, NewSlot, Founder, WorldText };
    enum class Dialog { None, Settle, Help, Settings, Companies, Sectors, Sources, Compare,
                        Contract, Slots, Pause, Result, Market, Journal, Exit };
    struct Slot { std::string name; SDL_Time modified; };
    struct Region { float x,y,w,h; };

    void frame();
    bool drawFrame();
    int graphicsCheck();
    int graphicsStudy();
    void waitForInput() const;
#ifdef __APPLE__
    int benchmark();
    friend class MacDesktop;
    std::unique_ptr<MacDesktop> desktop_;
    struct EditState { std::string text; size_t cursor; bool all; };
    std::vector<EditState> undo_,redo_;
    void rememberEdit();
    void restoreEdit(bool redo);
#endif
    void updateLayout(int width,int height);
    void resize(int width,int height);
    void events(bool& quit);
    void key(const SDL_KeyboardEvent& event);
    void press(int index);
    void focusControl(int index);
    void stepFocus(int direction);
    bool focusNeighbor(SDL_Scancode direction);
    void trackScroll(float y);
    void cancelPointer();
    void activateInput(Input input,const std::string& value);
    void positionIME(float x,float top,float bottom);
    void commitInput();
    void openFinder();
    void finderDialog();
    void moveResult(int delta);
    void visitResult(int index);
    size_t textOffset(const std::string& line,float x) const;
    void placeCaret(float x,bool all);
    void textField(float x,float top,float width,const std::string& placeholder="");
    int resultIndex_=0;
    std::string previousQuery_;
    void cancelInput();
    void editKey(const SDL_KeyboardEvent& event);
    void type(const std::string& value);
    void setScale();
    void scroll(int delta);
    void navigate(Page page,int tab=0);
    void setView(View view);
    void selectCompany(int id);
    void replaceGame(const Options& options);
    void afterLoad();
    void goHome();
    void previewCommand(const std::string& verb,const std::string& arg="",Money amount=0);
    void confirm();
    void settle();
    void pickSlot(const std::string& path);
    void newGame();
    void scanSlots();
    void createCompany();
    void branch();
    void capture(const std::string& name);
    void injectKey(SDL_Scancode key,SDL_Keymod modifiers=SDL_KMOD_NONE,bool repeat=false);
    void buildAcceptance();
    void runAcceptanceStep();
    void accept(bool condition,const std::string& description);
    void screenshotStep(const std::string& name);

    float W() const { return float(width_); }
    float H() const { return float(height_); }
    bool big() const { return game_->textScale>100; }
    float row(float size) const { return big()?size*1.28f:size; }
    float margin() const;
    float top() const { return big()?84.f:72.f; }
    float bottom() const { return H()-(big()?84.f:74.f); }
    float body() const { return top()+(big()?83.f:70.f); }
    float clock() const;
    bool motionEnabled() const {
        return game_->motion && !reduceMotion_ && (!acceptance_ || previewTime_) && !options_.graphicsCheck;
    }
    float animate(Motion& track,float target,int settleMs=320);
    void finish(float bottomY);
    void scrollArea(float start,float end,int& value);
    void endArea(int& value,int& maximum);
    void scrollbar(float x,float y,float h,int value,int maximum);
    void panel(float x,float y,float w,float h,Color color=theme::Paper,float radius=13);
    void title(const std::string& label,float x,float y,float w,Icon icon=Icon::None);
    void pageTitle(const std::string& name,const std::string& sub="");
    void badge(const std::string& value,float x,float y,float w,Color fg=theme::Teal,
               Color bg=theme::Foam,Icon icon=Icon::None);
    void meter(float x,float y,float w,float value,Color color,Color bg=theme::Line,float h=6);
    void valueLine(const std::string& name,const std::string& value,float x,float cy,float w,
                   Color color=theme::Ink,bool strong=false);
    bool hot(const std::string& name,Rect rect,Action action,bool disabled=false,Rect linked={},float cap=0);
    void button(const std::string& label,float x,float y,float w,float h,Action action,
                Style style=Style::Plain,Icon icon=Icon::None,bool disabled=false,int size=15);
    void iconButton(Icon icon,const std::string& label,float x,float y,float d,Action action,
                    Style style=Style::Plain,bool disabled=false);
    void field(const std::string& label,Input input,const std::string& value,float x,float y,float w);
    void stepper(const std::string& label,Input input,int value,int lo,int hi,int step,float x,float y,
                 float w,const std::string& unit, std::function<void(int)> set);
    void tabs(const std::vector<std::string>& items,int& selected,float x,float y,float w,float h);
    void pageTabs(const std::vector<std::string>& items,int& selected,float width);
    void toggle(const std::string& label,bool on,float x,float y,float w,Action action,bool disabled=false);
    void navBar();
    void topBar();
    void toast();
    void sparkles(float x,float y,float w,float h);
    void harbor();
    void industryPage();
    bool onMap() const;
    void spatialView();
    void journal(float left,bool popup=false);
    void paper(Rect a,unsigned seed=703);
    void telemetryPanel();
    void trackFrame(double cpu);
    float bookWidth() const;
    float mapWidth() const { return W()-bookWidth(); }
    float sunHour() const;
    void locate(Facility building,Room room);
    void resizeBook(float x);
    bool resizingBook_=false,stats_=false;
    bool haveSpace_=true;
    int graphicTab_=0;
    gfx::DisplayEditor editor_;
    void startInspection(bool detection);
    bool inspectionFrame();
    void comparisonDialog();
    void detectionDialog();
    void cancelEditorStep();
    void changeZoom(float factor);
    void applyDisplay();
    void restoreWindow();
    bool setWindowMode(const gfx::Preferences&);
    float inspectionTime_=0;
    Uint64 lastFrame_=0,frameStart_=0;
    gfx::Telemetry perf_;
    std::array<float,100> cpuHistory_{};
    std::array<int,100> presentedHistory_{};
    int samples_=0;
    void place(Place where,bool keepParent=false);
    void visit(int index);
    void leavePlace();
    void zoom(float step,float x,float y);
    void shiftMap(float dx,float dy);
    void centerMap();
    void marketDialog();
    void office();
    void terminalDashboard();
    void timeline(float x,float y,float w,float h);
    void contractTable(float x,float y,float w);
    void ordersPage();
    const play::Preview& baseOffer(bool rush);
    void previewOffer(bool rush);
    void offerSheet(float x,float y,float w);
    void quoteCard(bool rush,float x,float y,float w,float h);
    void financePage();
    void managerPage();
    void groupPage();
    void reportsPage();
    void challenge(float x,float y,float w,float h,bool dark=false);
    void sandboxPage();
    void branchControls(float x,float y,float w);
    void cashChart(float x,float y,float w,float h,const std::vector<group::Report>& data);
    void ledgerPage(float x,float y,float w);
    void showDialog(Dialog which);
    Region modal(float width,float height,const std::string& name,Icon icon,bool close=true,float anchorHeight=0);
    void dialog();
    void inputDialog();
    void pendingDialog();
    void settleDialog();
    void resultDialog();
    void compareDialog();
    void slotDialog();
    void chooseImport();
    void finishImport();
    void selectionDialog();
    void contractDialog();
    void settingsDialog();
    void helpDialog();

    SDL_Window* window_=nullptr;
    std::unique_ptr<gfx::Canvas> surface_;
    SDL_Cursor* pointer_=nullptr;
    SDL_Cursor* beam_=nullptr;
#ifdef __APPLE__
    Uint64 renderTimeNS_=0;
#endif
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<Game> game_;
    Options options_;
    std::string backend_,screenshotPath_;
    std::vector<Hotspot> hotspots_;
    int focus_=-1, hover_=-1;
    // Only restore focus to the same control on the same screen.
    struct ReturnFocus {
        int index=-1;
        std::string label;
        Page page=Page::Industries;
        View view=View::Office;
        bool home=false;
    } returnFocus_;
    int pressedControl_=-1;
    Rect pressedRect_{};
    struct ScrollTrack {
        Rect hit{};
        float thumb=0,top=0,grab=0;
        int max=0;
        bool dragging=false;
    } track_;
    float mouseX_=-1000,mouseY_=-1000;
    int width_=1280,height_=720;
    MapView map_;
    struct Camera {
        Place where;
        float zoom,panX,panY;
    };
    std::vector<Camera> parents_;
    float panX_=0,panY_=0,zoom_=1;
    float downX_=0,downY_=0;
    bool panning_=false,dragged_=false;
    std::string pressedName_;
    Uint64 arrived_=0;
    int scroll_=0,maxScroll_=0,modalScroll_=0,maxModalScroll_=0;
    float clipTop_=0,clipBottom_=0,contentEnd_=0;
    int lastLayer_=-1;
    bool refreshSoon_=false;
    bool reduceMotion_=false;
    Uint64 frameTime_=0,previewTime_=0;
    Motion pressMotion_;
    int animatedControl_=-1;
    std::string animatedName_;
    Page lastPage_=Page::Industries;
    View lastView_=View::Office;
    bool quitting_=false, home_=true, drawingModal_=false, inScroll_=false;
    Input input_=Input::None;
    // Desktop acceptance supplies an isolated clipboard, never the player's.
    std::function<bool(const char*)> writeClipboard_=SDL_SetClipboardText;
    std::function<char*()> readClipboard_=SDL_GetClipboardText;
    std::string inputValue_,editing_,inputError_;
    size_t cursor_=0;
    int compositionStart_=-1;
    SDL_Rect inputCaret_{};
    bool selectAll_=false;
    Dialog dialog_=Dialog::None;
    Uint64 noticeTime_=0,noticeId_=0;
    Rect inputBox_{};
    float inputOrigin_=0,inputScroll_=0;
    std::vector<Slot> slots_;
    std::shared_ptr<FileSelection> selection_;
    std::string newSlot_="main",founder_,slotError_;
    std::string comparisonSlot_,comparisonPath_,branchSlot_="branch";
    std::string groupSector_="software";
    Money amount_=10000;
    int lots_=1;
    group::Policy policy_;
    int sortColumn_=0,selectedContract_=0;
    bool sortAscending_=true;
    std::vector<int> compared_;
    int industryFilter_=0,managerTab_=0,reportTab_=0,financeTab_=0,groupTab_=0,orderTab_=0;
    int reportPage_=0,ledgerPage_=0;
    // Cache read-only projections until the current file, company or revision changes.
    play::Desk desk_;
    std::unique_ptr<play::Preview> baseOffers_[2];
    play::CashRisk risk_;
    std::string deskFile_;
    play::Origin origin_;
    std::string originError_;
    std::vector<std::size_t> contractOrder_;
    group::Contract contractDetail_;
    struct ComparisonHistory {
        std::string comparison, error;
        SDL_Time modified = -1;
        std::unique_ptr<play::Session> other;
        std::vector<play::Comparison> recent;
        play::Comparison divergence;
        int searchEnd = 0;
        std::vector<play::Comparison> read(const play::Session& left, int start, int end);
        void refresh(const Game& game, const std::string& path, SDL_Time stamp);
    } comparisonHistory_;
    struct ManagerHistory {
        std::string file, error;
        int unit = 0, page = 0;
        long long revision = -1, end = 0;
        std::vector<group::Audit> matches;
        static constexpr int pageSize=4;
        bool needsMore() const {
            return error.empty() && end>0 && int(matches.size())<=(page+1)*pageSize;
        }
        void append(const std::vector<group::Audit>& entries);
        void refresh(const Game& game);
    } managerHistory_;
    std::vector<play::Preview> offers_;
    std::string offerSector_;
    int offerCompany_=0;
    std::vector<group::Report> reports_;
    std::vector<group::Ledger> entries_;
    int fetchedReport_=-1,fetchedLedger_=-1;
    std::string reportError_,ledgerError_;
    bool acceptance_=false,acceptanceDone_=false;
    int acceptanceStep_=0;
    std::vector<Action> acceptanceSteps_;
    std::string acceptanceReport_;
};
} // namespace gui
