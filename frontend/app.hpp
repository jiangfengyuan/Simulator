#pragma once

#include "game.hpp"
#include "renderer.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gui {

class App {
public:
    App();
    ~App();
    bool initialize(const Options& options, std::string& error);
    int run();

    Game& game() { return *game_; }
    void replaceGame(const Options& options);
    void capture(const std::string& name);
    void resize(int width, int height);
    void injectKey(SDL_Scancode key, SDL_Keymod modifiers = SDL_KMOD_NONE);
    void buildAcceptance();
    const std::string& acceptanceReport() const { return acceptanceReport_; }

private:
    struct Hotspot {
        SDL_FRect rect;
        std::function<void()> action;
        std::string label;
        bool disabled = false;
    };
    enum class Input { None, Units, Price, Advance, Delivery, Alias, Branch, Compare, Amount, PolicyLimit, PolicyReserve };
    enum class Dialog { None, Settle, Help };

    void frame();
    void updateLayout(int width, int height);
    void nameDialog();
    void events(bool& quit);
    void key(const SDL_KeyboardEvent& event);
    void activateInput(Input input, const std::string& value);
    void commitInput();
    void cancelInput();
    void adjustTerm(Input input, int delta);
    void button(const std::string& label, float x, float y, float w, float h, std::function<void()> action, bool disabled = false, bool primary = false);
    void inputField(const std::string& label, Input input, const std::string& value, float x, float y, float w);
    void panel(float x, float y, float w, float h, const std::string& title = "");
    void heading(const std::string& text, float x, float y, int size = 24);
    void money(const std::string& label, group::Money value, float x, float y, float w, bool strong = false);
    void topBar();
    void navigation();
    void statusBar();
    void industryPage();
    void dashboard();
    void office(bool orders);
    void terminalDashboard();
    void ordersPage();
    void managerPage();
    void groupPage();
    void reportsPage();
    void sandboxPage();
    void pendingDialog();
    void settleDialog();
    void helpDialog();
    void companySelector(float x, float y, float w);
    void quoteCard(const std::string& title, const group::Quote& quote, float x, float y, float w, bool rush);
    void timeline(float x, float y, float w, float h);
    void contractTable(float x, float y, float w, float h);
    void previewCommand(const std::string& verb, const std::string& arg = "", group::Money amount = 0);
    void runAcceptanceStep();
    void accept(bool condition, const std::string& description);
    void screenshotStep(const std::string& name);

    SDL_Window* window_ = nullptr;
    SDL_Renderer* sdlRenderer_ = nullptr;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<Game> game_;
    Options options_;
    std::string backend_;
    std::vector<Hotspot> hotspots_;
    int focus_ = -1;
    float mouseX_ = -1000, mouseY_ = -1000;
    int width_ = 1280, height_ = 720;
    int scroll_ = 0;
    int maxScroll_ = 0;
    int lastLayer_ = -1;
    int firstContent_ = 0;
    Page lastPage_ = Page::Industries;
    View lastView_ = View::Office;
    Input input_ = Input::None;
    std::string inputValue_;
    Dialog dialog_ = Dialog::None;
    std::string screenshotPath_;
    std::string comparisonSlot_ = "main";
    std::string comparisonPath_;
    std::string branchSlot_ = "branch";
    std::string groupSector_ = "software";
    group::Money amount_ = 10000;
    group::Policy policy_;
    int sortColumn_ = 0;
    bool sortAscending_ = true;
    std::vector<int> compared_;
    bool acceptance_ = false;
    bool acceptanceDone_ = false;
    int acceptanceStep_ = 0;
    std::vector<std::function<void()>> acceptanceSteps_;
    std::string acceptanceReport_;
    std::string manufacturingPath_;
};

std::string formatMoney(group::Money value);
std::string orgName(group::Org org);
std::string modeName(sim::Mode mode);

} // namespace gui
